// Tending a field (docs/DESIGN.md 3, farming): ripe crops are taken and planted again, bare
// farmland is planted, dirt is opened with a hoe. What a cell needs is decided in core/Farm.h; the
// hoe and the seeds are used on the block as a player uses them, and the world says whether it
// worked.

#include "mod/Jobs.h"

#include "core/Area.h"
#include "core/Farm.h"
#include "mod/Game.h"
#include "mod/Mod.h"
#include "mod/World.h"

#include "mc/server/SimulatedPlayer.h"
#include "mc/world/actor/player/Inventory.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/level/block/VanillaStates.h"

#include <cmath>
#include <functional>
#include <map>
#include <vector>

namespace karakuri {

namespace {

BlockPos    pos(BlockOffset const& o) { return {o.x, o.y, o.z}; }
BlockOffset up(BlockOffset const& o) { return {o.x, o.y + 1, o.z}; }
Vec3        topOf(BlockOffset const& o) { return {o.x + 0.5f, o.y + 1.0f, o.z + 0.5f}; }

std::string fullName(std::string name) {
    if (!name.empty() && name.find(':') == std::string::npos) name = "minecraft:" + name;
    return name;
}
std::string shortName(std::string const& name) { return name.rfind("minecraft:", 0) == 0 ? name.substr(10) : name; }

bool endsWith(std::string const& s, std::string_view suffix) {
    return s.size() >= suffix.size() && std::string_view(s).substr(s.size() - suffix.size()) == suffix;
}

// The name of the first inventory item that `want` accepts, or empty.
std::string firstItem(Player const& p, std::function<bool(std::string const&)> const& want) {
    auto& inv = p.getInventory();
    for (int i = 0; i < inv.getContainerSize(); ++i)
        if (auto const& it = inv.getItem(i); !it.isNull() && want(it.getTypeName())) return it.getTypeName();
    return {};
}

FieldCell look(BlockSource& region, BlockOffset const& ground) {
    FieldCell c;
    if (!region.getChunkAt(pos(ground))) return c;
    auto const& g = region.getBlock(pos(ground)).getTypeName();
    c.ground = g == "minecraft:farmland" ? FieldGround::Farmland
             : g == "minecraft:dirt" || g == "minecraft:grass_block" ? FieldGround::Tillable : FieldGround::Other;
    if (c.ground == FieldGround::Other) return c;
    auto const& top = region.getBlock(pos(up(ground)));
    if (top.isAir()) {
        c.top = FieldTop::Empty;
    } else if (auto const* crop = cropOfBlock(top.getTypeName())) {
        c.top    = FieldTop::Crop;
        c.ripe   = crop->ripe;
        c.growth = top.getState<int>(VanillaStates::Growth()).value_or(0);
    } else if (classify(top) == path::CellKind::Passable) {
        c.top = FieldTop::Weed;
    }
    return c;
}

// Uses an inventory item on the top of a block (a hoe on dirt, a seed on farmland) and waits for
// the world to show it: `worked` is asked every tick. Walks within reach first.
class UseOnTopJob final : public Job {
public:
    UseOnTopJob(BlockOffset block, std::string item, std::string what, std::function<bool(BlockSource&)> worked)
    : mBlock(block),
      mItem(std::move(item)),
      mWhat(std::move(what)),
      mWorked(std::move(worked)) {}

    std::string describe() const override { return fmt::format("{} ({},{},{})", mWhat, mBlock.x, mBlock.y, mBlock.z); }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mApproach) mApproach->pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        auto& region = sp.getDimensionBlockSource();
        if (mWorked(region)) return JobStep::done();
        if (!withinReach(sp, topOf(mBlock))) {
            if (!mApproach) {
                if (++mWalks > 2) return JobStep::fail("still out of reach after approaching");
                mApproach = makeApproach(pos(mBlock), kReach - 1.0f);
            }
            auto r = mApproach->step(sp);
            if (!r.finished()) return JobStep::running();
            mApproach.reset();
            if (r.state == JobState::Failed) return JobStep::fail("could not get within reach: " + r.reason);
            return JobStep::running();
        }
        mApproach.reset();
        // Item use has a cooldown: a click right after another does nothing. Click for two seconds.
        if (++mClicks > 40) return JobStep::fail(fmt::format("using {} on it changed nothing", shortName(mItem)));
        int slot = bringToHotbar(sp, mItem);
        if (slot < 0) return JobStep::fail(fmt::format("no {} in the inventory", shortName(mItem)));
        sp.setSelectedSlot(slot);
        sp.simulateLookAt(topOf(mBlock), sim::LookDuration::Instant);
        sp.simulateUseItemInSlotOnBlock(slot, pos(mBlock), ScriptModuleMinecraft::ScriptFacing::Up, {0.5f, 1.0f, 0.5f});
        return JobStep::running();
    }

private:
    BlockOffset                       mBlock;
    std::string                       mItem, mWhat;
    std::function<bool(BlockSource&)> mWorked;
    int                               mClicks{0}, mWalks{0};
    std::unique_ptr<Job>              mApproach;
};

class FarmJob final : public Job {
public:
    FarmJob(Box box, std::string seed) : mBox(box), mSeed(fullName(std::move(seed))) {}

    std::string describe() const override {
        return fmt::format("farm ({},{},{}) to ({},{},{}){}", mBox.x1, mBox.y1, mBox.z1, mBox.x2, mBox.y2, mBox.z2,
                           mSeed.empty() ? "" : " with " + shortName(mSeed));
    }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mInner) mInner->pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        if (mBox.volume() > kAreaCells) return JobStep::fail(fmt::format("the box has {} cells; {} at most", mBox.volume(), kAreaCells));
        if (!mSeed.empty() && !cropOfSeed(mSeed)) return JobStep::fail(fmt::format("{} plants no crop (wheat_seeds, carrot, potato, beetroot_seeds)", shortName(mSeed)));
        if (mHeld < 0) mHeld = sp.getSelectedItemSlot();
        if (mLimit > 0 && ++mTicks > mLimit) return finish(sp, "timed out");
        auto& region = sp.getDimensionBlockSource();
        if (mInner) {
            auto r = mInner->step(sp);
            if (!r.finished()) return JobStep::running();
            mInner.reset();
            auto did = mDoing;
            mDoing   = FieldWork::None;
            if (mCollecting) {
                mCollecting = false;
            } else if (r.state == JobState::Failed) {
                mSkip.push_back(mTarget);
                mLastFailure = r.reason;
                if (++mFailures >= 6) return finish(sp, "gave up after 6 cells: " + mLastFailure);
            } else if (did == FieldWork::Harvest) {
                ++mHarvested;
                ++mByCrop[mCrop];
                mInner      = makeCollect(4.0f); // the seeds to plant it again are among the drops
                mCollecting = true;
                return JobStep::running();
            } else if (did == FieldWork::Till) {
                ++mTilled;
            } else if (did == FieldWork::Plant) {
                ++mPlanted;
            }
        }

        auto hoe  = firstItem(sp, [](std::string const& n) { return endsWith(n, "_hoe"); });
        auto seed = !mSeed.empty() ? (hasItem(sp, mSeed) ? mSeed : std::string())
                                   : firstItem(sp, [](std::string const& n) { return cropOfSeed(n) != nullptr; });
        auto      f = sp.getFeetPos();
        BlockOffset bot{(int)std::floor(f.x), (int)std::floor(f.y + 0.5f), (int)std::floor(f.z)};
        // Ripe crops first (their seeds plant the rest), then the nearest cell with anything to do.
        std::optional<BlockOffset> next;
        FieldWork                  work = FieldWork::None;
        long long                  best = 0;
        int                        cells = 0;
        for (int y = mBox.y1; y <= mBox.y2; ++y)
            for (int x = mBox.x1; x <= mBox.x2; ++x)
                for (int z = mBox.z1; z <= mBox.z2; ++z) {
                    BlockOffset g{x, y, z};
                    auto        cell = look(region, g);
                    if (cell.ground == FieldGround::Other) continue;
                    ++cells;
                    auto w = fieldWork(cell, !hoe.empty(), !seed.empty());
                    if (w == FieldWork::None) continue;
                    bool skipped = false;
                    for (auto const& s : mSkip) skipped = skipped || (s.x == x && s.y == y && s.z == z);
                    if (skipped) continue;
                    long long d    = area::dist2(g, bot);
                    bool      ripe = w == FieldWork::Harvest;
                    if (!next || (ripe && work != FieldWork::Harvest) || (ripe == (work == FieldWork::Harvest) && d < best)) {
                        next = g;
                        work = w;
                        best = d;
                    }
                }
        if (mLimit == 0) mLimit = 20 * (120 + 12 * cells);
        if (!next) return finish(sp, "");

        mTarget = *next;
        mDoing  = work;
        auto top = pos(up(mTarget));
        switch (work) {
        case FieldWork::Harvest:
            mCrop  = region.getBlock(top).getTypeName();
            mInner = makeMine(top, false);
            break;
        case FieldWork::Weed:
            mInner = makeMine(top, false);
            break;
        case FieldWork::Till:
            mInner = std::make_unique<UseOnTopJob>(mTarget, hoe, "till", [g = pos(mTarget)](BlockSource& r) {
                return r.getBlock(g).getTypeName() == "minecraft:farmland";
            });
            break;
        case FieldWork::Plant:
            mInner = std::make_unique<UseOnTopJob>(mTarget, seed, "plant", [top](BlockSource& r) {
                return cropOfBlock(r.getBlock(top).getTypeName()) != nullptr;
            });
            break;
        case FieldWork::None:
            break;
        }
        return JobStep::running();
    }

private:
    JobStep finish(SimulatedPlayer& sp, std::string why) {
        if (mInner) mInner->cancel(sp);
        mInner.reset();
        if (mHeld >= 0) sp.setSelectedSlot(mHeld);
        // The field as it is now, read from the world.
        auto& region  = sp.getDimensionBlockSource();
        int   growing = 0, ripe = 0, bare = 0, untilled = 0;
        for (int y = mBox.y1; y <= mBox.y2; ++y)
            for (int x = mBox.x1; x <= mBox.x2; ++x)
                for (int z = mBox.z1; z <= mBox.z2; ++z) {
                    auto c = look(region, {x, y, z});
                    if (c.ground == FieldGround::Other || c.top == FieldTop::Blocked) continue;
                    if (c.top == FieldTop::Crop) ++(c.growth >= c.ripe ? ripe : growing);
                    else if (c.ground == FieldGround::Farmland) ++bare;
                    else ++untilled;
                }
        auto msg = fmt::format("harvested {}, tilled {}, planted {}; the field has {} growing", mHarvested, mTilled, mPlanted, growing);
        if (ripe > 0) msg += fmt::format(", {} ripe", ripe);
        if (bare > 0) msg += fmt::format(", {} farmland bare", bare);
        if (untilled > 0) msg += fmt::format(", {} dirt or grass not tilled", untilled);
        if ((bare > 0 || untilled > 0) && why.empty() && mSkip.empty()) {
            bool noSeed = mSeed.empty() ? firstItem(sp, [](std::string const& n) { return cropOfSeed(n) != nullptr; }).empty() : !hasItem(sp, mSeed);
            msg += noSeed ? " (nothing left to plant)" : " (no hoe)";
        }
        if (why.empty() && !mSkip.empty()) why = mLastFailure;
        if (!why.empty()) msg += ": " + why;
        // Failed only when a cell it tried did not work: a field left bare for want of seeds is a
        // finished job with that said.
        auto r = !mSkip.empty() || !why.empty() ? JobStep::fail(msg) : JobStep::done(msg);
        r.facts.emplace_back("harvested", std::to_string(mHarvested));
        r.facts.emplace_back("tilled", std::to_string(mTilled));
        r.facts.emplace_back("planted", std::to_string(mPlanted));
        r.facts.emplace_back("growing", std::to_string(growing));
        r.facts.emplace_back("ripe", std::to_string(ripe));
        r.facts.emplace_back("bare", std::to_string(bare + untilled));
        for (auto const& [name, n] : mByCrop) r.facts.emplace_back("harvested:" + name, std::to_string(n));
        return r;
    }

    Box                        mBox;
    std::string                mSeed; // full name; empty: whatever seed the bot has
    int                        mHeld{-1};
    int                        mLimit{0};
    int                        mHarvested{0}, mTilled{0}, mPlanted{0}, mFailures{0};
    bool                       mCollecting{false};
    FieldWork                  mDoing{FieldWork::None};
    BlockOffset                mTarget{};
    std::string                mCrop, mLastFailure;
    std::map<std::string, int> mByCrop;
    std::vector<BlockOffset>   mSkip;
    std::unique_ptr<Job>       mInner;
};

} // namespace

std::unique_ptr<Job> makeFarm(BlockPos a, BlockPos b, std::string seed) {
    return std::make_unique<FarmJob>(boxBetween({a.x, a.y, a.z}, {b.x, b.y, b.z}), std::move(seed));
}

} // namespace karakuri
