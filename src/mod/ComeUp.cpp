// The way up out of a tunnel under the Nether's lava sea (docs/DESIGN.md 8.3, task F): core/WayUp.h picks the
// column of rock, the bot tunnels to it and climbs in it.

#include "core/WayUp.h"
#include "mod/Game.h"
#include "mod/Jobs.h"
#include "mod/Mod.h"
#include "mod/World.h"

#include "mc/server/SimulatedPlayer.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/phys/AABB.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>
#include <tuple>

namespace karakuri {

namespace {

class ComeUpJob final : public Job {
public:
    explicit ComeUpJob(BlockPos target) : mTarget(target) {}

    std::string          describe() const override { return fmt::format("come up to y {} near ({},{})", mTarget.y, mTarget.x, mTarget.z); }
    std::unique_ptr<Job> again() const override { return std::make_unique<ComeUpJob>(mTarget); }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mInner) mInner->pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        auto f    = sp.getFeetPos();
        int  feet = (int)std::floor(f.y + 0.1f);
        if (mInner) {
            auto r = mInner->step(sp);
            if (!r.finished()) return JobStep::running();
            mInner.reset();
            if (r.state == JobState::Failed) {
                mWhy = r.reason;
                if (!mClimbing) return nextColumn(sp);
                // A fight takes the bot out of its column, and the way on starts beside it: back into it. One
                // up at 52 in a fortress went down again to the next column's foot at 15.
                if (++mFails <= kClimbFails) return JobStep::running();
                if (feet > kOverLavaSea && feet >= mTarget.y - kNearTop)
                    return JobStep::done(fmt::format("at ({:.0f},{:.0f},{:.0f}), and no farther: {}", std::floor(f.x), (float)feet, std::floor(f.z), mWhy));
                return nextColumn(sp);
            }
            mClimbing = true;
            return JobStep::running();
        }
        if (mClimbing) return climb(sp);
        if (!mSearched) {
            if (feet >= mTarget.y) return JobStep::done("at that height already");
            if (!mSearch) {
                mFrom = feet;
                mSearch.emplace(path::Pos{mTarget.x, mFrom, mTarget.z}, mTarget.y, kRadius);
            }
            BlockWorld w(sp.getDimensionBlockSource(), sp);
            if (!mSearch->step(w, kColumnsPerTick)) return JobStep::running();
            mColumns  = mSearch->best(kTries, kApart);
            mSearched = true;
            mSearch.reset();
            if (mColumns.empty())
                return JobStep::fail(fmt::format("no column of rock within {} blocks of ({},{}) goes up from y {}", kRadius, mTarget.x, mTarget.z, mFrom));
        }
        if (mAt >= mColumns.size()) return JobStep::fail(fmt::format("tried {} columns of rock: {}", mColumns.size(), mWhy));
        auto const& c = mColumns[mAt];
        logger().info("{} comes up at ({},{}) ({} open beside it; column {} of {})", sp.getRealName(), c.x, c.z, c.open, mAt + 1, mColumns.size());
        // Level: let up higher, it would come under the sea's bed and find no way on.
        mInner = makePathTunnel(BlockPos{c.x, mFrom, c.z}, 0.4f, std::max(mFrom, feet) + 2);
        return JobStep::running();
    }

private:
    JobStep nextColumn(SimulatedPlayer& sp) {
        auto const& c = mColumns[mAt];
        logger().info("{} comes up: {} at ({},{}): {}", sp.getRealName(), mClimbing ? "no climb" : "no way to the column", c.x, c.z, mWhy);
        mClimbing = false;
        mFails    = 0;
        mQuiet    = 0;
        mHighest  = -1000;
        ++mAt;
        return JobStep::running();
    }

    // A few blocks up at a time, the column's open sides walled as it goes: skeletons in a cave beside it shot
    // two bots in their climbs from 20 to 8, and the fight took each out of the column into the cave.
    JobStep climb(SimulatedPlayer& sp) {
        auto const& c    = mColumns[mAt];
        auto        feet = feetCell(sp);
        if (feet.y >= mTarget.y)
            return JobStep::done(fmt::format("at ({},{},{}), up a column of rock", feet.x, feet.y, feet.z));
        if (here(feet, c) && sp.isOnGround() && feet.y > mHighest) {
            mHighest = feet.y;
            mFails   = 0;
        }
        BlockWorld w(sp.getDimensionBlockSource(), sp);
        auto       open = [&](int dx, int y, int dz) { return path::canOccupy(w.cell({c.x + dx, y, c.z + dz})); };
        static constexpr std::pair<int, int> kSides[4] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        bool in = here(feet, c);
        if (in && sp.isOnGround() && feet.y > mFrom) {
            // Its feet's row first: what is put at its head stands on that.
            for (int y : {feet.y, feet.y + 1})
                for (auto [dx, dz] : kSides)
                    if (BlockPos at{c.x + dx, y, c.z + dz}; open(dx, y, dz) && mWallTries[{at.x, at.y, at.z}] < 3) {
                        if (mWallWait-- > 0) return JobStep::running();
                        mWallWait = 4;
                        ++mWallTries[{at.x, at.y, at.z}];
                        if (int slot = cheapScaffoldSlot(sp); slot >= 0) placeAgainstNeighbor(sp, at, slot);
                        return JobStep::running();
                    }
        }
        auto closed = [&](int y) { return std::none_of(std::begin(kSides), std::end(kSides), [&](auto const& s) { return open(s.first, y, s.second); }); };
        int opens = feet.y + 1;
        while (opens < feet.y + kAtATime + 3 && closed(opens)) ++opens;
        // Up to under the floor of what it comes out in, a block left over its head.
        int to = std::min({mTarget.y, feet.y + kAtATime, opens - 3});
        if (to <= feet.y) {
            // Out among monsters a bot was dead in four seconds (the middle of a fortress hall, seven to
            // nine wither skeletons and blazes in it): it waits in the rock for them to go.
            if (in && !path::canOccupy(w.cell({c.x, feet.y + 2, c.z})) && monstersAbove(sp) >= kCrowd) {
                if (mQuiet == 0) logger().info("{} comes up: waits under {} monsters at ({},{},{})", sp.getRealName(), monstersAbove(sp), feet.x, feet.y, feet.z);
                if (++mQuiet <= kQuietWait) return JobStep::running();
                if (mAt + 1 < mColumns.size()) {
                    mWhy = "monsters over it";
                    return nextColumn(sp);
                }
            }
            to = feet.y + 1;
        }
        mInner = in ? makePathStraightUp(BlockPos{c.x, to, c.z}) : makePathGoto(BlockPos{c.x, feet.y, c.z}, 0.4f);
        return JobStep::running();
    }

    static bool here(BlockPos const& feet, UpColumn const& c) { return feet.x == c.x && feet.z == c.z; }

    // Monsters after a bot around where it comes out.
    static int monstersAbove(SimulatedPlayer& sp) {
        auto f = sp.getFeetPos();
        AABB box{f - Vec3{kNear, 2, kNear}, f + Vec3{kNear, 9, kNear}};
        int  n = 0;
        for (auto* a : sp.getDimensionBlockSource().getEntities(box, 0.0f))
            if (a && a->isAlive() && hostileTo(*a, sp)) ++n;
        return n;
    }

    static constexpr float kNear = 12;
    static constexpr int   kCrowd = 2, kQuietWait = 45 * 20;
    static constexpr int kRadius = 40, kColumnsPerTick = 100; // about 5 ms
    static constexpr int kTries = 4, kApart = 6;
    static constexpr int kAtATime = 8; // blocks up
    static constexpr int kClimbFails = 3, kNearTop = 12;

    BlockPos                    mTarget;
    int                         mFrom{0};
    std::optional<ColumnSearch> mSearch;
    bool                        mSearched{false}, mClimbing{false};
    std::vector<UpColumn>       mColumns;
    size_t                      mAt{0};
    int                         mQuiet{0}; // ticks it has waited under monsters
    int                         mHighest{-1000};
    int                         mFails{0}; // of the climb in this column, since it was last this high
    int                         mWallWait{0};
    std::map<std::tuple<int, int, int>, int> mWallTries;
    std::string                 mWhy;
    std::unique_ptr<Job>        mInner;
};

} // namespace

std::unique_ptr<Job> makeComeUp(BlockPos target) { return std::make_unique<ComeUpJob>(target); }

} // namespace karakuri
