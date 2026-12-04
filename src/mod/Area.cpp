// Work over a box of blocks: clear it, fill it (docs/DESIGN.md 7). Each is mine or place in a
// loop, in the order core/Area.h gives; what is left is read from the world when the job ends.

#include "mod/Jobs.h"

#include "core/Area.h"
#include "mod/Game.h"
#include "mod/Mod.h"
#include "mod/World.h"

#include "mc/server/SimulatedPlayer.h"
#include "mc/world/level/BlockSource.h"

#include <cmath>
#include <map>
#include <vector>

namespace karakuri {

namespace {

using path::CellKind;

BlockOffset off(BlockPos const& p) { return {p.x, p.y, p.z}; }
BlockPos    pos(BlockOffset const& o) { return {o.x, o.y, o.z}; }

// The cell the bot's feet are in, as place counts it (half a block up: a bot on a slab).
BlockOffset feetOf(SimulatedPlayer& sp) {
    auto f = sp.getFeetPos();
    return {(int)std::floor(f.x), (int)std::floor(f.y + 0.5f), (int)std::floor(f.z)};
}

std::string boxText(Box const& b) { return fmt::format("({},{},{}) to ({},{},{})", b.x1, b.y1, b.z1, b.x2, b.y2, b.z2); }

std::string shortName(std::string const& name) { return name.rfind("minecraft:", 0) == 0 ? name.substr(10) : name; }

template <class F>
void eachCell(Box const& b, F&& f) {
    for (int y = b.y1; y <= b.y2; ++y)
        for (int x = b.x1; x <= b.x2; ++x)
            for (int z = b.z1; z <= b.z2; ++z) f(BlockOffset{x, y, z});
}

bool has(std::vector<BlockOffset> const& v, BlockOffset const& p) {
    for (auto const& o : v)
        if (o.x == p.x && o.y == p.y && o.z == p.z) return true;
    return false;
}

class ClearAreaJob final : public Job {
public:
    explicit ClearAreaJob(Box box) : mBox(box) {}

    std::string describe() const override { return "clear " + boxText(mBox); }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mInner) mInner->pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        if (mBox.volume() > kAreaCells) return JobStep::fail(fmt::format("the box has {} cells; {} at most", mBox.volume(), kAreaCells));
        if (mHeld < 0) mHeld = sp.getSelectedItemSlot();
        if (mLimit > 0 && ++mTicks > mLimit) return finish(sp, "timed out");
        if (mInner) {
            auto r = mInner->step(sp);
            if (!r.finished()) return JobStep::running();
            mInner.reset();
            if (mCollecting) {
                // Not the end yet: the walk to the drops may have put a block of its own in the box
                // (seen: a pit left with one dirt in it, "path placed 1 dirt"). Look again.
                mCollecting = false;
            } else if (r.state == JobState::Done) {
                ++mBroken;
                ++mByType[mBlock];
            } else {
                mSkip.push_back(mTarget);
                mLastFailure = r.reason;
                if (++mFailures >= 6) return finish(sp, "gave up after 6 blocks it could not break: " + mLastFailure);
            }
        }
        auto scan = look(sp);
        if (mLimit == 0) mLimit = 20 * (120 + 8 * (int)scan.blocks.size()); // about 8 s a block, and a start
        int i = nextToClear(scan.blocks, feetOf(sp));
        if (i < 0) {
            if (mBroken == 0 || mCollected) return finish(sp, "");
            mInner      = makeCollect(12.0f); // the drops lie where the blocks were
            mCollecting = mCollected = true;
            return JobStep::running();
        }
        mTarget = scan.blocks[i];
        mBlock  = blockName(sp.getDimensionBlockSource(), pos(mTarget));
        // Clearing is for the space, not the drops: stone goes by hand too, as it does for a player.
        mInner = makeMine(pos(mTarget), false);
        return JobStep::running();
    }

private:
    struct Scan {
        std::vector<BlockOffset> blocks; // to break, the ones given up on left out
        int                      left{0};  // cells that are not air
        int                      fixed{0}; // of those, water, lava and what cannot be broken or is not loaded
    };

    Scan look(SimulatedPlayer& sp) const {
        Scan       s;
        BlockWorld w(sp.getDimensionBlockSource(), sp);
        eachCell(mBox, [&](BlockOffset const& c) {
            auto cell = w.cell({c.x, c.y, c.z});
            if (cell.kind == CellKind::Air) return;
            ++s.left;
            if (cell.kind == CellKind::Unknown || cell.kind == CellKind::Water || cell.kind == CellKind::Danger || cell.breakTicks < 0) {
                ++s.fixed;
                return;
            }
            if (!has(mSkip, c)) s.blocks.push_back(c);
        });
        return s;
    }

    JobStep finish(SimulatedPlayer& sp, std::string why) {
        if (mInner) mInner->cancel(sp);
        mInner.reset();
        if (mHeld >= 0) sp.setSelectedSlot(mHeld);
        auto scan = look(sp);
        int  open = scan.left - scan.fixed; // what a bot could still break
        auto msg  = fmt::format("cleared {} block{}", mBroken, mBroken == 1 ? "" : "s");
        if (scan.fixed > 0) msg += fmt::format("; {} left that it does not break (water, lava, bedrock)", scan.fixed);
        if (open > 0) msg += fmt::format("; {} still there", open);
        if (why.empty() && open > 0) why = mLastFailure;
        if (!why.empty()) msg += ": " + why;
        auto r = open > 0 ? JobStep::fail(msg) : JobStep::done(msg);
        r.facts.emplace_back("cleared", std::to_string(mBroken));
        r.facts.emplace_back("left", std::to_string(scan.left));
        for (auto const& [name, n] : mByType) r.facts.emplace_back("broke:" + name, std::to_string(n));
        return r;
    }

    Box                        mBox;
    int                        mHeld{-1}; // the hotbar slot selected when the job started
    int                        mLimit{0};
    int                        mBroken{0}, mFailures{0};
    bool                       mCollecting{false}, mCollected{false};
    BlockOffset                mTarget{};
    std::string                mBlock, mLastFailure;
    std::map<std::string, int> mByType;
    std::vector<BlockOffset>   mSkip;
    std::unique_ptr<Job>       mInner;
};

class FillAreaJob final : public Job {
public:
    FillAreaJob(Box box, std::string item) : mBox(box), mItem(std::move(item)) {
        if (mItem.find(':') == std::string::npos) mItem = "minecraft:" + mItem;
    }

    std::string describe() const override { return fmt::format("fill {} with {}", boxText(mBox), shortName(mItem)); }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mInner) mInner->pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        if (mBox.volume() > kAreaCells) return JobStep::fail(fmt::format("the box has {} cells; {} at most", mBox.volume(), kAreaCells));
        if (mHeld < 0) {
            mHeld   = sp.getSelectedItemSlot();
            mAnchor = feetOf(sp);
        }
        if (mLimit > 0 && ++mTicks > mLimit) return finish(sp, "timed out");
        if (mInner) {
            auto r = mInner->step(sp);
            if (!r.finished()) return JobStep::running();
            mInner.reset();
            auto doing = mDoing;
            mDoing     = Doing::Nothing;
            if (doing == Doing::Moving && r.state == JobState::Failed) return finish(sp, "could not step out of the cells left to fill: " + r.reason);
            if (doing == Doing::Placing && r.state == JobState::Done) ++mPlaced;
            if (doing != Doing::Moving && r.state == JobState::Failed) {
                mSkip.push_back(mTarget);
                mLastFailure = r.reason;
                if (++mFailures >= 6) return finish(sp, "gave up after 6 cells it could not fill: " + mLastFailure);
            }
        }
        auto scan = look(sp);
        if (mLimit == 0) mLimit = 20 * (120 + 8 * (int)scan.cells.size());
        auto pick = nextToFill(scan.cells, mAnchor, bodyOf(sp));
        // Cells given up on get another turn once the rest is done: the bot has moved since, and
        // most of them failed because it was in the way (seen: the last cell of a pit, beside the
        // bot that had just stepped out of it, 5 times of 5).
        if ((pick.what == FillPick::Done || pick.what == FillPick::Stuck) && !mSkip.empty() && mRounds < 2) {
            ++mRounds;
            mSkip.clear();
            mFailures = 0;
            return JobStep::running();
        }
        switch (pick.what) {
        case FillPick::Done:
            return finish(sp, "");
        case FillPick::Stuck:
            return finish(sp, "nothing solid next to the cells left to place against");
        case FillPick::MoveOff: {
            auto to = standNearby(sp);
            if (!to) return finish(sp, "the bot stands in the cells left and has nowhere to step to");
            if (++mMoves > 64) return finish(sp, "kept standing in the cells left");
            mInner = makePathGoto(pos(*to));
            mDoing = Doing::Moving;
            return JobStep::running();
        }
        case FillPick::Place:
            break;
        }
        mTarget = scan.cells[pick.index].at;
        if (!isAir(sp.getDimensionBlockSource(), pos(mTarget))) {
            // A plant in the cell: a player's block replaces it, place wants the cell empty.
            mInner = makeMine(pos(mTarget), false);
            mDoing = Doing::Breaking;
            return JobStep::running();
        }
        if (!hasItem(sp, mItem)) return finish(sp, fmt::format("out of {}", shortName(mItem)));
        mInner = makePlace(pos(mTarget), mItem);
        mDoing = Doing::Placing;
        return JobStep::running();
    }

private:
    enum class Doing { Nothing, Placing, Breaking, Moving };

    struct Scan {
        std::vector<FillCell> cells; // empty cells, the ones given up on left out
        int                   open{0};  // empty cells in all
        int                   water{0}; // cells of water or lava: not filled
    };

    Scan look(SimulatedPlayer& sp) const {
        Scan       s;
        auto&      region = sp.getDimensionBlockSource();
        BlockWorld w(region, sp);
        static constexpr BlockOffset sides[] = {{0, -1, 0}, {1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, 1, 0}};
        eachCell(mBox, [&](BlockOffset const& c) {
            auto kind = w.cell({c.x, c.y, c.z}).kind;
            if (kind == CellKind::Water || kind == CellKind::Danger) ++s.water;
            if (kind != CellKind::Air && kind != CellKind::Passable) return;
            ++s.open;
            if (has(mSkip, c)) return;
            bool supported = false;
            for (auto const& d : sides)
                if (isSolid(region, {c.x + d.x, c.y + d.y, c.z + d.z})) supported = true;
            s.cells.push_back({c, supported});
        });
        return s;
    }

    // The columns the body reaches into (0.3 to each side, and a little for a body still moving).
    static BotBody bodyOf(SimulatedPlayer& sp) {
        auto  f = sp.getFeetPos();
        float r = 0.35f;
        return {(int)std::floor(f.x - r), (int)std::floor(f.x + r), (int)std::floor(f.z - r), (int)std::floor(f.z + r), (int)std::floor(f.y + 0.5f)};
    }

    // A place to stand within a few blocks, away from the bot's own columns: the nearest, on its
    // own level before a step up (the layer just filled is the floor beside a bot in the last
    // hole) or down.
    std::optional<BlockOffset> standNearby(SimulatedPlayer& sp) const {
        BlockWorld w(sp.getDimensionBlockSource(), sp);
        auto       feet = feetOf(sp);
        auto       open = [&](BlockOffset const& c) {
            auto k = w.cell({c.x, c.y, c.z}).kind;
            return k == CellKind::Air || k == CellKind::Passable;
        };
        // Two columns away at least: a body is 0.6 wide, and from the middle of the next column's
        // edge it reaches into the cell it has just left, where nothing can then be placed.
        static constexpr int rise[] = {0, 1, -1, 2, -2};
        for (int r = 2; r <= 5; ++r)
            for (int dy : rise)
                for (int dx = -r; dx <= r; ++dx)
                    for (int dz = -r; dz <= r; ++dz) {
                        if (std::abs(dx) + std::abs(dz) != r) continue;
                        BlockOffset p{feet.x + dx, feet.y + dy, feet.z + dz};
                        if (open(p) && open({p.x, p.y + 1, p.z}) && path::canStandOn(w.cell({p.x, p.y - 1, p.z}))) return p;
                    }
        return std::nullopt;
    }

    JobStep finish(SimulatedPlayer& sp, std::string why) {
        if (mInner) mInner->cancel(sp);
        mInner.reset();
        if (mHeld >= 0) sp.setSelectedSlot(mHeld);
        auto scan = look(sp);
        auto msg  = fmt::format("placed {} {}", mPlaced, shortName(mItem));
        if (scan.open > 0) msg += fmt::format("; {} cell{} still empty", scan.open, scan.open == 1 ? "" : "s");
        if (scan.water > 0) msg += fmt::format("; {} of water or lava left as they are", scan.water);
        if (why.empty() && scan.open > 0) why = mLastFailure;
        if (!why.empty()) msg += ": " + why;
        auto r = scan.open > 0 ? JobStep::fail(msg) : JobStep::done(msg);
        r.facts.emplace_back("filled", std::to_string(mPlaced));
        r.facts.emplace_back("left", std::to_string(scan.open));
        if (scan.water > 0) r.facts.emplace_back("water", std::to_string(scan.water));
        return r;
    }

    Box                      mBox;
    std::string              mItem;
    BlockOffset              mAnchor{}; // where the bot stood when the job started
    int                      mHeld{-1};
    int                      mLimit{0};
    int                      mPlaced{0}, mFailures{0}, mMoves{0}, mRounds{0};
    Doing                    mDoing{Doing::Nothing};
    BlockOffset              mTarget{};
    std::string              mLastFailure;
    std::vector<BlockOffset> mSkip;
    std::unique_ptr<Job>     mInner;
};

} // namespace

std::unique_ptr<Job> makeClearArea(BlockPos a, BlockPos b) { return std::make_unique<ClearAreaJob>(boxBetween(off(a), off(b))); }
std::unique_ptr<Job> makeFillArea(BlockPos a, BlockPos b, std::string item) {
    return std::make_unique<FillAreaJob>(boxBetween(off(a), off(b)), std::move(item));
}

} // namespace karakuri
