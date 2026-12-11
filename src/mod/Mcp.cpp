#include "mod/Mcp.h"

#include "core/Area.h"
#include "core/BlockMatch.h"

#include "mod/BotManager.h"
#include "mod/DecisionLog.h"
#include "mod/Game.h"
#include "mod/Mod.h"
#include "mod/World.h"

#include "ll/api/service/Bedrock.h"
#include "ll/api/thread/ServerThreadExecutor.h"
#include "mc/world/item/Item.h"
#include "mc/deps/shared_types/legacy/actor/ArmorSlot.h"

#include "mc/server/SimulatedPlayer.h"
#include "mc/world/actor/ActorCategory.h"
#include "mc/world/actor/player/Inventory.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/phys/AABB.h"

#include <httplib.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <fstream>
#include <future>
#include <memory>
#include <thread>
#include <unordered_map>

namespace karakuri::mcp {

using json = nlohmann::json;

namespace {

constexpr char const* kProtocolVersions[] = {"2025-06-18", "2025-03-26", "2024-11-05"};

std::unique_ptr<httplib::Server>   gServer;
std::thread                        gThread;
std::shared_ptr<std::atomic<bool>> gAlive;

// ---------------------------------------------------------------------------------------------
// Running work on the server thread.

struct Failure {
    std::string message;
};

// Runs `fn` on the server thread and waits for its result. `fn` returns json, or throws Failure.
// `fn` must own what it uses (capture by value): it may run after this call has given up.
json onGame(std::function<json()> fn, std::chrono::milliseconds timeout = std::chrono::seconds(5)) {
    auto promise = std::make_shared<std::promise<json>>();
    auto future  = promise->get_future();
    auto alive   = gAlive;
    ll::thread::ServerThreadExecutor::getDefault().execute([promise, alive, fn = std::move(fn)] {
        if (!alive || !*alive) {
            promise->set_value(json{{"error", "server is stopping"}});
            return;
        }
        try {
            promise->set_value(fn());
        } catch (Failure const& f) {
            promise->set_value(json{{"error", f.message}});
        } catch (std::exception const& e) {
            promise->set_value(json{{"error", std::string("internal error: ") + e.what()}});
        }
    });
    // Poll so a shutdown (which runs on the server thread) is never blocked by a waiting request.
    auto deadline = std::chrono::steady_clock::now() + timeout;
    while (future.wait_for(std::chrono::milliseconds(50)) != std::future_status::ready) {
        if (!*alive) return json{{"error", "server is stopping"}};
        if (std::chrono::steady_clock::now() > deadline) return json{{"error", "the server thread did not answer in time"}};
    }
    return future.get();
}

void need(bool ok, std::string const& message) {
    if (!ok) throw Failure{message};
}

std::string str(json const& a, char const* key) {
    need(a.contains(key) && a[key].is_string(), std::string("missing string argument: ") + key);
    return a[key].get<std::string>();
}

int integer(json const& a, char const* key) {
    need(a.contains(key) && a[key].is_number(), std::string("missing number argument: ") + key);
    return (int)std::floor(a[key].get<double>());
}

int optInt(json const& a, char const* key, int def) { return a.contains(key) && a[key].is_number() ? (int)a[key].get<double>() : def; }

BlockPos blockArg(json const& a) { return {integer(a, "x"), integer(a, "y"), integer(a, "z")}; }
// Corner `n` (1 or 2) of a box given as x1 y1 z1 x2 y2 z2.
BlockPos cornerArg(json const& a, int n) {
    auto k = std::to_string(n);
    return {integer(a, ("x" + k).c_str()), integer(a, ("y" + k).c_str()), integer(a, ("z" + k).c_str())};
}
Box boxArg(json const& a) {
    auto p = cornerArg(a, 1), q = cornerArg(a, 2);
    return boxBetween({p.x, p.y, p.z}, {q.x, q.y, q.z});
}

SimulatedPlayer& bot(std::string const& name) {
    auto* sp = BotManager::instance().player(name);
    need(sp != nullptr, "no bot named " + name + " in the world");
    return *sp;
}

double round1(double v) { return std::round(v * 10) / 10; }
double round2(double v) { return std::round(v * 100) / 100; }
json   posJson(Vec3 const& v) { return {{"x", round2(v.x)}, {"y", round2(v.y)}, {"z", round2(v.z)}}; }

// ---------------------------------------------------------------------------------------------
// Tools that run on the server thread.

json botStatus(std::string const& name) {
    auto i = BotManager::instance().info(name);
    need(i.has_value(), "no bot named " + name);
    json job = nullptr;
    if (!i->job.empty()) {
        job = json{{"id", i->jobId}, {"description", i->job}};
        if (!i->jobStep.empty()) job["step"] = i->jobStep; // of a job made of several skills
        if (!i->pausedBy.empty()) job["paused_by"] = i->pausedBy; // waiting behind that reflex
    }
    json queue = json::array();
    for (auto const& [id, what] : i->queue) queue.push_back({{"id", id}, {"description", what}});
    json out{
        {"name", i->name},
        {"job", job},
        {"queue", queue},
        {"scaffold", {{"keep", i->scaffold.keep}, {"planks", i->scaffold.planks}}},
        {"reflex", i->reflex},
        {"reflexes_enabled", i->reflexesEnabled},
        {"resume", i->resume},
        {"last_result", i->lastResult},
    };
    if (!i->held.empty()) out["waiting_for_day"] = i->held;
    auto* sp = i->player;
    if (!sp) {
        out["in_world"] = false;
        return out;
    }
    out["in_world"]      = true;
    out["position"]      = posJson(sp->getFeetPos());
    out["dimension"]     = (int)sp->getDimensionId();
    out["health"]        = sp->getHealth();
    out["hunger"]        = round1(hunger(*sp));
    out["alive"]         = sp->isAlive();
    out["on_ground"]     = sp->isOnGround();
    out["selected_slot"] = sp->getSelectedItemSlot();
    out["is_night"]      = BotManager::instance().isNight();
    auto const& seen     = BotManager::instance().observation(*sp);
    out["enclosed"]      = seen.enclosed; // walled or dug in: monsters cannot reach it
    out["threats"]       = bodyState(seen).threats; // monsters close enough to hurt it, as the reflexes count them
    // A flee from the dragon's breath counts no threat: an agent read paused_by flee with threats 0 as stuck.
    if (bodyState(seen).inCloud) out["in_cloud"] = true;
    out["in_water"]      = seen.inWater;
    if (seen.air < 300) out["air_seconds"] = round1(std::max(0, seen.air) / 20.0); // under water: drowning starts at 0
    if (auto level = ll::service::getLevel()) out["time_of_day"] = level->getTime() % 24000;
    json inv             = json::array();
    auto& container      = sp->getInventory();
    for (int s = 0; s < container.getContainerSize(); ++s) {
        auto const& it = container.getItem(s);
        if (it.isNull()) continue;
        json e = {{"slot", s}, {"item", it.getTypeName()}, {"count", (int)it.mCount}};
        // A tool's wear: tunnelling through the Nether breaks about two blocks for each block crossed.
        if (auto* item = it.mItem.get(); item && it.isDamageableItem()) e["uses_left"] = (int)item->getMaxDamage() - (int)it.getDamageValue();
        inv.push_back(std::move(e));
    }
    out["inventory"] = inv;
    // Worn, apart from the inventory: a fight swaps the helmet for a carved pumpkin and back, and agents
    // could not tell which was on.
    json armor = json::object();
    using SharedTypes::Legacy::ArmorSlot;
    for (auto [slot, name] : {std::pair{ArmorSlot::Head, "head"}, {ArmorSlot::Torso, "chest"}, {ArmorSlot::Legs, "legs"}, {ArmorSlot::Feet, "feet"}}) {
        auto const& it = sp->getArmor(slot);
        if (!it.isNull()) armor[name] = it.getTypeName();
    }
    out["armor"] = armor;
    // Blocks a path may place right now: without what the running job is getting for its own sake.
    out["scaffold"]["placeable"] = pathScaffold(*sp, i->scaffold, BotManager::instance().reserved(*sp)).count;
    return out;
}

json findBlocksTool(json const& a) {
    auto&        sp = bot(str(a, "bot"));
    BlockPattern pattern(str(a, "block"));
    need(!pattern.empty(), "block is empty");
    int    radius   = std::clamp(optInt(a, "radius", 8), 1, 64);
    int    limit    = std::clamp(optInt(a, "limit", 10), 1, 50);
    int    searched = 0;
    size_t found    = 0;
    auto   t0       = std::chrono::steady_clock::now();
    auto   hits     = findBlocks(sp, pattern, radius, limit, &searched, &found);
    logger().info(
        "{} find_blocks {}: {} found within {} of {} ({:.1f} ms)",
        sp.getRealName(), str(a, "block"), found, searched, radius,
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count()
    );
    auto& region = sp.getDimensionBlockSource();
    json  out    = json::array();
    for (auto const& h : hits)
        out.push_back({{"block", region.getBlock(h.pos).getTypeName()}, {"x", h.pos.x}, {"y", h.pos.y}, {"z", h.pos.z}, {"distance", round1(h.distance)}});
    return {{"block", str(a, "block")}, {"radius", radius}, {"searched_radius", searched}, {"found", found}, {"nearest", out}};
}

json nearbyEntities(json const& a) {
    auto& sp     = bot(str(a, "bot"));
    float radius = (float)std::clamp(optInt(a, "radius", 16), 1, 48);
    auto  center = sp.getPosition();
    AABB  box{center - Vec3{radius, radius, radius}, center + Vec3{radius, radius, radius}};
    json  out = json::array();
    for (auto* e : sp.getDimensionBlockSource().getEntities(box, 0.0f)) {
        if (!e || e == &sp || !e->isAlive()) continue;
        float d = e->getPosition().distanceTo(center);
        if (d > radius) continue;
        json j{
            {"type", e->getTypeName()},
            {"position", posJson(e->getFeetPos())},
            {"distance", round1(d)},
            {"hostile", hostileTo(*e, sp)},
            {"health", e->getHealth()},
        };
        if (e->isPlayer()) j["name"] = static_cast<Player*>(e)->getRealName();
        out.push_back(std::move(j));
    }
    std::sort(out.begin(), out.end(), [](json const& l, json const& r) { return l["distance"] < r["distance"]; });
    return {{"entities", out}};
}

json getBlock(json const& a) {
    auto& sp     = bot(str(a, "bot"));
    auto  p      = blockArg(a);
    auto& region = sp.getDimensionBlockSource();
    if (!region.getChunkAt(p)) return {{"loaded", false}};
    auto const& b = region.getBlock(p);
    static constexpr char const* kinds[] = {"unknown", "air", "passable", "solid", "partial", "obstacle", "water", "danger"};
    return {{"loaded", true}, {"block", b.getTypeName()}, {"kind", kinds[(int)classify(b)]}};
}

// ---------------------------------------------------------------------------------------------
// Tool table.

struct Tool {
    char const*                       name;
    char const*                       description;
    json                              schema;
    std::function<json(json const&)> run; // runs on the HTTP thread
};

json obj(json props, std::vector<std::string> required) {
    return {{"type", "object"}, {"properties", std::move(props)}, {"required", std::move(required)}};
}

json const kBot  = {{"type", "string"}, {"description", "Bot name"}};
json const kInt  = {{"type", "integer"}};
json const kQueue = {{"type", "boolean"},
                     {"description",
                      "true: run after the current job and those already queued, instead of replacing them. If a job "
                      "fails or is stopped, the ones queued behind it are cancelled (job_finished, state cancelled)."}};
json const kWait = {{"type", "number"},
                    {"description",
                     "Seconds to wait for the job to finish before returning (0 = return at once, max 45; longer jobs "
                     "keep running: follow them with wait_for_event and the returned event_cursor; the job's job_note events from "
                     "the wait come back in `notes`)"}};

using decisions::eventJson;

// Starts a job on the server thread; optionally waits for its job_finished event.
json startJob(json const& a, std::function<std::unique_ptr<Job>(json const&)> make) {
    auto name   = a.value("bot", "");
    bool queued = a.value("queue", false);
    // The job's notes during the wait come back with the result: the cursor returned is past them, and
    // agents never saw a fight's crystals go down, which all came in its first 45 s.
    uint64_t before = BotManager::instance().events().lastId();
    auto start  = onGame([=]() -> json {
        need(!name.empty(), "missing string argument: bot");
        bot(name);
        uint64_t id  = 0;
        auto     err = BotManager::instance().assign(name, make(a), &id, queued);
        need(err.empty(), err);
        auto i = BotManager::instance().info(name);
        return {{"job_id", id}, {"queued", i && i->jobId != id}};
    });
    if (start.contains("error")) return start;
    uint64_t id   = start["job_id"];
    // MCP clients time requests out (often around 60 s), so never hold one longer than this.
    double   wait = std::clamp(a.value("wait_seconds", 0.0), 0.0, 45.0);
    json     out{{"bot", name}, {"job_id", id}, {"state", "running"}};
    // A job that is not finished is either running or waiting behind a reflex: say which.
    auto     held = [&] {
        auto r = onGame([=]() -> json {
            auto i = BotManager::instance().info(name);
            if (!i) return json::object();
            for (auto const& q : i->queue)
                if (q.first == id) return {{"queued", true}};
            return {{"by", i->jobId == id ? i->pausedBy : std::string()}};
        });
        if (r.value("queued", false)) {
            out["state"] = "queued";
            return;
        }
        auto by = r.value("by", std::string());
        if (by.empty()) return;
        out["state"]     = "paused";
        out["paused_by"] = by;
    };
    if (wait <= 0) held();
    if (wait > 0) {
        auto evs = BotManager::instance().events().wait(
            0,
            std::chrono::milliseconds((int)(wait * 1000)),
            [id](Event const& e) { return e.kind == "job_finished" && e.jobId == id; },
            1
        );
        if (!evs.empty()) {
            auto ev       = eventJson(evs[0]);
            out["state"]  = evs[0].state;
            out["detail"] = evs[0].detail;
            out["inventory_change"] = ev.value("inventory_change", json::object());
            if (ev.contains("data")) out["data"] = ev["data"];
        } else {
            held();
        }
        json notes = json::array();
        for (auto const& e : BotManager::instance().events().since(before, [id](Event const& e) { return e.kind == "job_note" && e.jobId == id; }, 20))
            notes.push_back(e.detail);
        if (!notes.empty()) out["notes"] = notes;
    }
    out["event_cursor"] = BotManager::instance().events().lastId();
    return out;
}

std::unique_ptr<Job> chestJob(json const& a, bool put) {
    std::optional<BlockPos> pos;
    if (a.contains("x") && a.contains("y") && a.contains("z")) pos = blockArg(a);
    return makeChest(put, a.value("item", ""), optInt(a, "count", 0), pos);
}

std::vector<Tool> const& tools() {
    static std::vector<Tool> const t = {
        {"list_bots", "List the bots by name.", obj(json::object(), {}), [](json const&) {
             return onGame([] { return json{{"bots", BotManager::instance().names()}}; });
         }},
        {"spawn_bot",
         "Spawn a survival bot at a position (overworld). Bots respawn on their own after dying.",
         obj({{"name", kBot}, {"x", kInt}, {"y", kInt}, {"z", kInt}}, {"name", "x", "y", "z"}),
         [](json const& a) {
             return onGame([=] {
                 auto p   = blockArg(a);
                 auto err = BotManager::instance().spawn(str(a, "name"), Vec3{p.x + 0.5f, (float)p.y, p.z + 0.5f}, 0);
                 need(err.empty(), err);
                 return botStatus(str(a, "name"));
             });
         }},
        {"remove_bot", "Remove a bot from the world.", obj({{"bot", kBot}}, {"bot"}), [](json const& a) {
             return onGame([=] {
                 auto err = BotManager::instance().remove(str(a, "bot"));
                 need(err.empty(), err);
                 return json{{"removed", str(a, "bot")}};
             });
         }},
        {"bot_status",
         "A bot's position, health, hunger (0-20), current job (with `step`, what an obtain is at now), last job result, reflex state, inventory and worn `armor` (by slot: armor it carries is put on by itself when better than what is worn); in_water, and "
         "air_seconds while its air is not full (drowning starts at 0).",
         obj({{"bot", kBot}}, {"bot"}),
         [](json const& a) { return onGame([=] { return botStatus(str(a, "bot")); }); }},
        {"goto",
         "Move a bot so its feet are in block (x,y,z). It plans its own path: walks, climbs, drops up to 3 blocks, digs "
         "through, bridges and pillars with plain blocks (dirt, cobblestone and the like) from its hotbar; see "
         "set_scaffold for what it may place. The result says what it placed (path placed ..., data placed:<block>). "
         "Replaces the current job.",
         obj({{"bot", kBot}, {"x", kInt}, {"y", kInt}, {"z", kInt}, {"wait_seconds", kWait}, {"queue", kQueue}}, {"bot", "x", "y", "z"}),
         [](json const& a) { return startJob(a, [](json const& a) { return makePathGoto(blockArg(a)); }); }},
        {"come_up",
         "In the Nether, from a tunnel under the lava sea (y 15 is a safe height to cross at), up to height y near "
         "(x,z), e.g. y 60 at a fortress whose pillars are in sight: finds a column of rock within 40 blocks of (x,z) "
         "that goes up past no lava, tunnels to its foot and climbs inside it, walling off the caves it passes and "
         "waiting in the rock while monsters crowd the place it would come out in. It takes 1 to 5 minutes and about "
         "50 plain blocks. obtain blaze_rod does this by itself. Replaces the current job.",
         obj({{"bot", kBot}, {"x", kInt}, {"y", kInt}, {"z", kInt}, {"wait_seconds", kWait}, {"queue", kQueue}}, {"bot", "x", "y", "z"}),
         [](json const& a) { return startJob(a, [](json const& a) { return makeComeUp(blockArg(a)); }); }},
        {"find_fortress",
         "In the Nether: digs down to y 15 and tunnels through the rock there, in a square spiral of 256-block legs "
         "around where it was first called, until a fortress's bricks show (64 blocks off at most), and on under the "
         "fortress to below a blaze spawner (`found` is then the spawner's place; its bricks' when no spawner showed). A "
         "call again after a stop or a death takes the search up where it was, or goes straight back to the place "
         "already seen. About a block a second and two pickaxe uses a block: take two diamond pickaxes or more, or "
         "one with a crafting table, two stacks of sticks and some cobblestone, from which it makes stone pickaxes on "
         "the way; and food. Then come_up there, to y 60, or 10 below the spawner when it is lower. obtain blaze_rod does all of this by itself. Replaces the current job.",
         obj({{"bot", kBot}, {"wait_seconds", kWait}, {"queue", kQueue}}, {"bot"}),
         [](json const& a) { return startJob(a, [](json const&) { return makeFindFortress(); }); }},
        {"mine",
         "Break block (x,y,z), walking within reach first, with the best tool in the hotbar. The drop stays on the "
         "ground unless the bot stands on it: call collect_items afterwards. Replaces the current job.",
         obj({{"bot", kBot}, {"x", kInt}, {"y", kInt}, {"z", kInt}, {"wait_seconds", kWait}, {"queue", kQueue}}, {"bot", "x", "y", "z"}),
         [](json const& a) { return startJob(a, [](json const& a) { return makeMine(blockArg(a)); }); }},
        {"place",
         "Place the held block at (x,y,z), walking within reach first. The spot must be empty with a solid "
         "neighbor. Replaces the current job.",
         obj({{"bot", kBot}, {"x", kInt}, {"y", kInt}, {"z", kInt}, {"wait_seconds", kWait}, {"queue", kQueue}}, {"bot", "x", "y", "z"}),
         [](json const& a) { return startJob(a, [](json const& a) { return makePlace(blockArg(a)); }); }},
        {"clear_area",
         "Break every block in the box between (x1,y1,z1) and (x2,y2,z2), corners in any order, at most 4096 cells "
         "(16 x 16 x 16): a pit, a cut into a slope, the ground for a floor. Top layer first, with the best tool in "
         "the hotbar; stone goes by hand too (slowly, and it drops nothing). The drops are picked up at the end. "
         "Water, lava and bedrock stay. Done when nothing it can break is left (data: cleared, broke:<block> counts, "
         "left = cells that are not air); failed, with the same data, when blocks are still there. Replaces the "
         "current job.",
         obj({{"bot", kBot}, {"x1", kInt}, {"y1", kInt}, {"z1", kInt}, {"x2", kInt}, {"y2", kInt}, {"z2", kInt},
              {"wait_seconds", kWait}, {"queue", kQueue}},
             {"bot", "x1", "y1", "z1", "x2", "y2", "z2"}),
         [](json const& a) {
             return startJob(a, [](json const& a) {
                 need(boxArg(a).volume() <= kAreaCells, "the box is more than 4096 cells; send it in parts");
                 return makeClearArea(cornerArg(a, 1), cornerArg(a, 2));
             });
         }},
        {"fill_area",
         "Fill the empty cells of the box between (x1,y1,z1) and (x2,y2,z2) with `block` (dirt, cobblestone, "
         "oak_planks) from the inventory, one block a cell: a hole, a floor, a wall, a platform. Bottom layer first, "
         "each layer from its far side back toward where the bot stood. Plants in the way are broken; cells that hold "
         "something already are left alone, and so is water. Count the cells first: it stops when the blocks run out. "
         "Done when no cell is empty (data: filled, left = empty cells, water); failed, with the same data, when some "
         "are. At most 4096 cells. Replaces the current job.",
         obj({{"bot", kBot}, {"x1", kInt}, {"y1", kInt}, {"z1", kInt}, {"x2", kInt}, {"y2", kInt}, {"z2", kInt},
              {"block", {{"type", "string"}}}, {"wait_seconds", kWait}, {"queue", kQueue}},
             {"bot", "x1", "y1", "z1", "x2", "y2", "z2", "block"}),
         [](json const& a) {
             return startJob(a, [](json const& a) {
                 need(boxArg(a).volume() <= kAreaCells, "the box is more than 4096 cells; send it in parts");
                 return makeFillArea(cornerArg(a, 1), cornerArg(a, 2), str(a, "block"));
             });
         }},
        {"follow",
         "Stay near a player (or another bot), by name as chat events give it: the bot walks after them, digging and "
         "bridging like goto, and keeps within `distance` blocks (default 3, 2 to 16). Runs until stopped or replaced "
         "by another job, so do not wait for it to finish; it fails when the player is gone for 15 s or cannot be "
         "reached. Reflexes still interrupt it.",
         obj({{"bot", kBot}, {"player", {{"type", "string"}}}, {"distance", kInt}, {"queue", kQueue}}, {"bot", "player"}),
         [](json const& a) {
             return startJob(a, [](json const& a) {
                 return makeFollow(str(a, "player"), (float)std::clamp(optInt(a, "distance", 3), 2, 16));
             });
         }},
        {"give",
         "Hand items to a player (or another bot): walk up to them and drop `count` of `item` at their feet (omit "
         "count for all of it). The result's data says what left the inventory (gave) and what the player picked up "
         "within 3 s (received); a player with a full inventory leaves it on the ground. Fails when the bot has "
         "fewer than `count`. Replaces the current job.",
         obj({{"bot", kBot}, {"player", {{"type", "string"}}}, {"item", {{"type", "string"}}}, {"count", kInt},
              {"wait_seconds", kWait}, {"queue", kQueue}},
             {"bot", "player", "item"}),
         [](json const& a) {
             return startJob(a, [](json const& a) { return makeGive(str(a, "player"), str(a, "item"), optInt(a, "count", 0)); });
         }},
        {"farm",
         "Tend a field: every dirt, grass or farmland block in the box between (x1,y1,z1) and (x2,y2,z2) (give the "
         "ground's level; the crops stand one above). Ripe wheat, carrots, potatoes and beetroot are harvested, the "
         "drops picked up and the cell planted again; bare farmland is planted; dirt and grass are tilled with a hoe "
         "from the inventory and planted, as far as there are seeds (`seed`: wheat_seeds, carrot, potato or "
         "beetroot_seeds; omit for whatever the bot has). Crops still growing are left: call it again later (wheat "
         "takes a few minutes to tens of minutes). Farmland wants water within 4 blocks, or it dries and turns back. "
         "Done with what the field holds now (data: harvested, tilled, planted, growing, ripe, bare); failed when a "
         "cell it tried did not work. At most 4096 cells. Replaces the current job.",
         obj({{"bot", kBot}, {"x1", kInt}, {"y1", kInt}, {"z1", kInt}, {"x2", kInt}, {"y2", kInt}, {"z2", kInt},
              {"seed", {{"type", "string"}}}, {"wait_seconds", kWait}, {"queue", kQueue}},
             {"bot", "x1", "y1", "z1", "x2", "y2", "z2"}),
         [](json const& a) {
             return startJob(a, [](json const& a) {
                 need(boxArg(a).volume() <= kAreaCells, "the box is more than 4096 cells; send it in parts");
                 return makeFarm(cornerArg(a, 1), cornerArg(a, 2), a.value("seed", ""));
             });
         }},
        {"hold", "Select hotbar slot 0-8.", obj({{"bot", kBot}, {"slot", kInt}}, {"bot", "slot"}), [](json const& a) {
             return onGame([=] {
                 auto err = BotManager::instance().hold(str(a, "bot"), integer(a, "slot"));
                 need(err.empty(), err);
                 return botStatus(str(a, "bot"));
             });
         }},
        {"eat", "Eat food from the hotbar (only works when not full).", obj({{"bot", kBot}, {"wait_seconds", kWait}, {"queue", kQueue}}, {"bot"}),
         [](json const& a) { return startJob(a, [](json const&) { return makeEat(); }); }},
        {"collect_items",
         "Walk over dropped items near the bot (radius max 16) to pick them up. Mining leaves drops on the ground; "
         "the result's inventory_change says what was picked up.",
         obj({{"bot", kBot}, {"radius", kInt}, {"wait_seconds", kWait}, {"queue", kQueue}}, {"bot"}),
         [](json const& a) {
             return startJob(a, [](json const& a) { return makeCollect((float)std::clamp(optInt(a, "radius", 8), 1, 16)); });
         }},
        {"recover_items",
         "Go back to where the bot died with the most on it and pick up what it dropped there. A dropped item lasts 5 "
         "minutes, counted only while something is near enough to load that place, so it usually still lies there after a "
         "respawn far off. The bot must be in the dimension it died in: go through the portal first (the failure says "
         "where the items lie). Bring armor and a weapon: what killed the bot may still be there.",
         obj({{"bot", kBot}, {"wait_seconds", kWait}, {"queue", kQueue}}, {"bot"}),
         [](json const& a) { return startJob(a, [](json const&) { return makeRecover(); }); }},
        {"craft",
         "Craft items by name (e.g. oak_planks, stick, crafting_table, wooden_pickaxe, furnace, iron_pickaxe) from "
         "the inventory, using the game's recipes. 3x3 recipes need a crafting table within reach: the bot walks to one "
         "within 16 blocks or places one from its hotbar. inventory_change in the result shows what was made and used.",
         obj({{"bot", kBot}, {"item", {{"type", "string"}}}, {"count", kInt},
              {"ingredients",
               {{"type", "boolean"},
                {"description",
                 "true: craft what the recipe lacks from the inventory first (logs to planks to sticks, and a crafting "
                 "table when a 3x3 recipe has none nearby). Off by default: it spends items you may want to keep."}}},
              {"wait_seconds", kWait}, {"queue", kQueue}},
             {"bot", "item"}),
         [](json const& a) {
             return startJob(a, [](json const& a) {
                 return makeCraft(str(a, "item"), optInt(a, "count", 1), a.value("ingredients", false));
             });
         }},
        {"gather",
         "Break `count` blocks matching `block` (a name, a list or a * pattern: *_log, cobblestone, *iron_ore), "
         "walking to each and picking up the drops. One plain item name stands for the blocks that give it: dirt is "
         "dirt and grass_block, cobblestone is stone and cobblestone, raw_iron the iron ores. It looks `radius` around the bot as it goes and around the place "
         "where the job started (default 32, max 64), never farther than 64 from that place nor more than 16 above or "
         "below it, and takes "
         "the blocks in shells around that place, within a shell the nearest to the bot first: stone under the bot "
         "comes out as a pit around that place, not as a shaft, and a tree it has walked to is finished before the "
         "next. Under the height it started at it takes first what leaves it a way back up on foot, never a block "
         "with a cave or a drop under it, and when the work still left it where it cannot walk back (down at stone "
         "under the ground, up a pillar) it ends with a path back to that height (data: climbed_out). `count` is 1 to 256. It is find_blocks, mine and "
         "collect_items in one job. Ends done with what it broke (data: broke:<block> counts), also when it ran out "
         "of blocks before `count`; fails when it could break none. Skips blocks it cannot reach or harvest, and for "
         "15 minutes blocks within 16 of where the bot ran from a pack of monsters or died (prospect skips them too).",
         obj({{"bot", kBot}, {"block", {{"type", "string"}}}, {"count", kInt}, {"radius", kInt}, {"wait_seconds", kWait},
              {"queue", kQueue}},
             {"bot", "block"}),
         [](json const& a) {
             return startJob(a, [](json const& a) {
                 // Refused, not cut down: an agent that asked for 128 and got a job for 64 found out
                 // from bot_status.
                 int count = optInt(a, "count", 1);
                 need(count >= 1 && count <= 256, "count is 1 to 256; send the rest as another gather");
                 return makeGather(str(a, "block"), count, std::clamp(optInt(a, "radius", 32), 1, 64));
             });
         }},
        {"obtain",
         "Get `count` of an item (default 1) into the inventory starting from whatever the bot has, even nothing: "
         "stone_pickaxe, iron_pickaxe, diamond_pickaxe, furnace, torch, cobblestone, iron_ingot, bucket, water_bucket, "
         "flint_and_steel, obsidian, carved_pumpkin (shears on a pumpkin it places), and drops it hunts for: feather "
         "(chickens), string (spiders), ender_pearl (endermen), blaze_rod (blazes), beef, porkchop, mutton, leather and "
         "the cooked meats, so arrow, bow and ender_eye too. It runs gather, craft, smelt, fill, carve "
         "and hunt one after another as needed, making the tools, iron armor before the deep ores (diamond, gold, "
         "redstone, obsidian) and before endermen or blazes, "
         "the crafting table and the furnace on the way, "
         "and a gather takes what the later steps need of the same blocks too "
         "(an iron pickaxe from nothing: logs, a wooden pickaxe, stone, a furnace, a stone pickaxe, iron ore, a smelt, "
         "the craft). An ore that is not in sight is looked for first (prospect: down to the height it is common at, "
         "diamonds at y -53, then a spiral there); obsidian not in sight, or only beside lava, is made by pouring the "
         "water bucket over lava (cast); blaze rods only in the Nether, where it looks for a fortress's bricks along a "
         "spiral at the bot's height and walks to it before the hunt (bring a shield, a cauldron and a water bucket, see hunt); logs or pumpkins not within 48 blocks are looked for along a spiral on the ground, and from deep down it climbs "
         "back up to its start height for them first. Other materials it only takes where gather finds them (within 48 "
         "blocks): when one is not around it fails saying which, and you move the bot and call it again (it goes on from "
         "the inventory). Its paths do not place what it is gathering for the crafts (they place "
         "something else or dig), and it walks back up to the height it started at when the work left it in a hole "
         "(data: climbed_out). Done with the steps it ran (data: item, count, steps); failed, with the "
         "same, when a step failed twice or nothing is known to give the item. Replaces the current job.",
         obj({{"bot", kBot}, {"item", {{"type", "string"}}}, {"count", kInt}, {"wait_seconds", kWait}, {"queue", kQueue}}, {"bot", "item"}),
         [](json const& a) {
             return startJob(a, [](json const& a) {
                 int count = optInt(a, "count", 1);
                 need(count >= 1 && count <= 256, "count is 1 to 256");
                 return makeObtain(str(a, "item"), count);
             });
         }},
        {"prospect",
         "Look for blocks that are not in sight: down to the height their ore is common at (diamond_ore y -53, "
         "gold_ore -16, iron_ore 16, lava and obsidian -53), then up to 8 legs of 32 blocks in a square spiral there, "
         "digging through what is in the way. Ends where the first comes in sight (data: found, bot_at), so gather it "
         "next. Blocks with no known height (logs) are looked for on the ground along the same spiral. In the Nether "
         "and the End the legs stay at the bot's own height (look for nether_brick* to find a fortress).",
         obj({{"bot", kBot}, {"block", {{"type", "string"}}}, {"wait_seconds", kWait}, {"queue", kQueue}}, {"bot", "block"}),
         [](json const& a) { return startJob(a, [](json const& a) { return makeProspect(str(a, "block"), 8); }); }},
        {"fill",
         "Fill an empty bucket from the nearest source of a liquid in sight (\"water\" or \"lava\").",
         obj({{"bot", kBot}, {"liquid", {{"type", "string"}}}, {"wait_seconds", kWait}, {"queue", kQueue}}, {"bot", "liquid"}),
         [](json const& a) { return startJob(a, [](json const& a) { return makeFill(str(a, "liquid")); }); }},
        {"hunt",
         "Kill animals or monsters of one type (cow, pig, sheep, chicken, spider, enderman, blaze, ...) within 48 blocks, "
         "nearest first and never babies, with the best weapon in the hotbar, picking up what each drops, until `count` "
         "more of `item` (feather, string, ender_pearl, blaze_rod, beef, ...) are in the inventory. Drops are random: "
         "a kill may give none. With none in range it walks a spiral of up to 8 legs of 48 blocks looking for one (on "
         "the ground in the overworld; not for blazes, which keep to their fortress). Fails when none is found that way, when three in a row get away, or after 10 "
         "minutes. Spiders and endermen are out at night or in the dark, blazes only in a Nether "
         "fortress; a monster hunt wants a sword and armor, and a shield, which it holds in the off hand to block creeper "
         "blasts and blaze fireballs. Fire does not go out by itself in the Nether: carry a cauldron and a water bucket "
         "there, so a burning bot can set the cauldron down, fill it and step in; its water lasts for later fires within 8 blocks, "
         "and with a spare water bucket or two the bot packs the cauldron up again to set down wherever it next burns. Data: killed, dropped, legs.",
         obj({{"bot", kBot}, {"type", {{"type", "string"}}}, {"item", {{"type", "string"}}}, {"count", kInt},
              {"wait_seconds", kWait}, {"queue", kQueue}},
             {"bot", "type", "item"}),
         [](json const& a) {
             return startJob(a, [](json const& a) { return makeHunt(str(a, "type"), str(a, "item"), optInt(a, "count", 1)); });
         }},
        {"cast",
         "Make obsidian: pour the water bucket into the cell over the nearest lava source in sight, wait for it to set, "
         "and take the water back. Mine the obsidian next with a diamond pickaxe (gather obsidian).",
         obj({{"bot", kBot}, {"wait_seconds", kWait}, {"queue", kQueue}}, {"bot"}),
         [](json const& a) { return startJob(a, [](json const&) { return makeCast(); }); }},
        {"shoot",
         "Shoot the bow at the nearest entity of a type within 48 blocks (blaze, ghast, ender_crystal, ender_dragon, "
         "skeleton, ...; omit type for the nearest monster) until it is gone, the arrows run out or two minutes pass. "
         "Needs a bow and arrows in the inventory. The aim allows for the arrow's drop and leads a moving target "
         "(data: arrows).",
         obj({{"bot", kBot}, {"type", {{"type", "string"}}}, {"wait_seconds", kWait}, {"queue", kQueue}}, {"bot"}),
         [](json const& a) { return startJob(a, [](json const& a) { return makeShoot(a.contains("type") ? str(a, "type") : std::string(), 48); }); }},
        {"fight_dragon",
         "In the End: fight the Ender Dragon until it is dead. From the obsidian platform a portal leaves the bot on, "
         "it walks (bridging where needed) toward the middle of the main island until it sees the dragon: no goto first. First the end crystals on the pillars, each shot from a "
         "place on the ground the arrows clear the pillar from. The two in cages of iron bars, and any it misses three "
         "times, are left: the dragon heals from them while it flies, so its health goes up between its sits and the "
         "fight takes longer (4 to 23 minutes in the runs seen), but it still ends; that is not a stuck job, and climbing "
         "to a cage killed bots in four of five tries, so it is not offered. Then the dragon: hit with the sword from "
         "behind while it sits on the portal in the middle (arrows glance off it then), shot when it flies near. Needs a "
         "bow and about 100 arrows, a sword, blocks; armor (all iron or better) and food help, and so does a carved_pumpkin "
         "(obtain makes one: shears on a pumpkin): it is worn for the fight in place of the helmet, and endermen, everywhere in the End, then "
         "no longer turn on the bot when it looks at them (without one they hit it 3 to 51 times a fight). Its breath and fireballs "
         "are run from by the flee reflex, and it eats as it goes. A bot that dies in the End leaves everything it "
         "carried there and comes back in the Overworld with nothing. Sends job_note events (crystals down, the dragon "
         "sitting and flying off, the bot down to 8 health or less). Afterwards walk into the exit portal with enter_portal. "
         "Data: arrows (shot; ones picked up again are not taken off, so the inventory may show fewer gone), hits, "
         "dragon_health (of 200; 0 once dead), crystals_skipped (left standing), crystals_caged (of those, in cages), "
         "lowest_health (the bot's), pumpkin (worn or none: on the bot's head as the fight began; back in the inventory "
         "afterwards), endermen_after_bot (the most seen angry at the bot at once). If the bot dies, the failed result says where the fight was.",
         obj({{"bot", kBot}, {"wait_seconds", kWait}, {"queue", kQueue}}, {"bot"}),
         [](json const& a) { return startJob(a, [](json const&) { return makeDragonFight(false); }); }},
        {"build_portal",
         "Build a Nether portal frame at the nearest place within 6 blocks with no water or lava at it (along the x "
         "axis) and light it: 10 obsidian, "
         "4 other blocks for the corners (cobblestone, dirt, ...) and flint_and_steel in the inventory. Clears what is "
         "in the way and puts ground under the bottom row. Done with the lit portal's place (data: portal).",
         obj({{"bot", kBot}, {"wait_seconds", kWait}, {"queue", kQueue}}, {"bot"}),
         [](json const& a) { return startJob(a, [](json const&) { return makeBuildPortal(); }); }},
        {"enter_portal",
         "Walk into the nearest portal block within 16 and stay until the bot is in the other dimension (a few "
         "seconds). Paths never go through a portal otherwise. A bot that just came through steps out and back in. "
         "In the End with no portal in sight it walks to the middle and waits up to 30 s for the exit portal (it forms "
         "some seconds after the dragon dies). "
         "Done with the dimension it is in now (data: dimension; night: true when it comes out in the Overworld at night).",
         obj({{"bot", kBot}, {"wait_seconds", kWait}, {"queue", kQueue}}, {"bot"}),
         [](json const& a) { return startJob(a, [](json const&) { return makeEnterPortal(); }); }},
        {"throw_eye",
         "Throw one eye of ender (ender_eye from the inventory) and watch where it flies: toward the nearest "
         "stronghold, within a few degrees. Picks it up again if it dropped (it shatters now and then). Done with "
         "the line it gave (data: from_x, from_z, dir_x, dir_z as a unit vector, heading in degrees with 0 north "
         "and 90 east, dy below -3 when it went down because the stronghold is near or under, eye_back). From far "
         "away, two lines a few hundred blocks apart cross hundreds of blocks off: follow the line and throw again.",
         obj({{"bot", kBot}, {"wait_seconds", kWait}, {"queue", kQueue}}, {"bot"}),
         [](json const& a) { return startJob(a, [](json const&) { return makeThrowEye(); }); }},
        {"find_stronghold",
         "Follow eyes of ender to the nearest stronghold and dig down to its portal room: throws an eye, walks "
         "beside the line it flew, throws again on the way (every 200 blocks until two lines cross, then nearer), "
         "and at the crossing digs down 15 blocks at a time until the end_portal_frame blocks are in sight, and walks to them. Keeps "
         "`keep` eyes (default 12) for the frames and throws only those over it; an eye that drops is picked up "
         "again. A trip of hundreds or thousands of blocks: follow it with wait_for_event (job_note: the first "
         "heading, where the lines cross, the dig). Done with the room's middle and how far from it the bot stopped "
         "(data: room_x, room_y, room_z, room_off, frames, throws, eyes_shattered, eyes_left; a job_note as each eye shatters); then fill_portal, from within 48 blocks of it.",
         obj({{"bot", kBot}, {"keep", kInt}, {"wait_seconds", kWait}, {"queue", kQueue}}, {"bot"}),
         [](json const& a) { return startJob(a, [](json const& a) { return makeFindStronghold(std::clamp(optInt(a, "keep", 12), 0, 64)); }); }},
        {"fill_portal",
         "Put an eye of ender into every end_portal_frame within 48 blocks that has none, walking within reach of "
         "each, until the End portal opens (a stronghold's frames may hold a few eyes already, often none: count on 12). Done with "
         "where the portal is (data: portal_x, portal_y, portal_z, eyes_put); then enter_portal. Fails with how many "
         "frames are still empty when the eyes run out.",
         obj({{"bot", kBot}, {"wait_seconds", kWait}, {"queue", kQueue}}, {"bot"}),
         [](json const& a) { return startJob(a, [](json const&) { return makeFillPortal(); }); }},
        {"smelt",
         "Smelt items (e.g. raw_iron, oak_log, sand) in a furnace within 16 blocks, or one placed from the hotbar. "
         "Fuel (coal, charcoal, logs, planks, sticks) comes from the inventory. Takes about 10 seconds per item; the "
         "result is taken back into the inventory.",
         obj({{"bot", kBot}, {"item", {{"type", "string"}}}, {"count", kInt}, {"wait_seconds", kWait}, {"queue", kQueue}}, {"bot", "item"}),
         [](json const& a) {
             return startJob(a, [](json const& a) { return makeSmelt(str(a, "item"), optInt(a, "count", 1)); });
         }},
        {"chest_put",
         "Put items from the inventory into a chest: the nearest one within 16 blocks, or the one at x,y,z. Omit item "
         "for any item, omit count for all. The result's data says which chest and what it holds now (holds:<item>).",
         obj({{"bot", kBot}, {"item", {{"type", "string"}}}, {"count", kInt}, {"x", kInt}, {"y", kInt}, {"z", kInt},
              {"wait_seconds", kWait}, {"queue", kQueue}},
             {"bot"}),
         [](json const& a) { return startJob(a, [](json const& a) { return chestJob(a, true); }); }},
        {"chest_take",
         "Take items from a chest into the inventory: the nearest one within 16 blocks, or the one at x,y,z. Omit item "
         "for any item, omit count for all.",
         obj({{"bot", kBot}, {"item", {{"type", "string"}}}, {"count", kInt}, {"x", kInt}, {"y", kInt}, {"z", kInt},
              {"wait_seconds", kWait}, {"queue", kQueue}},
             {"bot"}),
         [](json const& a) { return startJob(a, [](json const& a) { return chestJob(a, false); }); }},
        {"stash_items",
         "Put all of an item away where a death does not lose it: into a chest within reach, or one from the inventory "
         "set into the wall of a hole (the bot digs in first). Carry a few chests for it into the Nether, and stash rods "
         "or pearls as they come. The result's data says which chest (chest: x,y,z); chest_take with x,y,z gets them back.",
         obj({{"bot", kBot}, {"item", {{"type", "string"}}}, {"wait_seconds", kWait}, {"queue", kQueue}}, {"bot", "item"}),
         [](json const& a) { return startJob(a, [](json const& a) { return makeStash(str(a, "item")); }); }},
        {"sleep",
         "Sleep in a bed within 16 blocks (or place one from the inventory) until morning. Only works at night; "
         "sleeping skips the night. Monsters nearby prevent sleeping.",
         obj({{"bot", kBot}, {"wait_seconds", kWait}, {"queue", kQueue}}, {"bot"}),
         [](json const& a) { return startJob(a, [](json const&) { return makeSleep(); }); }},
        {"shelter",
         "Wall the bot in with scaffold blocks from the inventory (sides at feet and head height, a corner and a "
         "roof; up to 10 blocks). Finishes when closed (the bot stays inside; goto digs back out), or fails naming "
         "the gaps it could not close.",
         obj({{"bot", kBot}, {"wait_seconds", kWait}, {"queue", kQueue}}, {"bot"}),
         [](json const& a) { return startJob(a, [](json const&) { return makeShelter(); }); }},
        {"dig_in",
         "Dig a 1x1 hole three blocks straight down, drop in and close the top with a block (the dug dirt will do). "
         "The quickest way through a night: monsters cannot reach the bot, and the reflexes stand down while it is "
         "enclosed. Fails at once where it would be unsafe or slow (water or lava nearby, a cave below, stone without "
         "a pickaxe). goto digs back out.",
         obj({{"bot", kBot}, {"wait_seconds", kWait}, {"queue", kQueue}}, {"bot"}),
         [](json const& a) { return startJob(a, [](json const&) { return makeDigIn(); }); }},
        {"attack", "Attack the nearest hostile monster within 16 blocks, with the best weapon in the hotbar. Never a creeper (the bot "
         "keeps away from those) and never a calm enderman or zombie pigman (hitting one turns it on the bot).", obj({{"bot", kBot}, {"wait_seconds", kWait}, {"queue", kQueue}}, {"bot"}),
         [](json const& a) { return startJob(a, [](json const&) { return makeAttack(std::nullopt); }); }},
        {"stop", "Cancel the current job.", obj({{"bot", kBot}}, {"bot"}), [](json const& a) {
             return onGame([=] {
                 auto err = BotManager::instance().stop(str(a, "bot"));
                 need(err.empty(), err);
                 return botStatus(str(a, "bot"));
             });
         }},
        {"set_resume",
         "A standing order for one bot: when a flee ends with the bot dug in, the job it stopped is normally left to "
         "you to send again. With resume on the bot takes it up again itself, 30 s after daybreak (by day 30 s after the "
         "stop, then 1, 2, 4 and 8 min), at most five times for one order; the stopped job's result then has data resumes: true, "
         "bot_status shows it as waiting_for_day, and a new job_started event follows. Only jobs that can start over "
         "from what the bot holds are taken up again: obtain. Any new job or stop cancels the wait. Off by default.",
         obj({{"bot", kBot}, {"enabled", {{"type", "boolean"}}}}, {"bot", "enabled"}),
         [](json const& a) {
             return onGame([=] {
                 need(a.contains("enabled") && a["enabled"].is_boolean(), "enabled must be true or false");
                 auto err = BotManager::instance().setResume(str(a, "bot"), a["enabled"].get<bool>());
                 need(err.empty(), err);
                 return botStatus(str(a, "bot"));
             });
         }},
        {"set_reflexes",
         "Turn the automatic reflexes on or off (get to air after 5 s with the head under water; fight back when hurt "
         "with a monster near; flee at low health, from 2 or more "
         "monsters at once (3 with a weapon), from an angry enderman (it kills in three hits; digging in is the way out) or "
         "from a creeper within 4 blocks, until it is 16 away; eat when hunger <= 6). Getting to air comes first and stops "
         "the job instead of pausing it (it fails with stopped_by: surface): the bot swims straight up and is left "
         "floating there, or, in water falling down a shaft, where swimming does not lift it, closes the water off with "
         "a block from the hotbar over its head and is left in the dry pit under it; with no block there it breaks one "
         "out of the wall beside it first, which takes a tool that makes the wall drop one (stone by hand drops "
         "nothing). With something solid over its head, or no block to be had, it still drowns. A flee lasts while a monster that "
         "is after the bot is within 16 blocks, and it digs the bot in as soon as there is room (it usually ends "
         "that way, enclosed, and then stops the job it had paused). Bots turn their head away from an "
         "enderman's, reflexes on or off. "
         "Reflexes pause the current job and resume it afterwards (job_paused and job_resumed events; a held job "
         "shows state paused and paused_by). A flee does not hold dig_in, shelter or sleep back once the nearest "
         "monster is 11 blocks off (a creeper 12): those are the bot's own way out.",
         obj({{"bot", kBot}, {"enabled", {{"type", "boolean"}}}}, {"bot", "enabled"}),
         [](json const& a) {
             return onGame([=] {
                 need(a.contains("enabled") && a["enabled"].is_boolean(), "missing boolean argument: enabled");
                 auto err = BotManager::instance().setReflexes(str(a, "bot"), a["enabled"].get<bool>());
                 need(err.empty(), err);
                 return botStatus(str(a, "bot"));
             });
         }},
        {"say",
         "Say something in the game's chat as the bot (at most 256 characters). Players see it like any player's "
         "message. What players and bots say arrives as chat events (wait_for_event).",
         obj({{"bot", kBot}, {"message", {{"type", "string"}}}}, {"bot", "message"}),
         [](json const& a) {
             return onGame([=] {
                 auto err = BotManager::instance().say(str(a, "bot"), str(a, "message"));
                 need(err.empty(), err);
                 return json{{"said", str(a, "message")}};
             });
         }},
        {"set_scaffold",
         "What a bot's paths may place from its hotbar to bridge and pillar. Every job that walks (goto, mine, gather, "
         "collect_items, craft and smelt on the way to a station) places blocks when the way needs it, cheapest first: "
         "dirt, then stone kinds. `keep`: how many scaffold blocks to hold back (default 0; e.g. 3 keeps dirt for a "
         "dig_in cap; 64 or more means paths place nothing). `planks`: whether planks may be placed too (default false: "
         "they are crafting material). The setting stays until changed. A fleeing bot ignores it, and shelter and dig_in "
         "use what they need. bot_status shows it with `placeable`, the blocks a path may place now.",
         obj({{"bot", kBot}, {"keep", kInt}, {"planks", {{"type", "boolean"}}}}, {"bot"}),
         [](json const& a) {
             return onGame([=] {
                 std::optional<int>  keep;
                 std::optional<bool> planks;
                 if (a.contains("keep") && a["keep"].is_number()) keep = (int)a["keep"].get<double>();
                 if (a.contains("planks") && a["planks"].is_boolean()) planks = a["planks"].get<bool>();
                 need(keep || planks, "give keep, planks or both");
                 auto err = BotManager::instance().setScaffold(str(a, "bot"), keep, planks);
                 need(err.empty(), err);
                 return botStatus(str(a, "bot"));
             });
         }},
        {"find_blocks",
         "Find the nearest blocks matching `block` around a bot, nearest first. `block` is a name (oak_log), a list "
         "(oak_log,birch_log) or a pattern with * (*_log, *iron_ore). `radius` (default 8, max 64) reaches that far "
         "sideways and at most 16 up and down. Within 16 blocks every match counts; farther out only blocks with a face "
         "open to the air (trees and surface blocks, not ores inside the ground). The search stops once it has the "
         "`limit` nearest (default 10, max 50), so `found` counts what it saw up to `searched_radius`.",
         obj({{"bot", kBot}, {"block", {{"type", "string"}}}, {"radius", kInt}, {"limit", kInt}}, {"bot", "block"}),
         [](json const& a) { return onGame([=] { return findBlocksTool(a); }); }},
        {"nearby_entities", "Mobs, players and items near a bot (radius max 48), nearest first. `hostile`: it will attack the bot (an "
         "enderman or zombie pigman only once angry).",
         obj({{"bot", kBot}, {"radius", kInt}}, {"bot"}),
         [](json const& a) { return onGame([=] { return nearbyEntities(a); }); }},
        {"get_block", "The block at (x,y,z) in the bot's dimension and how the pathfinder sees it.",
         obj({{"bot", kBot}, {"x", kInt}, {"y", kInt}, {"z", kInt}}, {"bot", "x", "y", "z"}),
         [](json const& a) { return onGame([=] { return getBlock(a); }); }},
        {"wait_for_event",
         "Wait for bot events newer than `after` (an event id or event_cursor; 0 = everything kept). Kinds: "
         "job_started, job_queued, job_finished (state done/failed/cancelled, with inventory_change: items gained or used, and data: "
         "the result as fields; bot_at is where the job left the bot and walked how many blocks it moved it, table and furnace where craft and smelt found or "
         "placed theirs, left_behind the drops a gather could not pick up; a job that broke or placed blocks adds blocks_broken (path_broke of them "
         "on its way), level (blocks above or below the height it started at) and way_out: none when the bot cannot walk back to "
         "that height without breaking or placing a block, as in a pit it dug, walk when it can, and left out when the few blocks "
         "looked at do not settle it), job_paused and job_resumed (a reflex took the body from the job, or gave it back), "
         "job_note (a milestone of a long job, such as fight_dragon's crystals going down and the dragon sitting and flying off), "
         "reflex (none/surface/flee/fight/eat/rest: below 10 health with nothing near and full enough to heal, the bot digs in and its job waits until 16), hurt, died, respawned, spawned, removed, chat (someone spoke: data has from, "
         "message and the speaker's block position x y z, and bot=true when a bot said it; it matches any bot filter), "
         "and the world events dusk (about 75 s "
         "before night), night and day. "
         "Returns as soon as something matches, or after timeout_seconds (max 45) with an empty list; with a bot given, an "
         "empty result adds `now`: that bot's job, its step, the reflex holding it and its health. `missed` in the "
         "result counts events between `after` and the oldest one still kept, when the reader fell that far behind.",
         obj({{"after", kInt}, {"bot", kBot}, {"kinds", {{"type", "array"}, {"items", {{"type", "string"}}}}},
              {"timeout_seconds", {{"type", "number"}}}},
             {}),
         [](json const& a) {
             uint64_t                 after = a.contains("after") && a["after"].is_number() ? a["after"].get<uint64_t>() : 0;
             std::string              botName = a.value("bot", "");
             std::vector<std::string> kinds;
             if (a.contains("kinds") && a["kinds"].is_array())
                 for (auto const& k : a["kinds"])
                     if (k.is_string()) kinds.push_back(k.get<std::string>());
             double timeout = std::clamp(a.value("timeout_seconds", 20.0), 0.0, 45.0);
             auto   evs     = BotManager::instance().events().wait(
                 after,
                 std::chrono::milliseconds((int)(timeout * 1000)),
                 [&](Event const& e) {
                     if (!botName.empty() && !e.bot.empty() && e.bot != botName) return false; // world events match any bot
                     return kinds.empty() || std::find(kinds.begin(), kinds.end(), e.kind) != kinds.end();
                 },
                 50
             );
             json list = json::array();
             for (auto const& e : evs) list.push_back(eventJson(e));
             uint64_t cursor = evs.empty() ? BotManager::instance().events().lastId() : evs.back().id;
             json     out{{"events", list}, {"cursor", cursor}};
             // The log keeps the last 2048 events: say so when the reader fell behind that.
             if (auto missed = BotManager::instance().events().missedSince(after)) out["missed"] = missed;
             // Agents following a long job filter to its end and get empty waits for minutes; the
             // job's step then was what they polled bot_status for.
             if (evs.empty() && !botName.empty()) {
                 auto now = onGame([=]() -> json {
                     auto i = BotManager::instance().info(botName);
                     if (!i) return json::object();
                     json n{{"job", i->job.empty() ? json(nullptr) : json(i->job)}, {"reflex", i->reflex}};
                     if (!i->jobStep.empty()) n["step"] = i->jobStep;
                     if (!i->pausedBy.empty()) n["paused_by"] = i->pausedBy;
                     if (auto* sp = i->player) {
                         n["health"]    = sp->getHealth();
                         n["dimension"] = (int)sp->getDimensionId();
                     }
                     return n;
                 });
                 if (!now.empty() && !now.contains("error")) out["now"] = now;
             }
             return out;
         }},
    };
    return t;
}

// ---------------------------------------------------------------------------------------------
// JSON-RPC.

json rpcError(json const& id, int code, std::string const& msg) {
    return {{"jsonrpc", "2.0"}, {"id", id}, {"error", {{"code", code}, {"message", msg}}}};
}

json rpcResult(json const& id, json result) { return {{"jsonrpc", "2.0"}, {"id", id}, {"result", std::move(result)}}; }

// Returns null for notifications.
json handle(json const& msg) {
    if (!msg.is_object() || msg.value("jsonrpc", "") != "2.0" || !msg.contains("method"))
        return rpcError(msg.is_object() && msg.contains("id") ? msg["id"] : json(nullptr), -32600, "invalid request");
    auto method = msg["method"].get<std::string>();
    if (!msg.contains("id")) return nullptr; // notification (e.g. notifications/initialized)
    auto const& id     = msg["id"];
    auto        params = msg.value("params", json::object());

    if (method == "initialize") {
        std::string asked   = params.value("protocolVersion", "");
        std::string version = kProtocolVersions[0];
        for (auto const* v : kProtocolVersions)
            if (asked == v) version = v;
        return rpcResult(id, {
            {"protocolVersion", version},
            {"capabilities", {{"tools", json::object()}}},
            {"serverInfo", {{"name", "karakuri"}, {"version", "0.1.0"}}},
            {"instructions",
             "Karakuri drives survival bots on a Minecraft Bedrock server. Jobs (goto, mine, gather, place, craft, smelt, "
             "chest_put, chest_take, stash_items, collect_items, eat, attack; obtain for an item with everything it takes; clear_area, "
             "fill_area and farm over a box of blocks; follow and give for a player) run "
             "in the background: pass wait_seconds to wait for the result, or call wait_for_event with the returned "
             "event_cursor. Paths place blocks from the hotbar when the way needs it (never planks unless set_scaffold "
             "allows; set_scaffold keep=N holds blocks back), and a job's result says what its paths placed. A job replaces the current one; with queue=true it runs after it instead, so a sequence "
             "(mine, collect_items, craft) can be sent at once. Players talk to the bots in chat: their words arrive "
             "as chat events with the speaker's position, and say answers them. Use bot_status, find_blocks, nearby_entities and get_block to look around. Coordinates "
             "are block coordinates; y is up. Bots fight back when hurt, flee at low health, keep away from creepers, avoid looking at endermen and eat when hungry on "
             "their own (reflexes). A reflex holds the current job back while it acts: the job then shows state paused "
             "(paused_by), and runs on when the reflex lets go; a flee that ended with the bot dug in stops the job "
             "instead (send it again once it is safe). A bot keeps its head above still water while it works. One "
             "whose head has been under water for 5 s all the same (falling water down a shaft holds it) gets to air on "
             "its own and its job is stopped (the job fails with stopped_by: surface). It is left floating where it "
             "came up, or in the pit it closed off over its head: move it from there yourself. Nights bring monsters: "
             "sleep in a bed, dig in or take "
             "shelter; a flee lets those three run once the nearest monster is 11 blocks off. An unarmed bot "
             "loses to a spider (it keeps up with a running bot); with a wooden sword it wins."},
        });
    }
    if (method == "ping") return rpcResult(id, json::object());
    if (method == "tools/list") {
        json list = json::array();
        for (auto const& t : tools()) list.push_back({{"name", t.name}, {"description", t.description}, {"inputSchema", t.schema}});
        return rpcResult(id, {{"tools", list}});
    }
    if (method == "tools/call") {
        auto name = params.value("name", "");
        auto args = params.value("arguments", json::object());
        for (auto const& t : tools()) {
            if (name != t.name) continue;
            json r;
            try {
                r = t.run(args);
            } catch (Failure const& f) {
                r = json{{"error", f.message}};
            }
            bool isError = r.is_object() && r.contains("error");
            return rpcResult(id, {{"content", json::array({{{"type", "text"}, {"text", r.dump()}}})}, {"isError", isError}});
        }
        return rpcError(id, -32602, "unknown tool: " + name);
    }
    return rpcError(id, -32601, "method not found: " + method);
}

bool localOrigin(httplib::Request const& req) {
    if (!req.has_header("Origin")) return true;
    auto o = req.get_header_value("Origin");
    return o.rfind("http://localhost", 0) == 0 || o.rfind("http://127.0.0.1", 0) == 0 || o.rfind("http://[::1]", 0) == 0;
}

} // namespace

Config loadConfig(std::filesystem::path const& dir) {
    Config cfg;
    auto   file = dir / "config.json";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    if (std::ifstream in(file); in) {
        auto j = json::parse(in, nullptr, false);
        if (j.is_object() && j.contains("mcp") && j["mcp"].is_object()) {
            auto const& m = j["mcp"];
            cfg.enabled   = m.value("enabled", cfg.enabled);
            cfg.host      = m.value("host", cfg.host);
            cfg.port      = m.value("port", cfg.port);
        }
        if (j.is_object()) cfg.decisionLog = j.value("decision_log", cfg.decisionLog);
    } else if (std::ofstream outFile(file); outFile) {
        outFile << json{{"mcp", {{"enabled", cfg.enabled}, {"host", cfg.host}, {"port", cfg.port}}}, {"decision_log", cfg.decisionLog}}.dump(4) << "\n";
    }
    return cfg;
}

bool start(Config const& cfg) {
    if (!cfg.enabled || gServer) return false;
    gAlive  = std::make_shared<std::atomic<bool>>(true);
    BotManager::instance().events().reopen();
    gServer = std::make_unique<httplib::Server>();
    gServer->Post("/mcp", [](httplib::Request const& req, httplib::Response& res) {
        if (!localOrigin(req)) {
            res.status = 403;
            return;
        }
        auto body = json::parse(req.body, nullptr, false);
        if (body.is_discarded()) {
            res.set_content(rpcError(nullptr, -32700, "parse error").dump(), "application/json");
            return;
        }
        json reply;
        if (body.is_array()) {
            reply = json::array();
            for (auto const& m : body)
                if (auto r = handle(m); !r.is_null()) reply.push_back(std::move(r));
            if (reply.empty()) reply = nullptr;
        } else {
            reply = handle(body);
        }
        if (reply.is_null()) {
            res.status = 202;
            return;
        }
        res.set_content(reply.dump(), "application/json");
    });
    gServer->Get("/mcp", [](httplib::Request const&, httplib::Response& res) { res.status = 405; });
    if (!gServer->bind_to_port(cfg.host, cfg.port)) {
        logger().error("MCP server could not listen on {}:{}", cfg.host, cfg.port);
        gServer.reset();
        return false;
    }
    gThread = std::thread([] { gServer->listen_after_bind(); });
    logger().info("MCP server listening on http://{}:{}/mcp", cfg.host, cfg.port);
    return true;
}

void stop() {
    if (!gServer) return;
    *gAlive = false;
    BotManager::instance().events().shutdown(); // wake waiting requests
    gServer->stop();
    if (gThread.joinable()) gThread.join();
    gServer.reset();
    logger().info("MCP server stopped");
}

} // namespace karakuri::mcp
