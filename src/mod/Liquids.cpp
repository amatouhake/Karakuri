// Buckets: filling one from a source block, and obsidian made by pouring water over a lava source
// (docs/DESIGN.md 8.3, task E). A bucket used on a block's top face fills from, or empties into,
// the cell itself (docs/SPIKE-1.md).

#include "mod/Jobs.h"

#include "mod/Game.h"
#include "mod/Mod.h"
#include "mod/World.h"

#include "mc/server/SimulatedPlayer.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/ShapeType.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/level/block/VanillaStates.h"

#include <cmath>

namespace karakuri {

namespace {

Vec3 middle(BlockPos const& p) { return {p.x + 0.5f, p.y + 0.5f, p.z + 0.5f}; }
BlockPos up(BlockPos const& p) { return {p.x, p.y + 1, p.z}; }

bool isFire(BlockSource& region, BlockPos const& p) {
    auto n = blockName(region, p);
    return n == "minecraft:fire" || n == "minecraft:soul_fire";
}

// A fire block is put out by hitting it, as a player does: the hit lands on the top of the block
// under it (starting to break the fire itself did nothing).
bool hitFire(SimulatedPlayer& sp, BlockPos const& fire) {
    return sp.getLevel().extinguishFire(sp.getDimensionBlockSource(), BlockPos{fire.x, fire.y - 1, fire.z}, 1, &sp);
}

// The nearest fire block in the cells around the feet, one step up or down.
std::optional<BlockPos> fireBeside(SimulatedPlayer& sp) {
    auto& region = sp.getDimensionBlockSource();
    auto  feet   = feetCell(sp);
    for (int dy : {0, -1, 1})
        for (int dx = -1; dx <= 1; ++dx)
            for (int dz = -1; dz <= 1; ++dz)
                if (BlockPos p{feet.x + dx, feet.y + dy, feet.z + dz}; isFire(region, p)) return p;
    return std::nullopt;
}

// A liquid block that is a source (a bucket takes only those).
bool isSource(BlockSource& region, BlockPos const& p, std::string_view liquid) {
    auto const& b    = region.getBlock(p);
    auto        name = blockName(region, p);
    if (name != fmt::format("minecraft:{}", liquid) && name != fmt::format("minecraft:flowing_{}", liquid)) return false;
    return b.getState<int>(VanillaStates::LiquidDepth()).value_or(1) == 0;
}

// The nearest source of `liquid` in sight whose top is open to the air, or nothing. `airOver`: the
// cell over it must be air (to pour into), not only free of the same liquid.
std::optional<BlockPos> nearestSource(SimulatedPlayer& sp, std::string_view liquid, bool airOver) {
    auto& region = sp.getDimensionBlockSource();
    auto  hits   = findBlocks(sp, BlockPattern(fmt::format("{0},flowing_{0}", liquid)), 48, 256);
    for (auto const& h : hits) {
        if (!isSource(region, h.pos, liquid)) continue;
        auto over = blockName(region, up(h.pos));
        if (airOver ? !isAir(region, up(h.pos)) : over.find(liquid) != std::string::npos) continue;
        return h.pos;
    }
    return std::nullopt;
}

// Walks within reach of `target` when needed: a step to hand back while walking, or nothing.
std::optional<JobStep> reach(SimulatedPlayer& sp, std::unique_ptr<Job>& walk, int& tries, BlockPos const& target, char const* what) {
    if (walk) {
        auto r = walk->step(sp);
        if (!r.finished()) return JobStep::running();
        walk.reset();
        if (r.state == JobState::Failed) return JobStep::fail(fmt::format("could not reach the {}: {}", what, r.reason));
    }
    if (withinReach(sp, middle(target))) return std::nullopt;
    if (tries++ > 2) return JobStep::fail(fmt::format("the {} stayed out of reach", what));
    walk = makeApproach(target, kReach - 1.0f);
    return JobStep::running();
}

void useOn(SimulatedPlayer& sp, int slot, BlockPos const& cell) {
    sp.setSelectedSlot(slot);
    sp.simulateLookAt(Vec3{cell.x + 0.5f, cell.y + 1.0f, cell.z + 0.5f}, sim::LookDuration::Instant);
    sp.simulateUseItemInSlotOnBlock(slot, cell, ScriptModuleMinecraft::ScriptFacing::Up, {0.5f, 1.0f, 0.5f});
}

class FillJob final : public Job {
public:
    explicit FillJob(std::string liquid) : mLiquid(std::move(liquid)) {}

    std::string describe() const override { return fmt::format("fill a bucket with {}", mLiquid); }
    void        pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mWalk) mWalk->pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        if (++mTicks > 20 * 120) return JobStep::fail("timed out");
        auto filled = fmt::format("minecraft:{}_bucket", mLiquid);
        if (mClicked) {
            bool full = inventoryCounts(sp)[filled] > mHad;
            // Item use has a cooldown of 10 ticks: a click right after the last fill does nothing, and
            // three such tries in a row failed the fill with water at hand.
            if (!full && mTicks - mClickAt < 10) return JobStep::running();
            mClicked = false;
            if (full) {
                auto r = JobStep::done(fmt::format("filled a bucket with {} at ({},{},{})", mLiquid, mPos->x, mPos->y, mPos->z));
                r.facts.emplace_back("source", fmt::format("{},{},{}", mPos->x, mPos->y, mPos->z));
                return r;
            }
            if (++mTries >= 3) return JobStep::fail(fmt::format("the bucket stayed empty at ({},{},{})", mPos->x, mPos->y, mPos->z));
            mPos.reset();
        }
        if (!mPos) {
            mPos = nearestSource(sp, mLiquid, false);
            if (!mPos) return JobStep::fail(fmt::format("no {} source in sight", mLiquid));
        }
        if (auto w = reach(sp, mWalk, mApproached, *mPos, "source")) return *w;
        int slot = bringToHotbar(sp, "minecraft:bucket");
        if (slot < 0) return JobStep::fail("no empty bucket");
        mHad = inventoryCounts(sp)[filled];
        useOn(sp, slot, *mPos);
        mClicked = true;
        mClickAt = mTicks;
        return JobStep::running();
    }

private:
    std::string             mLiquid;
    std::optional<BlockPos> mPos;
    std::unique_ptr<Job>    mWalk;
    int                     mTicks{0}, mTries{0}, mApproached{0}, mHad{0}, mClickAt{0};
    bool                    mClicked{false};
};

// Pours the bucket's water into the cell over a lava source, waits for the source to set into
// obsidian, and takes the water back: the bucket is kept for the next one.
class CastJob final : public Job {
public:
    std::string describe() const override { return "cast obsidian"; }
    void        pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mWalk) mWalk->pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        if (++mTicks > 20 * 120) return JobStep::fail("timed out");
        auto& region = sp.getDimensionBlockSource();
        if (!mLava) {
            mLava = nearestSource(sp, "lava", true);
            if (!mLava) return JobStep::fail("no lava source with air over it in sight");
        }
        auto over = up(*mLava);
        switch (mPhase) {
        case Phase::Approach: {
            if (auto w = reach(sp, mWalk, mApproached, over, "lava")) return *w;
            int slot = bringToHotbar(sp, "minecraft:water_bucket");
            if (slot < 0) return JobStep::fail("no water bucket");
            useOn(sp, slot, over);
            mPhase = Phase::Setting;
            mWait  = 0;
            return JobStep::running();
        }
        case Phase::Setting: {
            bool set = blockName(region, *mLava) == "minecraft:obsidian";
            if (!set && ++mWait < 40) return JobStep::running();
            mSet   = set;
            mPhase = Phase::TakeBack;
            mWait  = 0;
            return JobStep::running();
        }
        case Phase::TakeBack: {
            bool water = blockName(region, over).find("water") != std::string::npos;
            if (!water || mWait > 3) {
                int obsidian = 0;
                for (int dx = -3; dx <= 3; ++dx)
                    for (int dz = -3; dz <= 3; ++dz)
                        if (blockName(region, {mLava->x + dx, mLava->y, mLava->z + dz}) == "minecraft:obsidian") ++obsidian;
                auto at = fmt::format("({},{},{})", mLava->x, mLava->y, mLava->z);
                if (!mSet) return JobStep::fail(fmt::format("the lava at {} did not set{}", at, water ? "; the water is still there" : ""));
                auto r = JobStep::done(fmt::format("obsidian at {}, {} around it{}", at, obsidian, water ? "; the water is still there" : ""));
                r.facts.emplace_back("obsidian", fmt::format("{},{},{}", mLava->x, mLava->y, mLava->z));
                return r;
            }
            int slot = bringToHotbar(sp, "minecraft:bucket");
            if (slot < 0) {
                mWait = 99;
                return JobStep::running();
            }
            ++mWait;
            useOn(sp, slot, over);
            return JobStep::running();
        }
        }
        return JobStep::fail("unreachable");
    }

private:
    enum class Phase { Approach, Setting, TakeBack };
    Phase                   mPhase{Phase::Approach};
    std::optional<BlockPos> mLava;
    std::unique_ptr<Job>    mWalk;
    int                     mTicks{0}, mWait{0}, mApproached{0};
    bool                    mSet{false};
};

// The douse reflex: the water bucket emptied into the cell at the bot's feet puts the fire out, and
// the water is taken back so the bucket is there for the next time (and for obsidian).
class DouseJob final : public Job {
public:
    std::string describe() const override { return "put the fire out"; }
    // At the cauldron's rim and while packing it up too: the moment the fire goes out the arbiter
    // lets go of the douse, and the kit would be left behind.
    bool        committed() const override { return mPotion != nullptr || mLavaTo.has_value() || mWalls >= 0 || (mPoured && !mDone) || mDig || (mCauldron.has_value() && (mStage < 2 || (mStage == 2 && mAtRim) || mStage == 3)); }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mWalk) mWalk->pause(sp);
        if (mDig) mDig->pause(sp);
        if (mOver) mOver->pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        ++mTicks;
        // A potion of fire resistance first, when one is carried: it works in lava and the Nether alike.
        if (mPotion) {
            auto r = mPotion->step(sp);
            if (!r.finished()) return JobStep::running();
            mPotion.reset();
            if (r.state == JobState::Done) return JobStep::done("took a potion of fire resistance");
            mNoPotion = true;
        }
        auto& region = sp.getDimensionBlockSource();
        bool  lava   = blockName(region, feetCell(sp)).find("lava") != std::string::npos || touchesLava(sp);
        // In lava only a splash one, thrown at once: a drink takes 32 ticks standing there.
        bool splash = false;
        if (!mNoPotion && !mCauldron && !mDig && !mPoured && !mWalk && !mLavaTo && !fireResistant(sp) && fireResistanceSlot(sp, &splash) >= 0 && (splash || !lava)) {
            mPotion = makeFireResistance();
            return JobStep::running();
        }
        // In the Nether water boils away, but not in a cauldron: one carried is set down beside the
        // bot, filled and stepped into (seen: a bot set alight stopped burning as it stepped into a
        // water cauldron there). Out of a fire block first: it lights the bot again each moment.
        bool nether = (int)sp.getDimensionId() == 1;
        // Lava first, whatever the cauldron was at: a bot dropped into lava a block under the ground
        // went for its cauldron (set off before it was all in) and was at 4 health when that gave up.
        if (lava && !mLavaTo && (mCauldron || mDig)) {
            if (mWalk) mWalk->cancel(sp);
            if (mDig) mDig->cancel(sp);
            if (mOver) mOver->cancel(sp);
            mWalk.reset();
            mDig.reset();
            mOver.reset();
            mCauldron.reset();
            mStage = 0;
        }
        // Not on the way out of lava: at the top of a hop over it the bot turned to a cauldron on the shore, and
        // sank on its path there (three of ten).
        if (mCauldron || mDig || (nether && !lava && !mLavaTo && mWalls < 0 && !mWalk && !touchesFire(sp) && (waterCauldronNear(sp, kCauldronWalk) || (hasItem(sp, "minecraft:water_bucket") && (hasItem(sp, "minecraft:cauldron") || fillableCauldronNear(sp, kCauldronWalk))))))
            return stepCauldron(sp);
        // No water to pour (none, the Nether, or lava at the feet): out of the fire the bot stands in.
        if (mWalk || mLavaTo || (!mPoured && (lava || nether || !hasItem(sp, "minecraft:water_bucket")))) return stepOut(sp);
        if (!mPoured) {
            if (mTicks > 20) return JobStep::fail("the water did not pour");
            int slot = bringToHotbar(sp, "minecraft:water_bucket");
            if (slot < 0) return JobStep::fail("no water bucket");
            auto f = sp.getFeetPos();
            mCell  = BlockPos{(int)std::floor(f.x), (int)std::floor(f.y + 0.1f), (int)std::floor(f.z)};
            useOn(sp, slot, mCell);
            mPoured = true;
            mAt     = mTicks;
            return JobStep::running();
        }
        bool water = blockName(region, mCell).find("water") != std::string::npos;
        if (!water && hasItem(sp, "minecraft:water_bucket") && mTicks - mAt >= 3) {
            mPoured = false; // it did not take: again, from where the bot is now
            return JobStep::running();
        }
        if (sp.isOnFire() && mTicks - mAt < 20) return JobStep::running();
        mDone = true;
        if (water && mTakes < 3) {
            int slot = bringToHotbar(sp, "minecraft:bucket");
            if (slot >= 0) {
                ++mTakes;
                useOn(sp, slot, mCell);
                return JobStep::running();
            }
        }
        if (sp.isOnFire()) return JobStep::fail("still burning after the water");
        return JobStep::done(water ? "put the fire out; the water is left where it was poured" : "put the fire out");
    }

private:
    JobStep stepCauldron(SimulatedPlayer& sp) {
        auto& region = sp.getDimensionBlockSource();
        // A fire block the bot stands in is hit out at any stage, as when there is no cauldron: it
        // would light the bot again on its way in.
        if (mPunches < 6)
            if (auto fire = fireTouching(sp)) {
                bool put = hitFire(sp, *fire);
                logger().info("{} hit the fire at ({},{},{}) on the way to a cauldron: {}", sp.getRealName(), fire->x, fire->y, fire->z, put ? "put out" : "still burning");
                ++mPunches;
                --mTicks; // not counted against the stage's time
                return JobStep::running();
            }
        if (!mCauldron) {
            // One with water left in it near: back into it (a burning body takes some of its water
            // each time, and a bucket takes it back only from a full one, so it is left where it is).
            if (auto near = waterCauldronNear(sp, kCauldronWalk)) {
                mCauldron = *near;
                mStage    = 2;
                mTicks    = 0;
                mAt       = 0;
                return JobStep::running();
            }
            // No cauldron carried, but the one used last time near and another water bucket: filled
            // again (a bucket takes the water back only from a full one, so each burn costs a bucket).
            if (!hasItem(sp, "minecraft:cauldron") && hasItem(sp, "minecraft:water_bucket"))
                if (auto near = fillableCauldronNear(sp, kCauldronWalk)) {
                    mCauldron = *near;
                    mStage    = 1;
                    mTicks    = 0;
                    logger().info("{} fills the cauldron at ({},{},{}) again", sp.getRealName(), near->x, near->y, near->z);
                    return JobStep::running();
                }
            // A dig for room finishes before the cells are looked at again: the cell came open the tick its
            // last block broke, the cauldron went there, and the dig left in hand was later run in place of
            // taking the cauldron back up.
            if (mDig) {
                auto r = mDig->step(sp);
                if (!r.finished()) return JobStep::running();
                mDig.reset();
                if (r.state == JobState::Failed) mRoom.clear();
                else mRoom.pop_back();
                return JobStep::running();
            }
            // A cell beside the bot with ground under it and room over it, not fire, clear of the
            // body: a block is not set down where it would overlap the bot (seen: its edge 0.3 into
            // the next cell, and the cauldron refused there).
            BlockWorld w(region, sp);
            auto       feet = feetCell(sp);
            auto       f    = sp.getFeetPos();
            // A cell on fire too: the fire is hit out before the cauldron goes there. Fireballs light the
            // ground round a bot, and with only air counted a douse found no cell, ended "it burns out" at
            // once each tick, and a bot carrying two cauldrons burned from 16 to 5.
            auto open = [&](path::Cell c, path::Pos p) {
                return c.kind == path::CellKind::Air || (c.kind == path::CellKind::Danger && isFire(region, BlockPos{p.x, p.y, p.z}));
            };
            float      best     = 1e9f;
            bool       headRoom = w.cell({feet.x, feet.y + 2, feet.z}).kind == path::CellKind::Air;
            for (int dx = -1; dx <= 1; ++dx)
                for (int dz = -1; dz <= 1; ++dz) {
                    path::Pos c{feet.x + dx, feet.y, feet.z + dz};
                    bool overlaps = f.x + 0.4f > c.x && f.x - 0.4f < c.x + 1 && f.z + 0.4f > c.z && f.z - 0.4f < c.z + 1;
                    path::Pos up{c.x, c.y + 1, c.z}, up2{c.x, c.y + 2, c.z};
                    // Room for the jump over the rim too, as below: in a tunnel two high the cauldron was
                    // filled and the roof kept the bot out of it.
                    if (overlaps || !headRoom || !open(w.cell(c), c) || !open(w.cell(up), up) || w.cell(up2).kind != path::CellKind::Air ||
                        !path::canStandOn(w.cell({c.x, c.y - 1, c.z})))
                        continue;
                    float d = std::hypot(c.x + 0.5f - f.x, c.z + 0.5f - f.z);
                    if (d < best) {
                        best      = d;
                        mCauldron = BlockPos{c.x, c.y, c.z};
                    }
                }
            // In a tunnel or the hole of a dig-in no cell beside it is open, and the douse ended at once
            // with the bot burning on: the two blocks of a cell beside it are broken first.
            if (!mCauldron && !mRoomTried) {
                mRoomTried = true;
                for (auto [dx, dz] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
                    path::Pos c{feet.x + dx, feet.y, feet.z + dz};
                    bool overlaps = f.x + 0.4f > c.x && f.x - 0.4f < c.x + 1 && f.z + 0.4f > c.z && f.z - 0.4f < c.z + 1;
                    auto room     = [&](path::Pos p) { auto k = w.cell(p).kind; return k == path::CellKind::Air || (k == path::CellKind::Solid && path::canBreak(w.cell(p)) && path::safeToBreak(w, p) && w.cell(p).breakTicks <= 20); };
                    // Over the rim takes a jump: two cells over the cauldron and one more over the bot (seen:
                    // in a 1x1 shaft with one cell dug beside it the cauldron was filled and never got into).
                    path::Pos over{feet.x, feet.y + 2, feet.z};
                    if (overlaps || !path::canStandOn(w.cell({c.x, c.y - 1, c.z})) || !room(c) || !room({c.x, c.y + 1, c.z}) || !room({c.x, c.y + 2, c.z}) || !room(over)) continue;
                    for (auto p : {c, path::Pos{c.x, c.y + 1, c.z}, path::Pos{c.x, c.y + 2, c.z}, over}) // broken from the top
                        if (w.cell(p).kind != path::CellKind::Air) mRoom.push_back(BlockPos{p.x, p.y, p.z});
                    break;
                }
            }
            if (!mCauldron && (mDig || !mRoom.empty())) {
                if (!mDig) mDig = makeMine(mRoom.back(), false);
                auto r = mDig->step(sp);
                if (!r.finished()) return JobStep::running();
                mDig.reset();
                if (r.state == JobState::Failed) mRoom.clear();
                else mRoom.pop_back();
                return JobStep::running();
            }
            if (!mCauldron) return stepOut(sp);
            mStage = 0;
            mTicks = 0;
        }
        auto cell = *mCauldron;
        bool there = blockName(region, cell) == "minecraft:cauldron";
        if (mStage == 0) { // set it down
            if (there) {
                mStage = 1;
                return JobStep::running();
            }
            if (mTicks > 10) return JobStep::fail(fmt::format("the cauldron was not set down at ({},{},{}): {} there", cell.x, cell.y, cell.z, blockName(region, cell)));
            if (isFire(region, cell)) { // the fire in its cell out first
                hitFire(sp, cell);
                return JobStep::running();
            }
            int slot = bringToHotbar(sp, "minecraft:cauldron");
            if (slot < 0) return JobStep::fail("no cauldron");
            useOn(sp, slot, BlockPos{cell.x, cell.y - 1, cell.z});
            return JobStep::running();
        }
        if (mStage == 1) { // fill it
            // On once there is water in it: with more buckets carried, one is enough.
            if (!hasItem(sp, "minecraft:water_bucket") || region.getBlock(cell).getState<int>(VanillaStates::FillLevel()).value_or(0) > 0) {
                mStage = 2;
                mAt    = mTicks;
                return JobStep::running();
            }
            // One set down earlier may be out of reach: walked to first.
            Vec3 c{cell.x + 0.5f, (float)cell.y + 0.5f, cell.z + 0.5f};
            if (sp.getEyePos().distanceTo(c) > 4.0f) {
                if (!mWalk) mWalk = makeApproach(cell, 2.0f);
                auto r = mWalk->step(sp);
                mTicks = 0;
                if (!r.finished()) return JobStep::running();
                mWalk.reset();
                if (r.state == JobState::Failed) return JobStep::fail("could not reach the cauldron: " + r.reason);
            }
            if (mTicks > 20) return JobStep::fail("the cauldron did not take the water");
            int slot = bringToHotbar(sp, "minecraft:water_bucket");
            if (slot < 0) return JobStep::fail("no water bucket");
            useOn(sp, slot, cell);
            return JobStep::running();
        }
        if (mStage == 2) { // into it: over its rim with a jump, to its middle
            Vec3 mid{cell.x + 0.5f, (float)cell.y, cell.z + 0.5f};
            auto f = sp.getFeetPos();
            mAtRim = std::hypot(f.x - mid.x, f.z - mid.z) < 1.3f;
            if (!sp.isOnFire() || mTicks - mAt > 100) {
                if (mOver) mOver->cancel(sp);
                mOver.reset();
                sp.simulateStopMoving();
                if (sp.isOnFire()) return JobStep::fail(fmt::format("still burning beside the cauldron, at {:.2f} {:.2f} {:.2f} from its middle", f.x - mid.x, f.y - mid.y, f.z - mid.z));
                // Its water lasts (one bot put itself out six times in one) but cannot be taken back
                // once a body has been in it, and a fight takes the bot past where it goes back to one:
                // with another water bucket carried, the cauldron is packed up to set down where the
                // next fire is. Not with monsters about: the next fire comes soon and here (a bot packed
                // it up three times in 10 s among blazes, spent its three buckets and burned to death).
                if (!hasItem(sp, "minecraft:cauldron") && (hasItem(sp, "minecraft:water_bucket") || hasItem(sp, "minecraft:bucket")) &&
                    !nearestMonster(sp, 16.0f)) {
                    mStage = 3;
                    mTicks = 0;
                    return JobStep::running();
                }
                return JobStep::done("put the fire out in a cauldron of water");
            }
            // A way to one a few blocks off; the last steps and the jump over its rim straight.
            if (std::hypot(f.x - mid.x, f.z - mid.z) > 2.0f) {
                if (!mWalk) mWalk = makeApproach(cell, 2.0f); // from the eyes: at 1.5 the cell beside it did not do, and the path dug down
                auto r = mWalk->step(sp);
                if (!r.finished()) return JobStep::running();
                mWalk.reset();
                if (r.state == JobState::Failed) return JobStep::fail("could not reach the cauldron: " + r.reason);
            }
            // From a block lower no jump clears the rim, and a block in between stops the straight way: a planned one
            // to the cell over it (a bot burned from 15 to 10 jumping at one, three times in a run).
            if (!mOver && mOvers < 2 && f.y < cell.y + 0.9f && std::hypot(f.x - mid.x, f.z - mid.z) <= 2.0f) {
                float off = std::hypot(f.x - mid.x, f.z - mid.z);
                if (off < mNearest - 0.1f || mDig) {
                    mNearest = off;
                    mNoNearer = 0;
                } else if (++mNoNearer > 20 || (sp.isOnGround() && f.y < cell.y - 0.3f)) {
                    ++mOvers;
                    mNearest  = 1e9f;
                    mNoNearer = 0;
                    mHead.clear();
                    mOver = makePathGoto(BlockPos{cell.x, cell.y + 1, cell.z}, 0.0f, true);
                    logger().info("{} cannot jump into the cauldron at ({},{},{}) from ({:.1f},{:.1f},{:.1f}): a way over it", sp.getRealName(), cell.x, cell.y,
                                  cell.z, f.x, f.y, f.z);
                }
            }
            if (mOver) {
                auto r = mOver->step(sp);
                if (!r.finished()) return JobStep::running();
                mOver.reset();
                if (r.state == JobState::Failed) logger().info("{} found no way over the cauldron: {}", sp.getRealName(), r.reason);
            }
            // Over the rim takes a jump, three high over the bot's cell and the cauldron's: in a passage two
            // high the bot jumped against the roof until the fire had burned out (40 of 40).
            if (!mHeadTried && f.y < cell.y + 0.9f) {
                mHeadTried = true;
                BlockWorld w(region, sp);
                // It jumps where its body meets the cauldron's side.
                float d = std::max(0.01f, std::hypot(f.x - mid.x, f.z - mid.z));
                int   x = (int)std::floor(mid.x + (f.x - mid.x) / d * 0.8f), z = (int)std::floor(mid.z + (f.z - mid.z) / d * 0.8f);
                for (auto p : {path::Pos{cell.x, cell.y + 2, cell.z}, path::Pos{x, cell.y + 2, z}})
                    if (auto c = w.cell(p); c.kind == path::CellKind::Solid && path::canBreak(c) && c.breakTicks <= 20) mHead.push_back(BlockPos{p.x, p.y, p.z});
            }
            if (!mHead.empty()) {
                if (!mDig) mDig = makeMine(mHead.back(), false);
                auto r = mDig->step(sp);
                if (!r.finished()) return JobStep::running();
                mDig.reset();
                mHead.pop_back();
                return JobStep::running();
            }
            // Over its rim, slower the nearer the middle: the hollow is 0.75 wide and a body 0.6, and at full speed
            // the bot went to and fro over it and stood on the rim until the fire had burned out, 40 times of 40.
            float off = std::hypot(f.x - mid.x, f.z - mid.z);
            if (f.y > cell.y + 0.9f && off < 0.06f) sp.simulateStopMoving();
            else sp.simulateMoveToLocation(mid, f.y > cell.y + 0.9f ? std::clamp(off * 1.5f, 0.1f, 1.0f) : 1.0f, true);
            // Below the rim's top: a jump (seen: a bot on soul sand, 0.125 under the rim of one a cell lower,
            // waited beside it without one).
            if (std::hypot(f.x - mid.x, f.z - mid.z) < 1.3f && f.y < cell.y + 1.0f && sp.isOnGround()) sp.simulateJump();
            return JobStep::running();
        }
        if (mStage == 3) { // the water back into the bucket if it will go (only from a full one), then the cauldron
            if (!hasItem(sp, "minecraft:water_bucket") && blockName(region, cell) == "minecraft:cauldron") {
                if (mTicks > 4) return JobStep::done("put the fire out in a cauldron of water; its water is left in it");
                int slot = bringToHotbar(sp, "minecraft:bucket");
                if (slot < 0) return JobStep::done("put the fire out in a cauldron of water");
                useOn(sp, slot, cell);
                return JobStep::running();
            }
            if (blockName(region, cell) == "minecraft:cauldron") {
                if (!mDig) mDig = makeMine(cell, false);
                auto r = mDig->step(sp);
                if (!r.finished()) return JobStep::running();
                mDig.reset();
                if (r.state == JobState::Failed) return JobStep::done("put the fire out in a cauldron of water; the cauldron is left: " + r.reason);
            }
            // Picked up where it fell (three times of eleven it did not come to the bot by itself).
            if (!hasItem(sp, "minecraft:cauldron") && ++mPickWait < 30) return JobStep::running();
            if (!hasItem(sp, "minecraft:cauldron") && !mPicked) {
                if (!mDig) mDig = makeCollect(4.0f);
                auto r = mDig->step(sp);
                if (!r.finished()) return JobStep::running();
                mDig.reset();
                mPicked = true;
            }
            return JobStep::done(hasItem(sp, "minecraft:cauldron") ? "put the fire out in a cauldron of water and packed it up again" : "put the fire out in a cauldron of water; the cauldron was not picked up");
        }
        return JobStep::fail("lost track of the cauldron");
    }

    JobStep stepOut(SimulatedPlayer& sp) {
        // Out of lava straight, jumping, not on a planned path: lava burns 2 a half second through
        // iron, and a crossing bot in a pool one block lower than the ground beside it burned from 20
        // to dead in 5 s while its paths out ended at the cell's edge or waited to land.
        if (mLavaTo) {
            // On ground, not only over the lava at the top of a jump: ended there the bot stopped, fell
            // back in and began again, five times over, and burned to death a block from the shore.
            if (!touchesLava(sp) && sp.isOnGround()) {
                sp.simulateStopMoving();
                return JobStep::done("climbed out of the lava");
            }
            if (++mOutTicks > 100) {
                sp.simulateStopMoving();
                return JobStep::fail("could not climb out of the lava");
            }
            // Round a corner of the tunnel it came in by: cell by cell.
            auto at = sp.getFeetPos();
            if (std::hypot(mLavaTo->x + 0.5f - at.x, mLavaTo->z + 0.5f - at.z) < 0.4f) {
                if (mLavaWay.empty()) { // there, and the lava came along: on from here
                    mLavaTo.reset();
                    return JobStep::running();
                }
                mLavaTo = mLavaWay.front();
                mLavaWay.erase(mLavaWay.begin());
            }
            Vec3 to{mLavaTo->x + 0.5f, (float)mLavaTo->y, mLavaTo->z + 0.5f};
            if (touchesLava(sp)) holdJumpInLiquid(sp);
            sp.simulateMoveToLocation(to, 1.0f, true);
            sp.simulateJump();
            return JobStep::running();
        }
        if (mWalk) {
            if (++mOutTicks > 60) { // a way out that does not move the bot is given up; the next try looks again
                mWalk->cancel(sp);
                mWalk.reset();
                return JobStep::fail("could not step out of the fire");
            }
            auto r = mWalk->step(sp);
            if (!r.finished()) return JobStep::running();
            mWalk.reset();
            if (touchesFire(sp)) return JobStep::fail("still in the fire: " + r.reason);
            return JobStep::done("stepped out of the fire");
        }
        if (mWalls >= 0) {
            // Dry once the lava at the bot has run off, with nothing feeding it (half a second a block here).
            if (!touchesLava(sp)) {
                mWalls = -1;
                return JobStep::done("walled the lava off");
            }
            if (++mWalls > 80) {
                mWalls     = -1;
                mWallTried = true;
            } else {
                if (mWalls % 4 == 0)
                    if (auto c = lavaToWall(sp)) placeAgainstNeighbor(sp, *c, scaffoldSlot(sp));
                return JobStep::running();
            }
        }
        if (!touchesFire(sp)) return JobStep::done("out of the fire; it burns out");
        // Lava that comes into a tunnel is walled off, as a player does: through lava the bot walks a block a
        // second, the lava runs two, and a way out of six blocks was death (10 of 10).
        if (!mWallTried && underRoof(sp) && touchesLava(sp) && lavaToWall(sp) && scaffoldSlot(sp) >= 0) {
            auto f = sp.getFeetPos();
            logger().info("{} walls off the lava at ({:.1f},{:.1f},{:.1f})", sp.getRealName(), f.x, f.y, f.z);
            mWalls = 0;
            sp.simulateMoveToLocation(Vec3{std::floor(f.x) + 0.5f, f.y, std::floor(f.z) + 0.5f}, 1.0f, true);
            return JobStep::running();
        }
        // The fire block it stands in is hit out (in a shaft it had dug itself into a bot had no cell to
        // step to and burned from 13 to dead). Lava is stepped out of.
        // The nearest one around the feet when none is at the body's corners (seen: a bot taking Fire
        // damage in a douse that hit nothing and stood still for 50 ticks until dead).
        if (mPunches < 6)
            if (auto fire = fireTouching(sp) ? fireTouching(sp) : fireBeside(sp)) {
                bool put = hitFire(sp, *fire);
                logger().info("{} hit the fire at ({},{},{}): {}", sp.getRealName(), fire->x, fire->y, fire->z, put ? "put out" : "still burning");
                ++mPunches;
                return JobStep::running();
            }
        // The nearest cell beside it with room for the body and ground under it, not fire or lava.
        BlockWorld w(sp.getDimensionBlockSource(), sp);
        auto       f    = sp.getFeetPos();
        BlockPos   feet{(int)std::floor(f.x), (int)std::floor(f.y + 0.1f), (int)std::floor(f.z)};
        auto       open = [](path::Cell c) { return c.kind == path::CellKind::Air || c.kind == path::CellKind::Passable; };
        std::optional<BlockPos> best;
        float                   bestD = 1e9f;
        bool                    lava  = touchesLava(sp);
        // Out of lava the bot goes straight, so nothing solid may stand on the line (one pushed at the
        // corner of a block between it and a cell two off until it died).
        auto clear = [&](path::Pos c) {
            float tx = c.x + 0.5f - f.x, tz = c.z + 0.5f - f.z;
            int   n  = (int)std::ceil(std::hypot(tx, tz) * 4);
            for (int i = 0; i < n; ++i)
                for (int y : {std::max(c.y, feet.y), std::max(c.y, feet.y) + 1})
                    for (float ox : {-0.25f, 0.25f})
                        for (float oz : {-0.25f, 0.25f}) {
                            path::Pos p{(int)std::floor(f.x + tx * i / n + ox), y, (int)std::floor(f.z + tz * i / n + oz)};
                            auto      k = w.cell(p).kind;
                            if (k != path::CellKind::Air && k != path::CellKind::Passable && k != path::CellKind::Danger) return false;
                        }
            return true;
        };
        // From the lava's top a bot gets onto what is one block up, not two (four of ten died under the top
        // of a cauldron on the shore).
        int top = feet.y;
        while (lava && top < feet.y + 8 && blockName(sp.getDimensionBlockSource(), {feet.x, top + 1, feet.z}).find("lava") != std::string::npos) ++top;
        // In the middle of a pool the shore is worth swimming for; with no clear line, whatever is near.
        auto look = [&](int far, int high, bool straight) {
            for (int dy = -1; dy <= high; ++dy)
                for (int dx = -far; dx <= far; ++dx)
                    for (int dz = -far; dz <= far; ++dz) {
                        path::Pos c{feet.x + dx, feet.y + dy, feet.z + dz};
                        if ((dx == 0 && dz == 0) || (lava && c.y > top + 1)) continue;
                        if (!open(w.cell(c)) || !open(w.cell({c.x, c.y + 1, c.z})) || !path::canStandOn(w.cell({c.x, c.y - 1, c.z}))) continue;
                        if (straight && !clear(c)) continue;
                        float d = std::hypot((float)dx, (float)dz) + std::abs(dy) * 0.5f;
                        // Not the next cell the lava comes to: in a tunnel it let in the cell beside the bot was
                        // dry when it was picked and under lava when it got there. (A pool's shore lies over it.)
                        if (lava && lavaBeside(sp.getDimensionBlockSource(), c)) d += 4;
                        if (d < bestD) {
                            bestD = d;
                            best  = BlockPos{c.x, c.y, c.z};
                        }
                    }
        };
        if (lava) look(5, 3, true); // up to 3 over the feet: from the bottom of a pool two deep
        if (!best && lava)
            if (auto way = wayThrough(w, {feet.x, feet.y, feet.z}); !way.empty()) {
                // Lava let into a tunnel fills it round the next corner, out of the straight look's sight (seen: a
                // bot that stood still in it, "no ground beside the fire", from 20 to dead in 5 s): back along the
                // way it came, through the lava, to the first dry cell.
                logger().info("{} goes back {} cells through the lava at ({},{},{}) to ({},{},{})", sp.getRealName(), way.size(), feet.x, feet.y, feet.z,
                              way.back().x, way.back().y, way.back().z);
                mLavaTo   = way.front();
                mLavaWay.assign(way.begin() + 1, way.end());
                mOutTicks = 0;
                return JobStep::running();
            }
        if (!best) look(2, 1, false);
        if (!best) {
            std::string round;
            auto&       region = sp.getDimensionBlockSource();
            for (int dy : {0, 1, 2})
                for (auto [dx, dz] : {std::pair{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}})
                    round += (round.empty() ? "" : " ") + shortBlock(blockName(region, {feet.x + dx, feet.y + dy, feet.z + dz}));
            logger().info("{} burns at ({:.1f},{:.1f},{:.1f}) with nowhere to step: {}", sp.getRealName(), f.x, f.y, f.z, round);
            return JobStep::fail("no ground beside the fire to step onto");
        }
        if (lava) {
            logger().info("{} climbs out of the lava at ({},{},{}) to ({},{},{})", sp.getRealName(), feet.x, feet.y, feet.z, best->x, best->y, best->z);
            mLavaTo    = best;
            mOutTicks  = 0;
            return JobStep::running();
        }
        logger().info("{} steps out of the fire at ({},{},{}) to ({},{},{})", sp.getRealName(), feet.x, feet.y, feet.z, best->x, best->y, best->z);
        mWalk = makePathGoto(*best, 0.0f); // to the middle of the cell: its edge still touches the fire
        return JobStep::running();
    }

    static std::string shortBlock(std::string const& n) { return n.rfind("minecraft:", 0) == 0 ? n.substr(10) : n; }

    // A block (or lava) right over the head: a tunnel or a hole, not a pool under the open.
    static bool underRoof(SimulatedPlayer& sp) {
        auto&    region = sp.getDimensionBlockSource();
        BlockPos c      = feetCell(sp);
        BlockPos top{c.x, c.y + 2, c.z};
        return isSolid(region, top) || blockName(region, top).find("lava") != std::string::npos;
    }

    // A cell beside the bot's two, or over them, that holds lava and takes a block: the body is not in it.
    static std::optional<BlockPos> lavaToWall(SimulatedPlayer& sp) {
        auto&    region = sp.getDimensionBlockSource();
        BlockPos c      = feetCell(sp);
        auto     f      = sp.getFeetPos();
        auto     takes  = [&](BlockPos const& p) {
            bool in = f.x + 0.3f > p.x && f.x - 0.3f < p.x + 1 && f.z + 0.3f > p.z && f.z - 0.3f < p.z + 1 && p.y < c.y + 2;
            return !in && blockName(region, p).find("lava") != std::string::npos;
        };
        for (int dy : {1, 0})
            for (auto [dx, dz] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}})
                if (BlockPos p{c.x + dx, c.y + dy, c.z + dz}; takes(p)) return p;
        if (BlockPos p{c.x, c.y + 2, c.z}; takes(p)) return p;
        return std::nullopt;
    }

    static bool lavaBeside(BlockSource& region, path::Pos c) {
        for (int dx = -1; dx <= 1; ++dx)
            for (int dz = -1; dz <= 1; ++dz)
                for (int dy : {0, 1})
                    if (blockName(region, {c.x + dx, c.y + dy, c.z + dz}).find("lava") != std::string::npos) return true;
        return false;
    }

    // The cells from `from` to the nearest dry one with room and ground, the fewest steps through air and lava.
    static std::vector<BlockPos> wayThrough(BlockWorld& w, path::Pos from) {
        auto room = [&](path::Pos c) {
            for (int y : {c.y, c.y + 1}) {
                auto k = w.cell({c.x, y, c.z}).kind;
                if (k != path::CellKind::Air && k != path::CellKind::Passable && k != path::CellKind::Danger) return false;
            }
            return true;
        };
        auto dry = [&](path::Pos c) {
            for (int y : {c.y, c.y + 1})
                if (w.cell({c.x, y, c.z}).kind == path::CellKind::Danger) return false;
            return room(c) && path::canStandOn(w.cell({c.x, c.y - 1, c.z}));
        };
        std::vector<std::pair<path::Pos, int>> seen{{from, -1}}; // and the one it was come to from
        for (size_t i = 0; i < seen.size() && seen.size() < 400; ++i) {
            auto c = seen[i].first;
            if (i > 0 && dry(c)) {
                std::vector<BlockPos> way;
                for (int k = (int)i; k > 0; k = seen[k].second) way.insert(way.begin(), BlockPos{seen[k].first.x, seen[k].first.y, seen[k].first.z});
                return way;
            }
            for (auto [dx, dz] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}})
                for (int dy : {0, 1, -1}) {
                    path::Pos n{c.x + dx, c.y + dy, c.z + dz};
                    if (!room(n) || std::abs(n.x - from.x) > 12 || std::abs(n.z - from.z) > 12) continue;
                    if (std::any_of(seen.begin(), seen.end(), [&](auto const& s) { return s.first.x == n.x && s.first.y == n.y && s.first.z == n.z; })) continue;
                    seen.emplace_back(n, (int)i);
                }
        }
        return {};
    }

    BlockPos             mCell{};
    std::optional<BlockPos> mCauldron; // set down for the Nether, or one found there with water in it
    int                  mStage{0};
    bool                 mPoured{false}, mDone{false};
    int                  mTicks{0}, mAt{0}, mTakes{0}, mPunches{0}, mOutTicks{0};
    std::unique_ptr<Job> mWalk, mDig;
    std::optional<BlockPos> mLavaTo; // the cell it climbs out of lava to
    std::vector<BlockPos>   mLavaWay; // ...and those after it
    int                  mWalls{-1};      // ticks it has been walling lava off
    bool                 mWallTried{false};
    std::vector<BlockPos> mRoom; // the blocks of a cell beside it to break for the cauldron
    bool                 mHeadTried{false};
    std::vector<BlockPos> mHead; // the roof over the rim, broken for the jump
    bool                 mRoomTried{false};
    bool                 mAtRim{false};  // within reach of a jump into the cauldron
    std::unique_ptr<Job> mOver;          // the way to the cell over it when no jump gets in
    int                  mOvers{0}, mNoNearer{0};
    float                mNearest{1e9f};
    int                  mPickWait{0};
    bool                 mPicked{false};

    static bool touchesLava(SimulatedPlayer& sp) {
        auto  f      = sp.getFeetPos();
        auto& region = sp.getDimensionBlockSource();
        for (float dy : {0.1f, 1.0f})
            for (float dx : {-0.3f, 0.3f})
                for (float dz : {-0.3f, 0.3f})
                    if (blockName(region, BlockPos{(int)std::floor(f.x + dx), (int)std::floor(f.y + dy), (int)std::floor(f.z + dz)}).find("lava") != std::string::npos)
                        return true;
        return false;
    }

    static std::optional<BlockPos> fireTouching(SimulatedPlayer& sp) {
        auto  f      = sp.getFeetPos();
        auto& region = sp.getDimensionBlockSource();
        for (float dy : {0.1f, 1.0f})
            for (float dx : {-0.3f, 0.3f})
                for (float dz : {-0.3f, 0.3f}) {
                    BlockPos p{(int)std::floor(f.x + dx), (int)std::floor(f.y + dy), (int)std::floor(f.z + dz)};
                    if (isFire(region, p)) return p;
                }
        return std::nullopt;
    }

    std::unique_ptr<Job> mPotion;
    bool                 mNoPotion{false}; // one tried and it took no effect
};

// The block reflex. A raised shield stops a creeper's blast and a blaze's fireballs from the front:
// of five bots in iron with a creeper set off 2 blocks before them, those sneaking behind one were
// unhurt, the others left at 6 of 20; a blaze 6 blocks off for 20 s took the others to a median of
// 9 and none behind a shield (sneaking with a shield in the off hand is how a Bedrock player raises it).
class BlockJob final : public Job {
public:
    std::string describe() const override { return "block with the shield"; }

    void pause(SimulatedPlayer& sp) override {
        lower(sp);
        Job::pause(sp);
    }
    void cancel(SimulatedPlayer& sp) override {
        lower(sp);
        Job::cancel(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        sp.simulateStopMoving();
        if (!sp.isSneaking()) sp.simulateSneaking();
        mSneaked = true;
        auto   c = sp.getPosition();
        AABB   box{c - Vec3{16.0f, 8.0f, 16.0f}, c + Vec3{16.0f, 8.0f, 16.0f}};
        // The nearest creeper, else the nearest blaze or ghast, else the nearest fireball: the shield
        // covers the front. The shooter, not its fireball: one hovering beside the bot turned it off
        // the blaze and the next came in past the shield.
        Actor* best  = nullptr;
        float  bestD = 0;
        int    rank  = 0;
        for (auto* a : sp.getDimensionBlockSource().getEntities(box, 0.0f)) {
            if (!a) continue;
            auto const& type = a->getTypeName();
            // A shooter behind a wall below a fireball: the shield faced a blaze that could not see the bot,
            // and the fireball of one that could came in past it.
            bool shooter = (type == "minecraft:blaze" || type == "minecraft:ghast") && a->isAlive();
            int  r       = type == "minecraft:creeper" && a->isAlive()                      ? 4
                         : shooter && a->canSee(sp.getEyePos(), ShapeType::Collision)      ? 3
                         : type == "minecraft:small_fireball" || type == "minecraft:fireball" ? 2
                         : shooter                                                          ? 1
                                                                                            : 0;
            if (r == 0) continue;
            float d = a->getPosition().distanceTo(c);
            if (!best || r > rank || (r == rank && d < bestD)) {
                best  = a;
                bestD = d;
                rank  = r;
            }
        }
        if (best) sp.simulateLookAt(*best, sim::LookDuration::Instant);
        // Fire beside the feet is hit out while blocking: fireballs set the ground around a bot alight,
        // and stepping into it lit the bot again each time (bots in iron burned to death behind a shield).
        if (++mTicks % 4 == 0)
            if (auto fire = fireBeside(sp)) hitFire(sp, *fire);
        return JobStep::running(); // the reflex ends it
    }

private:
    void lower(SimulatedPlayer& sp) {
        if (mSneaked) sp.simulateStopSneaking();
        mSneaked = false;
    }
    bool mSneaked{false};
    int  mTicks{0};
};

} // namespace

std::unique_ptr<Job> makeDouse() { return std::make_unique<DouseJob>(); }
std::unique_ptr<Job> makeBlock() { return std::make_unique<BlockJob>(); }

std::optional<BlockPos> fillableCauldronNear(SimulatedPlayer& sp, int radius) {
    auto&                   region = sp.getDimensionBlockSource();
    auto                    feet   = feetCell(sp);
    std::optional<BlockPos> best;
    int                     bestD = 1 << 30;
    for (int dx = -radius; dx <= radius; ++dx)
        for (int dy = -2; dy <= 2; ++dy)
            for (int dz = -radius; dz <= radius; ++dz) {
                BlockPos p{feet.x + dx, feet.y + dy, feet.z + dz};
                if (blockName(region, p) != "minecraft:cauldron") continue;
                auto const& b = region.getBlock(p);
                bool full = b.getState<int>(VanillaStates::FillLevel()).value_or(0) > 0;
                if (full && b.getState<CauldronLiquidType>(VanillaStates::CauldronLiquid()).value_or(CauldronLiquidType::Lava) != CauldronLiquidType::Water) continue;
                int d = dx * dx + dy * dy + dz * dz;
                if (d < bestD) {
                    bestD = d;
                    best  = p;
                }
            }
    return best;
}

std::optional<BlockPos> waterCauldronNear(SimulatedPlayer& sp, int radius) {
    auto&                   region = sp.getDimensionBlockSource();
    auto                    feet   = feetCell(sp);
    std::optional<BlockPos> best;
    int                     bestD = 1 << 30;
    for (int dx = -radius; dx <= radius; ++dx)
        for (int dy = -2; dy <= 2; ++dy)
            for (int dz = -radius; dz <= radius; ++dz) {
                BlockPos p{feet.x + dx, feet.y + dy, feet.z + dz};
                if (blockName(region, p) != "minecraft:cauldron") continue;
                auto const& b = region.getBlock(p);
                if (b.getState<int>(VanillaStates::FillLevel()).value_or(0) <= 0) continue;
                if (b.getState<CauldronLiquidType>(VanillaStates::CauldronLiquid()).value_or(CauldronLiquidType::Lava) != CauldronLiquidType::Water) continue;
                int d = dx * dx + dy * dy + dz * dz;
                if (d < bestD) {
                    bestD = d;
                    best  = p;
                }
            }
    return best;
}

bool cauldronNear(SimulatedPlayer& sp) {
    auto& region = sp.getDimensionBlockSource();
    auto  feet   = feetCell(sp);
    for (int dx = -2; dx <= 2; ++dx)
        for (int dy = -1; dy <= 1; ++dy)
            for (int dz = -2; dz <= 2; ++dz)
                if (blockName(region, BlockPos{feet.x + dx, feet.y + dy, feet.z + dz}) == "minecraft:cauldron") return true;
    return false;
}

bool castableLavaInSight(SimulatedPlayer& sp) { return nearestSource(sp, "lava", true).has_value(); }
bool castableLava(BlockSource& region, BlockPos const& p) { return isSource(region, p, "lava") && isAir(region, up(p)); }
std::unique_ptr<Job> makeFill(std::string liquid) { return std::make_unique<FillJob>(std::move(liquid)); }
std::unique_ptr<Job> makeCast() { return std::make_unique<CastJob>(); }

} // namespace karakuri
