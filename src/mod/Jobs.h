#pragma once

// L1 skills as cancellable jobs (docs/DESIGN.md 6). A job is stepped once per tick on the server
// thread and never keeps game pointers between ticks: the player is passed in every step and
// targets are kept as ids or positions.

#include "core/Job.h"

#include "mc/deps/core/math/Vec3.h"
#include "mc/legacy/ActorUniqueID.h"
#include "mc/world/level/BlockPos.h"

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

class BlockSource;
class SimulatedPlayer;

namespace karakuri {

class Job {
public:
    virtual ~Job() = default;

    [[nodiscard]] virtual std::string describe() const = 0;
    [[nodiscard]] virtual JobTraits   traits() const { return {}; }
    // In the middle of something that must not be dropped (a reflex closing the bot in): it keeps
    // the body until it ends, even when the reason it started is gone.
    [[nodiscard]] virtual bool        committed() const { return false; }
    // The same order as a new job, for one that can be given again from wherever it was stopped
    // (it reads what is left to do from the world or the inventory); null for the others.
    [[nodiscard]] virtual std::unique_ptr<Job> again() const { return nullptr; }

    // What a job made of several skills is at now ("3: gather 8 stone,cobblestone"); empty for the others.
    [[nodiscard]] virtual std::string doing() const { return {}; }

    // Advances the job by one tick.
    virtual JobStep step(SimulatedPlayer& sp) = 0;

    // Stops whatever the job asked the engine to do. A paused job restarts its engine actions on
    // the next step (used when an L0 reflex takes over and then hands control back).
    virtual void pause(SimulatedPlayer& sp);
    virtual void cancel(SimulatedPlayer& sp) { pause(sp); }

    // Milestones of a long job since the last call ("a crystal is down, 7 left"): sent to agents as
    // job_note events, so a wait for events sees the job move on before it ends.
    std::vector<std::string> takeNotes() { return std::exchange(mNotes, {}); }

protected:
    void note(std::string text) { mNotes.push_back(std::move(text)); }

    bool                     mStarted{false};
    int                      mTicks{0};
    std::vector<std::string> mNotes;
};

// Pathfinder movement (src/core/Pathfinder.h): walks, digs, bridges and pillars as needed. It places
// what the bot's scaffold policy allows (core/Scaffold.h); with `anyScaffold` every scaffold block in
// the hotbar, for a flee.
std::unique_ptr<Job> makePathGoto(BlockPos target, float range = 0, bool anyScaffold = false);
// The same, but through the rock where it can: a long way in the Nether, whose monsters are in the open.
std::unique_ptr<Job> makePathTunnel(BlockPos target, float range = 0);
// To a cell at the height of `target` or above it, within `range` of it: the walk back up of a job that dug down.
std::unique_ptr<Job> makePathClimb(BlockPos target, float range);
// Straight up the column of `target` to it, from the column's foot.
std::unique_ptr<Job> makePathStraightUp(BlockPos target);
// From under the Nether's lava sea up over it near `target` (x, z), to its height: along a tunnel to a column
// of rock, and up in that (core/WayUp.h).
std::unique_ptr<Job> makeComeUp(BlockPos target);
std::unique_ptr<Job> makeFindFortress();
// What a removed bot searched and found, kept by its name across jobs, forgotten: a new bot of that name
// starts from where it is.
void forgetFortressSearch(std::string const& bot);
void forgetHuntPlaces(std::string const& bot);
// The same never higher than `maxY` on the way: a tunnel, from a hole whose mouth is watched.
std::unique_ptr<Job> makePathTunnel(BlockPos target, float range, int maxY);
// Moves until `block` is within `reach` of the eyes.
std::unique_ptr<Job> makeApproach(BlockPos block, float reach);
// Breaks `pos`. With `needDrop`, refuses blocks the hotbar cannot harvest (they would drop nothing).
std::unique_ptr<Job> makeMine(BlockPos pos, bool needDrop = true);
// Places the held block at `pos`; with `item` (a full name, minecraft:dirt), that item from the
// inventory instead.
std::unique_ptr<Job> makePlace(BlockPos pos, std::string item = {});
// Breaks every block in the box between two corners (at most kAreaCells cells), from the top
// down, and picks up the drops. Water, lava and what cannot be broken stay.
std::unique_ptr<Job> makeClearArea(BlockPos a, BlockPos b);
// Fills the empty cells of the box between two corners with the block item `item` from the
// inventory, from the bottom up. Plants in the way are broken; water is left.
std::unique_ptr<Job> makeFillArea(BlockPos a, BlockPos b, std::string item);
std::unique_ptr<Job> makeEat();
// Drinks (or throws at its feet, a splash one) a potion of fire resistance from the inventory.
std::unique_ptr<Job> makeFireResistance();
std::unique_ptr<Job> makeMilk(); // a milk bucket drunk, against the Wither
// Crafts `count` of `item` (e.g. "oak_planks"). Recipes needing a 3x3 grid use a crafting table
// within reach: walks to one nearby, or places one from the hotbar. With `ingredients`, what the
// recipe lacks is crafted from the inventory first (and a crafting table, when none is around).
std::unique_ptr<Job> makeCraft(std::string item, int count, bool ingredients = false);
// Gets `count` of `item` into the inventory from whatever is there: gathers the raw materials,
// crafts and smelts, tools, table and furnace included, one skill after another.
std::unique_ptr<Job> makeObtain(std::string item, int count);
// Breaks `count` blocks matching `pattern` (a name, a list or a * pattern, as find_blocks takes),
// nearest first within `radius`, picking up the drops after each.
// `item`: what the blocks are gathered for. The job then goes on, a few blocks at most, until the
// inventory has gained `count` of it (any log for a log).
// `stay`: the gather ends where its work left the bot; whoever runs it sees to the way back up.
std::unique_ptr<Job> makeGather(std::string pattern, int count, int radius, std::string item = {}, bool stay = false);
// Looks for blocks matching `pattern` that are not in sight: down to the height their ore is common
// at (core/Prospect.h), then up to `legs` legs of 32 blocks in a square spiral there. Ends where the
// first one comes in sight. `away`: the ones in sight when it starts do not count (a gather found
// none of them it could break).
std::unique_ptr<Job> makeProspect(std::string pattern, int legs, bool away = false);
// Fills an empty bucket from the nearest source of `liquid` ("water", "lava") in sight.
std::unique_ptr<Job> makeFill(std::string liquid);
// Pours the water bucket over the nearest lava source in sight with air over it, waits for the
// obsidian, and takes the water back.
std::unique_ptr<Job> makeCast();
// Whether a lava source with air over it is in sight (what makeCast works on).
// The douse reflex: the water bucket at the feet puts the fire out, and the water is taken back.
std::unique_ptr<Job> makeDouse();
// A cauldron within 2 blocks of the feet (one the douse reflex set down in the Nether).
bool cauldronNear(SimulatedPlayer& sp);
// The nearest cauldron with water in it within `radius` blocks sideways (2 up or down).
std::optional<BlockPos> waterCauldronNear(SimulatedPlayer& sp, int radius);
// The nearest cauldron with no lava in it within `radius` blocks sideways (2 up or down): one with
// water to step into or an empty one to fill again.
std::optional<BlockPos> fillableCauldronNear(SimulatedPlayer& sp, int radius);
// How far the douse reflex goes back to a water cauldron in the Nether.
inline constexpr int kCauldronWalk = 8;
// Places a block from `slot` in cell `c`, against any solid neighbor of it. False when there is none.
bool placeAgainstNeighbor(SimulatedPlayer& sp, BlockPos const& c, int slot);
// The block reflex: stands sneaking (which raises a shield in the off hand) facing the nearest creeper,
// else the nearest fireball.
std::unique_ptr<Job> makeBlock();
bool castableLavaInSight(SimulatedPlayer& sp);
// A lava source with air over it, which the water bucket turns to obsidian.
bool castableLava(BlockSource& region, BlockPos const& p);
// Builds a Nether portal frame two blocks in front of the bot (10 obsidian, 4 other blocks for the
// corners) and lights it with flint and steel.
std::unique_ptr<Job> makeBuildPortal();
// Steps into the nearest portal block within 16 and waits there for the other dimension.
std::unique_ptr<Job> makeEnterPortal();
std::unique_ptr<Job> makeThrowEye();
std::unique_ptr<Job> makeFindStronghold(int keep = 12);
std::unique_ptr<Job> makeFillPortal();
// Shoots the bow at the nearest entity of `type` (any monster when empty) within `radius` until it
// is gone, the arrows run out or two minutes pass. Only along a clear way: fails when the target
// stays hidden for 3 s.
struct ShootOptions {
    std::optional<ActorUniqueID> target; // this one, not the nearest
    int                          maxArrows{0}; // done after this many (0: no limit)
};
std::unique_ptr<Job> makeShoot(std::string type, float radius, ShootOptions opt = {});
// The point an arrow is aimed at to hit an end crystal standing at `pos`: where it shows, a block up.
inline Vec3 crystalAim(Vec3 const& pos) { return Vec3{pos.x, pos.y + 1.0f, pos.z}; }
// Fights the Ender Dragon from the island: shoots the crystals (opening a cage of bars first from a
// column of blocks), then hits the dragon with the sword while it sits on the portal and shoots it
// when it flies near, until it is dead. Needs a bow, arrows, a sword, blocks and a pickaxe.
std::unique_ptr<Job> makeDragonFight(bool openCages = false);
// Smelts `count` of `item` in a furnace nearby (or one placed from the hotbar), adding fuel from
// the inventory, and takes the result.
std::unique_ptr<Job> makeSmelt(std::string item, int count);
// Moves items between the inventory and a chest (the nearest one, or the one at `pos`).
// An empty `item` means any item; count <= 0 means all.
std::unique_ptr<Job> makeChest(bool put, std::string item, int count, std::optional<BlockPos> pos);
// Puts all of `item` into a chest within reach, or into one from the inventory set into the wall of the hole the
// bot is closed in (it digs in first). What is put away outlives a death.
std::unique_ptr<Job> makeStash(std::string item);
// Tends the field in the box between two corners: takes ripe crops and plants them again, plants
// bare farmland, and opens dirt and grass with a hoe when there is a seed to go in. `seed` is the
// item to plant (minecraft:wheat_seeds); empty: whatever seed the inventory has.
std::unique_ptr<Job> makeFarm(BlockPos a, BlockPos b, std::string seed = {});
// Stays within `distance` blocks of the player (or bot) called `player`, walking after them, until
// the job is stopped or replaced.
std::unique_ptr<Job> makeFollow(std::string player, float distance = 3.0f);
// Walks up to the player and drops `count` of `item` in front of them (count <= 0: all of it). The
// result says what left the inventory and what the player picked up.
std::unique_ptr<Job> makeGive(std::string player, std::string item, int count);
// Runs from nearby monsters (L0 flee reflex): heads for the way out that keeps farthest from all
// of them, and digs in (or pillars up) when it gets a moment or is cornered. Holds still once
// enclosed.
std::unique_ptr<Job> makeFlee();
// Digs in where the bot stands and waits there (the rest reflex: low health, nothing near).
std::unique_ptr<Job> makeRest();
// Sleeps in a bed nearby (or one placed from the inventory) until morning. Night only.
std::unique_ptr<Job> makeSleep();
// Walls the bot in with scaffold blocks (four sides at feet and head height, and a roof) and
// waits there until the job is stopped or replaced.
std::unique_ptr<Job> makeShelter();
// Digs a 1x1 hole three blocks deep under the bot, drops in and closes the top with a block (the
// first dug dirt will do). Refuses next to water or lava, over caves, or where digging would take
// too long with the hotbar's tools.
std::unique_ptr<Job> makeDigIn();
// Gets the eyes out of the water (L0 surface reflex), for as long as it is stepped: swims straight
// up, and where that does not lift the bot (falling water) closes the water off with a hotbar
// block over its head. Fails when neither works (something solid over it, or no block).
std::unique_ptr<Job> makeSurface();
// Whether makeDigIn() can work where the bot stands, and roughly how many ticks it would take.
// Fills `why` when it cannot.
std::optional<int> digInTicks(SimulatedPlayer& sp, std::string* why = nullptr);
// Walks over dropped items within `radius` until none are left (or none can be reached).
// `leaveOn`: a block pattern; items lying on such a block over the bot's head are left (a gather is
// about to break it).
// `around`: the blocks whose drops are gone for; nothing else is. Empty: every item in the radius.
// Goes back to where the bot died with the most on it and picks up what it dropped (core/Deaths.h).
std::unique_ptr<Job> makeRecover();
// `leaveRubble`: with the pack nearly full, rock lying about is left (core/Pack.h).
std::unique_ptr<Job> makeCollect(float radius = 8.0f, std::string leaveOn = {}, std::vector<BlockPos> around = {}, bool leaveRubble = false);
// Kills entities of `type` (cow, chicken, spider, enderman, blaze, ...) within `radius`, nearest
// first, picking up what they drop, until `count` more of `item` are in the inventory.
std::unique_ptr<Job> makeHunt(std::string type, std::string item, int count, float radius = 48.0f);
// Attacks `target`, or the nearest monster within `radius` when no target is given.
std::unique_ptr<Job> makeAttack(std::optional<ActorUniqueID> target, float radius = 16.0f);

} // namespace karakuri
