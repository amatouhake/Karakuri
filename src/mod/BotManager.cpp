#include "mod/BotManager.h"

#include "core/Gaze.h"
#include "core/Niche.h"
#include "mod/DecisionLog.h"
#include "mod/Game.h"
#include "mod/World.h"
#include "mod/Mod.h"

#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/command/EnumName.h"
#include "ll/api/service/Bedrock.h"

#include "mc/server/SimulatedPlayer.h"
#include "mc/server/sim/LookAtIntent.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/ShapeType.h"
#include "mc/world/phys/AABB.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/level/material/Material.h"
#include "mc/world/level/GameType.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/dimension/Dimension.h"

#include <chrono>
#include <cmath>

namespace karakuri {

namespace {
constexpr int   kRespawnDelay = 20;
// The fight reflex takes on monsters this far: as far as an archer counts for an armed bot, or one
// shooting from 15 blocks stopped the job and was never gone for.
constexpr float kRangedRadius = Senses{}.rangedArmed;

std::unique_ptr<Job> makeReflexJob(Reflex r) {
    switch (r) {
    case Reflex::Surface:
        return makeSurface();
    case Reflex::Flee:
        return makeFlee();
    case Reflex::Fight:
        return makeAttack(std::nullopt, kRangedRadius);
    case Reflex::Rest:
        return makeRest();
    case Reflex::Douse:
        return makeDouse();
    case Reflex::Block:
        return makeBlock();
    case Reflex::Drink:
        return makeMilk();
    default:
        return makeEat();
    }
}

// Night as far as monsters and beds are concerned (ticks within the 24000-tick day).
bool isNightTime(int64_t time) {
    auto t = time % 24000;
    return t >= 12542 && t < 23460;
}

// The last stretch of daylight before night: about 75 s of warning to finish up and take cover.
constexpr int64_t kDuskStart = 11000;
bool              isDusk(int64_t time) {
    auto t = time % 24000;
    return t >= kDuskStart && t < 12542;
}
} // namespace

BotManager& BotManager::instance() {
    static BotManager m;
    return m;
}

Bot* BotManager::find(std::string const& name) {
    auto it = mBots.find(name);
    return it == mBots.end() ? nullptr : &it->second;
}

SimulatedPlayer* BotManager::resolve(Bot const& bot) const {
    auto level = ll::service::getLevel();
    if (!level) return nullptr;
    auto* p = level->getPlayer(bot.name);
    return p && p->isSimulated() ? static_cast<SimulatedPlayer*>(p) : nullptr;
}

Observation const& BotManager::observe(Bot const& bot, SimulatedPlayer& sp) const {
    if (bot.seenTick != mTick && !mInListener) {
        bot.seen     = karakuri::observe(sp, (int)std::min<int64_t>(mTick - bot.lastHurtTick, 1 << 30));
        bot.seenTick = mTick;
    }
    return bot.seen;
}

Observation const& BotManager::observation(SimulatedPlayer& sp) {
    static Observation none;
    auto*              bot = find(sp.getRealName());
    return bot ? observe(*bot, sp) : none;
}

bool BotManager::nearDanger(SimulatedPlayer& sp, BlockPos const& p) {
    auto* bot = find(sp.getRealName());
    return bot && karakuri::nearDanger(bot->danger, p.x, p.y, p.z, mTick, (int)sp.getDimensionId());
}

std::optional<DeathSpot> BotManager::deathToRecover(SimulatedPlayer& sp) {
    auto* bot = find(sp.getRealName());
    return bot ? karakuri::deathToRecover(bot->deaths, (int)sp.getDimensionId()) : std::nullopt;
}

void BotManager::pickedUpPart(SimulatedPlayer& sp, DeathSpot const& d, int got) {
    if (auto* bot = find(sp.getRealName())) karakuri::pickedUpPart(bot->deaths, d, got);
}

void BotManager::forgetDeath(SimulatedPlayer& sp, DeathSpot const& d) {
    // The pick-up looks 16 around the bot; what lay at a death scatters a few blocks.
    auto p = sp.getFeetPos();
    if (auto* bot = find(sp.getRealName())) forgetDeaths(bot->deaths, d, p.x, p.y, p.z, 12);
}

nlohmann::json BotManager::stateJson(Bot const& bot, SimulatedPlayer& sp) const {
    auto s      = decisions::snapshot(sp, observe(bot, sp));
    s["job"]    = bot.job ? nlohmann::json(bot.job->describe()) : nlohmann::json(nullptr);
    s["reflex"] = toString(bot.arbiter.current());
    return s;
}

void BotManager::emit(Bot const& bot, std::string kind, std::string detail, uint64_t jobId, std::string state, ItemChange change, Facts facts) {
    Event e{0, mTick, bot.name, std::move(kind), jobId, std::move(state), std::move(detail), std::move(change), std::move(facts)};
    e.id = mEvents.push(e);
    if (e.kind == "job_finished") {
        if (auto it = mTell.find(e.jobId); it != mTell.end()) {
            // A job another one replaced, or a stop, was the player's own doing: nothing to add.
            auto level = ll::service::getLevel();
            if (auto* p = level && e.state != "cancelled" ? level->getPlayer(it->second) : nullptr)
                p->sendMessage(fmt::format("{}: {} {}", bot.name, e.state, e.detail));
            mTell.erase(it);
        }
    }
    // A removed bot is still in the level for a moment, but its state is no longer worth recording.
    auto* sp = e.kind == "removed" ? nullptr : resolve(bot);
    if (sp) {
        auto snap = stateJson(bot, *sp);
        decisions::write(e, &snap);
    } else {
        decisions::write(e);
    }
}

void BotManager::emitWorld(std::string kind, std::string detail, Facts facts) {
    Event e{0, mTick, "", std::move(kind), 0, "", std::move(detail), {}, std::move(facts)};
    e.id = mEvents.push(e);
    decisions::write(e);
}

void BotManager::mark(std::string const& label) {
    Event e{0, mTick, "", "mark", 0, "", label, {}, {}};
    e.id      = mEvents.push(e);
    auto line = decisions::eventJson(e);
    auto bots = nlohmann::json::object();
    for (auto const& [name, bot] : mBots)
        if (auto* sp = resolve(bot)) bots[name] = stateJson(bot, *sp);
    line["bots"] = std::move(bots);
    decisions::writeRaw(std::move(line));
    logger().info("mark: {}", label);
}

std::optional<BotManager::Info> BotManager::info(std::string const& name) {
    auto* bot = find(name);
    if (!bot) return std::nullopt;
    Info i;
    i.name            = bot->name;
    i.player          = resolve(*bot);
    i.job             = bot->job ? bot->job->describe() : "";
    i.jobStep         = bot->job ? bot->job->doing() : "";
    i.jobId           = bot->job ? bot->jobId : 0;
    i.reflex          = toString(bot->arbiter.current());
    i.pausedBy        = bot->job && bot->heldBy != Reflex::None ? toString(bot->heldBy) : "";
    for (auto const& [id, job] : bot->queue) i.queue.emplace_back(id, job->describe());
    i.scaffold = bot->scaffold;
    i.reflexesEnabled = bot->reflexesEnabled;
    i.resume          = bot->resume;
    if (bot->held) i.held = bot->held->describe();
    i.lastResult      = bot->lastResult;
    return i;
}

std::vector<std::string> BotManager::names() const {
    std::vector<std::string> out;
    for (auto const& [name, _] : mBots) out.push_back(name);
    return out;
}

void BotManager::publishNames() {
    ll::command::CommandRegistrar::getServerInstance().setSoftEnumValues(
        ll::command::enum_name_v<BotName>,
        names()
    );
}

std::string BotManager::spawn(std::string const& name, Vec3 pos, int dimension) {
    if (name.empty() || name.size() > 16) return "bot names are 1 to 16 characters";
    if (find(name)) return fmt::format("bot {} already exists", name);
    auto level = ll::service::getLevel();
    if (!level) return "level not ready";
    if (level->getPlayer(name)) return fmt::format("a player named {} is online", name);

    SimulatedPlayer* sp = SimulatedPlayer::create(name, pos, dimension, {0, 0}).as_ptr();
    if (!sp) return "the engine refused to create the bot";
    sp->setPlayerGameType(GameType::Survival);
    // The End's exit portal shows a player the credits and keeps them out of the level until the
    // client says they are over; a simulated player has no client, and was left out for good.
    sp->mHasSeenCredits = true;

    auto& bot = mBots[name];
    bot.name  = name;
    publishNames();
    logger().info("{} spawned: {}", name, describe(*sp));
    emit(bot, "spawned", describe(*sp));
    return {};
}

std::string BotManager::remove(std::string const& name) {
    auto* bot = find(name);
    if (!bot) return fmt::format("no bot named {}", name);
    if (auto* sp = resolve(*bot)) sp->simulateDisconnect();
    if (bot->job) emit(*bot, "job_finished", bot->job->describe() + ": bot removed", bot->jobId, "cancelled");
    dropQueue(*bot, "bot removed");
    emit(*bot, "removed", "");
    forgetFortressSearch(name);
    forgetHuntPlaces(name);
    mBots.erase(name);
    publishNames();
    logger().info("{} removed", name);
    return {};
}

void BotManager::removeAll() {
    for (auto& [name, bot] : mBots) {
        if (auto* sp = resolve(bot)) sp->simulateDisconnect();
        forgetFortressSearch(name);
        forgetHuntPlaces(name);
    }
    mBots.clear();
}

std::string BotManager::assign(std::string const& name, std::unique_ptr<Job> job, uint64_t* jobId, bool queued) {
    auto* bot = find(name);
    if (!bot) return fmt::format("no bot named {}", name);
    auto* sp = resolve(*bot);
    if (!sp) return fmt::format("{} is not in the world", name);
    if (!sp->isAlive()) return fmt::format("{} is dead and respawns in a moment; try again after the respawned event", name);
    uint64_t id = mNextJobId++;
    if (jobId) *jobId = id;
    // A new order replaces the one waiting for the day.
    bot->held.reset();
    bot->heldTries = 0;
    if (queued && bot->job) {
        logger().info("{} job {} queued", name, job->describe());
        emit(*bot, "job_queued", job->describe(), id);
        bot->queue.emplace_back(id, std::move(job));
        return {};
    }
    if (bot->job) {
        bot->job->cancel(*sp);
        logger().info("{} job {} cancelled: replaced", name, bot->job->describe());
        emit(*bot, "job_finished", bot->job->describe() + ": replaced", bot->jobId, "cancelled");
    }
    dropQueue(*bot, "replaced");
    startJob(*bot, *sp, std::move(job), id);
    return {};
}

void BotManager::startJob(Bot& bot, SimulatedPlayer& sp, std::unique_ptr<Job> job, uint64_t id) {
    bot.jobId         = id;
    bot.invAtJobStart = inventoryCounts(sp);
    bot.placed.clear();
    bot.reserved.clear();
    bot.broke = bot.pathBroke = 0;
    bot.walked = 0;
    bot.walkedFrom.reset();
    bot.levelAtJobStart       = (int)std::floor(sp.getFeetPos().y + 0.1f);
    logger().info("{} job {} started", bot.name, job->describe());
    emit(bot, "job_started", job->describe(), bot.jobId);
    bot.job     = std::move(job);
    bot.heldBy  = Reflex::None;
    bot.yielded = bot.yielded && bot.job->traits().protective;
    // A reflex has the body: the job waits, unless it is the bot's own way out and there is room for it.
    if (bot.acting == Reflex::Flee && bot.job->traits().protective) {
        auto const& seen = observe(bot, sp);
        if (fleeYields(true, false, fleeView(seen).pursuer, bodyState(seen).creeper)) {
            bot.yielded = true;
            releaseReflex(bot, &sp);
        }
    }
    reportHold(bot);
}

void BotManager::dropQueue(Bot& bot, char const* why) {
    for (auto const& [id, job] : bot.queue) {
        logger().info("{} job {} cancelled: {}", bot.name, job->describe(), why);
        emit(bot, "job_finished", fmt::format("{}: not started ({})", job->describe(), why), id, "cancelled");
    }
    bot.queue.clear();
}

std::string BotManager::stop(std::string const& name) {
    auto* bot = find(name);
    if (!bot) return fmt::format("no bot named {}", name);
    auto* sp = resolve(*bot);
    if (sp && bot->job) bot->job->cancel(*sp);
    if (sp && bot->reflex) bot->reflex->cancel(*sp);
    if (bot->job) {
        bot->lastResult = fmt::format("{}: cancelled", bot->job->describe());
        auto change     = sp ? diffCounts(bot->invAtJobStart, inventoryCounts(*sp)) : ItemChange{};
        std::string why = "stopped";
        Facts       facts;
        addPlaced(*bot, why, facts);
        emit(*bot, "job_finished", bot->job->describe() + ": " + why, bot->jobId, "cancelled", std::move(change), std::move(facts));
    }
    dropQueue(*bot, "stopped");
    bot->held.reset();
    bot->heldTries = 0;
    bot->job.reset();
    bot->reflex.reset();
    bot->arbiter.reset();
    bot->acting  = Reflex::None;
    bot->heldBy  = Reflex::None;
    bot->yielded = false;
    return {};
}

std::string BotManager::setScaffold(std::string const& name, std::optional<int> keep, std::optional<bool> planks) {
    auto* bot = find(name);
    if (!bot) return fmt::format("no bot named {}", name);
    if (keep && *keep < 0) return "keep cannot be negative";
    if (keep) bot->scaffold.keep = *keep;
    if (planks) bot->scaffold.planks = *planks;
    logger().info("{} scaffold: keep {}, planks {}", name, bot->scaffold.keep, bot->scaffold.planks ? "placed" : "not placed");
    return {};
}

ScaffoldPolicy BotManager::scaffoldPolicy(SimulatedPlayer& sp) {
    auto* bot = find(sp.getRealName());
    return bot ? bot->scaffold : ScaffoldPolicy{};
}

void BotManager::reserve(SimulatedPlayer& sp, std::string const& item) {
    auto* bot = find(sp.getRealName());
    if (bot && !item.empty() && std::find(bot->reserved.begin(), bot->reserved.end(), item) == bot->reserved.end()) bot->reserved.push_back(item);
}

std::vector<std::string> BotManager::reserved(SimulatedPlayer& sp) {
    auto* bot = find(sp.getRealName());
    // A reflex's own paths place what there is: getting away comes first.
    return bot && bot->job && bot->acting == Reflex::None ? bot->reserved : std::vector<std::string>{};
}

void BotManager::notePlaced(SimulatedPlayer& sp, std::string const& block) {
    auto* bot = find(sp.getRealName());
    // A reflex's own paths (a flee pillaring up) are not the job's doing.
    if (bot && bot->job && bot->acting == Reflex::None) ++bot->placed[block];
}

void BotManager::noteBroke(SimulatedPlayer& sp, bool path) {
    auto* bot = find(sp.getRealName());
    if (!bot || !bot->job || bot->acting != Reflex::None) return;
    ++bot->broke;
    if (path) ++bot->pathBroke;
}

// "path placed 3 cobblestone, 3 oak_planks", and the same as data: what the job's inventory change
// owes to the way there, not to the job itself.
void BotManager::addPlaced(Bot const& bot, std::string& reason, Facts& facts) const {
    if (bot.placed.empty()) return;
    std::string list;
    for (auto const& [block, n] : bot.placed) {
        std::string_view shortName = block;
        if (shortName.rfind("minecraft:", 0) == 0) shortName.remove_prefix(10);
        list += (list.empty() ? "" : ", ") + std::to_string(n) + " " + std::string(shortName);
        facts.emplace_back("placed:" + block, std::to_string(n));
    }
    reason += (reason.empty() ? "" : "; ") + std::string("path placed ") + list;
}

std::string BotManager::hold(std::string const& name, int slot) {
    auto* bot = find(name);
    if (!bot) return fmt::format("no bot named {}", name);
    if (slot < 0 || slot > 8) return "hotbar slots are 0 to 8";
    auto* sp = resolve(*bot);
    if (!sp) return fmt::format("{} is not in the world", name);
    sp->setSelectedSlot(slot);
    return {};
}

std::string BotManager::setTrace(std::string const& name, int every) {
    auto* bot = find(name);
    if (!bot) return fmt::format("no bot named {}", name);
    bot->traceEvery = every;
    return {};
}

SimulatedPlayer* BotManager::player(std::string const& name) {
    auto* bot = find(name);
    return bot ? resolve(*bot) : nullptr;
}

std::string BotManager::setResume(std::string const& name, bool on) {
    auto* bot = find(name);
    if (!bot) return fmt::format("no bot named {}", name);
    bot->resume = on;
    if (!on) {
        bot->held.reset();
        bot->heldTries = 0;
    }
    return {};
}

std::string BotManager::setReflexes(std::string const& name, bool on) {
    auto* bot = find(name);
    if (!bot) return fmt::format("no bot named {}", name);
    bot->reflexesEnabled = on;
    if (!on) {
        releaseReflex(*bot, resolve(*bot));
        bot->arbiter.reset();
        bot->yielded = false;
        reportHold(*bot);
    }
    return {};
}

std::string BotManager::status(std::string const& name) {
    auto* bot = find(name);
    if (!bot) return fmt::format("no bot named {}", name);
    auto* sp = resolve(*bot);
    return fmt::format(
        "{}: {} | job={} reflex={} reflexes={} | last: {}{}",
        name,
        sp ? describe(*sp) : std::string("not in world"),
        bot->job ? bot->job->describe() : bot->held ? "(by day: " + bot->held->describe() + ")" : "-",
        toString(bot->arbiter.current()),
        bot->reflexesEnabled ? "on" : "off",
        bot->lastResult,
        sp ? fmt::format(" | inv: {}", inventorySummary(*sp)) : ""
    );
}

void BotManager::onHurt(SimulatedPlayer& sp, bool byEntity, std::string const& cause) {
    auto* bot = find(sp.getRealName());
    if (!bot) return;
    mInListener = true;
    struct Leave {
        bool& flag;
        ~Leave() { flag = false; }
    } leave{mInListener};
    if (byEntity) bot->lastHurtTick = mTick;
    // Said to whoever follows the job: an agent learned only from bot_status that a stronghold
    // search had taken its bot to 2 health, and the dragon fight's deaths came between two polls.
    if (float hp = (float)sp.getHealth(); hp > 8) {
        bot->lowNoted = false;
    } else if (bot->job && !bot->lowNoted) {
        bot->lowNoted = true;
        emit(*bot, "job_note", fmt::format("{}: the bot is down to {:.0f} health ({})", bot->job->describe(), hp, cause), bot->jobId);
    }
    if (mTick - bot->lastHurtEventTick >= 10) { // at most two hurt events per second
        bot->lastHurtEventTick = mTick;
        logger().info("{} hurt: hp {} ({}{})", bot->name, sp.getHealth(), cause, sp.isOnFire() ? ", burning" : "");
        // Breath that hurts where no cloud is seen: what was seen, to find out why.
        if (cause.starts_with("Magic by ender_dragon")) {
            auto const& o = observation(sp);
            if (!inCloud(o)) {
                std::string seen;
                for (auto const& c : o.clouds) seen += fmt::format(" ({:.1f},{:.1f},{:.1f} r{:.1f})", c.x, c.y, c.z, c.radius);
                logger().info("{} breath where no cloud is seen: feet ({:.1f},{:.1f},{:.1f}), clouds{}", bot->name, o.feetX, o.feetY, o.feetZ,
                              seen.empty() ? " none" : seen);
            }
        }
        emit(*bot, "hurt", fmt::format("hp {} ({})", sp.getHealth(), cause));
    }
}

void BotManager::onChat(Player& said, std::string const& message) {
    // The chat event names the wrong speaker for a simulated player (seen: with two bots, what the
    // second said arrived as the first's; they share one network identity). While a bot of ours is
    // speaking, it is the speaker.
    Player* who = &said;
    if (!mSpeaking.empty())
        if (auto* bot = find(mSpeaking))
            if (auto* sp = resolve(*bot)) who = sp;
    Player&     speaker = *who;
    auto const& name    = speaker.getRealName();
    auto        pos     = speaker.getFeetPos();
    Facts       facts{
        {"from", name},
        {"message", message},
        {"x", std::to_string((int)std::floor(pos.x))},
        {"y", std::to_string((int)std::floor(pos.y))},
        {"z", std::to_string((int)std::floor(pos.z))},
    };
    // A bot's own words come back as chat too: marked, so an agent does not answer itself.
    if (find(name)) facts.emplace_back("bot", "true");
    logger().info("chat <{}> {}", name, message);
    emitWorld("chat", fmt::format("<{}> {}", name, message), std::move(facts));
}

std::string BotManager::say(std::string const& name, std::string const& message) {
    auto* bot = find(name);
    if (!bot) return fmt::format("no bot named {}", name);
    auto* sp = resolve(*bot);
    if (!sp) return fmt::format("{} is not in the world", name);
    if (message.empty()) return "nothing to say";
    if (message.size() > 256) return "a chat message is at most 256 characters";
    mSpeaking = name; // the chat event fires inside this call
    sp->simulateChat(message);
    mSpeaking.clear();
    return {};
}

void BotManager::onDeath(SimulatedPlayer& sp) {
    auto* bot = find(sp.getRealName());
    if (!bot) return;
    mInListener = true;
    struct Leave {
        bool& flag;
        ~Leave() { flag = false; }
    } leave{mInListener};
    {
        auto f = sp.getFeetPos();
        noteDanger(bot->danger, (int)std::floor(f.x), (int)std::floor(f.y), (int)std::floor(f.z), mTick, (int)sp.getDimensionId());
        int items = 0;
        for (auto const& [item, n] : inventoryCounts(sp)) items += n;
        noteDeath(bot->deaths, {f.x, f.y, f.z, (int)sp.getDimensionId(), items, mTick});
    }
    if (bot->job) {
        bot->job->cancel(sp);
        // Where the job was when the bot died: agents asked for the dragon's health then.
        auto doing      = bot->job->doing();
        auto died       = doing.empty() ? std::string("died") : "died (" + doing + ")";
        bot->lastResult = fmt::format("{}: failed ({})", bot->job->describe(), died);
        logger().info("{} job {} failed: {}", bot->name, bot->job->describe(), died);
        emit(*bot, "job_finished", bot->job->describe() + ": " + died, bot->jobId, "failed");
    }
    dropQueue(*bot, "the bot died");
    bot->job.reset();
    bot->reflex.reset();
    bot->arbiter.reset();
    bot->acting       = Reflex::None;
    bot->heldBy       = Reflex::None;
    bot->yielded      = false;
    bot->lastHurtTick = -100000; // do not respawn straight into a fight with the killer
    // A bot that dies before ever standing still (spawned in mid-air, killed by the landing)
    // gets its respawn point where it landed, if that spot is solid ground and open air.
    if (!bot->respawnPointSet && (int)sp.getDimensionId() == 0) {
        BlockPos feet{sp.getFeetPos()};
        auto&    region = sp.getDimensionBlockSource();
        if (isAir(region, feet) && isSolid(region, {feet.x, feet.y - 1, feet.z})) {
            sp.setRespawnPosition(feet, sp.getDimensionId());
            bot->respawnPointSet = true;
            logger().info("{} respawn point set to ({},{},{})", bot->name, feet.x, feet.y, feet.z);
        }
    }
    bot->respawnAt = mTick + kRespawnDelay;
    logger().info("{} died: {}", bot->name, describe(sp));
    emit(*bot, "died", describe(sp));
}

// Takes the body back from the acting reflex.
void BotManager::releaseReflex(Bot& bot, SimulatedPlayer* sp) {
    if (bot.reflex && sp) bot.reflex->cancel(*sp);
    bot.reflex.reset();
    bot.acting = Reflex::None;
}

// Says so when the job starts or stops waiting behind a reflex: a held job looks like a running
// one from outside otherwise.
void BotManager::reportHold(Bot& bot) {
    Reflex holder = bot.job ? bot.acting : Reflex::None;
    if (holder == bot.heldBy) return;
    if (bot.job) {
        if (holder != Reflex::None)
            emit(
                bot, "job_paused", fmt::format("{}: waiting behind the {} reflex", bot.job->describe(), toString(holder)), bot.jobId,
                "paused", {}, {{"by", toString(holder)}}
            );
        else emit(bot, "job_resumed", bot.job->describe(), bot.jobId);
    }
    bot.heldBy = holder;
}

void BotManager::finishJob(Bot& bot, std::unique_ptr<Job>& slot, JobStep const& r, char const* kind) {
    auto what = slot->describe();
    logger().info(
        "{} {} {} {}{}{}",
        bot.name,
        kind,
        what,
        toString(r.state),
        r.reason.empty() ? "" : ": ",
        r.reason
    );
    if (&slot == &bot.job) {
        std::string reason = r.reason;
        ItemChange  change;
        Facts       facts = r.facts;
        addPlaced(bot, reason, facts);
        if (auto* sp = resolve(bot)) {
            change = diffCounts(bot.invAtJobStart, inventoryCounts(*sp));
            if (!change.empty()) reason += (reason.empty() ? "" : "; ") + std::string("inventory ") + formatChange(change);
            // Where the job left the bot: agents asked for bot_status after every job that walked
            // (a gather took one 43 blocks off without saying so).
            if (sp->isAlive()) {
                auto f = sp->getFeetPos();
                facts.emplace_back("bot_at", fmt::format("{},{},{}", (int)std::floor(f.x), (int)std::floor(f.y), (int)std::floor(f.z)));
                if (bot.walked >= 1.0f) facts.emplace_back("walked", std::to_string((int)std::lround(bot.walked)));
                // What the work cost and where it left the bot (docs/DESIGN.md 5.4, evaluation): the
                // blocks broken, and whether the bot can walk back to the height it started at.
                if (bot.broke > 0 || !bot.placed.empty()) {
                    facts.emplace_back("blocks_broken", std::to_string(bot.broke));
                    facts.emplace_back("path_broke", std::to_string(bot.pathBroke));
                    BlockWorld world(sp->getDimensionBlockSource(), *sp);
                    path::Pos  feet = standingCell(*sp, world);
                    auto t0 = std::chrono::steady_clock::now();
                    facts.emplace_back("level", std::to_string(feet.y - bot.levelAtJobStart));
                    // Unsettled says nothing either way, and agents read it as a warning after every fight.
                    if (auto w = wayOut(world, feet, bot.levelAtJobStart); w != WayOut::Unsettled) facts.emplace_back("way_out", toString(w));
                    // On the server thread, once a job: said when it is more than a fifth of a tick.
                    if (auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); ms > 10.0)
                        logger().warn("{}: looking for the way out took {:.1f} ms", bot.name, ms);
                }
            }
        }
        bot.lastResult = fmt::format("{}: {}{}", what, toString(r.state), reason.empty() ? "" : " (" + reason + ")");
        emit(bot, "job_finished", reason.empty() ? what : what + ": " + reason, bot.jobId, toString(r.state), std::move(change), std::move(facts));
        slot.reset();
        bot.heldBy = Reflex::None;
        // The next queued job starts where this one succeeded; after a failure the rest is dropped.
        if (r.state != JobState::Done) {
            dropQueue(bot, "the job before it failed");
        } else if (!bot.queue.empty()) {
            if (auto* sp = resolve(bot)) {
                auto [id, next] = std::move(bot.queue.front());
                bot.queue.pop_front();
                startJob(bot, *sp, std::move(next), id);
            }
        }
        return;
    }
    slot.reset();
}

void BotManager::tick(Level& level) {
    ++mTick;
    if (mTick % 20 == 0) {
        auto time  = level.getTime();
        bool night = isNightTime(time);
        if (night != mNight) {
            mNight = night;
            if (!night) mDayAt = mTick;
            logger().info("world: {}", night ? "night fell" : "day broke");
            emitWorld(night ? "night" : "day", night ? "night fell" : "day broke");
        }
        bool dusk = isDusk(time);
        if (dusk && !mDusk) logger().info("world: dusk");
        if (dusk && !mDusk)
            emitWorld("dusk", fmt::format("night falls in about {} s: monsters come out then", (12542 - time % 24000) / 20));
        mDusk = dusk;
    }
    for (auto& [name, bot] : mBots) {
        auto* sp = resolve(bot);
        if (!sp) continue;
        tickBot(bot, *sp);
    }
}

// Where the bot will look next tick, if a skill asked for a position: simulateLookAt does not turn
// the head at once (seen: right after the call the view was still where it was), it leaves an
// intent the player applies on its own tick.
static std::optional<Vec3> pendingLook(SimulatedPlayer& sp) {
    auto& intent = *sp.mLookAtIntent->mType;
    if (auto* p = std::get_if<sim::LookAtPositionIntent>(&intent)) return Vec3{p->mPosition->x, p->mPosition->y, p->mPosition->z};
    if (auto* p = std::get_if<sim::ContinuousLookAtPositionIntent>(&intent))
        return Vec3{p->mPosition->x, p->mPosition->y, p->mPosition->z};
    return std::nullopt;
}

void BotManager::avertEndermanGaze(Bot& bot, SimulatedPlayer& sp) {
    // Under a pumpkin a look turns none (seen: no enderman hit in four dragon fights, against 9 to 51
    // in each without one), and turning the head away only spoils aims.
    if (wearsPumpkin(sp)) return;
    auto eye     = sp.getEyePos();
    auto view    = sp.getViewVector();
    auto pending = pendingLook(sp);
    AABB box{eye - Vec3{64, 32, 64}, eye + Vec3{64, 32, 64}};
    for (auto* a : sp.getDimensionBlockSource().getEntities(box, 0.0f)) {
        if (!a || !a->isAlive() || a->getTypeName() != "minecraft:enderman" || a->isAngry()) continue;
        auto head = a->getEyePos();
        V3   e{eye.x, eye.y, eye.z}, h{head.x, head.y, head.z};
        // Both the head as it is now and where a skill just asked it to turn: checking only the
        // current view let every other tick look straight at the enderman.
        bool now  = tooCloseToGaze(e, {view.x, view.y, view.z}, h);
        bool next = pending && tooCloseToGaze(e, {pending->x - eye.x, pending->y - eye.y, pending->z - eye.z}, h);
        if (!now && !next) continue;
        if (!a->canSee(eye, ShapeType::Collision)) continue;
        auto at = avertedLook(e, h);
        sp.simulateLookAt(Vec3{at.x, at.y, at.z}, sim::LookDuration::Instant);
        if (mTick - bot.lastAvertLogTick >= 100) {
            bot.lastAvertLogTick = mTick;
            logger().info("{} looked away from an enderman {:.1f} blocks off", bot.name, head.distanceTo(eye));
        }
        return;
    }
}

void BotManager::tickBot(Bot& bot, SimulatedPlayer& sp) {
    if (bot.traceEvery > 0 && mTick % bot.traceEvery == 0) {
        auto f = sp.getFeetPos();
        auto d = sp.getPosDelta();
        logger().info(
            "[trace] {} pos=({:.2f},{:.2f},{:.2f}) delta=({:.2f},{:.2f},{:.2f}) onGround={} sneaking={} inWater={} eyesUnder={} air={}",
            bot.name, f.x, f.y, f.z, d.x, d.y, d.z, sp.isOnGround(), sp.isSneaking(), sp.isInWater(), eyesUnderWater(sp), airSupply(sp)
        );
    }
    if (!sp.isAlive()) {
        // Keep trying until the bot is back, also after a death the event listener missed.
        if (bot.respawnAt < 0) bot.respawnAt = mTick + kRespawnDelay;
        if (mTick >= bot.respawnAt) {
            sp.simulateRespawn();
            bot.respawnAt = mTick + kRespawnDelay;
        }
        return;
    }
    // Armor made or picked up is worn, as a player puts it on (an agent's craft as well as obtain's).
    if (mTick % 20 == 7) {
        for (auto const& name : wearBetterArmor(sp)) logger().info("{} put on {}", bot.name, name);
        if (holdShield(sp)) logger().info("{} took a shield in its off hand", bot.name);
    }
    // The End's exit portal takes a player to their respawn point through the client's respawn; a
    // simulated player was left in the End at the point's coordinates (inside the bedrock under the
    // portal, or over the void), so the mod finishes the trip.
    if ((int)sp.getDimensionId() == 2 && mTick - bot.movedHomeAt > 100) {
        BlockPos feet{sp.getFeetPos()};
        auto&    region = sp.getDimensionBlockSource();
        bool     inPortal = blockName(region, feet) == "minecraft:end_portal" || blockName(region, {feet.x, feet.y - 1, feet.z}) == "minecraft:end_portal";
        if (sp.mRespawningFromTheEnd || inPortal) {
            auto at = sp.getExpectedSpawnPosition();
            auto home = sp.getExpectedSpawnDimensionId();
            if ((int)home == 2) home = DimensionType(0);
            logger().info("{} left the End (exit portal: {}, respawning flag: {}); moving it to ({},{},{}) in {}", bot.name, inPortal,
                          (bool)sp.mRespawningFromTheEnd, at.x, at.y, at.z, (int)home);
            bot.movedHomeAt = mTick;
            sp.mRespawningFromTheEnd = false;
            sp.teleport(Vec3{at.x + 0.5f, (float)at.y, at.z + 0.5f}, home);
            return;
        }
    }
    // Keep the head above water. Jumping does not lift a simulated player in deep water (it bobs
    // and sinks); moving straight up does (seen with /kr debug rise*). Also while a job or a reflex
    // has the body: one that does not move it (breaking a block, a path step that digs first) let
    // the bot sink, and 5 s later the surface reflex stopped the job (seen: nothing sent to a bot
    // floating in a shaft could finish). This comes before the job's own step, so a job that moves
    // the body this tick (PathJob swims toward its target with an upward component) still decides.
    // A gather too: left to sink, it could not swim to logs over a pond (it had no path from under
    // the surface: night run 17). Kept up while it took its blocks around where it started, it no
    // longer dug down under a flooded pit; it went on around the rim.
    bool probing = bot.job && bot.job->traits().rawMotion;
    bool eyesWet = eyesUnderWater(sp);
    if (!probing && eyesWet) {
        sp.simulateWorldMove(Vec3{0, 1, 0}, 1.0f);
        bot.surfacing = true;
    } else if (bot.surfacing) {
        bot.surfacing = false;
        sp.simulateStopMoving();
    }
    if (bot.respawnAt >= 0) {
        // simulateRespawn brings the bot back at its respawn point's coordinates but in the
        // dimension it died in (seen: dead in the End, back inside its end stone at the Overworld
        // point's place, and dead again). A player's respawn goes to the point's dimension.
        auto home = sp.getExpectedSpawnDimensionId();
        if (sp.getDimensionId() != home && mTick - bot.movedHomeAt <= 100) return; // on its way
        if (sp.getDimensionId() != home && mTick - bot.movedHomeAt > 100) {
            auto at = sp.getExpectedSpawnPosition();
            if (at.y > -1000) {
                bot.movedHomeAt = mTick;
                logger().info("{} respawned in dimension {}; moving it to its respawn point in {}", bot.name,
                              (int)sp.getDimensionId(), (int)home);
                sp.teleport(Vec3{at.x + 0.5f, (float)at.y, at.z + 0.5f}, home);
                return;
            }
        }
        bot.respawnAt = -1;
        // The respawn point does not move (same rules: only a bed moves it), so it may be where the bot
        // just died: say what waits there.
        int  near = bodyState(observe(bot, sp)).threats;
        auto msg  = near ? fmt::format("{}; {} monsters near", describe(sp), near) : describe(sp);
        logger().info("{} respawned: {}", bot.name, msg);
        emit(bot, "respawned", msg);
    }

    // The respawn point defaults to the spawn position, so a bot spawned in mid-air would fall to
    // its death on every respawn (docs/SPIKE-0.md). Pin it the first time the bot stands on solid
    // ground; the terrain may not be loaded yet when the bot is created. Only in the Overworld: a
    // player who dies in the Nether or the End comes back at the Overworld spawn, and a point
    // pinned there brought the bot back in the End.
    if (!bot.respawnPointSet && sp.isOnGround() && (int)sp.getDimensionId() == 0) {
        BlockPos feet{sp.getFeetPos()};
        sp.setRespawnPosition(feet, sp.getDimensionId());
        bot.respawnPointSet = true;
        logger().info("{} respawn point set to ({},{},{})", bot.name, feet.x, feet.y, feet.z);
    }

    // Observed once a tick whether or not a reflex reads it: events from the damage and death
    // listeners report this observation and must not scan themselves.
    observe(bot, sp);

    // Reflexes may take the body from the job, which pauses and resumes afterwards. A flee leaves it
    // to a protective job (dig in, shelter, sleep) once there is room for that: see fleeYields.
    // Getting to air comes before all of it and stops the job.
    if (bot.reflexesEnabled) {
        auto const& seen = observe(bot, sp);
        BodyState   s    = bodyState(seen);
        s.jobEats        = bot.job && bot.job->traits().eatsItself;
        // A job of its own to rest from: not one that already takes the bot out of danger, the
        // dragon fight (which waits out of the middle itself) or a debug probe.
        // Water stays put where there is water to stay: not in the Nether, where it boils away, unless
        // in a cauldron the bot carries.
        s.shield  = sp.getOffhandSlot().getTypeName() == "minecraft:shield";
        // Under fire resistance burning does no harm: nothing to put out, but out of lava all the same,
        // before the effect runs out there.
        auto feetAt = feetCell(sp);
        bool inLava = blockName(sp.getDimensionBlockSource(), feetAt).find("lava") != std::string::npos ||
                      blockName(sp.getDimensionBlockSource(), BlockPos{feetAt.x, feetAt.y + 1, feetAt.z}).find("lava") != std::string::npos;
        s.burning = sp.isOnFire() && (!fireResistant(sp) || inLava);
        // Milk ends every effect, a potion's too.
        s.withered = sp.getEffect(20u) && hasItem(sp, "minecraft:milk_bucket") && !fireResistant(sp);
        bool potion = false;
        if (s.burning) {
            auto at    = blockName(sp.getDimensionBlockSource(), feetCell(sp));
            s.inFire   = touchesFire(sp);
            bool nether = (int)sp.getDimensionId() == 1;
            bool noLava = at.find("lava") == std::string::npos;
            s.canDouse  = (!nether || hasItem(sp, "minecraft:cauldron")) && !s.submerged && hasItem(sp, "minecraft:water_bucket") && noLava;
            // ...or with a water cauldron near (one it set down), and once one is down, until it is in it; or
            // with another water bucket and the empty one it used near, to fill again.
            if (nether && !s.canDouse && noLava)
                s.canDouse = waterCauldronNear(sp, kCauldronWalk).has_value() || (bot.reflex && bot.acting == Reflex::Douse && cauldronNear(sp)) ||
                             (!s.submerged && hasItem(sp, "minecraft:water_bucket") && fillableCauldronNear(sp, kCauldronWalk).has_value());
            if (mTick < bot.noDouseUntil) s.canDouse = false;
            // Not out of a hole with something outside it: in one the way into a cauldron breaks the cap, and
            // a bot that had just dug in walked out to the one it had set down and died beside it.
            if (nether && seen.enclosed && !seen.monsters.empty()) s.canDouse = false;
            // Not out of lava: that is a step, not a trip to a cauldron, and waiting for a monster to
            // go first kept a bot knocked into a pool from swimming out.
            s.slowDouse = nether && !inLava;
            // A potion of fire resistance puts an end to it anywhere, lava included: the douse takes it first.
            if (fireResistanceSlot(sp, &potion) >= 0) s.canDouse = true;
        }
        if (bot.job) {
            auto t    = bot.job->traits();
            s.working = !t.protective && !t.outlastsDigIn && !t.rawMotion && !t.rawGaze;
        }

        Reflex before = bot.arbiter.current();
        Reflex now    = bot.arbiter.choose(s);
        bool   protective = bot.job && bot.job->traits().protective;
        // Only with room to finish, also for a protective job that was already running when the
        // flee started: letting a dig_in go on with a zombie 6 blocks off got the bot killed in its
        // hole 10 times of 10, where breaking off and digging in farther away saved it every time.
        bot.yielded = now == Reflex::Flee && fleeYields(protective, bot.yielded, fleeView(seen).pursuer, s.creeper);
        Reflex acting     = bot.yielded ? Reflex::None : now;
        // A reflex that is closing the bot in finishes that first, whatever the arbiter says now. A
        // creeper out of sight ended the flee halfway down the hole, and came back to a bot standing
        // in an open pit (10 of 10 blown up). Not when the bot is drowning in that hole.
        if (bot.reflex && bot.reflex->committed() && !bot.yielded && now != Reflex::Surface) acting = bot.acting;
        if (acting != bot.acting) {
            Reflex was = bot.acting;
            releaseReflex(bot, &sp);
            bot.acting = acting;
            if (acting != Reflex::None) {
                if (acting == Reflex::Surface && bot.job) {
                    // The job took the bot under water, and resumed it does so again: a gather in a
                    // flooded pit went back down nine times in 90 s, and one of ten moved under a
                    // ledge on the way, could not rise and drowned. The agent decides what next.
                    bot.job->cancel(sp);
                    finishJob(
                        bot, bot.job,
                        JobStep::fail("stopped: the bot was running out of air under water and gets its head out first; the job took it under, so it is not resumed")
                            .with("stopped_by", "surface"),
                        "job"
                    );
                }
                if (bot.job) bot.job->pause(sp);
                bot.reflex = makeReflexJob(acting);
            } else if (was == Reflex::Flee && !bot.yielded && bot.job && !protective && !bot.job->traits().outlastsDigIn && enclosed(sp)) {
                // The flee ended in a hole: resuming the job would walk the bot back out to whatever
                // chased it in. The agent decides when it is safe.
                bot.job->cancel(sp);
                // With the standing order the mod sends it again itself, by day.
                auto again = bot.resume && bot.heldTries < kResumeTries ? bot.job->again() : nullptr;
                if (again) {
                    finishJob(
                        bot, bot.job,
                        JobStep::fail("stopped: the bot dug in while fleeing; it is taken up again by day (resume is on)").with("resumes", "true"), "job"
                    );
                    bot.held   = std::move(again);
                    bot.heldAt = mTick;
                    ++bot.heldTries;
                } else {
                    finishJob(bot, bot.job, JobStep::fail("stopped: the bot dug in while fleeing; send it again when it is safe"), "job");
                }
            }
        }
        if (now != before) {
            // Say why when a creeper is the reason: the bot ran at full health.
            std::string why;
            // The rule that fired, as data for the decision log.
            char const* rule = now == Reflex::Fight ? "hurt" : now == Reflex::Eat ? "hungry" : now == Reflex::Flee ? "low_health" : now == Reflex::Rest ? "rest" : now == Reflex::Douse ? "burning" : now == Reflex::Block ? "shield" : now == Reflex::Drink ? "wither" : "over";
            if (now == Reflex::Surface) {
                why  = fmt::format(" (under water, air for {:.0f} s)", s.air / 20.0f);
                rule = "drowning";
            } else if (now == Reflex::Flee && bot.arbiter.creeperClose(s)) {
                why  = fmt::format(" (creeper {:.0f} blocks away)", s.creeper);
                rule = "creeper";
            } else if (now == Reflex::Flee && bot.arbiter.outnumbered(s)) {
                why  = fmt::format(" ({} monsters near)", s.threats);
                rule = "outnumbered";
                auto f = sp.getFeetPos();
                noteDanger(bot.danger, (int)std::floor(f.x), (int)std::floor(f.y), (int)std::floor(f.z), mTick, (int)sp.getDimensionId());
            } else if (now == Reflex::Flee && s.deadly) {
                why  = " (an angry enderman)";
                rule = "deadly";
            } else if (now == Reflex::Flee && s.inCloud) {
                rule = "cloud"; // the dragon's breath, or where a fireball lands: "in a cloud" in the line
            }
            emit(
                bot, "reflex", fmt::format("{} -> {}{}", toString(before), toString(now), why), 0, {}, {},
                {{"from", toString(before)}, {"to", toString(now)}, {"rule", rule}}
            );
            logger().info(
                "{} reflex {} -> {} (hp {:.0f}, hunger {:.0f}, threats {}, creeper {:.1f}{}, hurt {} ticks ago, air {})",
                bot.name,
                toString(before),
                toString(now),
                s.health,
                s.hunger,
                s.threats,
                std::min(s.creeper, 99.0f),
                std::string(s.creeperFusing ? " fusing" : "") + (s.deadly ? ", deadly" : "") + (s.inCloud ? ", in a cloud" : "") +
                    (s.burning ? (s.canDouse ? ", burning, water at hand" : ", burning") : ""),
                s.ticksSinceHurt,
                s.air
            );
        }
        reportHold(bot);
    }

    [&] {
        if (bot.reflex) {
            auto r = bot.reflex->step(sp);
            if (r.finished()) {
                finishJob(bot, bot.reflex, r, "reflex");
                // A reflex that is still wanted starts again: soon after success (the next bread, the
                // next mob), later after a failure so a hopeless one does not spin every tick.
                bot.reflexRetryAt = mTick + (r.state == JobState::Done ? 1 : 20);
                // A douse that could not get the bot into its cauldron is not tried again at once: one
                // with four blazes on it tried again at the rim and was struck from 17 to dead there.
                if (bot.acting == Reflex::Douse && r.state == JobState::Failed) bot.noDouseUntil = mTick + 100;
            }
            return;
        }
        if (bot.acting != Reflex::None) {
            if (mTick >= bot.reflexRetryAt) bot.reflex = makeReflexJob(bot.acting);
            return; // the job stays paused until the reflex lets go
        }

        if (bot.held && !bot.job && resumeNow(mNight, mTick - bot.heldAt, mTick - mDayAt, bot.heldTries)) {
            logger().info("{} takes {} up again ({} of {})", bot.name, bot.held->describe(), bot.heldTries, kResumeTries);
            startJob(bot, sp, std::move(bot.held), mNextJobId++);
        }
        if (bot.job) {
            // How far the job walks the bot: the measure of a job that goes back and forth.
            auto at = sp.getFeetPos();
            // Not a portal's or a pearl's jump: an agent read 103 blocks walked for 3 into the portal.
            if (bot.walkedFrom) {
                float d = at.distanceTo(*bot.walkedFrom);
                if (d < 4.0f) bot.walked += d;
            }
            bot.walkedFrom = at;
            auto r = bot.job->step(sp);
            for (auto& n : bot.job->takeNotes()) emit(bot, "job_note", bot.job->describe() + ": " + n, bot.jobId);
            if (r.finished()) {
                finishJob(bot, bot.job, r, "job");
                bot.heldBy = Reflex::None;
            }
        }

    }();
    // Whatever the skills pointed the head at, never at an enderman's head.
    if (!bot.job || !bot.job->traits().rawGaze) avertEndermanGaze(bot, sp);
}

} // namespace karakuri
