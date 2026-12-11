// `/karakuri` (alias `/kr`): typed subcommands with bot-name completion. Jobs run asynchronously;
// their results go to the server log and to `/kr status`.

#include "mod/BotManager.h"
#include "mod/Mod.h"

#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/command/EnumName.h"
#include "ll/api/command/Optional.h"
#include "ll/api/command/SoftEnum.h"

#include "mc/server/commands/Command.h"
#include "mc/server/commands/CommandOrigin.h"
#include "mc/server/commands/CommandOutput.h"
#include "mc/server/commands/CommandPermissionLevel.h"
#include "mc/server/commands/CommandPositionFloat.h"
#include "mc/server/commands/CommandRawText.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/player/Player.h"

#include <cmath>

namespace karakuri {

using ll::command::Optional;
using ll::command::SoftEnum;

// Parameter structs need external linkage: the command layer reflects over them with pfr.
namespace cmd {

struct NewBot {
    std::string                    name;
    Optional<CommandPositionFloat> pos;
};
struct OneBot {
    SoftEnum<BotName> bot;
};
struct BotAt {
    SoftEnum<BotName>    bot;
    CommandPositionFloat pos;
};
enum class Toggle : int { on, off };
struct BotToggle {
    SoftEnum<BotName> bot;
    Toggle            state;
};
struct BotItem {
    SoftEnum<BotName> bot;
    std::string       item;
    Optional<int>     count;
};
enum class ChestOp : int { put, take };
struct BotChest {
    SoftEnum<BotName> bot;
    ChestOp           op;
    std::string       item; // "all" for any item
    Optional<int>     count;
};
struct BotChestAt {
    SoftEnum<BotName>    bot;
    ChestOp              op;
    std::string          item;
    int                  count; // 0: all
    CommandPositionFloat pos;
};
struct BotBlock {
    SoftEnum<BotName> bot;
    std::string       block; // a name, a list or a * pattern
    Optional<int>     count;
};
struct BotHunt {
    SoftEnum<BotName> bot;
    std::string       type; // an entity type: cow, spider, enderman, ...
    std::string       item; // the drop wanted
    Optional<int>     count;
};
struct BotSlot {
    SoftEnum<BotName> bot;
    int               slot;
};
struct Label {
    std::string label;
};
struct BotText {
    SoftEnum<BotName> bot;
    CommandRawText    message;
};
struct BotPlayer {
    SoftEnum<BotName> bot;
    std::string       player;
};
struct BotGive {
    SoftEnum<BotName> bot;
    std::string       player;
    std::string       item;
    Optional<int>     count;
};
struct BotBox {
    SoftEnum<BotName>    bot;
    CommandPositionFloat from;
    CommandPositionFloat to;
};
struct BotBoxBlock {
    SoftEnum<BotName>    bot;
    CommandPositionFloat from;
    CommandPositionFloat to;
    std::string          block;
};
struct BotBoxSeed {
    SoftEnum<BotName>    bot;
    CommandPositionFloat from;
    CommandPositionFloat to;
    std::string          seed;
};
struct BotScaffold {
    SoftEnum<BotName> bot;
    int               keep;
    Optional<Toggle>  planks;
};
} // namespace cmd

namespace {
using namespace cmd;

void reply(CommandOutput& out, std::string const& err, std::string const& ok) {
    if (err.empty()) out.success(ok);
    else out.error(err);
}

// Starts a job. A player who asked for it is told in chat how it ends, as from the menu
// (BotManager::tellWhenDone): the command's own answer only says that it started.
std::string start(CommandOrigin const& origin, BotManager& bots, std::string const& bot, std::unique_ptr<Job> job) {
    uint64_t id  = 0;
    auto     err = bots.assign(bot, std::move(job), &id);
    auto*    e   = origin.getEntity();
    if (err.empty() && id != 0 && e && e->isPlayer() && !static_cast<Player*>(e)->isSimulated())
        bots.tellWhenDone(id, static_cast<Player*>(e)->getRealName());
    return err;
}

BlockPos toBlock(Vec3 const& v) {
    return {(int)std::floor(v.x), (int)std::floor(v.y), (int)std::floor(v.z)};
}

} // namespace

void registerCommands() {
    auto& reg = ll::command::CommandRegistrar::getServerInstance();
    reg.tryRegisterSoftEnum(ll::command::enum_name_v<BotName>, {});
    auto& cmd = reg.getOrCreateCommand("karakuri", "Karakuri bots", CommandPermissionLevel::GameDirectors).alias("kr");
    auto& bots = BotManager::instance();

    cmd.overload<NewBot>().text("spawn").required("name").optional("pos").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, NewBot const& p, Command const& c) {
            Vec3 pos;
            if (p.pos.has_value()) {
                pos = origin.getExecutePosition(c.mVersion, *p.pos);
            } else if (auto* e = origin.getEntity()) {
                pos = e->getFeetPos();
            } else {
                return out.error("give a position when running from the console");
            }
            int dim = 0;
            if (auto* e = origin.getEntity()) dim = (int)e->getDimensionId();
            reply(out, bots.spawn(p.name, pos, dim), "spawned " + p.name);
        }
    );
    cmd.overload<OneBot>().text("remove").required("bot").execute(
        [&bots](CommandOrigin const&, CommandOutput& out, OneBot const& p) {
            reply(out, bots.remove(p.bot), "removed " + std::string(p.bot));
        }
    );
    cmd.overload().text("list").execute([&bots](CommandOrigin const&, CommandOutput& out) {
        auto names = bots.names();
        if (names.empty()) return out.success("no bots");
        std::string all;
        for (auto const& n : names) all += (all.empty() ? "" : ", ") + n;
        out.success(fmt::format("{} bot(s): {}", names.size(), all));
    });
    cmd.overload().text("menu").execute([](CommandOrigin const& origin, CommandOutput& out) {
        auto* e = origin.getEntity();
        if (!e || !e->isPlayer() || static_cast<Player*>(e)->isSimulated()) return out.error("the menu is a form: run it as a player");
        openMenu(*static_cast<Player*>(e));
        out.success("menu opened");
    });
    cmd.overload<OneBot>().text("status").required("bot").execute(
        [&bots](CommandOrigin const&, CommandOutput& out, OneBot const& p) {
            out.success(bots.status(p.bot));
        }
    );
    cmd.overload<OneBot>().text("stop").required("bot").execute(
        [&bots](CommandOrigin const&, CommandOutput& out, OneBot const& p) {
            reply(out, bots.stop(p.bot), "stopped " + std::string(p.bot));
        }
    );
    cmd.overload<BotToggle>().text("reflexes").required("bot").required("state").execute(
        [&bots](CommandOrigin const&, CommandOutput& out, BotToggle const& p) {
            bool on = p.state == Toggle::on;
            reply(out, bots.setReflexes(p.bot, on), fmt::format("reflexes {} for {}", on ? "on" : "off", p.bot));
        }
    );
    cmd.overload<BotToggle>().text("resume").required("bot").required("state").execute(
        [&bots](CommandOrigin const&, CommandOutput& out, BotToggle const& p) {
            bool on = p.state == Toggle::on;
            reply(out, bots.setResume(p.bot, on), fmt::format("{} {} a job a flee stopped up again by day", std::string(p.bot), on ? "takes" : "does not take"));
        }
    );
    cmd.overload<BotAt>().text("goto").required("bot").required("pos").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, BotAt const& p, Command const& c) {
            auto pos = toBlock(origin.getExecutePosition(c.mVersion, p.pos));
            reply(out, start(origin, bots, p.bot, makePathGoto(pos)), "goto started");
        }
    );
    cmd.overload<BotAt>().text("comeup").required("bot").required("pos").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, BotAt const& p, Command const& c) {
            auto pos = toBlock(origin.getExecutePosition(c.mVersion, p.pos));
            reply(out, start(origin, bots, p.bot, makeComeUp(pos)), "comeup started");
        }
    );
    cmd.overload<OneBot>().text("fortress").required("bot").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, OneBot const& p) {
            reply(out, start(origin, bots, p.bot, makeFindFortress()), "looking for a fortress");
        }
    );
    cmd.overload<BotAt>().text("mine").required("bot").required("pos").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, BotAt const& p, Command const& c) {
            auto pos = toBlock(origin.getExecutePosition(c.mVersion, p.pos));
            reply(out, start(origin, bots, p.bot, makeMine(pos)), "mine started");
        }
    );
    cmd.overload<BotAt>().text("place").required("bot").required("pos").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, BotAt const& p, Command const& c) {
            auto pos = toBlock(origin.getExecutePosition(c.mVersion, p.pos));
            reply(out, start(origin, bots, p.bot, makePlace(pos)), "place started");
        }
    );
    cmd.overload<BotBox>().text("clear").required("bot").required("from").required("to").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, BotBox const& p, Command const& c) {
            auto a = toBlock(origin.getExecutePosition(c.mVersion, p.from)), b = toBlock(origin.getExecutePosition(c.mVersion, p.to));
            reply(out, start(origin, bots, p.bot, makeClearArea(a, b)), "clear started");
        }
    );
    cmd.overload<BotBoxBlock>().text("fill").required("bot").required("from").required("to").required("block").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, BotBoxBlock const& p, Command const& c) {
            auto a = toBlock(origin.getExecutePosition(c.mVersion, p.from)), b = toBlock(origin.getExecutePosition(c.mVersion, p.to));
            reply(out, start(origin, bots, p.bot, makeFillArea(a, b, p.block)), "fill started");
        }
    );
    cmd.overload<BotPlayer>().text("follow").required("bot").required("player").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, BotPlayer const& p) {
            reply(out, start(origin, bots, p.bot, makeFollow(p.player)), "follow started");
        }
    );
    cmd.overload<BotGive>().text("give").required("bot").required("player").required("item").optional("count").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, BotGive const& p) {
            reply(out, start(origin, bots, p.bot, makeGive(p.player, p.item, p.count.has_value() ? *p.count : 0)), "give started");
        }
    );
    cmd.overload<BotBox>().text("farm").required("bot").required("from").required("to").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, BotBox const& p, Command const& c) {
            auto a = toBlock(origin.getExecutePosition(c.mVersion, p.from)), b = toBlock(origin.getExecutePosition(c.mVersion, p.to));
            reply(out, start(origin, bots, p.bot, makeFarm(a, b)), "farm started");
        }
    );
    cmd.overload<BotBoxSeed>().text("farm").required("bot").required("from").required("to").required("seed").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, BotBoxSeed const& p, Command const& c) {
            auto a = toBlock(origin.getExecutePosition(c.mVersion, p.from)), b = toBlock(origin.getExecutePosition(c.mVersion, p.to));
            reply(out, start(origin, bots, p.bot, makeFarm(a, b, p.seed)), "farm started");
        }
    );
    cmd.overload<BotSlot>().text("hold").required("bot").required("slot").execute(
        [&bots](CommandOrigin const&, CommandOutput& out, BotSlot const& p) {
            reply(out, bots.hold(p.bot, p.slot), fmt::format("{} holds slot {}", p.bot, p.slot));
        }
    );
    cmd.overload<OneBot>().text("eat").required("bot").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, OneBot const& p) {
            reply(out, start(origin, bots, p.bot, makeEat()), "eat started");
        }
    );
    cmd.overload<BotItem>().text("craft").required("bot").required("item").optional("count").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, BotItem const& p) {
            reply(out, start(origin, bots, p.bot, makeCraft(p.item, p.count.has_value() ? *p.count : 1)), "craft started");
        }
    );
    cmd.overload<BotItem>().text("obtain").required("bot").required("item").optional("count").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, BotItem const& p) {
            reply(out, start(origin, bots, p.bot, makeObtain(p.item, p.count.has_value() ? *p.count : 1)), "obtain started");
        }
    );
    cmd.overload<BotBlock>().text("gather").required("bot").required("block").optional("count").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, BotBlock const& p) {
            reply(out, start(origin, bots, p.bot, makeGather(p.block, p.count.has_value() ? *p.count : 1, 32)), "gather started");
        }
    );
    cmd.overload<BotItem>().text("smelt").required("bot").required("item").optional("count").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, BotItem const& p) {
            reply(out, start(origin, bots, p.bot, makeSmelt(p.item, p.count.has_value() ? *p.count : 1)), "smelt started");
        }
    );
    cmd.overload<BotChest>().text("chest").required("bot").required("op").required("item").optional("count").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, BotChest const& p) {
            auto job = makeChest(
                p.op == ChestOp::put,
                p.item == "all" ? "" : p.item,
                p.count.has_value() ? *p.count : 0,
                std::nullopt
            );
            reply(out, start(origin, bots, p.bot, std::move(job)), "chest job started");
        }
    );
    cmd.overload<BotChestAt>().text("chest").required("bot").required("op").required("item").required("count").required("pos").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, BotChestAt const& p, Command const& c) {
            auto pos = toBlock(origin.getExecutePosition(c.mVersion, p.pos));
            reply(out, start(origin, bots, p.bot, makeChest(p.op == ChestOp::put, p.item == "all" ? "" : p.item, p.count, pos)), "chest job started");
        }
    );
    cmd.overload<BotItem>().text("stash").required("bot").required("item").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, BotItem const& p) { reply(out, start(origin, bots, p.bot, makeStash(p.item)), "stash started"); }
    );
    cmd.overload<OneBot>().text("sleep").required("bot").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, OneBot const& p) {
            reply(out, start(origin, bots, p.bot, makeSleep()), "sleep started");
        }
    );
    cmd.overload<OneBot>().text("shelter").required("bot").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, OneBot const& p) {
            reply(out, start(origin, bots, p.bot, makeShelter()), "shelter started");
        }
    );
    cmd.overload<BotHunt>().text("hunt").required("bot").required("type").required("item").optional("count").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, BotHunt const& p) {
            reply(out, start(origin, bots, p.bot, makeHunt(p.type, p.item, p.count.has_value() ? *p.count : 1)), "hunt started");
        }
    );
    cmd.overload<BotBlock>().text("prospect").required("bot").required("block").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, BotBlock const& p) {
            reply(out, start(origin, bots, p.bot, makeProspect(p.block, 8)), "prospect started");
        }
    );
    cmd.overload<BotBlock>().text("fill").required("bot").required("block").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, BotBlock const& p) {
            reply(out, start(origin, bots, p.bot, makeFill(p.block)), "fill started");
        }
    );
    cmd.overload<BotBlock>().text("shoot").required("bot").required("block").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, BotBlock const& p) {
            reply(out, start(origin, bots, p.bot, makeShoot(p.block == "any" ? "" : p.block, 48)), "shoot started");
        }
    );
    cmd.overload<OneBot>().text("dragon").required("bot").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, OneBot const& p) {
            reply(out, start(origin, bots, p.bot, makeDragonFight()), "dragon fight started");
        }
    );
    cmd.overload<OneBot>().text("dragon").required("bot").text("cages").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, OneBot const& p) {
            reply(out, start(origin, bots, p.bot, makeDragonFight(true)), "dragon fight started (cages opened)");
        }
    );
    cmd.overload<OneBot>().text("cast").required("bot").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, OneBot const& p) {
            reply(out, start(origin, bots, p.bot, makeCast()), "cast started");
        }
    );
    cmd.overload<OneBot>().text("portal").required("bot").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, OneBot const& p) {
            reply(out, start(origin, bots, p.bot, makeBuildPortal()), "portal build started");
        }
    );
    cmd.overload<OneBot>().text("enter").required("bot").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, OneBot const& p) {
            reply(out, start(origin, bots, p.bot, makeEnterPortal()), "enter portal started");
        }
    );
    cmd.overload<OneBot>().text("digin").required("bot").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, OneBot const& p) {
            reply(out, start(origin, bots, p.bot, makeDigIn()), "dig in started");
        }
    );
    cmd.overload<OneBot>().text("eye").required("bot").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, OneBot const& p) {
            reply(out, start(origin, bots, p.bot, makeThrowEye()), "eye thrown");
        }
    );
    cmd.overload<OneBot>().text("stronghold").required("bot").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, OneBot const& p) {
            reply(out, start(origin, bots, p.bot, makeFindStronghold()), "stronghold search started");
        }
    );
    cmd.overload<OneBot>().text("fillportal").required("bot").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, OneBot const& p) {
            reply(out, start(origin, bots, p.bot, makeFillPortal()), "portal filling started");
        }
    );
    cmd.overload<OneBot>().text("collect").required("bot").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, OneBot const& p) {
            reply(out, start(origin, bots, p.bot, makeCollect()), "collect started");
        }
    );
    cmd.overload<OneBot>().text("recover").required("bot").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, OneBot const& p) {
            reply(out, start(origin, bots, p.bot, makeRecover()), "recover started");
        }
    );
    cmd.overload<OneBot>().text("attack").required("bot").execute(
        [&bots](CommandOrigin const& origin, CommandOutput& out, OneBot const& p) {
            reply(out, start(origin, bots, p.bot, makeAttack(std::nullopt)), "attack started");
        }
    );
    cmd.overload<BotScaffold>().text("scaffold").required("bot").required("keep").optional("planks").execute(
        [&bots](CommandOrigin const&, CommandOutput& out, BotScaffold const& p) {
            std::optional<bool> planks;
            if (p.planks.has_value()) planks = *p.planks == Toggle::on;
            auto err    = bots.setScaffold(p.bot, p.keep, planks);
            auto policy = bots.info(p.bot);
            reply(out, err, policy ? fmt::format("{} keeps {} scaffold blocks back; planks {}", std::string(p.bot), policy->scaffold.keep, policy->scaffold.planks ? "may be placed" : "are not placed") : "");
        }
    );
    cmd.overload<BotText>().text("say").required("bot").required("message").execute(
        [&bots](CommandOrigin const&, CommandOutput& out, BotText const& p) {
            reply(out, bots.say(p.bot, p.message.mText), fmt::format("{} said it", std::string(p.bot)));
        }
    );
    cmd.overload<Label>().text("mark").required("label").execute(
        [&bots](CommandOrigin const&, CommandOutput& out, Label const& p) {
            bots.mark(p.label);
            out.success("marked " + p.label);
        }
    );
    registerDebugCommands(cmd);
}

} // namespace karakuri
