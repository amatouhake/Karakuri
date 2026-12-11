// Executes pathfinder plans one step at a time. Every step is confirmed from world state (block
// gone, block placed, feet in the expected cell); on any mismatch the job plans again from where
// the bot is. A pause (reflex) also ends in a fresh plan.

#include "mod/Jobs.h"

#include "mod/BotManager.h"
#include "mod/Game.h"
#include "mod/Mod.h"
#include "mod/World.h"

#include "mc/world/item/ItemStack.h"
#include "mc/server/SimulatedPlayer.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/level/material/Material.h"

#include <chrono>
#include <cmath>

namespace karakuri {

namespace {

using path::Move;
using path::Pos;

Pos feetCell(SimulatedPlayer& sp) {
    auto f = sp.getFeetPos();
    // +0.5: standing on a slab or stair puts the feet half a block into the cell below.
    Pos p{(int)std::floor(f.x), (int)std::floor(f.y + 0.5f), (int)std::floor(f.z)};
    if (!sp.isInWater()) return p;
    // In water the planner's "feet" cell is the surface cell (water with no water above). A
    // swimming bot bobs: its feet can be up to about two blocks below that, or just above it.
    auto& region = sp.getDimensionBlockSource();
    auto  wet    = [&](int y) { return region.getBlock(BlockPos{p.x, y, p.z}).getMaterial().mLiquid; };
    int   base   = (int)std::floor(f.y);
    for (int y = base - 1; y <= base + 2; ++y)
        if (wet(y) && !wet(y + 1)) return {p.x, y, p.z};
    return p;
}

BlockPos toBlock(Pos p) { return {p.x, p.y, p.z}; }
Vec3     center(Pos p) { return {p.x + 0.5f, p.y + 0.5f, p.z + 0.5f}; }
Vec3     floorCenter(Pos p) { return {p.x + 0.5f, (float)p.y, p.z + 0.5f}; }

ScriptModuleMinecraft::ScriptFacing faceFromTo(Pos support, Pos target) {
    using F = ScriptModuleMinecraft::ScriptFacing;
    int dx = target.x - support.x, dy = target.y - support.y, dz = target.z - support.z;
    if (dy > 0) return F::Up;
    if (dy < 0) return F::Down;
    if (dx > 0) return F::East;
    if (dx < 0) return F::West;
    return dz > 0 ? F::South : F::North;
}

class PathGotoJob final : public Job {
public:
    PathGotoJob(path::Goal goal, std::string label, bool anyScaffold = false, bool tunnel = false)
    : mGoal(goal),
      mLabel(std::move(label)),
      mAnyScaffold(anyScaffold),
      mTunnel(tunnel) {}

    std::string describe() const override { return mLabel; }

    JobStep step(SimulatedPlayer& sp) override {
        if (!mStarted) { // first step, or resuming after a pause
            mStarted  = true;
            mNeedPlan = true;
            unsneak(sp);
        }
        Pos feet = feetCell(sp);
        if ((sp.isOnGround() || sp.isInWater()) && path::goalReached(feet, mGoal)) {
            sp.simulateStopMoving();
            unsneak(sp);
            return JobStep::done(fmt::format("{} replans", mReplans));
        }
        if (mNeedPlan) {
            // Not from the top of a jump: a plan from the cell in the air began a step up from where the bot landed
            // (seen: jumps at that step for four seconds, over and over).
            if (!sp.isOnGround() && !sp.isInWater() && mAirTicks++ < 15) {
                if (mAirTicks == 1) sp.simulateStopMoving();
                return JobStep::running();
            }
            mAirTicks = 0;
            if (auto r = startPlan(sp, feet); r.finished()) return r;
        }
        if (mSearch) return continuePlan(sp);
        if (mIdx >= mSteps.size()) return replan(sp, feet, mPartial ? "partial path done" : "path done but goal not reached");
        return execute(sp, feet, mSteps[mIdx]);
    }

private:
    JobStep startPlan(SimulatedPlayer& sp, Pos feet) {
        mNeedPlan = false;
        unsneak(sp);
        float d   = path::distanceToGoal(feet, mGoal);
        if (d < mBestDist - 0.5f) {
            mBestDist   = d;
            mNoProgress = 0;
        } else if (mReplans > 0 && ++mNoProgress >= 3) {
            sp.simulateStopMoving();
            return JobStep::fail(fmt::format("no progress after {} replans ({:.1f} blocks left)", mReplans, d));
        }
        if (mReplans > 60) return JobStep::fail("too many replans");
        path::Options opt;
        opt.allowDig       = true;
        if (mTunnel) {
            // A dug step costs about 20: a way round through five times as much rock rather than a cave. The weight
            // near that cost too, or the search looks at all the rock around (20000 nodes for 30 blocks).
            opt.openCost        = 100;
            opt.heuristicWeight = 3.5f;
        }
        // Blocks below the hotbar are no use to a path: an agent found its bot with 145 blocks and
        // none it could place after shears, seeds and a bow had filled the hotbar.
        if (auto up = scaffoldBelowHotbar(sp, reserved(sp)); !up.empty()) bringToHotbar(sp, up);
        auto scaffold      = pathScaffold(sp, policy(sp), reserved(sp));
        opt.scaffoldBlocks = scaffold.count;
        mScaffold          = scaffold.count;
        mHeldBack          = scaffold.heldBack;
        mSearch.emplace(feet, mGoal, opt);
        mSearch->setMaxNodes(kMaxNodes);
        mPlanMs = 0;
        return JobStep::running();
    }

    JobStep continuePlan(SimulatedPlayer& sp) {
        BlockWorld w(sp.getDimensionBlockSource(), sp);
        auto       t0 = std::chrono::steady_clock::now();
        // About 20 microseconds per node on the test machine: keep each tick's share small, and the
        // sum over all planning bots bounded.
        int        nodes = BotManager::instance().planNodes(kNodesPerTick);
        if (nodes <= 0) return JobStep::running();
        auto       st = mSearch->step(w, nodes);
        mPlanMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        if (st == path::SearchState::Running) return JobStep::running();
        mSteps = mSearch->path();
        int moves[7]{}, breaks = 0;
        for (auto const& s : mSteps) {
            ++moves[(int)s.move];
            breaks += (int)s.breaks.size();
        }
        logger().info(
            "{} plan {} for {}: {} steps (walk {}, ascend {}, descend {}, bridge {}, pillar {}, dig-down {}, swim {}; {} "
            "blocks to break), {} nodes, {:.1f} ms over the ticks",
            sp.getRealName(),
            toString(st),
            mLabel,
            mSteps.size(),
            moves[0],
            moves[1],
            moves[2],
            moves[3],
            moves[4],
            moves[5],
            moves[6],
            breaks,
            mSearch->expanded(),
            mPlanMs
        );
        mPartial     = st == path::SearchState::Partial;
        // A step onto a block the path itself breaks on the way: the plan ends before it.
        if (auto sound = path::soundSteps(mSteps); sound < mSteps.size()) {
            logger().info("{} plan cut to {} of {} steps: the next stands on a block the path breaks", sp.getRealName(), sound, mSteps.size());
            mSteps.resize(sound);
            mPartial = true;
        }
        int expanded = mSearch->expanded();
        mSearch.reset();
        if (mSteps.empty()) {
            sp.simulateStopMoving();
            return JobStep::fail(fmt::format(
                "no path ({} nodes searched{}, {} scaffold blocks to place{})",
                expanded,
                expanded >= kMaxNodes ? ", search limit reached" : "",
                mScaffold,
                heldBackNote()
            ));
        }
        mIdx = 0;
        resetStep();
        return JobStep::running();
    }

    JobStep replan(SimulatedPlayer& sp, Pos feet, std::string const& why) {
        ++mReplans;
        logger().info("{} replan #{} at ({},{},{}): {}", sp.getRealName(), mReplans, feet.x, feet.y, feet.z, why);
        sp.simulateStopMoving();
        sp.simulateStopDestroyingBlock();
        mNeedPlan = true;
        return JobStep::running();
    }

    void resetStep() {
        mPhase      = Phase::Break;
        mBreakIdx   = 0;
        mBreaking   = false;
        mBreakTicks = 0;
        mStepTicks  = 0;
        mPlaceTries = 0;
        mRefused    = 0;
        mJumpAgain  = false;
        mJumped     = false;
        mMoving     = false;
        mBlocked    = 0;
    }

    void unsneak(SimulatedPlayer& sp) {
        if (mSneaked) sp.simulateStopSneaking();
        mSneaked = false;
    }

    JobStep nextStep() {
        ++mIdx;
        resetStep();
        return JobStep::running();
    }

    JobStep execute(SimulatedPlayer& sp, Pos feet, path::Step const& s) {
        auto& region = sp.getDimensionBlockSource();
        if (mStepTicks == 0) unsneak(sp);
        if (mStepTicks++ == 0 && !(feet == s.from)) return replan(sp, feet, "not where the step starts");

        if (mPhase == Phase::Break) {
            while (mBreakIdx < s.breaks.size()) {
                Pos  b    = s.breaks[mBreakIdx];
                auto bp   = toBlock(b);
                auto kind = classify(region.getBlock(bp));
                if (kind == path::CellKind::Air || kind == path::CellKind::Passable) {
                    if (mBreaking) BotManager::instance().noteBroke(sp, true); // this path's own swing
                    // A block that took long: said with what it was and what was in hand.
                    if (mBreakTicks > 60)
                        logger().info(
                            "{} took {} ticks to break {} at ({},{},{}) with {} in hand ({} starts)",
                            sp.getRealName(), mBreakTicks, mBreakName, b.x, b.y, b.z, sp.getSelectedItem().getTypeName(), mBreakStarts
                        );
                    mBreakStarts = 0;
                    ++mBreakIdx;
                    mBreaking   = false;
                    mBreakTicks = 0;
                    continue;
                }
                if (++mBreakTicks > 20 * 30) return replan(sp, feet, "could not break a block");
                if (!mBreaking) {
                    if (!withinReach(sp, center(b))) return replan(sp, feet, "block out of reach");
                    sp.setSelectedSlot(thriftyToolSlot(sp, region.getBlock(bp)));
                    sp.simulateLookAt(center(b), sim::LookDuration::Instant);
                    if (!sp.simulateDestroyBlock(bp, faceToward(bp, sp.getEyePos())))
                        return replan(sp, feet, "engine refused to break");
                    mBreaking  = true;
                    mBreakName = blockName(region, bp);
                    ++mBreakStarts;
                } else if (!sp.isSimulatingDestroyingBlock()) {
                    mBreaking = false; // interrupted: start again next tick
                }
                return JobStep::running();
            }
            mPhase = s.place ? Phase::Place : Phase::Move;
            // The waits below (a pillar jump, a swim, a walk) count from here, not from the first
            // swing: a climb out of water "timed out" after the two blocks before it had taken
            // most of the time to break (seen), and the other waits are as short.
            if (!s.breaks.empty()) mStepTicks = 1;
        }

        if (mPhase == Phase::Place) {
            Pos target = *s.place;
            if (classify(region.getBlock(toBlock(target))) != path::CellKind::Air
                && classify(region.getBlock(toBlock(target))) != path::CellKind::Passable) {
                // Placed: say so, the block came out of the bot's inventory for the path's sake.
                if (mPlaceTries > 0) BotManager::instance().notePlaced(sp, blockName(region, toBlock(target)));
                mPhase = Phase::Move;
            } else {
                auto scaffold = pathScaffold(sp, policy(sp), reserved(sp));
                int  slot     = scaffold.slot;
                mHeldBack     = scaffold.heldBack;
                if (slot < 0) return JobStep::fail("out of scaffold blocks to place" + heldBackNote());
                if (s.move == Move::Pillar) {
                    if (!mJumped) {
                        // The body is 0.6 wide: off the middle of the cell a shoulder is under
                        // whatever is over the next column, and the jump stops there (seen in a
                        // tunnel: "pillar jump did not rise" until the job gave up). A second at
                        // most; then the jump is tried from where the bot is.
                        auto mid = floorCenter(s.from);
                        auto at  = sp.getFeetPos();
                        // Straight up: a jump at a sprint is thrown forward, and one on the move carries on. Seen at
                        // a fortress: three of five fleeing bots jumped 0.1 off the middle of the last block of a
                        // ledge, came down a block past it and fell into the lava sea.
                        sp.setSprinting(false);
                        if (std::max(std::abs(at.x - mid.x), std::abs(at.z - mid.z)) > 0.15f && mStepTicks <= 20) {
                            // A block past the middle: sent to the middle itself from a third of a block
                            // off, bots stood still for the whole second.
                            float dx = mid.x - at.x, dz = mid.z - at.z, d = std::hypot(dx, dz);
                            sp.simulateMoveToLocation({mid.x + dx / d, mid.y, mid.z + dz / d}, 0.5f, true);
                            return JobStep::running();
                        }
                        sp.simulateStopMoving();
                        auto v = sp.getPosDelta();
                        if (std::hypot(v.x, v.z) > 0.02f && mStepTicks <= 30) return JobStep::running();
                        mStepTicks = 1;
                        sp.setSelectedSlot(slot);
                        sp.simulateJump();
                        mJumped = true;
                        return JobStep::running();
                    }
                    if (sp.getFeetPos().y < target.y + 1.0f - 0.01f) {
                        // Down again with the block refused all the way (below): another jump.
                        if (mJumpAgain && sp.isOnGround()) {
                            mJumpAgain = false;
                            mJumped    = false;
                            mStepTicks = 1;
                            return JobStep::running();
                        }
                        if (mStepTicks > 20) {
                            auto at = sp.getFeetPos();
                            return replan(sp, feet, fmt::format("pillar jump did not rise (from {:.2f},{:.2f},{:.2f})", at.x, at.y, at.z));
                        }
                        return JobStep::running();
                    }
                }
                Pos support = s.move == Move::Pillar ? target.down() : s.from.down();
                // Against a furnace or a table a click uses it (seen: a pillar off the furnace the
                // bot stood on failed four times running, 14 blocks under its table). A player
                // sneaks; the sneak counts from the next tick.
                if (interactive(blockName(region, toBlock(support))) && !sp.isSneaking()) {
                    sp.simulateSneaking();
                    mSneaked = true;
                    return JobStep::running();
                }
                if (mPlaceTries >= 4 || mRefused > 12) {
                    auto at = sp.getFeetPos();
                    return replan(
                        sp, feet,
                        fmt::format(
                            "placing failed ({} {} against {} at ({},{},{}), {} there, from {:.2f} {:.2f} {:.2f}{}{}{})", path::toString(s.move),
                            sp.getSelectedItem().getTypeName(), blockName(region, toBlock(support)), target.x, target.y, target.z,
                            blockName(region, toBlock(target)), at.x, at.y, at.z, sp.getStatusFlag(ActorFlags::Usingitem) ? ", using an item" : "",
                            sp.isSneaking() ? ", sneaking" : "", sp.isOnGround() ? "" : ", in the air"
                        )
                    );
                }
                Vec3 hit{
                    0.5f + (target.x - support.x) * 0.5f,
                    0.5f + (target.y - support.y) * 0.5f,
                    0.5f + (target.z - support.z) * 0.5f
                };
                sp.setSelectedSlot(slot);
                sp.simulateLookAt(center(target), sim::LookDuration::Instant);
                // A use within 10 ticks of the last (a wall's block, a click) is refused and no try: counted as one,
                // a pillar after a wall gave up in the air on its first jump.
                if (sp.simulateUseItemInSlotOnBlock(slot, toBlock(support), faceFromTo(support, target), hit)) ++mPlaceTries;
                else {
                    ++mRefused;
                    mJumpAgain = true;
                }
                return JobStep::running(); // checked on the next tick
            }
        }

        // Move phase.
        bool inWater = sp.isInWater();
        bool arrived = (sp.isOnGround() || inWater) && feet == s.to;
        if (s.move == Move::Pillar || s.move == Move::DigDown) {
            if (arrived) return nextStep();
            // The block under the bot is gone and the bot is not: off the middle of the cell, its
            // edge rests on the next block (seen: `did not land` after two seconds, run after run
            // at the same cells, the bot's cell then the one beside the hole).
            if (s.move == Move::DigDown && !mMoving && mStepTicks > 5) {
                sp.simulateMoveToLocation(floorCenter(s.to), 1.0f, true);
                mMoving = true;
            }
            if (mStepTicks > 40) return replan(sp, feet, "did not land");
            return JobStep::running();
        }
        auto  f   = sp.getFeetPos();
        Vec3  dst = floorCenter(s.to);
        float hd  = std::hypot(f.x - dst.x, f.z - dst.z);
        // Through a straight run of plain walks, aim at its far end and move on as each cell is
        // entered. Stopping in the middle of every block made the bot slower than a chasing zombie
        // (seen: about 2.3 blocks/s over mixed ground, against a player's 4.3).
        size_t end = mIdx;
        while (end + 1 < mSteps.size() && flows(mSteps[end], mSteps[end + 1])) ++end;
        bool flowing = end > mIdx;
        if (arrived && (flowing || hd < 0.35f)) return nextStep();
        if (flowing) dst = floorCenter(mSteps[end].to);
        if (inWater) {
            // Swim: head for the target with an upward component so the head stays out (moving up
            // is what lifts a simulated player in water; jumping does not). A climb onto the bank
            // still needs a jump.
            float dx = dst.x - f.x, dz = dst.z - f.z, len = std::max(0.01f, std::hypot(dx, dz));
            sp.simulateWorldMove(Vec3{dx / len * 0.8f, 0.6f, dz / len * 0.8f}, 1.0f);
            if (s.move == Move::Ascend) sp.simulateJump();
            mMoving = false; // re-issue a land move when the bot gets out
            if (mStepTicks > 120) return replan(sp, feet, "swim step timed out");
            return JobStep::running();
        }
        if (!mMoving) {
            sp.simulateMoveToLocation(dst, 1.0f, true);
            mMoving = true;
        }
        auto d = sp.getPosDelta();
        if (sp.isOnGround() && std::abs(d.x) + std::abs(d.z) < 0.01f && mStepTicks > 2) {
            // Blocked on the ground: a step up (or a slab edge) needs a jump.
            if (++mBlocked >= 2) {
                sp.simulateJump();
                sp.simulateMoveToLocation(dst, 1.0f, true);
                mBlocked = 0;
            }
        }
        if (mStepTicks > 80) {
            // With where it stuck: a climb out of a dig timed out at the same cells run after run.
            auto at = sp.getPosition();
            return replan(
                sp,
                feet,
                fmt::format(
                    "step timed out ({} to ({},{},{}), at {:.2f} {:.2f} {:.2f}, {})",
                    path::toString(s.move), s.to.x, s.to.y, s.to.z, at.x, at.y, at.z, sp.isOnGround() ? "on the ground" : "in the air"
                )
            );
        }
        return JobStep::running();
    }

    // What the path may place: the bot's standing order, or anything when fleeing.
    ScaffoldPolicy policy(SimulatedPlayer& sp) const {
        return mAnyScaffold ? ScaffoldPolicy{0, true} : BotManager::instance().scaffoldPolicy(sp);
    }

    // What the job is getting for its own sake is not placed by its paths; a flee places anything.
    std::vector<std::string> reserved(SimulatedPlayer& sp) const {
        return mAnyScaffold ? std::vector<std::string>{} : BotManager::instance().reserved(sp);
    }

    // Why there are fewer blocks to place than the hotbar holds, for a failure message.
    std::string heldBackNote() const {
        return mHeldBack > 0 ? fmt::format("; {} more are held back: planks, kept by set_scaffold, or what the job is getting", mHeldBack) : "";
    }

    // Whether the bot can walk on from `a` into `b` without stopping: both plain walks on one line.
    static bool flows(path::Step const& a, path::Step const& b) {
        auto plain = [](path::Step const& s) { return s.move == Move::Walk && s.breaks.empty() && !s.place; };
        return plain(a) && plain(b) && b.to.x - b.from.x == a.to.x - a.from.x && b.to.y - b.from.y == a.to.y - a.from.y
            && b.to.z - b.from.z == a.to.z - a.from.z;
    }

    enum class Phase { Break, Place, Move };
    static constexpr int kNodesPerTick = 800;
    static constexpr int kMaxNodes     = 20000;

    path::Goal                  mGoal;
    std::string                 mLabel;
    std::string                 mBreakName;      // the block being broken, for the log
    int                         mBreakStarts{0}; // swings started at it
    std::optional<path::Search> mSearch;
    std::vector<path::Step>     mSteps;
    size_t                      mIdx{0};
    bool                        mPartial{false};
    bool                        mNeedPlan{true};
    double                      mPlanMs{0};
    int                         mReplans{0};
    int                         mNoProgress{0};
    float                       mBestDist{1e30f};
    int                         mAirTicks{0}; // waited to land before a plan
    int                         mScaffold{0};
    int                         mHeldBack{0};
    bool                        mAnyScaffold{false};
    bool                        mTunnel{false};

    Phase  mPhase{Phase::Break};
    size_t mBreakIdx{0};
    bool   mBreaking{false};
    int    mBreakTicks{0};
    int    mStepTicks{0};
    int    mPlaceTries{0};
    int    mRefused{0};       // uses the engine refused this step
    bool   mJumpAgain{false}; // in this jump
    bool   mSneaked{false}; // sneaking to place against a block that a click would use
    bool   mJumped{false};
    bool   mMoving{false};
    int    mBlocked{0};
};

} // namespace

std::unique_ptr<Job> makePathGoto(BlockPos target, float range, bool anyScaffold) {
    return std::make_unique<PathGotoJob>(
        path::Goal{{target.x, target.y, target.z}, range, false},
        fmt::format("goto ({},{},{})", target.x, target.y, target.z),
        anyScaffold
    );
}

std::unique_ptr<Job> makePathTunnel(BlockPos target, float range) {
    return std::make_unique<PathGotoJob>(
        path::Goal{{target.x, target.y, target.z}, range, false},
        fmt::format("goto ({},{},{})", target.x, target.y, target.z),
        false,
        true
    );
}

std::unique_ptr<Job> makePathClimb(BlockPos target, float range) {
    return std::make_unique<PathGotoJob>(
        path::Goal{{target.x, target.y, target.z}, range, false, target.y},
        fmt::format("climb to ({},{},{})", target.x, target.y, target.z)
    );
}

std::unique_ptr<Job> makePathStraightUp(BlockPos target) {
    path::Goal goal{{target.x, target.y, target.z}, 0.4f};
    goal.within = 0;
    return std::make_unique<PathGotoJob>(goal, fmt::format("straight up to ({},{},{})", target.x, target.y, target.z));
}

std::unique_ptr<Job> makePathTunnel(BlockPos target, float range, int maxY) {
    return std::make_unique<PathGotoJob>(
        path::Goal{{target.x, target.y, target.z}, range, false, -100000, maxY},
        fmt::format("tunnel to ({},{},{})", target.x, target.y, target.z)
    );
}

std::unique_ptr<Job> makeApproach(BlockPos block, float reach) {
    return std::make_unique<PathGotoJob>(
        path::Goal{{block.x, block.y, block.z}, reach, true},
        fmt::format("approach ({},{},{})", block.x, block.y, block.z)
    );
}

} // namespace karakuri
