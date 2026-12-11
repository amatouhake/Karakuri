// The way from where a portal comes out to a Nether fortress (docs/DESIGN.md 8.3, task F): through the rock at
// y 15, in a wide square spiral, until its bricks show.

#include "core/Prospect.h"
#include "core/WayUp.h"
#include "mod/Game.h"
#include "mod/Jobs.h"
#include "mod/Mod.h"
#include "mod/World.h"

#include "mc/server/SimulatedPlayer.h"

#include <cmath>
#include <map>
#include <optional>

namespace karakuri {

namespace {

// How far each bot's search got, by its name: a reflex stops one now and then, and a death sends the bot back to
// the portal. Kept until the server stops.
struct FortressSearch {
    std::optional<ColumnXZ> start;
    int                     leg{1};
    std::optional<ColumnXZ> seen; // a brick
};
std::map<std::string, FortressSearch>& searches() {
    static std::map<std::string, FortressSearch> m;
    return m;
}

class FindFortressJob final : public Job {
public:
    std::string describe() const override { return "find a fortress"; }
    std::string doing() const override { return mDoing; }
    std::unique_ptr<Job> again() const override { return std::make_unique<FindFortressJob>(); }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mInner) mInner->pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        if (mDown) return goDown(sp);
        if ((int)sp.getDimensionId() != 1) return JobStep::fail("fortresses are in the Nether: take the bot through a portal first");
        if (mInner) {
            auto r = mInner->step(sp);
            if (!r.finished()) return JobStep::running();
            mInner.reset();
            mFails = r.state == JobState::Failed ? mFails + 1 : 0;
            if (mFails) mWhy = r.reason;
        }
        auto&    s = searches()[sp.getRealName()];
        BlockPos feet{sp.getFeetPos()};
        ColumnXZ at{feet.x, feet.z};
        if (!s.start) s.start = at;

        auto hits = findBlocks(sp, BlockPattern("nether_brick*"), kLook, 1);
        if (!hits.empty()) {
            auto b = hits.front().pos;
            if (!s.seen) logger().info("{} sees a fortress: ({},{},{}), on leg {}", sp.getRealName(), b.x, b.y, b.z, s.leg);
            s.seen = ColumnXZ{b.x, b.z};
            if (apart(at, *s.seen) <= kNear)
                return JobStep::done(fmt::format("a fortress's bricks at ({},{},{})", b.x, b.y, b.z)).with("found", fmt::format("{},{},{}", b.x, b.y, b.z));
        } else if (s.seen && apart(at, *s.seen) <= 8) {
            s.seen.reset(); // not there after all
        }

        if (mFails >= 3) {
            mFails = 0;
            // On to the next leg's end from here; the legs left out count only once the bot gets there.
            if (s.seen || ++mSkipped >= 3) return JobStep::fail(fmt::format("the way on failed three times running: {}", mWhy));
        }
        if (!s.seen && apart(at, spiralLeg(*s.start, s.leg + mSkipped, kLeg)) <= 8) {
            s.leg += mSkipped + 1;
            mSkipped = 0;
        }
        if (!s.seen && s.leg + mSkipped > kLegs) {
            auto from = *s.start;
            s         = {};
            return JobStep::fail(fmt::format("no fortress in sight on {} legs of {} blocks from ({},{}); asked again it looks around where the bot is", kLegs, kLeg, from.x, from.z));
        }
        if (!hasPickaxe(sp)) return JobStep::fail("no pickaxe left to tunnel with");
        if (feet.y > kOverLavaSea) {
            mDown.emplace(path::Pos{feet.x, kDepth, feet.z}, feet.y, kDownRadius);
            mDoing = "down into the rock";
            return JobStep::running();
        }
        int  leg = s.leg + mSkipped;
        auto to  = s.seen ? *s.seen : spiralLeg(*s.start, leg, kLeg);
        auto on  = std::abs(feet.y - kDepth) > 3 ? at : strideToward(at, to, kStride);
        mDoing   = s.seen ? fmt::format("to the bricks at ({},{})", to.x, to.z) : fmt::format("leg {} of {}, to ({},{})", leg, kLegs, to.x, to.z);
        mInner  = makePathGoto(BlockPos{on.x, kDepth, on.z}, 2.0f);
        return JobStep::running();
    }

private:
    // From over the lava sea down into the rock: a portal comes out over it as well as over land (straight
    // down from there no path was found in 20000 nodes). In a column of rock, as `come_up` goes up in one.
    JobStep goDown(SimulatedPlayer& sp) {
        BlockPos feet{sp.getFeetPos()};
        if (mInner) {
            auto r = mInner->step(sp);
            if (!r.finished()) return JobStep::running();
            mInner.reset();
            if (feet.y <= kOverLavaSea) {
                mDown.reset();
                mColumns.reset();
                return JobStep::running();
            }
            if (r.state == JobState::Failed) {
                mWhy = r.reason;
                logger().info("{} finds no way down at ({},{}): {}", sp.getRealName(), mColumns->at(mAt).x, mColumns->at(mAt).z, mWhy);
                ++mAt;
            }
        } else if (!mColumns) {
            BlockWorld w(sp.getDimensionBlockSource(), sp);
            if (!mDown->step(w, kColumnsPerTick)) return JobStep::running();
            mColumns = mDown->best(4, 6);
            mAt      = 0;
            if (mColumns->empty()) return JobStep::fail(fmt::format("no column of rock within {} blocks goes down past the lava sea", kDownRadius));
        }
        if (mAt >= mColumns->size()) return JobStep::fail(fmt::format("tried {} columns of rock down past the lava sea: {}", mColumns->size(), mWhy));
        auto const& c = mColumns->at(mAt);
        if (feet.x != c.x || feet.z != c.z) {
            mInner = makePathGoto(BlockPos{c.x, feet.y, c.z}, 0.4f);
        } else {
            logger().info("{} goes down into the rock at ({},{})", sp.getRealName(), c.x, c.z);
            mInner = makePathGoto(BlockPos{c.x, kDepth, c.z}, 2.0f);
        }
        return JobStep::running();
    }

    static float apart(ColumnXZ a, ColumnXZ b) { return std::hypot((float)(a.x - b.x), (float)(a.z - b.z)); }
    static bool  hasPickaxe(SimulatedPlayer& sp) {
        for (auto const& [item, n] : carriedCounts(sp))
            if (n > 0 && item.ends_with("_pickaxe")) return true;
        return false;
    }

    static constexpr int   kDepth = 15;  // rock with next to no air or lava in it (VALIDATION.md, "Rock by height")
    static constexpr int   kLook  = 64;
    static constexpr int   kLeg   = 256; // of the patterns scored on a map of fortresses, the one that found most
    static constexpr int   kLegs  = 10;
    static constexpr int   kStride = 48; // as far as a path is planned well
    static constexpr int   kDownRadius = 40, kColumnsPerTick = 100;
    static constexpr float kNear  = 24;  // `come_up` looks for its column within 40

    int                  mFails{0}, mSkipped{0};
    std::optional<ColumnSearch>          mDown; // on the way down from over the lava sea
    std::optional<std::vector<UpColumn>> mColumns;
    size_t                               mAt{0};
    std::string          mWhy, mDoing;
    std::unique_ptr<Job> mInner;
};

} // namespace

std::unique_ptr<Job> makeFindFortress() { return std::make_unique<FindFortressJob>(); }

} // namespace karakuri
