// Getting through the night: sleeping in a bed, walling in, or digging in. Same rules as players: beds work
// only at night, blocks come from the inventory.

#include "mod/Jobs.h"

#include "mod/BotManager.h"
#include "mod/Game.h"
#include "mod/Mod.h"
#include "mod/World.h"

#include "core/Niche.h"

#include "ll/api/service/Bedrock.h"

#include "mc/server/SimulatedPlayer.h"
#include "mc/world/actor/ActorCategory.h"
#include "mc/world/level/Level.h"
#include "mc/world/actor/player/Inventory.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/level/material/Material.h"

#include <map>
#include <tuple>
#include <cmath>
#include <optional>
#include <set>

namespace karakuri {

namespace {

Vec3 center(BlockPos const& p) { return {p.x + 0.5f, p.y + 0.5f, p.z + 0.5f}; }

BlockPos feetBlock(SimulatedPlayer& sp) {
    auto f = sp.getFeetPos();
    return {(int)std::floor(f.x), (int)std::floor(f.y + 0.5f), (int)std::floor(f.z)};
}

std::optional<BlockPos> nearestBed(SimulatedPlayer& sp, int radius) {
    auto&                   region = sp.getDimensionBlockSource();
    auto                    c      = feetBlock(sp);
    std::optional<BlockPos> best;
    int                     bestD = 1 << 30;
    for (int x = -radius; x <= radius; ++x)
        for (int y = -radius; y <= radius; ++y)
            for (int z = -radius; z <= radius; ++z) {
                BlockPos q{c.x + x, c.y + y, c.z + z};
                int      d = x * x + y * y + z * z;
                if (d >= bestD || !region.getChunkAt(q)) continue;
                if (region.getBlock(q).getTypeName() == "minecraft:bed") {
                    best  = q;
                    bestD = d;
                }
            }
    return best;
}

class SleepJob final : public Job {
public:
    std::string describe() const override { return "sleep"; }
    JobTraits   traits() const override { return {.protective = true}; }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mInner) mInner->pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        if (++mTicks > 20 * 60 * 10) return JobStep::fail("timed out");
        if (mSlept) {
            if (sp.isSleeping()) return JobStep::running();
            auto level = ll::service::getLevel();
            bool night = level && (level->getTime() % 24000) >= 12542 && (level->getTime() % 24000) < 23460;
            return JobStep::done(night ? "woke up (still night)" : "slept until morning");
        }
        if (!BotManager::instance().isNight()) return JobStep::fail("beds only work at night");
        if (mInner) {
            auto r = mInner->step(sp);
            if (!r.finished()) return JobStep::running();
            mInner.reset();
            if (r.state == JobState::Failed) return JobStep::fail("could not reach a bed: " + r.reason);
        }
        auto bed = nearestBed(sp, 16);
        if (!bed) {
            if (mPlaced++ > 0) return JobStep::fail("placing a bed failed");
            int slot = -1;
            auto& inv = sp.getInventory();
            for (int i = 0; i < 9; ++i)
                if (!inv.getItem(i).isNull() && inv.getItem(i).getTypeName() == "minecraft:bed") slot = i;
            if (slot < 0) return JobStep::fail("no bed within 16 blocks and none in the hotbar");
            // A bed takes two blocks and extends away from the player who places it: find a cell
            // and the one beyond it (seen from the bot), both open with solid ground, at the
            // bot's level or one step up or down.
            auto& region = sp.getDimensionBlockSource();
            auto  f      = feetBlock(sp);
            for (int d = 1; d <= 3; ++d)
                for (auto [dx, dz] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}})
                    for (int o = -1; o <= 1; ++o)
                        for (int dy : {0, -1, 1}) {
                            BlockPos q{f.x + dx * d + dz * o, f.y + dy, f.z + dz * d + dx * o};
                            BlockPos q2{q.x + dx, q.y, q.z + dz};
                            if (isAir(region, q) && isAir(region, q2) && isAir(region, {q.x, q.y + 1, q.z})
                                && isSolid(region, {q.x, q.y - 1, q.z}) && isSolid(region, {q2.x, q2.y - 1, q2.z})) {
                                sp.setSelectedSlot(slot);
                                mInner = makePlace(q);
                                return JobStep::running();
                            }
                        }
            return JobStep::fail("no flat open spot within 3 blocks to place the bed");
        }
        // Beds only accept a player standing close by (much closer than block reach).
        constexpr float kBedReach = 2.5f;
        if (!withinReach(sp, center(*bed), kBedReach)) {
            if (mApproached++ > 2) return JobStep::fail("could not get next to the bed");
            mInner = makeApproach(*bed, kBedReach - 0.3f);
            return JobStep::running();
        }
        sp.simulateLookAt(center(*bed), sim::LookDuration::Instant);
        sp.simulateInteract(*bed, ScriptModuleMinecraft::ScriptFacing::Up);
        if (++mTries > 40) return JobStep::fail("could not lie down (monsters nearby, or the bed is blocked)");
        if (sp.isSleeping()) {
            mSlept = true;
            logger().info("{} is sleeping at ({},{},{})", sp.getRealName(), bed->x, bed->y, bed->z);
        }
        return JobStep::running();
    }

private:
    std::unique_ptr<Job> mInner;
    bool                 mSlept{false};
    int                  mPlaced{0};
    int                  mApproached{0};
    int                  mTries{0};
};

} // namespace

bool placeAgainstNeighbor(SimulatedPlayer& sp, BlockPos const& c, int slot) {
    auto& region = sp.getDimensionBlockSource();
    static constexpr int dirs[6][3] = {{0, -1, 0}, {1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, 1, 0}};
    using F                         = ScriptModuleMinecraft::ScriptFacing;
    static constexpr F faces[6]     = {F::Up, F::West, F::East, F::North, F::South, F::Down};
    for (int d = 0; d < 6; ++d) {
        BlockPos n{c.x + dirs[d][0], c.y + dirs[d][1], c.z + dirs[d][2]};
        if (!isSolid(region, n) || interactive(blockName(region, n))) continue;
        Vec3 hit{0.5f - dirs[d][0] * 0.5f, 0.5f - dirs[d][1] * 0.5f, 0.5f - dirs[d][2] * 0.5f};
        sp.setSelectedSlot(slot);
        sp.simulateLookAt(center(c), sim::LookDuration::Instant);
        sp.simulateUseItemInSlotOnBlock(slot, n, faces[d], hit);
        return true;
    }
    return false;
}

namespace {

// Whether a mob or a player other than the bot reaches into the cell: no block is placed there.
// The players are asked for as well: a bot a block beside this one was not found among the
// entities of the box.
bool somebodyIn(SimulatedPlayer& sp, path::Pos c) {
    AABB box{Vec3{c.x - 1.0f, c.y - 2.0f, c.z - 1.0f}, Vec3{c.x + 2.0f, c.y + 2.0f, c.z + 2.0f}};
    for (auto* a : sp.getDimensionBlockSource().getEntities(box, 0.0f)) {
        if (!a || a == &sp || !a->isAlive()) continue;
        if (!a->isPlayer() && !a->hasCategory(ActorCategory::Mob)) continue;
        auto f = a->getFeetPos();
        if (bodyReachesInto(f.x, f.y, f.z, c)) return true;
    }
    bool found = false;
    if (auto level = ll::service::getLevel())
        level->forEachPlayer([&](Player& p) {
            if (&p == &sp || !p.isAlive() || p.getDimensionId() != sp.getDimensionId()) return true;
            auto f = p.getFeetPos();
            if (bodyReachesInto(f.x, f.y, f.z, c)) found = true;
            return !found;
        });
    return found;
}

bool clearCell(BlockSource& region, BlockPos const& p) {
    auto k = classify(region.getBlock(p));
    return k == path::CellKind::Air || k == path::CellKind::Passable;
}

class ShelterJob final : public Job {
public:
    std::string describe() const override { return "shelter"; }
    JobTraits   traits() const override { return {.protective = true}; }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mMove) mMove->pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        auto& region = sp.getDimensionBlockSource();
        if (mMove) {
            if (!mMove->step(sp).finished()) return JobStep::running();
            mMove.reset(); // wherever that ended: the cell the bot is in now is looked at again
            mStarted = false;
            mTicks   = 0;
            return JobStep::running();
        }
        if (!mStarted) {
            if (!sp.isOnGround()) return JobStep::running();
            mFeet = feetBlock(sp);
            // Not where somebody stands in a cell of the wall (seen from a client: the player a
            // block beside the bot, and the shelter left open on that side): a cell beside it.
            if (moveAway(sp)) return JobStep::running();
            // Not begun with fewer blocks than there are gaps (seen from a client: ten blocks went
            // into walls somebody stepped into, and every shelter after that said "out of blocks
            // with 1 gaps left"): what is short is said, and the blocks are kept.
            int gaps = 0;
            for (auto const& cell : shelterCells({mFeet.x, mFeet.y, mFeet.z}))
                if (clearCell(region, {cell.x, cell.y, cell.z})) ++gaps;
            if (int have = scaffoldCount(sp); have < gaps)
                return JobStep::fail(fmt::format(
                           "needs {} block{} at ({},{},{}) and has {} in the hotbar (dirt, cobblestone and the like){}", gaps,
                           gaps == 1 ? "" : "s", mFeet.x, mFeet.y, mFeet.z, have,
                           mMoves > 0 ? "; it moved out of the way of somebody and left the blocks it had placed" : ""
                ))
                    .with("needs", std::to_string(gaps))
                    .with("has", std::to_string(have));
            // Stand in the middle of the cell first: a bot overlapping a wall cell blocks placing there.
            sp.simulateMoveToLocation(Vec3{mFeet.x + 0.5f, (float)mFeet.y, mFeet.z + 0.5f}, 1.0f, false);
            mStarted = true;
            return JobStep::running();
        }
        if (mTicks < 10) {
            ++mTicks;
            return JobStep::running();
        }
        if (++mTicks % 5 != 0) return JobStep::running();
        // Cells to close, in an order where each one has something to be placed against.
        BlockPos const f = mFeet;
        int      open = 0, blocked = 0;
        bool     dry = false;
        BlockPos where = f;
        for (auto const& cell : shelterCells({f.x, f.y, f.z})) {
            BlockPos c{cell.x, cell.y, cell.z};
            auto     k = classify(region.getBlock(c));
            if (k != path::CellKind::Air && k != path::CellKind::Passable) continue;
            ++open;
            int slot = scaffoldSlot(sp);
            if (slot < 0) { // counted to the end: the message says how many are open, not the first
                dry = true;
                continue;
            }
            // A cell that stays open after six tries takes no block (seen: a player stood in it, and
            // the job went on clicking for 79 s until another replaced it): the next gap.
            int& tries = mTries[{c.x, c.y, c.z}];
            if (tries >= 6) {
                ++blocked;
                where = c;
                mNoGo.insert({c.x, c.y, c.z});
                continue;
            }
            // Place against any solid neighbor of the cell (not the bot's own cells).
            if (placeAgainstNeighbor(sp, c, slot)) {
                ++tries;
                return JobStep::running(); // one block per step; checked on the next round
            }
            ++mUnsupported; // nothing to place against: try the next gap
        }
        mUnsupported = 0;
        if (dry)
            return JobStep::fail(fmt::format("out of blocks with {} gap{} left open at ({},{},{})", open, open == 1 ? "" : "s", f.x, f.y, f.z))
                .with("needs", std::to_string(open))
                .with("has", "0");
        // Nothing was clicked this round, so nothing changes any more: the gaps left are the cells
        // that take no block and the ones that had only those to be placed against. Somebody
        // stepped in after the start: once more somewhere else, then that is said.
        if (blocked > 0) {
            if (moveAway(sp)) return JobStep::running();
            return JobStep::fail(fmt::format(
                "{} gap{} left open at ({},{},{}): no block could be placed at ({},{},{}) (is somebody standing there?)", open, open == 1 ? "" : "s",
                f.x, f.y, f.z, where.x, where.y, where.z
            ));
        }
        // Done once closed, or once only unsupported gaps are left (reported, so the agent can fix
        // them). The bot simply stays inside afterwards.
        if (open == 0)
            return JobStep::done(fmt::format("sheltered at ({},{},{}){}", f.x, f.y, f.z, mMoves > 0 ? ", out of the way of somebody who stood beside it" : ""))
                .with("moves", std::to_string(mMoves));
        if (mTicks > 20 * 15)
            return JobStep::fail(fmt::format("{} gaps had nothing to place against at ({},{},{})", open, f.x, f.y, f.z));
        return JobStep::running();
    }

private:
    static constexpr int kMoves = 2; // how often the shelter is begun again somewhere else

    // Starts a walk to the nearest cell whose walls nobody stands in (core/Niche.h, shelterSpot),
    // when that is not the one the bot is in. False when there is none, or it has moved enough.
    bool moveAway(SimulatedPlayer& sp) {
        if (mMoves >= kMoves) return false;
        BlockWorld world(sp.getDimensionBlockSource(), sp);
        auto       taken = [&](path::Pos c) { return mNoGo.count({c.x, c.y, c.z}) > 0 || somebodyIn(sp, c); };
        path::Pos  feet{mFeet.x, mFeet.y, mFeet.z};
        // Only for a wall cell that takes no block: not for the ground the bot happens to stand on.
        bool       inTheWay = false;
        for (auto const& w : shelterCells(feet)) inTheWay = inTheWay || taken(w);
        if (!inTheWay) return false;
        auto       spot = shelterSpot(world, feet, taken);
        if (!spot || *spot == feet) return false;
        ++mMoves;
        mTries.clear();
        mMove = makePathGoto(BlockPos{spot->x, spot->y, spot->z}, 0.0f);
        return true;
    }

    BlockPos mFeet;
    int      mUnsupported{0};
    int      mMoves{0};
    std::unique_ptr<Job>                     mMove;  // the walk to another cell
    std::map<std::tuple<int, int, int>, int> mTries; // clicks on a cell that is still open
    std::set<std::tuple<int, int, int>>      mNoGo;  // cells that took no block
};

// Solid on all four sides at feet and head height, open above: a shaft (dug earlier, or a hole
// whose top was never closed) that only needs a cap.
bool inShaft(SimulatedPlayer& sp) {
    auto& region = sp.getDimensionBlockSource();
    auto  f      = feetBlock(sp);
    if (isSolid(region, {f.x, f.y + 2, f.z})) return false;
    for (int dy = 0; dy < 2; ++dy)
        for (auto [dx, dz] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}})
            if (!isSolid(region, {f.x + dx, f.y + dy, f.z + dz})) return false;
    return true;
}

// How many blocks under the feet stand free of the ground: 0 on ordinary ground, 1 on a crafting
// table or a single placed block, at most 2. A dig-in's cap goes in the cell the bot stood on, and
// needs a block beside that cell to be placed against: a bot that dug in from on top of its own
// crafting table went two blocks into the ground instead of three and could not close the hole
// (night run 15). The dig starts that much higher and still ends three blocks into the ground.
int perched(BlockSource& region, BlockPos const& feet) {
    int k = 0;
    for (; k < 2; ++k) {
        int  y    = feet.y - 1 - k;
        bool side = false;
        for (auto [dx, dz] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) side = side || isSolid(region, {feet.x + dx, y, feet.z + dz});
        if (side) break;
    }
    return k;
}

// Digs straight down three blocks, drops in and closes the top: the cap sits in the ground layer,
// so it always has solid sides to be placed against. What the agent did by hand to get through the
// end of a night (docs/VALIDATION.md).
class DigInJob final : public Job {
public:
    std::string describe() const override { return "dig in"; }
    JobTraits   traits() const override { return {.protective = true}; }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mInner) mInner->pause(sp);
        mInner.reset();
        // Whatever took the body may have moved the bot: start over where it stands then. Resuming
        // the old column walked the bot back to it, toward the monster it had just run from. In the
        // same place, starting over finds the hole as far as it got.
        mPhase      = Phase::Start;
        mWait       = 0;
        mCloseTries = 0;
        mSides.clear();
    }

    JobStep step(SimulatedPlayer& sp) override {
        auto& region = sp.getDimensionBlockSource();
        if (++mTicks > 20 * 40) return JobStep::fail("timed out");
        // Already closed in (the flee reflex may have dug in while this job was paused): never dig
        // further, that would break the cap.
        if (mPhase != Phase::Close && sp.isOnGround() && enclosed(sp)) {
            if (mPrevSlot >= 0) sp.setSelectedSlot(mPrevSlot);
            return JobStep::done("already enclosed");
        }
        switch (mPhase) {
        case Phase::Start: {
            if (sp.isInWater()) return JobStep::fail("cannot dig in while in water");
            if (!sp.isOnGround()) {
                if (++mWait > 40) return JobStep::fail("not standing on solid ground");
                return JobStep::running();
            }
            if (enclosed(sp)) return JobStep::done("already enclosed");
            if (monsterInside(sp, 1.0f)) return JobStep::fail("a monster is right next to the bot: it would be closed in too");
            std::string why;
            auto        t = digInTicks(sp, &why);
            if (!t) return JobStep::fail(why);
            if (scaffoldSlot(sp) < 0) {
                // The cap can come from the dig itself (grass gives dirt), but not from stone by hand.
                auto        f     = feetBlock(sp);
                bool        drops = false;
                std::string below;
                for (int i = 1; i <= 3; ++i) {
                    BlockPos q{f.x, f.y - i, f.z};
                    drops = drops || dropsScaffold(sp, region.getBlock(q));
                    below += (i > 1 ? ", " : "") + blockName(region, q);
                }
                if (!drops)
                    return JobStep::fail(fmt::format(
                        "no block in the hotbar to close the top, and digging here ({}) would not give one; try dirt or grass",
                        below
                    ));
            }
            if (*t > 20 * 15) return JobStep::fail(fmt::format("digging in here would take about {} s with the hotbar's tools", *t / 20));
            if (mPrevSlot < 0) mPrevSlot = sp.getSelectedItemSlot(); // digging switches to tools; switched back at the end
            if (inShaft(sp)) { // only the cap is missing: close it over the head
                auto f = feetBlock(sp);
                mTop   = {f.x, f.y + 3, f.z};
                mPhase = Phase::Close;
                mWait  = 0;
                return JobStep::running();
            }
            mTop  = feetBlock(sp);
            mFrom = mTop.y;
            // Stand in the middle of the column: a bot overlapping the next one would not drop in.
            sp.simulateMoveToLocation(Vec3{mTop.x + 0.5f, (float)mTop.y, mTop.z + 0.5f}, 1.0f, false);
            mTop.y -= perched(region, mTop); // the ground's top, when the bot stands on something on it
            mWait  = 8;
            mPhase = Phase::Dig;
            return JobStep::running();
        }
        case Phase::Dig: {
            if (mWait > 0) {
                --mWait;
                return JobStep::running();
            }
            if (mInner) { // the block being broken; it finishes before the next one starts
                auto r = mInner->step(sp);
                if (!r.finished()) return JobStep::running();
                mInner.reset();
                if (r.state == JobState::Failed) return JobStep::fail("digging: " + r.reason);
                return JobStep::running();
            }
            // A cauldron the bot stands in after a douse (feet 0.3 up in it) holds it up over the hole:
            // a bot dug three blocks under one four times and never dropped. It goes first, back to the pack.
            if (BlockPos feet{mTop.x, mFrom, mTop.z}; blockName(region, feet).find("cauldron") != std::string::npos) {
                mInner = makeMine(feet, false);
                return JobStep::running();
            }
            for (int y = mFrom - 1; y >= mTop.y - 3; --y) {
                BlockPos c{mTop.x, y, mTop.z};
                if (clearCell(region, c)) continue;
                mInner = makeMine(c, false);
                return JobStep::running();
            }
            mPhase = Phase::Drop;
            mWait  = 0;
            return JobStep::running();
        }
        case Phase::Drop: {
            auto f = feetBlock(sp);
            if (f.y <= mTop.y - 3 && sp.isOnGround()) {
                mPhase = Phase::Close;
                mWait  = 0;
                return JobStep::running();
            }
            // Off the column once it is dug: back over it. A dig-in given up with "did not drop" was seen 7
            // times in the hall and at a fortress, with monsters on the bot; why it stayed up was not seen.
            auto p = sp.getFeetPos();
            float off = std::hypot(p.x - (mTop.x + 0.5f), p.z - (mTop.z + 0.5f));
            if (off > 3.0f) return JobStep::fail("knocked away from the hole");
            if (off > 0.2f && mWait % 5 == 0) sp.simulateMoveToLocation(Vec3{mTop.x + 0.5f, p.y, mTop.z + 0.5f}, 1.0f, false);
            if (++mWait > 40) return JobStep::fail(fmt::format("did not drop into the hole ({:.1f} off its middle, feet at y {:.1f}, hole to {})", off, p.y, mTop.y - 3));
            return JobStep::running();
        }
        case Phase::Close: {
            BlockPos cap{mTop.x, mTop.y - 1, mTop.z};
            if (mInner) {
                auto r = mInner->step(sp);
                if (!r.finished()) return JobStep::running();
                mInner.reset();
                if (!mSides.empty() && isSolid(region, cap)) return JobStep::running(); // a side's block
                // Thrown up into the cap's cell while it was placed: again once the bot is down.
                if (!isSolid(region, cap) && !(inCapCell(sp, cap) && mCloseTries <= 2))
                    return JobStep::fail("could not close the top: " + (r.reason.empty() ? std::string("nothing placed") : r.reason));
            }
            if (isSolid(region, cap)) {
                // Dug beside another hole or a tunnel it is open to that side: a bot dug in eight times beside its
                // own last hole, each time taken for open and left again, and was shot in between until it died.
                if (!enclosed(sp)) {
                    for (int y : {mTop.y - 3, mTop.y - 2})
                        for (auto [dx, dz] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
                            BlockPos side{mTop.x + dx, y, mTop.z + dz};
                            if (isSolid(region, side) || std::find(mSides.begin(), mSides.end(), side) != mSides.end()) continue;
                            int slot = cheapScaffoldSlot(sp);
                            if (slot < 0) break;
                            mSides.push_back(side);
                            sp.setSelectedSlot(slot);
                            mInner = makePlace(side);
                            return JobStep::running();
                        }
                }
                if (mPrevSlot >= 0) sp.setSelectedSlot(mPrevSlot); // back to what it held (the sword)
                if (monsterInside(sp)) return JobStep::fail("closed the top, but a monster is in the hole with the bot");
                auto f = feetBlock(sp);
                logger().info("{} dug in at ({},{},{})", sp.getRealName(), f.x, f.y, f.z);
                return JobStep::done(fmt::format("dug in at ({},{},{})", f.x, f.y, f.z));
            }
            // A fireball throws the bot up in the hole, and no block goes where its head is: two bots at a
            // fortress gave the hole up at that, and died in it. It comes down within a second.
            if (inCapCell(sp, cap) && ++mUp < 30) return JobStep::running();
            mUp = 0;
            if (mCloseTries++ > 2) return JobStep::fail("could not close the top");
            int slot = cheapScaffoldSlot(sp);
            if (slot < 0) {
                // The dug blocks drop at the bot's feet and are picked up a moment later.
                if (++mWait < 30) return JobStep::running();
                return JobStep::fail("dug down but has no block in the hotbar to close the top");
            }
            sp.setSelectedSlot(slot);
            mInner = makePlace(cap);
            return JobStep::running();
        }
        }
        return JobStep::running();
    }

private:
    static bool inCapCell(SimulatedPlayer& sp, BlockPos const& cap) { return cellOverHead(sp.getFeetPos().y) > cap.y; }

    enum class Phase { Start, Dig, Drop, Close };
    Phase                mPhase{Phase::Start};
    int                  mUp{0}; // ticks the bot has been up in the cap's cell
    BlockPos             mTop;      // the cell on the ground's top: the hole is the three below it
    int                  mFrom{0};  // the feet's height when the dig started (above mTop when perched)
    int                  mWait{0};
    int                  mCloseTries{0};
    std::vector<BlockPos> mSides; // the cells beside the hole a block was tried in
    int                  mPrevSlot{-1};
    std::unique_ptr<Job> mInner;
};

// Gets the eyes out of the water. Moving straight up is the one thing seen to lift a simulated
// player in still water (jumping bobs and sinks); it goes on with the eyes out, so the head stays
// out while the reflex counts. In water that falls down a shaft nothing moves the bot (seen: 0.06
// blocks a second whatever it does), so when it does not rise it closes the water off with a block
// over its head instead, and the column under the block runs dry. With no block in the hotbar it
// breaks one out of the wall beside it first (seen without that: drowned with a pickaxe in its
// hand and stone all round).
class SurfaceJob final : public Job {
public:
    std::string describe() const override { return "surface"; }

    JobStep step(SimulatedPlayer& sp) override {
        auto& region = sp.getDimensionBlockSource();
        auto  f      = sp.getFeetPos();
        if (mDig || mSettling) return dig(sp, region);
        if (mUp) return breakUp(sp, region);
        if (!BotManager::instance().observation(sp).submerged || f.y > mBest + 0.25f) {
            mBest  = f.y;
            mStuck = 0;
        } else {
            ++mStuck;
        }
        // A block over the next column stops the head of a bot that stands off the middle of its
        // cell (seen: drowned a block under open air). It swims to the middle on its way up. Only a
        // block with room under it counts: next to a wall the body cannot be in that column.
        BlockPos over{(int)std::floor(f.x), cellOverHead(f.y), (int)std::floor(f.z)};
        auto     side = clearOfLedges(f.x, f.z, [&](int dx, int dz) {
            BlockPos c{over.x + dx, over.y, over.z + dz};
            return isSolid(region, c) && !isSolid(region, BlockPos{c.x, c.y - 1, c.z});
        });
        if (side.any() && mSideTicks < kSideTicks) {
            if (mSideTicks++ == 0)
                logger().info("{} moves clear of a block over the next column at y {:.1f}", sp.getRealName(), f.y);
            float len = std::hypot(side.dx, side.dz);
            sp.simulateWorldMove(Vec3{side.dx / len * 0.8f, 0.6f, side.dz / len * 0.8f}, 1.0f);
            mStuck = 0;
            return JobStep::running();
        }
        sp.simulateWorldMove(Vec3{0, 1, 0}, 1.0f);
        if (mStuck < kStuckTicks) return JobStep::running();

        if (!region.getBlock(over).getMaterial().mLiquid) {
            if (mPlaced && isSolid(region, over)) { // the block is in: wait for the water under it to run off
                if (!mSaid) logger().info("{} closed the water off over its head at ({},{},{})", sp.getRealName(), over.x, over.y, over.z);
                mSaid = true;
                if (mHeld >= 0) sp.setSelectedSlot(mHeld); // back to what the bot held
                mHeld = -1;
                return ++mDrain > 60 ? giveUp(sp, "closed the water off over its head, and is still under water") : JobStep::running();
            }
            if (side.any())
                return giveUp(sp, fmt::format("not rising at y {:.1f}: its head is under a block over the next column, and it did not get clear of it", f.y));
            // Something solid over its own column (seen: drowned under dirt, two blocks of water
            // around it under the ground, the reflex saying so for 34 s): through it, as a player
            // would go, and on up from there.
            if (isSolid(region, over) && mUpCount < kUpMax && BlockWorld(region, sp).cell({over.x, over.y, over.z}).breakTicks >= 0) {
                mUp      = over;
                mUpTicks = 0;
                ++mUpCount;
                if (mHeld < 0) mHeld = sp.getSelectedItemSlot();
                logger().info("{} is under {} at ({},{},{}) with no air: breaks it to get up", sp.getRealName(), blockName(region, over), over.x, over.y, over.z);
                return JobStep::running();
            }
            return giveUp(sp, fmt::format("not rising at y {:.1f}: {} is over the bot", f.y, blockName(region, over)));
        }
        int slot = scaffoldSlot(sp);
        if (slot < 0) {
            if (mNoWall)
                return giveUp(sp, fmt::format(
                    "not rising at y {:.1f}, and no block in the hotbar to close the water off with{}", f.y,
                    mDug.empty() ? ", nor one in the wall that it can break for one" : ": what it broke out of the wall did not reach the hotbar"
                ));
            // One out of the wall, then: first down to where the bot will stand while it breaks it.
            settle(f);
            if (mHeld < 0) mHeld = sp.getSelectedItemSlot();
            return JobStep::running();
        }
        if (mHeld < 0) mHeld = sp.getSelectedItemSlot();
        if (++mTries > 6 || !placeAgainstNeighbor(sp, over, slot))
            return giveUp(sp, fmt::format("not rising at y {:.1f}, and could not place a block over its head", f.y));
        mPlaced = true;
        return JobStep::running(); // checked on the next step
    }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mDig || mUp) sp.simulateStopDestroyingBlock();
        if (mHeld >= 0) sp.setSelectedSlot(mHeld); // back to what the bot held before it dug and placed
        mHeld = -1;
    }

private:
    // The wall cell to break for a block: beside the head or the feet, one that the tool at hand
    // makes drop something, not one already tried.
    std::optional<BlockPos> wallBlock(SimulatedPlayer& sp, BlockSource& region, Vec3 const& f) {
        BlockWorld            w(region, sp);
        BlockPos              feet{(int)std::floor(f.x), (int)std::floor(f.y), (int)std::floor(f.z)};
        std::vector<WallCell> cells;
        std::vector<BlockPos> at;
        static constexpr int  dirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (int level = 0; level <= 1; ++level)
            for (auto const& d : dirs) {
                BlockPos c{feet.x + d[0], feet.y + level, feet.z + d[1]};
                if (std::find(mDug.begin(), mDug.end(), c) != mDug.end()) continue;
                auto cell = w.cell({c.x, c.y, c.z});
                WallCell wc;
                wc.level = level;
                wc.ticks = cell.breakTicks;
                wc.drops = cell.kind == path::CellKind::Solid && cell.breakTicks >= 0 && !cell.falls
                        && harvestSlot(sp, region.getBlock(c)) >= 0 && !interactive(blockName(region, c));
                // What is behind and around it, apart from the bot's own column.
                for (auto const& o : {BlockPos{1, 0, 0}, BlockPos{-1, 0, 0}, BlockPos{0, 1, 0}, BlockPos{0, -1, 0}, BlockPos{0, 0, 1}, BlockPos{0, 0, -1}}) {
                    BlockPos n{c.x + o.x, c.y + o.y, c.z + o.z};
                    if (n.x == feet.x && n.z == feet.z) continue;
                    if (w.cell({n.x, n.y, n.z}).kind == path::CellKind::Danger) wc.danger = true;
                }
                cells.push_back(wc);
                at.push_back(c);
            }
        int i = wallCellToBreak(cells);
        return i < 0 ? std::nullopt : std::optional<BlockPos>(at[i]);
    }

    void settle(Vec3 const& f) {
        mSettling    = true;
        mSettleTicks = mStill = 0;
        mLow         = f.y;
    }

    // Gets a block out of the wall: down to the floor, then the wall cell chosen from there, broken,
    // and what it drops waited for. Not given up halfway: the job is made anew after a failure,
    // and would start on the same block again.
    JobStep dig(SimulatedPlayer& sp, BlockSource& region) {
        // Down, and kept down: off the ground a block takes five times as long to break, and the
        // try at swimming up has lifted the bot off the floor. Falling water lets a body down.
        sp.simulateWorldMove(Vec3{0, -1, 0}, 1.0f);
        auto f = sp.getFeetPos();
        if (mSettling) {
            if (f.y < mLow - 0.02f) {
                mLow   = f.y;
                mStill = 0;
            } else {
                ++mStill;
            }
            // On the floor, or as low as the water lets it: the cell is chosen from where it stays.
            if (!sp.isOnGround() && mStill < 10 && ++mSettleTicks < 60) return JobStep::running();
            mSettling = false;
            auto wall = wallBlock(sp, region, f);
            if (!wall) {
                mNoWall = true;
                mStuck  = kStuckTicks;
                return JobStep::running();
            }
            mDig      = *wall;
            mDigTicks = mDropTicks = 0;
            logger().info(
                "{} has no block to close the water off with: breaks {} at ({},{},{}) for one (feet at y {:.1f}, on the ground: {})",
                sp.getRealName(), blockName(region, *wall), wall->x, wall->y, wall->z, f.y, sp.isOnGround()
            );
            return JobStep::running();
        }
        auto const& b = region.getBlock(*mDig);
        // Same rules as a player: not a block out of reach. It was chosen beside the bot, so this is
        // a bot that moved since (sank further, was pushed): choose again from where it is now.
        if (!withinReach(sp, center(*mDig))) {
            sp.simulateStopDestroyingBlock();
            mDig.reset();
            settle(f);
            return JobStep::running();
        }
        if (b.isAir() || b.getMaterial().mLiquid) {
            if (scaffoldSlot(sp) >= 0) {
                logger().info(
                    "{} has a block from the wall: {} ticks to break it (feet at y {:.1f}, on the ground: {}), {} more to pick it up",
                    sp.getRealName(), mDigTicks, f.y, sp.isOnGround(), mDropTicks
                );
                mDug.push_back(*mDig);
                mDig.reset();
                mStuck = kStuckTicks; // straight on to placing it
                return JobStep::running();
            }
            if (++mDropTicks > 40) {
                logger().info("{} broke the wall at ({},{},{}), and nothing it dropped reached the hotbar", sp.getRealName(), mDig->x, mDig->y, mDig->z);
                mDug.push_back(*mDig);
                mDig.reset();
                mStuck = kStuckTicks; // the next one, or give up
            }
            return JobStep::running();
        }
        if (++mDigTicks > 20 * 15) {
            sp.simulateStopDestroyingBlock();
            mDug.push_back(*mDig);
            mDig.reset();
            mStuck = kStuckTicks;
            return JobStep::running();
        }
        if (!sp.isSimulatingDestroyingBlock()) {
            int slot = harvestSlot(sp, b);
            if (slot >= 0) sp.setSelectedSlot(slot);
            sp.simulateLookAt(center(*mDig), sim::LookDuration::Instant);
            sp.simulateDestroyBlock(*mDig, faceToward(*mDig, sp.getEyePos()));
        }
        return JobStep::running();
    }

    // Breaks the block over the bot's head, standing on the floor when there is one right under it
    // (off the ground a block takes five times as long), and goes on rising when it is gone.
    JobStep breakUp(SimulatedPlayer& sp, BlockSource& region) {
        auto f = sp.getFeetPos();
        bool floor = isSolid(region, BlockPos{(int)std::floor(f.x), (int)std::floor(f.y - 0.6f), (int)std::floor(f.z)});
        sp.simulateWorldMove(Vec3{0, floor ? -1.0f : 1.0f, 0}, 1.0f);
        auto const& b = region.getBlock(*mUp);
        if (b.isAir() || b.getMaterial().mLiquid) {
            logger().info("{} broke the block over its head in {} ticks", sp.getRealName(), mUpTicks);
            mUp.reset();
            mStuck = 0;
            mBest  = f.y;
            if (mHeld >= 0) sp.setSelectedSlot(mHeld);
            mHeld = -1;
            return JobStep::running();
        }
        if (!withinReach(sp, center(*mUp)) || ++mUpTicks > 20 * 25) {
            sp.simulateStopDestroyingBlock();
            return giveUp(sp, fmt::format("not rising at y {:.1f}: could not break {} over the bot", f.y, blockName(region, *mUp)));
        }
        if (!sp.isSimulatingDestroyingBlock()) {
            sp.setSelectedSlot(bestToolSlot(sp, b));
            sp.simulateLookAt(center(*mUp), sim::LookDuration::Instant);
            sp.simulateDestroyBlock(*mUp, faceToward(*mUp, sp.getEyePos()));
        }
        return JobStep::running();
    }

    JobStep giveUp(SimulatedPlayer& sp, std::string why) {
        sp.simulateStopMoving();
        return JobStep::fail(std::move(why));
    }

    static constexpr int kStuckTicks = 20; // in still water it gains a quarter block in 4 ticks
    static constexpr int kUpMax      = 8;  // blocks over its head it breaks on one way up
    static constexpr int kSideTicks  = 40; // the way to the middle of a cell is under half a block

    std::optional<BlockPos> mUp;   // the block over its head being broken to get up
    int                     mUpTicks{0}, mUpCount{0};
    std::optional<BlockPos> mDig;  // the wall block being broken for a block to place
    std::vector<BlockPos>   mDug;  // wall blocks already broken or given up
    int                     mDigTicks{0}, mDropTicks{0};
    bool                    mSettling{false}; // going down to the floor before a wall block is chosen
    int                     mSettleTicks{0}, mStill{0};
    float                   mLow{0};
    bool                    mNoWall{false}; // nothing in the wall to break for a block
    int                     mHeld{-1};      // the slot the bot held before it dug or placed
    float mBest{-1e9f};
    int   mStuck{0};
    int   mSideTicks{0};
    int   mTries{0};
    int   mDrain{0};
    bool  mPlaced{false};
    bool  mSaid{false};
};

} // namespace

std::optional<int> digInTicks(SimulatedPlayer& sp, std::string* why) {
    auto&      region = sp.getDimensionBlockSource();
    BlockWorld w(region, sp);
    auto       f     = feetBlock(sp);
    auto       say   = [&](std::string s) {
        if (why) *why = std::move(s);
        return std::nullopt;
    };
    if (inShaft(sp)) return 0;
    float total = 0;
    int   from  = f.y;
    f.y -= perched(region, f);
    for (int y = from - 1; y >= f.y - 3; --y) {
        path::Pos c{f.x, y, f.z};
        auto      cell = w.cell(c);
        if (cell.kind == path::CellKind::Air || cell.kind == path::CellKind::Passable) continue;
        if (!path::canBreak(cell)) return say(fmt::format("cannot break {} at ({},{},{})", blockName(region, {c.x, c.y, c.z}), c.x, c.y, c.z));
        if (!path::safeToBreak(w, c, y < from - 1))
            return say(fmt::format("water, lava, falling blocks or unloaded chunks next to ({},{},{})", c.x, c.y, c.z));
        total += cell.breakTicks;
    }
    if (!path::canStandOn(w.cell({f.x, f.y - 4, f.z})))
        return say(fmt::format("no floor at ({},{},{}): a cave or drop below", f.x, f.y - 4, f.z));
    return (int)std::ceil(total);
}

std::unique_ptr<Job> makeDigIn() { return std::make_unique<DigInJob>(); }
std::unique_ptr<Job> makeSurface() { return std::make_unique<SurfaceJob>(); }
std::unique_ptr<Job> makeSleep() { return std::make_unique<SleepJob>(); }
std::unique_ptr<Job> makeShelter() { return std::make_unique<ShelterJob>(); }

} // namespace karakuri
