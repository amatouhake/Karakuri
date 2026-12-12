// Buckets: filling one from a source block, and obsidian made by pouring water over a lava source
// (docs/DESIGN.md 8.3, task E). A bucket used on a block's top face fills from, or empties into,
// the cell itself (docs/SPIKE-1.md).

#include "mod/Jobs.h"

#include "mod/Game.h"
#include "mod/Mod.h"
#include "mod/World.h"

#include "mc/server/SimulatedPlayer.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/level/block/VanillaStates.h"

#include <cmath>

namespace karakuri {

namespace {

Vec3 middle(BlockPos const& p) { return {p.x + 0.5f, p.y + 0.5f, p.z + 0.5f}; }
BlockPos up(BlockPos const& p) { return {p.x, p.y + 1, p.z}; }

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

} // namespace

bool castableLavaInSight(SimulatedPlayer& sp) { return nearestSource(sp, "lava", true).has_value(); }
std::unique_ptr<Job> makeFill(std::string liquid) { return std::make_unique<FillJob>(std::move(liquid)); }
std::unique_ptr<Job> makeCast() { return std::make_unique<CastJob>(); }

} // namespace karakuri
