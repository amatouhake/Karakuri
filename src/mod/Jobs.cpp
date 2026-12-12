#include "mod/Jobs.h"

#include "core/Flee.h"
#include "core/Ledge.h"
#include "core/Niche.h"
#include "core/Obtain.h"
#include "core/Pack.h"
#include "core/Prospect.h"
#include "core/Reflex.h"
#include "mod/BotManager.h"
#include "mod/Game.h"
#include "mod/Mod.h"
#include "mod/World.h"

#include "ll/api/service/Bedrock.h"

#include "mc/scripting/modules/gametest/ScriptNavigationResult.h"
#include "mc/server/SimulatedPlayer.h"
#include "mc/world/actor/ActorCategory.h"
#include "mc/world/actor/item/ItemActor.h"
#include "mc/world/actor/player/Inventory.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/phys/AABB.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <vector>

namespace karakuri {

void Job::pause(SimulatedPlayer& sp) {
    sp.simulateStopMoving();
    sp.simulateStopDestroyingBlock();
    sp.simulateStopUsingItem();
    mStarted = false;
}

namespace {

Vec3 center(BlockPos const& p) { return {p.x + 0.5f, p.y + 0.5f, p.z + 0.5f}; }

// Walks within reach of `pos` first when needed. Returns a step to hand back while approaching
// (or its failure), or nothing once the block is within reach.
std::optional<JobStep> approach(SimulatedPlayer& sp, std::unique_ptr<Job>& job, BlockPos const& pos) {
    if (withinReach(sp, center(pos))) {
        job.reset();
        return std::nullopt;
    }
    if (!job) job = makeApproach(pos, kReach - 1.0f);
    auto r = job->step(sp);
    if (!r.finished()) return JobStep::running();
    job.reset();
    if (r.state == JobState::Failed) return JobStep::fail("could not get within reach: " + r.reason);
    if (!withinReach(sp, center(pos))) return JobStep::fail("still out of reach after approaching");
    return std::nullopt;
}

class MineJob final : public Job {
public:
    MineJob(BlockPos pos, bool needDrop) : mPos(pos), mNeedDrop(needDrop) {}

    std::string describe() const override { return fmt::format("mine ({},{},{})", mPos.x, mPos.y, mPos.z); }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mApproach) mApproach->pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        auto& region = sp.getDimensionBlockSource();
        if (!mStarted) {
            if (isAir(region, mPos)) return mBlock.empty() ? JobStep::fail("block is air") : JobStep::done();
            if (auto r = approach(sp, mApproach, mPos); r) return *r;
            mBlock = blockName(region, mPos);
            // Same rules as players: a block that needs a proper tool drops nothing without one,
            // so refuse instead of breaking it for nothing.
            int slot = mNeedDrop ? harvestSlot(sp, region.getBlock(mPos)) : bestToolSlot(sp, region.getBlock(mPos));
            // The tool may be in the pack: a crafted pickaxe lands there when the hotbar is full
            // (seen: a wooden pickaxe in slot 9 and "none in the hotbar").
            if (slot < 0) {
                if (auto packed = packedHarvestTool(sp, region.getBlock(mPos)); !packed.empty() && bringToHotbar(sp, packed) >= 0)
                    slot = harvestSlot(sp, region.getBlock(mPos));
            }
            if (slot < 0) return JobStep::fail(fmt::format("{} needs a better tool to drop anything; the bot has none", mBlock));
            sp.setSelectedSlot(slot);
            sp.simulateLookAt(center(mPos), sim::LookDuration::Instant);
            if (!sp.simulateDestroyBlock(mPos, faceToward(mPos, sp.getEyePos())))
                return JobStep::fail("engine refused to start breaking");
            mStarted = true;
        }
        if (blockName(region, mPos) != mBlock) {
            BotManager::instance().noteBroke(sp, false);
            return JobStep::done(fmt::format("broke {}", mBlock)).with("broke", mBlock);
        }
        if (!withinReach(sp, center(mPos))) {
            sp.simulateStopDestroyingBlock();
            return JobStep::fail("moved out of reach");
        }
        // Stone by hand takes 150 ticks; obsidian with a diamond pickaxe about 190.
        if (++mTicks > 20 * 30) {
            sp.simulateStopDestroyingBlock();
            return JobStep::fail("timed out");
        }
        if (!sp.isSimulatingDestroyingBlock()) mStarted = false; // knocked out of it: start again
        return JobStep::running();
    }

private:
    BlockPos             mPos;
    bool                 mNeedDrop;
    std::string          mBlock;
    std::unique_ptr<Job> mApproach;
};

class PlaceJob final : public Job {
public:
    PlaceJob(BlockPos pos, std::string item) : mPos(pos), mItem(std::move(item)) {}

    std::string describe() const override { return fmt::format("place ({},{},{})", mPos.x, mPos.y, mPos.z); }

    JobStep step(SimulatedPlayer& sp) override {
        auto& region = sp.getDimensionBlockSource();
        if (mClicked) {
            // The engine reports success even when nothing was placed, so check the world.
            if (!isAir(region, mPos)) return JobStep::done(fmt::format("placed {}", blockName(region, mPos)));
            // A click right after another one places nothing (seen: of blocks placed tick after tick,
            // the third and those after it; item use has a cooldown of 10 ticks). Click again for a second.
            if (++mClicks > 20) return JobStep::fail("nothing was placed (something may be in the way)");
            mClicked = false;
        }
        // With an item named, that one is placed, whatever the walk here left in the hand (a path
        // selects tools and scaffold blocks).
        if (mItem.empty() ? sp.getSelectedItem().isNull() : !hasItem(sp, mItem))
            return JobStep::fail(mItem.empty() ? "nothing in hand" : fmt::format("no {} in the inventory", mItem));
        // Unnamed, the block in hand now, and its slot: a path on the way may bring scaffold up into the
        // selected slot, and another stack of the same name (a shulker box, filled otherwise) may come first.
        if (mItem.empty()) {
            mItem = sp.getSelectedItem().getTypeName();
            mSlot = sp.getSelectedItemSlot();
        }
        if (!isAir(region, mPos)) return JobStep::fail(fmt::format("occupied by {}", blockName(region, mPos)));
        if (auto r = approach(sp, mApproach, mPos); r) return *r;
        {
            auto f = sp.getFeetPos();
            int  fx = (int)std::floor(f.x), fy = (int)std::floor(f.y + 0.5f), fz = (int)std::floor(f.z);
            if (fx == mPos.x && fz == mPos.z && (fy == mPos.y || fy + 1 == mPos.y))
                return JobStep::fail("the bot is standing in that spot");
        }

        // Click a solid neighbor on the face that points at the target.
        using F = ScriptModuleMinecraft::ScriptFacing;
        struct Side {
            BlockPos off;
            F        face;
        };
        static constexpr Side sides[] = {
            {{0, -1, 0}, F::Up},
            {{0, 1, 0}, F::Down},
            {{1, 0, 0}, F::West},
            {{-1, 0, 0}, F::East},
            {{0, 0, 1}, F::North},
            {{0, 0, -1}, F::South},
        };
        for (auto const& s : sides) {
            BlockPos n{mPos.x + s.off.x, mPos.y + s.off.y, mPos.z + s.off.z};
            if (!isSolid(region, n)) continue;
            Vec3 hit{0.5f - s.off.x * 0.5f, 0.5f - s.off.y * 0.5f, 0.5f - s.off.z * 0.5f};
            if (!mItem.empty()) {
                auto const& held = mSlot >= 0 ? sp.getInventory().getItem(mSlot) : ItemStack::EMPTY_ITEM();
                int         slot = !held.isNull() && held.getTypeName() == mItem ? mSlot : bringToHotbar(sp, mItem);
                if (slot < 0) return JobStep::fail(fmt::format("no {} in the inventory", mItem));
                sp.setSelectedSlot(slot);
            }
            sp.simulateLookAt(center(mPos), sim::LookDuration::Instant);
            sp.simulateUseItemInSlotOnBlock(sp.getSelectedItemSlot(), n, s.face, hit);
            mClicked = true; // survives pause(): a reflex between click and check must not hide the result
            return JobStep::running();
        }
        return JobStep::fail("no solid block next to the target to place against");
    }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mApproach) mApproach->pause(sp);
    }

private:
    BlockPos             mPos;
    std::string          mItem; // full name of the item to place; empty: whatever is in the hand
    int                  mSlot{-1}; // the hotbar slot it was in, when it was taken from the hand
    bool                 mClicked{false};
    int                  mClicks{0};
    std::unique_ptr<Job> mApproach;
};

class EatJob final : public Job {
public:
    std::string describe() const override { return "eat"; }

    JobStep step(SimulatedPlayer& sp) override {
        if (!mStarted) {
            int slot = foodToHotbar(sp);
            if (slot < 0) return JobStep::fail("no food");
            sp.setSelectedSlot(slot);
            mHunger = hunger(sp);
            mCount  = sp.getSelectedItem().mCount;
            // Refused the tick a bow is let go or the slot changes (seen in the dragon fight): again
            // a few ticks on, with nothing else in use.
            if (!sp.simulateUseItem()) {
                sp.simulateStopUsingItem();
                if (++mRefusals > 5) return JobStep::fail("engine refused to use the item");
                return JobStep::running();
            }
            mStarted = true;
            mTicks   = 0;
        }
        if (hunger(sp) > mHunger || sp.getSelectedItem().mCount < mCount || sp.getSelectedItem().isNull()) {
            sp.simulateStopUsingItem();
            return JobStep::done(fmt::format("hunger {:.0f}", hunger(sp)));
        }
        // Eating takes 32 ticks.
        if (++mTicks > 60) {
            sp.simulateStopUsingItem();
            return JobStep::fail("did not finish eating");
        }
        return JobStep::running();
    }

private:
    float mHunger{0};
    int   mCount{0}, mRefusals{0};
};

// A potion of fire resistance taken, done once the effect is on: a splash one thrown straight down,
// at the feet, works at once; one drunk takes 32 ticks. In a fortress with the effect given by a
// command, 3 of 4 bots came back with all their rods where none had (VALIDATION.md 2026-12-10).
class FireResistanceJob final : public Job {
public:
    std::string describe() const override { return "take a potion of fire resistance"; }
    bool        committed() const override { return mStarted; }

    JobStep step(SimulatedPlayer& sp) override {
        if (fireResistant(sp)) {
            sp.simulateStopUsingItem();
            return JobStep::done("fire resistance on");
        }
        if (++mTicks > 80) {
            sp.simulateStopUsingItem();
            return JobStep::fail("the potion took no effect");
        }
        if (mStarted) return JobStep::running();
        bool splash = false;
        int  slot   = slotToHotbar(sp, fireResistanceSlot(sp, &splash));
        if (slot < 0) return JobStep::fail("no potion of fire resistance");
        sp.setSelectedSlot(slot);
        // The look is applied on the player's own tick: thrown once the view points down.
        if (splash && sp.getViewVector().y > -0.8f) {
            auto f = sp.getFeetPos();
            sp.simulateLookAt(Vec3{f.x, f.y - 1.0f, f.z}, sim::LookDuration::Instant);
            return JobStep::running();
        }
        if (!sp.simulateUseItem()) {
            sp.simulateStopUsingItem();
            if (++mRefusals > 5) return JobStep::fail("engine refused to use the potion");
            return JobStep::running();
        }
        mStarted = true;
        return JobStep::running();
    }

private:
    bool mStarted{false};
    int  mTicks{0}, mRefusals{0};
};

// A milk bucket drunk against the Wither, done once the effect is off (32 ticks).
class MilkJob final : public Job {
public:
    std::string describe() const override { return "drink milk"; }

    JobStep step(SimulatedPlayer& sp) override {
        if (!sp.getEffect(20u)) {
            sp.simulateStopUsingItem();
            return JobStep::done("the Wither is off");
        }
        if (++mTicks > 60) {
            sp.simulateStopUsingItem();
            return JobStep::fail("the milk took no effect");
        }
        if (mStarted) return JobStep::running();
        auto& inv  = sp.getInventory();
        int   slot = -1;
        for (int i = 0; i < inv.getContainerSize() && slot < 0; ++i)
            if (!inv.getItem(i).isNull() && inv.getItem(i).getTypeName() == "minecraft:milk_bucket") slot = i;
        slot = slotToHotbar(sp, slot);
        if (slot < 0) return JobStep::fail("no milk");
        sp.simulateStopMoving();
        sp.setSelectedSlot(slot);
        if (!sp.simulateUseItem()) {
            sp.simulateStopUsingItem();
            // Refused for the first quarter of a second after a dig-in, six times of ten.
            if (++mRefusals > 25) return JobStep::fail("engine refused to drink");
            return JobStep::running();
        }
        mStarted = true;
        return JobStep::running();
    }

private:
    bool mStarted{false};
    int  mTicks{0}, mRefusals{0};
};

class CollectJob final : public Job {
public:
    explicit CollectJob(float radius, std::string leaveOn = {}, std::vector<BlockPos> around = {}, bool leaveRubble = false)
    : mRadius(radius), mLeaveOn(leaveOn), mAround(std::move(around)), mLeaveRubble(leaveRubble) {}

    std::string describe() const override { return fmt::format("collect items within {:.0f}", mRadius); }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mWalk) mWalk->pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        if (++mTicks > 20 * 90) return JobStep::fail(fmt::format("timed out after {} pickup attempts", mPicked));
        if (mWalk) {
            auto r = mWalk->step(sp);
            if (!r.finished()) return JobStep::running();
            mWalk.reset();
            if (r.state == JobState::Failed) mSkipped.push_back(mTarget); // unreachable: try others
            mSettle = 10; // give the pickup a moment
            return JobStep::running();
        }
        if (mSettle > 0) {
            --mSettle;
            return JobStep::running();
        }
        auto* item = nearestItem(sp);
        if (!item) {
            sp.simulateStopMoving();
            return JobStep::done(fmt::format("{} item stacks left behind", mSkipped.size())).with("left_behind", std::to_string(mSkipped.size()));
        }
        ++mPicked;
        // Still there after walking up to it: standing next to an item does not always pick it up (one
        // in the hole its block left, a step below). Step into its cell, and leave it if that fails too:
        // walking up to the same item again and again ran the job to its time limit.
        auto id = item->getOrCreateUniqueID();
        mTries  = id == mTarget ? mTries + 1 : 0;
        mTarget = id;
        if (mTries >= 2) {
            mSkipped.push_back(id);
            return JobStep::running();
        }
        mWalk = makePathGoto(restCell(sp, *item), mTries == 0 ? 1.0f : 0.0f);
        return JobStep::running();
    }

private:
    // The cell an item lies in, or the one it is falling to: a drop is gone for the moment its block
    // breaks, and one still in the air was walked to where it was then (seen: a pillar of five to a
    // log's drop two blocks over a branch, which it came to rest on).
    static BlockPos restCell(SimulatedPlayer& sp, Actor const& item) {
        auto     f = item.getPosition();
        BlockPos c{(int)std::floor(f.x), (int)std::floor(f.y + 0.1f), (int)std::floor(f.z)};
        auto&    region = sp.getDimensionBlockSource();
        for (int i = 0; i < 16 && isAir(region, {c.x, c.y - 1, c.z}); ++i) --c.y;
        return c;
    }

    Actor* nearestItem(SimulatedPlayer& sp) {
        auto  c = sp.getPosition();
        AABB  box{c - Vec3{mRadius, mRadius, mRadius}, c + Vec3{mRadius, mRadius, mRadius}};
        Actor* best  = nullptr;
        float  bestD = mRadius;
        bool   crowded = mLeaveRubble && packCrowded(sp);
        for (auto* a : sp.getDimensionBlockSource().getEntities(box, 0.0f)) {
            if (!a || a->getTypeName() != "minecraft:item") continue;
            if (crowded && isRubble(static_cast<ItemActor*>(a)->item().getTypeName())) continue;
            auto id = a->getOrCreateUniqueID();
            if (std::find(mSkipped.begin(), mSkipped.end(), id) != mSkipped.end()) continue;
            if (!mAround.empty()) {
                auto p    = a->getPosition();
                bool ours = false;
                for (auto const& b : mAround)
                    ours = ours || (p.x >= b.x - 2.0f && p.x <= b.x + 3.0f && p.z >= b.z - 2.0f && p.z <= b.z + 3.0f && p.y >= b.y - 8.0f && p.y <= b.y + 1.5f);
                if (!ours) continue;
            }
            if (!mLeaveOn.empty()) {
                auto rest = restCell(sp, *a);
                if (rest.y >= (int)std::floor(sp.getFeetPos().y + 0.5f) + 2
                    && mLeaveOn.matches(blockName(sp.getDimensionBlockSource(), {rest.x, rest.y - 1, rest.z})))
                    continue;
            }
            float d = a->getPosition().distanceTo(c);
            if (d <= bestD) {
                bestD = d;
                best  = a;
            }
        }
        return best;
    }

    float                      mRadius;
    // Items lying on one of these blocks over the bot's head are left where they are: the job that
    // asked is about to break the block, and the item comes down with it. Not those at its feet or
    // under it: every drop of a dig lies on the next block to dig (seen: left to the end, they took
    // 9 to 13 blocks broken by the paths to them, and one bot ended four down with no way up).
    BlockPattern               mLeaveOn;
    // The blocks whose drops this collect is for: an item is gone for only where one of them drops
    // (two blocks around it and down to eight under it). Empty: every item in the radius (seen: a
    // dig for stone, and seven blocks pillared out of the pit to saplings a tree had shed).
    std::vector<BlockPos>      mAround;
    bool                       mLeaveRubble;
    int                        mPicked{0};
    int                        mTries{0}; // walks to the current target that did not pick it up
    int                        mSettle{0};
    ActorUniqueID              mTarget{};
    std::vector<ActorUniqueID> mSkipped;
    std::unique_ptr<Job>       mWalk;
};

// find_blocks, mine and collect_items in a loop: what an agent otherwise spends three calls per
// block on (the drops are picked up once for a run of blocks). The blocks are taken in shells around where the job started, and within a shell the
// nearest to the bot (core/BlockMatch.h, nextToGather): the block under a bot's feet is always its
// nearest, so a search that followed the bot dug a shaft (seen: 16 stone, 15 blocks down; 130 stone
// asked for at the surface, the bot at y 1).
// Back to where the bot died, for what it dropped there.
class RecoverJob final : public Job {
public:
    std::string          describe() const override { return "recover what it dropped"; }
    std::unique_ptr<Job> again() const override { return std::make_unique<RecoverJob>(); }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mInner) mInner->pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        if (!mSpot) {
            mSpot = BotManager::instance().deathToRecover(sp);
            if (!mSpot) return JobStep::fail("it has not died with anything on it since it last went back");
            mHad = total(sp);
        }
        auto where = fmt::format("({:.0f},{:.0f},{:.0f})", mSpot->x, mSpot->y, mSpot->z);
        if ((int)sp.getDimensionId() != mSpot->dimension)
            return JobStep::fail(fmt::format("what it dropped lies at {} in {}: go there first", where, dimensionName(mSpot->dimension)))
                .with("dropped_at", fmt::format("{:.0f},{:.0f},{:.0f}", mSpot->x, mSpot->y, mSpot->z));
        if (mInner) {
            auto r = mInner->step(sp);
            if (!r.finished()) return JobStep::running();
            mInner.reset();
            if (mCollecting) {
                if (r.state == JobState::Failed) return JobStep::fail("picking up at " + where + ": " + r.reason);
                // Kept while anything was left there (out of reach, or no room in the pack): sent again, the bot
                // goes back for it.
                int left = 0;
                for (auto const& [k, v] : r.facts)
                    if (k == "left_behind") left = std::atoi(v.c_str());
                int got = total(sp) - mHad;
                // ...after another pile, if there is one: what is out of reach here stays so.
                if (left == 0) BotManager::instance().forgetDeath(sp, *mSpot);
                else BotManager::instance().pickedUpPart(sp, *mSpot, std::max(0, got));
                if (got <= 0)
                    return JobStep::fail(left ? fmt::format("picked up nothing at {}: {} item stacks left there", where, left) : "nothing left to pick up at " + where);
                auto done = JobStep::done(fmt::format("picked up {} of the {} items it died with at {}", got, mSpot->items, where)).with("picked_up", std::to_string(got));
                if (left) done = std::move(done).with("left_behind", std::to_string(left));
                return done;
            }
            if (r.state == JobState::Failed && ++mFails >= 4) return JobStep::fail("could not get to " + where + ": " + r.reason);
        }
        if (sp.getFeetPos().distanceTo(Vec3{mSpot->x, mSpot->y, mSpot->z}) > 5.0f) {
            mInner = makePathGoto(BlockPos{(int)std::floor(mSpot->x), (int)std::floor(mSpot->y + 0.1f), (int)std::floor(mSpot->z)}, 3.0f);
        } else {
            mCollecting = true;
            mInner      = makeCollect(16.0f);
        }
        return JobStep::running();
    }

private:
    static int total(SimulatedPlayer& sp) {
        int n = 0;
        for (auto const& [item, count] : inventoryCounts(sp)) n += count;
        return n;
    }
    static char const* dimensionName(int d) { return d == 0 ? "the Overworld" : d == 1 ? "the Nether" : "the End"; }

    std::optional<DeathSpot> mSpot;
    std::unique_ptr<Job>     mInner;
    bool                     mCollecting{false};
    int                      mFails{0}, mHad{0};
};

class GatherJob final : public Job {
public:
    GatherJob(std::string pattern, int count, int radius, std::string item = {}, bool stay = false)
    : mText(std::move(pattern)), mPattern(blocksFor(mText)), mCount(std::max(1, count)), mRadius(radius), mItem(std::move(item)), mStay(stay) {
        mNeed = mCount;
    }

    // The blocks to look for. One plain name that is an item with blocks known to give it stands
    // for those blocks: dirt is in the grass too, cobblestone comes out of stone (seen: 12 dirt
    // asked for, the grass left alone and the dirt dug out from under it).
    static std::string blocksFor(std::string const& text) {
        if (text.find_first_of(",*") != std::string::npos) return text;
        auto name = text.find(':') == std::string::npos ? "minecraft:" + text : text;
        if (auto const* s = sourceOf(name); s && s->kind == Source::Kind::Gather && s->item == name) return std::string(s->from);
        return text;
    }

    std::string describe() const override { return fmt::format("gather {} {}", mCount, mText); }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mInner) mInner->pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        if (mPattern.empty()) return JobStep::fail("block is empty");
        if (mHeld < 0) {
            mHeld  = sp.getSelectedItemSlot();
            mHave0 = holding(sp);
        }
        if (!mStart) {
            auto f = sp.getFeetPos();
            mStart = BlockPos{(int)std::floor(f.x), (int)std::floor(f.y), (int)std::floor(f.z)};
        }
        if (++mTicks > 20 * (120 + 8 * mCount)) return finish(sp, "timed out"); // about 8 s a block, and a start
        if (mInner) {
            auto r = mInner->step(sp);
            if (!r.finished()) return JobStep::running();
            mInner.reset();
            if (mLeaving) return finish(sp, mEndWhy); // however the walk out went: the blocks are in hand
            if (mCollecting) {
                mCollecting = false;
                notePending(sp);
                if (mEnding) {
                    // Gathered for an item, and the inventory is short of it (a drop left lying, a
                    // block of it placed by a path on the way: 13 stone asked for a furnace, a
                    // pickaxe and a sword, 2 of it pillared with, and a second dig for those 2): a
                    // few more blocks, here and now.
                    if (!extend(sp)) return leave(sp);
                }
            }
            if (mMining) {
                mMining = false;
                if (r.state == JobState::Done) {
                    ++mBroken;
                    ++mByType[mBlock];
                    // The drop lands near the block and is picked up with the others of this run of
                    // blocks, not now: a walk to every drop and a wait made a player watch the bot
                    // break a block, turn, wait, and break the next (1.6 s a block of dirt).
                    mPending.push_back({mTarget, mBefore});
                    if (mBrokenAt.size() < 256) mBrokenAt.push_back(mTarget);
                    // What the block gives is what the job is for: its paths, the walk out of the
                    // dig among them, place something else or dig (seen: 16 stone asked for, one
                    // of the cobblestone pillared with on the way out, 15 in hand).
                    for (auto const& s : kSources)
                        if (s.kind == Source::Kind::Gather && s.item.front() != '*' && BlockPattern(s.from).matches(mBlock))
                            BotManager::instance().reserve(sp, std::string(s.item));
                    // Broken through what covers it (dirt through the grass over it): the drop lies
                    // where no later block opens a way to it. Gone for now, the bot ends up in the
                    // hole, and the blocks around it there drop at its feet.
                    if (mSealed) mDigIn = true;
                } else {
                    mSkip.push_back(mTarget);
                    mLastFailure = r.reason;
                    if (++mFailures >= 4) return finish(sp, "gave up after 4 blocks it could not break: " + mLastFailure);
                }
            }
        }
        // A block of the kind that was beside the bot and is gone was broken by a path on the way to
        // another (seen: "broke 7 of 8" and "no more" with eight logs in the pack): it counts.
        for (auto const& [pos, name] : mNear)
            if (pos != mTarget && blockName(sp.getDimensionBlockSource(), pos) != name) {
                ++mBroken;
                ++mByType[name];
            }
        mNear.clear();
        if (mBroken >= mNeed) return end(sp, "");
        // The order is around the start; the radius is around the bot, which may have walked to a
        // tree at its edge. Enough of the nearest to hold a whole shell of them (in stone a shell
        // is that many blocks).
        auto        f = sp.getFeetPos();
        BlockOffset bot{(int)std::floor(f.x) - mStart->x, (int)std::floor(f.y) - mStart->y, (int)std::floor(f.z) - mStart->z};
        int         packed = 0; // left out for being where the bot ran from a pack or died lately (core/Danger.h)
        auto        hits   = findBlocksAround(sp, *mStart, mPattern, gatherSearchRadius(mRadius, bot), 96 + (int)mSkip.size(), nullptr, nullptr, [&](BlockPos const& q) {
            return BotManager::instance().nearDanger(sp, q) && ++packed;
        });
        std::vector<BlockOffset> from;
        std::vector<BlockPos>    at;
        // Not a block that lets water into the dig (core/Niche.h, letsLiquidIn).
        BlockWorld world(sp.getDimensionBlockSource(), sp);
        OpenCells  open(world, {(int)std::floor(f.x), (int)std::floor(f.y + 0.5f), (int)std::floor(f.z)});
        std::vector<char> sealed;
        int        wet = 0, hollow = 0;
        for (auto const& h : hits) {
            if (std::find(mSkip.begin(), mSkip.end(), h.pos) != mSkip.end()) continue;
            if (letsLiquidIn(world, {h.pos.x, h.pos.y, h.pos.z}, blockName(sp.getDimensionBlockSource(), h.pos) != "minecraft:obsidian")) {
                ++wet;
                continue;
            }
            // Not a block with a cave under it: its drop, and a bot standing on it, go down there.
            if (h.pos.y < (int)std::floor(f.y + 0.5f) && overDrop(world, {h.pos.x, h.pos.y, h.pos.z})) {
                ++hollow;
                continue;
            }
            from.push_back({h.pos.x - mStart->x, h.pos.y - mStart->y, h.pos.z - mStart->z});
            at.push_back(h.pos);
            sealed.push_back(open.sealed({h.pos.x, h.pos.y, h.pos.z}));
            if (std::abs(h.pos.x - (int)std::floor(f.x)) <= 5 && std::abs(h.pos.y - (int)std::floor(f.y)) <= 6 && std::abs(h.pos.z - (int)std::floor(f.z)) <= 5)
                mNear.emplace_back(h.pos, blockName(sp.getDimensionBlockSource(), h.pos));
        }
        // Of what is under the height the job started at, first a block that leaves the bot a way
        // back up on foot from where its drop lies (core/Niche.h, keepsWayOut).
        std::function<bool(int)> strands = [&](int i) {
            return at[i].y < mStart->y && !keepsWayOut(world, {at[i].x, at[i].y, at[i].z}, mStart->y);
        };
        std::optional<BlockOffset> last;
        if (!mBrokenAt.empty()) last = BlockOffset{mBrokenAt.back().x - mStart->x, mBrokenAt.back().y - mStart->y, mBrokenAt.back().z - mStart->z};
        if (int i = nextToGather(from, bot, (float)mRadius, &sealed, kGatherShell, &strands, std::max(1, mNeed - mBroken), last ? &*last : nullptr); i >= 0) {
            // Before the bot leaves the drops behind: the next block is a walk away, or the run is long.
            auto away = [&](BlockPos const& b) {
                return std::max({std::abs(b.x - (int)std::floor(f.x)), std::abs(b.y - (int)std::floor(f.y)), std::abs(b.z - (int)std::floor(f.z))});
            };
            if (!mPending.empty() && (mDigIn || mPending.size() >= kRun || away(at[i]) > kRunReach || away(mPending.front().pos) > kRunReach)) {
                mDigIn      = false;
                mInner      = makeCollect(kRunCollect, blocksFor(mText), pendingAt());
                mCollecting = true;
                return JobStep::running();
            }
            mTarget = at[i];
            mSealed = sealed[i];
            mBefore = itemsBelow(sp, mTarget);
            mBlock  = blockName(sp.getDimensionBlockSource(), mTarget);
            mInner  = makeMine(mTarget);
            mMining = true;
            return JobStep::running();
        }
        if ((wet > 0 || hollow > 0 || packed > 0) && mSkip.empty()) {
            std::string left;
            if (wet > 0) left = fmt::format("{} left beside water under the ground", wet);
            if (hollow > 0) left += fmt::format("{}{} left over a cave or a drop", left.empty() ? "" : ", ", hollow);
            if (packed > 0) left += fmt::format("{}{} left near where the bot ran from a pack or died lately", left.empty() ? "" : ", ", packed);
            return end(sp, fmt::format("no more {} within {} blocks that can be broken safely ({})", mText, mRadius, left));
        }
        // In reach: within the radius of the bot or of the start, and no farther than the range from the start.
        return end(sp, mSkip.empty() ? fmt::format("no more {} within {} blocks of the bot or of where it started (it goes {} from there at most)", mText, mRadius, kGatherRange)
                                    : fmt::format("no more {} it can break within {} blocks of the bot or of where it started ({})", mText, mRadius, mLastFailure));
    }

private:
    static constexpr int    kExtra    = 8; // blocks broken beyond the count for an item the inventory is short of
    static constexpr size_t kRun      = 8; // blocks broken before their drops are picked up
    static constexpr int    kRunReach = 4; // as long as the next block and the first drop are this near
    // How far around the bot the drops of a run are gone for: the run reaches kRunReach to either
    // side, and the walk to the drops on one side takes the bot that far from the other (seen with 6:
    // two trunks four blocks east and west, and two or three logs left under the second).
    static constexpr float kRunCollect = 6.0f + kRunReach;

    struct Pending {
        BlockPos                   pos;
        std::vector<ActorUniqueID> before; // the items under the block before it broke
    };

    // A block's own drops still lying under it: items there that were not there before it broke.
    // (A collect's own count took in saplings and sticks around the bot, the same ones again after
    // every block: "6 left" with all six logs picked up.)
    void notePending(SimulatedPlayer& sp) {
        for (auto const& p : mPending)
            for (auto const& id : itemsBelow(sp, p.pos))
                if (std::find(p.before.begin(), p.before.end(), id) == p.before.end()
                    && std::find(mUnpicked.begin(), mUnpicked.end(), id) == mUnpicked.end())
                    mUnpicked.push_back(id);
        mPending.clear();
    }

    // The end of the job when it has all it can get: the drops of the last run first.
    JobStep end(SimulatedPlayer& sp, std::string why) {
        if (mEnding) return finish(sp, std::move(why));
        mEnding = true;
        mEndWhy = std::move(why);
        if (mPending.empty() && mUnpicked.empty()) {
            if (extend(sp)) return JobStep::running();
            return leave(sp);
        }
        // Around every block of the job, not the last run's only: a drop an earlier collect did
        // not get is gone for once more (seen: one of 12 dirt left lying in one gather of five).
        mInner      = makeCollect(kRunCollect, {}, mBrokenAt);
        mCollecting = true;
        return JobStep::running();
    }

    std::vector<BlockPos> pendingAt() const {
        std::vector<BlockPos> out;
        for (auto const& p : mPending) out.push_back(p.pos);
        return out;
    }

    // Whether the job goes on for the item's sake: it ended on its count, and the inventory gained
    // less of the item than that.
    bool extend(SimulatedPlayer& sp) {
        int shortBy = mItem.empty() ? 0 : mCount - (holding(sp) - mHave0);
        if (!mEndWhy.empty() || shortBy <= 0 || mNeed + shortBy > mCount + kExtra) return false;
        mNeed  += shortBy;
        mEnding = false;
        return true;
    }

    // The last thing a gather does: back to the height it started at, when the bot cannot walk
    // there from where the work left it (down a shaft to stone under the ground, up a pillar beside
    // a trunk). The path digs or pillars as any other; its own failure is not the gather's.
    JobStep leave(SimulatedPlayer& sp) {
        BlockWorld world(sp.getDimensionBlockSource(), sp);
        auto       feet = standingCell(sp, world);
        // Not when the job that runs this one goes on from here (an obtain: the next step is a
        // craft at a table a few blocks up or the ore under the stone, and it climbs out itself).
        if (mStay || mBroken == 0 || !mStart || wayOut(world, feet, mStart->y) != WayOut::None) return finish(sp, mEndWhy);
        mLeaving = true;
        mInner   = makePathClimb(BlockPos{feet.x, mStart->y, feet.z}, 1.5f);
        return JobStep::running();
    }

    JobStep finish(SimulatedPlayer& sp, std::string why) {
        notePending(sp); // a job cut short: what lies there is counted as it is
        // Back to what the bot held: mining switches to tools, and two agents found their bot
        // holding an empty slot after a gather with the sword they had selected put away.
        if (mHeld >= 0) sp.setSelectedSlot(mHeld);
        if (mBroken == 0) return JobStep::fail(why.empty() ? "broke nothing" : why);
        auto msg = fmt::format("broke {} of {}", mBroken, mCount);
        if (!why.empty()) msg += ": " + why;
        // Counted at the end: a drop one collect missed is often picked up by a later one.
        if (auto level = ll::service::getLevel())
            for (auto const& id : mUnpicked)
                if (auto* a = level->fetchEntity(id, false); a && a->isAlive()) ++mLeft;
        // Said, not left to the inventory change: "broke 8 of 8" with 7 logs gained read as a count gone wrong.
        if (mLeft > 0) msg += fmt::format("; {} drop{} left on the ground (could not be picked up)", mLeft, mLeft == 1 ? "" : "s");
        auto r = JobStep::done(msg);
        if (mLeft > 0) r.facts.emplace_back("left_behind", std::to_string(mLeft));
        if (mLeaving) r.facts.emplace_back("climbed_out", "true");
        for (auto const& [name, n] : mByType) r.facts.emplace_back("broke:" + name, std::to_string(n));
        return r;
    }

    int                        mHeld{-1};    // the hotbar slot selected when the job started
    std::optional<BlockPos>    mStart;       // where the bot stood when the job started: the search's center
    std::string                mText;
    BlockPattern               mPattern;
    int                        mCount, mRadius;
    std::string                mItem;        // the item the blocks are for, when the caller named one
    bool                       mStay{false}; // no climb back at the end: the caller's job goes on from there
    int                        mNeed{0};     // blocks to break: `mCount`, and more when the item is short
    int                        mHave0{0};    // how many of the item the bot held at the start
    int                        mBroken{0}, mFailures{0};

    // How many of the item the inventory holds; a log of any wood for a log.
    int holding(SimulatedPlayer& sp) const {
        if (mItem.empty()) return 0;
        bool anyLog = mItem.ends_with("_log");
        int  n      = 0;
        for (auto const& [name, count] : inventoryCounts(sp))
            if (name == mItem || (anyLog && name.ends_with("_log"))) n += count;
        return n;
    }
    bool                       mMining{false};
    bool                       mCollecting{false};
    int                        mLeft{0};   // drops the collect after a block could not pick up
    std::vector<ActorUniqueID> mBefore;    // items lying under the block before it broke
    std::vector<ActorUniqueID> mUnpicked;  // drops still lying there after the collect that followed

    // Items where a block's drops land: two blocks around it, and down to 8 blocks under it (a drop
    // pops out with a little speed, and one from a high log falls the height of the tree).
    static std::vector<ActorUniqueID> itemsBelow(SimulatedPlayer& sp, BlockPos const& b) {
        AABB box{Vec3{b.x - 2.0f, b.y - 8.0f, b.z - 2.0f}, Vec3{b.x + 3.0f, b.y + 1.5f, b.z + 3.0f}};
        std::vector<ActorUniqueID> out;
        for (auto* a : sp.getDimensionBlockSource().getEntities(box, 0.0f))
            if (a && a->getTypeName() == "minecraft:item") out.push_back(a->getOrCreateUniqueID());
        return out;
    }
    BlockPos                   mTarget{};
    std::string                mBlock, mLastFailure;
    std::map<std::string, int> mByType;
    std::vector<BlockPos>      mSkip;
    std::vector<Pending>       mPending;       // blocks broken whose drops have not been gone for yet
    std::vector<BlockPos>      mBrokenAt;      // every block broken: where the last collect looks
    bool                       mEnding{false}; // the last collect is running; `mEndWhy` is the job's reason
    bool                       mLeaving{false}; // the walk back to the starting height is running
    bool                       mSealed{false}; // the block being broken has no face open to the bot (core/Niche.h, OpenCells)
    bool                       mDigIn{false};  // such a block was broken: its drop is gone for before the next block
    std::string                mEndWhy;
    std::vector<std::pair<BlockPos, std::string>> mNear; // blocks of the kind beside the bot when the last one was chosen
    std::unique_ptr<Job>       mInner;
};

class AttackJob final : public Job {
public:
    AttackJob(std::optional<ActorUniqueID> target, float radius) : mTarget(target), mRadius(radius) {}

    std::string describe() const override { return mTarget ? "attack target" : "attack nearest monster"; }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        drop(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        if (!mTarget) {
            // Never a creeper: in reach is in its blast, and the creeper reflex pulls the bot away first.
            auto* m = nearestMonster(sp, mRadius, false);
            if (!m) return JobStep::fail("no monster nearby (creepers are not attacked: the bot keeps away from them)");
            // A wither skeleton on its way, before what shoots from farther off than a hand reaches: it is shot as it comes.
            if (hasBow(sp) && m->getTypeName() != "minecraft:wither_skeleton" && sp.getPosition().distanceTo(m->getPosition()) > 4)
                if (auto* w = nearestMonster(sp, mRadius, false, "minecraft:wither_skeleton"); w && w->canSee(sp.getEyePos(), ShapeType::Collision)) m = w;
            mTarget = m->getOrCreateUniqueID();
        }
        auto  level = ll::service::getLevel();
        auto* t     = level ? level->fetchEntity(*mTarget, false) : nullptr;
        if (!t || !t->isAlive()) {
            sp.simulateStopMoving();
            return mHits > 0 ? JobStep::done(fmt::format("target down after {} hits", mHits))
                             : JobStep::done("target gone");
        }
        float dist = sp.getPosition().distanceTo(t->getPosition());
        if (dist > mRadius + 8) {
            sp.simulateStopMoving();
            return JobStep::fail("target got away");
        }
        if (++mTicks > 20 * 60) return JobStep::fail("timed out");

        // Neither a blow nor a step for ten seconds: it is where the bot cannot get.
        Vec3 here = sp.getFeetPos();
        if (here.distanceTo(mStood) > 1.0f) {
            mStood = here;
            mStill = 0;
        } else if (++mStill > 200) {
            sp.simulateStopMoving();
            return JobStep::fail("could not get at the target");
        }

        mCooldown.tick();
        // Out of reach and no nearer for a second and a half: the bow. Four arrows came in from a skeleton on a ledge
        // four blocks off while a bot stood under it, its bow in the pack. Not a blaze, which comes by itself.
        bool const comes = t->getTypeName() == "minecraft:wither_skeleton"; // shot as it comes: it strikes hard, and only in hand
        if (mShoot && dist <= (comes ? 3.5f : 2.8f)) drop(sp);
        if (!mShoot && comes && dist > 5.0f && mTicks >= mShootAt && hasBow(sp) && t->canSee(sp.getEyePos(), ShapeType::Collision)) {
            logger().info("{} shoots a {} {:.1f} off as it comes", sp.getRealName(), t->getTypeName(), dist);
            sp.simulateStopMoving();
            mShoot = makeShoot("", mRadius + 8, {.target = *mTarget});
        }
        if (!mShoot && dist > 2.8f && mStill > 30 && mTicks >= mShootAt && t->getTypeName() != "minecraft:blaze" && hasBow(sp) && t->canSee(sp.getEyePos(), ShapeType::Collision)) {
            logger().info("{} cannot get at a {} {:.1f} off: shooting it", sp.getRealName(), t->getTypeName(), dist);
            sp.simulateStopMoving();
            mShoot = makeShoot("", mRadius + 8, {.target = *mTarget, .maxArrows = 3});
        }
        if (mShoot) {
            auto r = mShoot->step(sp);
            if (!r.finished()) return JobStep::running();
            for (auto const& [key, value] : r.facts)
                if (key == "arrows" && value != "0") mStill = 31; // it did something: not given up yet
            logger().info("{} shooting the target: {}", sp.getRealName(), r.reason);
            mShootAt = mTicks + (r.state == JobState::Done ? 0 : 60);
            drop(sp);
            return JobStep::running();
        }
        if (dist > 2.8f) {
            // Not after it onto lava: the game's navigation walked four bots into the Nether's lava
            // sea within seconds of an attack starting. The way the bot moves, or toward the target
            // before it moves.
            Vec3  at = sp.getFeetPos();
            float dx = at.x - mPrev.x, dz = at.z - mPrev.z;
            mPrev    = at;
            if (!mStarted || dx * dx + dz * dz < 0.0004f) {
                auto tp = t->getPosition();
                dx      = tp.x - at.x;
                dz      = tp.z - at.z;
            }
            if (dangerAhead(LavaView{sp.getDimensionBlockSource()}, at.x, (int)std::floor(at.y + 0.01f), at.z, dx, dz)) {
                sp.simulateStopMoving();
                return JobStep::fail("lava on the way to the target").with("lava_ahead", "true");
            }
            // Re-aim the navigation now and then; the target moves.
            if (!mStarted || mTicks % 10 == 0) {
                sp.simulateNavigateToEntity(*t, 1.0f);
                mStarted = true;
            }
            return JobStep::running();
        }
        sp.simulateStopMoving();
        mStarted = false;
        if (!mArmed) {
            sp.setSelectedSlot(bestWeaponSlot(sp));
            mArmed = true;
        }
        sp.simulateLookAt(*t, sim::LookDuration::Instant);
        if (mCooldown.ready() && sp.simulateAttack(t)) {
            ++mHits;
            mStill = 0;
            mCooldown.trigger();
        }
        return JobStep::running();
    }

private:
    static bool hasBow(SimulatedPlayer& sp) {
        auto have = inventoryCounts(sp);
        return have["minecraft:bow"] > 0 && have["minecraft:arrow"] > 0;
    }

    void drop(SimulatedPlayer& sp) {
        if (!mShoot) return;
        mShoot->cancel(sp);
        sp.simulateStopUsingItem();
        mShoot.reset();
        mArmed   = false;
        mStarted = false;
    }

    std::unique_ptr<Job>         mShoot;      // at a target it cannot get at
    int                          mShootAt{0}; // not before this tick
    std::optional<ActorUniqueID> mTarget;
    float                        mRadius;
    int                          mHits{0};
    bool                         mArmed{false};
    Cooldown                     mCooldown{10};
    Vec3                         mPrev{};
    Vec3                         mStood{}; // where it last moved to
    int                          mStill{0};
};

// Low on health with nothing near: dug in, and waiting there while health comes back. Never done by
// itself: the arbiter ends it (at 16, or when something comes).
class RestJob final : public Job {
public:
    std::string describe() const override { return "rest"; }
    bool        committed() const override { return mDig && mDig->committed(); }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mDig) mDig->pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        ++mTicks;
        if (!mDig && enclosed(sp)) return JobStep::running();
        if (!mDig && mTicks >= mNextTry) mDig = makeDigIn();
        if (mDig) {
            auto r = mDig->step(sp);
            if (r.finished()) {
                if (r.state != JobState::Done) {
                    logger().info("{} could not dig in to rest: {}", sp.getRealName(), r.reason);
                    mNextTry = mTicks + 100; // stands where it is meanwhile
                }
                mDig.reset();
            }
        }
        return JobStep::running();
    }

private:
    int                  mTicks{0}, mNextTry{0};
    std::unique_ptr<Job> mDig;
};

// Where a straight walk from `f` toward (tx, tz) ends a block at a time (ground a block up or down
// a step, two down at most, room for the body), or nothing where something is in the way.
template <class Open>
std::optional<int> straightWalk(BlockWorld& w, Vec3 const& f, int fy, float tx, float tz, Open open) {
    float dx = tx - f.x, dz = tz - f.z, len = std::hypot(dx, dz);
    int   y  = fy;
    for (float s = 1.0f; s <= len + 0.01f; s += 1.0f) {
        int  x = (int)std::floor(f.x + dx / len * s), z = (int)std::floor(f.z + dz / len * s);
        bool step = false;
        for (int ny : {y, y + 1, y - 1, y - 2}) {
            if (open(w.cell({x, ny, z})) && open(w.cell({x, ny + 1, z})) && path::canStandOn(w.cell({x, ny - 1, z}))) {
                y    = ny;
                step = true;
                break;
            }
        }
        if (!step) return std::nullopt;
    }
    return y;
}

class FleeJob final : public Job {
public:
    std::string describe() const override { return "flee"; }
    bool        committed() const override { return mDigging; }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mWalk) mWalk->pause(sp);
        sp.setSprinting(false);
    }

    JobStep step(SimulatedPlayer& sp) override {
        ++mTicks;
        // Same rule as players: sprinting needs more than 6 hunger (three drumsticks).
        sp.setSprinting(!mDigging && hunger(sp) > 6);
        if (!mDigging && enclosed(sp)) {
            // Walled in or dug in: nothing can reach the bot, so stay put while health comes back.
            if (mWalk) {
                mWalk->cancel(sp);
                mWalk.reset();
            }
            return JobStep::running();
        }
        strike(sp);
        if (!mDigging && escapeCloud(sp)) return JobStep::running();
        // Not begun anew in the air over the cell a pillar goes in: a bot with blazes at hand in a slot hopped
        // there for 43 s, its pillar dropped every half second, and was shot dead.
        if (mWalk && (mDigging || mTicks < mReplanAt || (mPillar && !sp.isOnGround() && mTicks < mReplanAt + 40))) {
            auto r = mWalk->step(sp);
            if (!r.finished()) return JobStep::running();
            mWalk.reset();
            if (mDigging) {
                mDigging = false;
                if (r.state == JobState::Done) return JobStep::done(r.reason);
                logger().info("{} could not dig in while fleeing after {} ticks: {}", sp.getRealName(), mTicks - mDigFrom, r.reason);
                mDigRetryAt = mTicks + 60; // the ground or the gap may be better a few blocks on
            } else if (r.state == JobState::Failed) {
                ++mFailures;
            }
        }

        auto        c       = sp.getPosition();
        auto const& seen    = BotManager::instance().observation(sp);
        auto        view    = fleeView(seen);
        auto const& threats = view.threats;
        // An angry enderman cannot be outrun (it teleports to its target), so running for room to
        // dig only loses the time the dig needs: with one after the bot, dig where it stands. It is
        // still a race the bot mostly loses by hand (the enderman arrives in about 2 s and kills in
        // 2 more; three blocks of dirt and a cap take about 4): 7 of 20 lived in clear weather.
        // Nor a fireball: with only blazes or ghasts shooting, a run for room to dig left a bot in iron
        // in their volleys until it burned to death; the hole hides it from them at once.
        auto body         = bodyState(seen);
        bool noOutrunning = body.deadly || body.onlyShooters;
        float       nearest = view.nearest, creeper = view.creeper;

        // Blazes at hand strike as well (3 a blow through iron) and knock the bot about: with five
        // within 3 blocks, 9 of 10 dig-ins begun 2.2 from the nearest failed (knocked off the column,
        // out of reach of the block, a blaze in the hole). Run until they are a few blocks off first;
        // an enderman still means digging where the bot stands.
        // Only blazes in sight, and five seconds of it: a bot with four of them 3 blocks off behind walls ran to
        // and fro for 20 minutes.
        bool shootersAtHand = body.onlyShooters && !body.deadly && view.blaze < kShooterDigGap && (!mHeldBack || mTicks - mHeldFrom < kHoldTicks);
        // Once there is a gap (or no way left to run), digging in beats running: the hole is safe
        // from every side. Only where it is quick with the tools at hand.
        auto tryDigIn = [&](bool cornered, bool noWayOut = false) {
            // A creeper that catches the bot mid-dig blows the hole open. One walking at the bot closed
            // about 2.6 blocks a second and lit its fuse at 3: a quick dig (3 s) needs a gap of about 11.
            // Not near a cloud, nor with none but clouds to run from: the hole would be dug where it
            // hurts, or for nothing (seen: a bot dug in twice beside the breath, then stood in a
            // hole under a cloud's edge).
            if (mTicks < mDigRetryAt || creeper < kDigInCreeperGap || inCloud(seen, 3.0f) || (view.monsters == 0 && !noOutrunning)) return false;
            if (shootersAtHand && !noWayOut) {
                if (!mHeldBack) logger().info("{} flee: blazes at hand ({:.1f} off), running before digging in", sp.getRealName(), view.blaze);
                if (!mHeldBack) mHeldFrom = mTicks;
                mHeldBack = true;
                return false;
            }
            auto t = digInTicks(sp);
            if (!t || *t > kQuickDig) return false;
            // Room from the monsters that are coming (after the bot, or able to see it). One sealed in
            // a cave under it is not on its way: waiting for 11 blocks from that one too cost hits.
            if (!cornered && view.pursuer < digInRoom(*t)) return false;
            logger().info("{} flee digs in: {} ticks to dig, nearest {:.1f}, the nearest coming {:.1f}{}", sp.getRealName(), *t, nearest,
                          view.pursuer, cornered ? ", cornered" : "");
            mWalk    = makeDigIn();
            mDigging = true;
            mDigFrom = mTicks;
            return true;
        };
        if (tryDigIn(noOutrunning)) return JobStep::running();

        auto  f  = sp.getFeetPos();
        int   fx = (int)std::floor(f.x), fy = (int)std::floor(f.y + 0.5f), fz = (int)std::floor(f.z);
        auto& region = sp.getDimensionBlockSource();
        BlockWorld w(region, sp);
        auto       options = fleeRing(c.x, c.z, 10);
        std::vector<int> heights(options.size(), fy);
        for (size_t i = 0; i < options.size(); ++i) {
            int  x = (int)std::floor(options[i].x), z = (int)std::floor(options[i].z);
            bool ok = false;
            // Safe ground: a floor with room for the body, close to the bot's level.
            for (int y = fy + 3; y >= fy - 3 && !ok; --y) {
                auto open = [](path::Cell c) { return c.kind == path::CellKind::Air || c.kind == path::CellKind::Passable; };
                if (open(w.cell({x, y, z})) && open(w.cell({x, y + 1, z})) && path::canStandOn(w.cell({x, y - 1, z}))) {
                    heights[i] = y;
                    ok         = true;
                }
            }
            options[i].usable = ok;
            auto open = [](path::Cell c) { return c.kind == path::CellKind::Air || c.kind == path::CellKind::Passable; };
            if (auto end = straightWalk(w, f, fy, options[i].x, options[i].z, open)) {
                heights[i] = *end;
            } else {
                options[i].straight = false;
            }
        }
        auto pick = threats.empty() ? std::nullopt : chooseFlee(c.x, c.z, options, threats);
        logger().info("{} flee: {} monsters, nearest {:.1f}, pick {}", sp.getRealName(), threats.size(), nearest, pick ? (int)*pick : -1);
        if (!pick || mFailures >= 2) {
            // Cornered (or running keeps failing): dig in at once if possible, else pillar up.
            mFailures = 0;
            if (tryDigIn(true, true)) return JobStep::running();
            mWalk   = makePathGoto(BlockPos{fx, fy + 3, fz}, 0.0f, true);
            mPillar = true;
        } else {
            mPillar = false;
            auto const& o = options[*pick];
            mWalk = makePathGoto(BlockPos{(int)std::floor(o.x), heights[*pick], (int)std::floor(o.z)}, 2.0f, true);
        }
        // Re-aim every two seconds (the monsters move too); every half second while running from
        // blazes at hand, so the dig starts once they are far enough.
        mReplanAt = mTicks + (shootersAtHand && !mPillar ? 10 : 40);
        return JobStep::running();
    }

private:
    // In a cloud of the dragon's breath, or where a fireball is about to land: straight out at a
    // sprint, re-aimed every second. A path through it was seen to go about a block a second (each
    // hit knocks the bot back and the path's next step is no longer under it), dead in 4 s.
    bool escapeCloud(SimulatedPlayer& sp) {
        auto const& seen = BotManager::instance().observation(sp);
        if (!inCloud(seen, 0.5f) && !incomingFireball(seen)) {
            mEscape.reset();
            mEscapeBlocked.clear();
            return false;
        }
        if (!mEscape && mTicks < mEscapeAt) return false; // no straight way out a moment ago: the path below runs
        if (!mEscape || mTicks >= mEscapeAt) {
            auto  f  = sp.getFeetPos();
            int   fy = (int)std::floor(f.y + 0.5f);
            // Past where a fireball's cloud will reach, or a cloud's edge.
            float r  = incomingFireball(seen) ? kFireballCloud + 2 : 4;
            for (auto const& c : seen.clouds) r = std::max(r, c.radius + 3);
            BlockWorld w(sp.getDimensionBlockSource(), sp);
            auto       options = fleeRing(f.x, f.z, std::min(r, 10.0f));
            // A way that got the bot little way in the last second (the portal's bedrock, a pillar,
            // each hit knocking it back) is not tried again while it is in this cloud: a sprint
            // goes 5 blocks a second, and two bots that went 1 to 1.5 kept to their ways and died.
            if (mEscape && std::hypot(f.x - mEscapeFrom.x, f.z - mEscapeFrom.z) < 2.0f) mEscapeBlocked.insert(mEscapePick);
            // Walked straight, so the way there is checked a block at a time: ground that goes up or
            // down at most a block a step, and room for the body (not the portal's pillar).
            auto open = [](path::Cell c) {
                // Danger is the cloud itself here (World.h marks it): only the ground counts.
                return c.kind == path::CellKind::Air || c.kind == path::CellKind::Passable || c.kind == path::CellKind::Danger;
            };
            std::vector<int> heights(options.size(), fy);
            for (size_t i = 0; i < options.size(); ++i) {
                auto end   = straightWalk(w, f, fy, options[i].x, options[i].z, open);
                heights[i] = end.value_or(fy);
                options[i].usable = end && !mEscapeBlocked.contains(i) && !acrossPortal(sp, f, options[i]);
            }
            auto pick = cloudEscape(seen, options);
            mEscapeAt = mTicks + 20;
            if (!pick) {
                // No straight way out (in a hole, among walls): a path out is left to run. Cancelling
                // it here before finding none undid it every tick, and a bot stood 150 s in a hole
                // under the edge of a cloud while the dragon healed.
                mEscape.reset();
                return false;
            }
            if (mWalk) {
                mWalk->cancel(sp);
                mWalk.reset();
            }
            mEscape     = Vec3{options[*pick].x, (float)heights[*pick], options[*pick].z};
            mEscapeFrom = f;
            mEscapePick = *pick;
            logger().info("{} flee: out of the breath toward ({:.0f},{:.0f})", sp.getRealName(), mEscape->x, mEscape->z);
        }
        sp.setSprinting(hunger(sp) > 6);
        sp.simulateMoveToLocation(*mEscape, 1.0f, true);
        // A block up on the way is jumped as the bot comes to it: walked at, it stops the bot dead,
        // and waiting to see it stopped cost a hit at a step (seen: a block in 25 ticks).
        auto f = sp.getFeetPos();
        if (float dx = mEscape->x - f.x, dz = mEscape->z - f.z, len = std::hypot(dx, dz); len > 0.5f && sp.isOnGround()) {
            BlockWorld w(sp.getDimensionBlockSource(), sp);
            int        fy    = (int)std::floor(f.y + 0.5f);
            int        ax    = (int)std::floor(f.x + dx / len * 0.9f), az = (int)std::floor(f.z + dz / len * 0.9f);
            auto       open  = [](path::Cell c) { return c.kind == path::CellKind::Air || c.kind == path::CellKind::Passable || c.kind == path::CellKind::Danger; };
            bool       step  = path::canStandOn(w.cell({ax, fy, az})) && open(w.cell({ax, fy + 1, az})) && open(w.cell({ax, fy + 2, az}));
            if (step) sp.simulateJump();
        }
        if (++mEscapeTicks % 5 == 0) {
            if (std::hypot(f.x - mEscapeLast.x, f.z - mEscapeLast.z) < 0.3f) sp.simulateJump();
            mEscapeLast = f;
        }
        return true;
    }

    // In the End, a way out that runs over the exit portal's basin and past its pillar: walked
    // straight, it looked open a block at a time, but a bot that ran into it was stuck against the
    // rim and the pillar and died in the breath there. Out of the basin is still fine.
    static bool acrossPortal(SimulatedPlayer& sp, Vec3 const& from, FleeOption const& to) {
        if ((int)sp.getDimensionId() != 2) return false;
        float dx = to.x - from.x, dz = to.z - from.z, len2 = dx * dx + dz * dz;
        float t  = len2 > 0 ? std::clamp(((0.5f - from.x) * dx + (0.5f - from.z) * dz) / len2, 0.0f, 1.0f) : 0.0f;
        float closest = std::hypot(from.x + dx * t - 0.5f, from.z + dz * t - 0.5f);
        float now     = std::hypot(from.x - 0.5f, from.z - 0.5f);
        return closest < 4.0f && closest < now - 0.5f;
    }

    // Hits a monster that has caught up, without stopping: a player running from a pack hits back at
    // whatever is in reach. The knockback opens the gap the run needs, and what the bot hits stays
    // hurt if it dies and comes back (seen: a bot that only ran, with a pack on it from the start,
    // was hit every second until it died). Not while it digs in: that needs the hand on the ground.
    void strike(SimulatedPlayer& sp) {
        mStrike.tick();
        if (mDigging || !mStrike.ready()) return;
        auto* m = nearestMonster(sp, kStrikeReach, false);
        // A creeper this close is about to blow whatever the bot does: a hit knocks it back, and a
        // bot cornered in its shaft by one did nothing for 13 s before it blew.
        if (!m) m = nearestMonster(sp, kCreeperBeside, true);
        if (!m) return;
        sp.setSelectedSlot(bestWeaponSlot(sp));
        sp.simulateLookAt(*m, sim::LookDuration::Instant);
        if (sp.simulateAttack(m)) {
            mStrike.trigger();
            ++mStrikes;
            logger().info("{} hit back while fleeing ({} hits): a {} {:.1f} off", sp.getRealName(), mStrikes, m->getTypeName(),
                          m->getPosition().distanceTo(sp.getPosition()));
        }
    }

    static constexpr int   kQuickDig   = 60;   // ticks: dirt by hand, or stone with a pickaxe
    static constexpr float kShooterDigGap = 5; // blocks from the nearest blaze before digging in
    bool                   mPillar{false};   // the walk is straight up
    bool                   mHeldBack{false}; // a dig-in held back for blazes at hand (logged once)
    int                    mHeldFrom{0};     // ...since
    static constexpr int   kHoldTicks = 100; // ...this long at most
    static constexpr float kStrikeReach = 3.0f; // a player's attack reach

    Cooldown             mStrike{10};
    int                  mStrikes{0};
    std::unique_ptr<Job> mWalk;
    std::optional<Vec3>  mEscape;
    Vec3                 mEscapeFrom, mEscapeLast;
    int                  mEscapeTicks{0};
    size_t               mEscapePick{0};
    std::set<size_t>     mEscapeBlocked;
    int                  mEscapeAt{0};
    int                  mReplanAt{0};
    int                  mFailures{0};
    bool                 mDigging{false};
    int                  mDigRetryAt{0};
    int                  mDigFrom{0};
};

// Looks for blocks that are not around (core/Prospect.h): goes to the height their ore is common at,
// then along the legs of a square spiral there, and looks again at the end of every leg. Ends as
// soon as one is in sight, where it is: the gather that follows takes it from there.
class ProspectJob final : public Job {
public:
    ProspectJob(std::string pattern, int legs, bool away) : mText(GatherJob::blocksFor(pattern)), mPattern(mText), mLegs(legs), mAway(away) {}

    std::string describe() const override { return fmt::format("prospect {}", mText); }
    std::string doing() const override { return fmt::format("leg {} of {}", mLeg, mLegs); }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mInner) mInner->pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        if (mPattern.empty()) return JobStep::fail("block is empty");
        BlockPos feet{sp.getFeetPos()};
        if (!mStart) {
            mStart   = ColumnXZ{feet.x, feet.z};
            // The ore heights and "the ground" are the overworld's: in the Nether (a roof over all of it)
            // and the End the legs stay at the bot's height, where a fortress's bricks show up.
            bool over = (int)sp.getDimensionId() == 0;
            auto d    = over ? prospectDepth(mText) : std::nullopt;
            mSurface  = !d && over;
            mDepth   = d.value_or(feet.y);
            if (mAway)
                for (auto const& h : findBlocks(sp, mPattern, kLook, 64)) mPassed.insert({h.pos.x, h.pos.y, h.pos.z});
        }
        if (mInner) {
            auto r = mInner->step(sp);
            if (!r.finished()) return JobStep::running();
            mInner.reset();
            if (r.state == JobState::Failed) {
                mWhy = r.reason;
                if (++mFails >= 3) return end(JobStep::fail(fmt::format("three legs running failed: {}", mWhy)), sp);
            } else {
                mFails = 0;
            }
        }
        // Lava only where the bucket can make obsidian of it: lava in the rock with more over it was
        // "in sight" while the cast found none, and the obtain looked again 60 times in two minutes.
        bool lava = mText.find("lava") != std::string::npos;
        auto& region = sp.getDimensionBlockSource();
        auto  hits   = findBlocks(sp, mPattern, kLook, mPassed.empty() && !lava ? 16 : 256, nullptr, nullptr, [&](BlockPos const& q) {
            if (mPassed.contains({q.x, q.y, q.z}) || BotManager::instance().nearDanger(sp, q)) return true;
            return lava && blockName(region, q).find("lava") != std::string::npos && !castableLava(region, q);
        });
        if (!hits.empty()) {
            auto h = hits.front().pos;
            auto r = JobStep::done(fmt::format("{} in sight at ({},{},{}) after {} leg{}", mText, h.x, h.y, h.z, mLeg, mLeg == 1 ? "" : "s"));
            r.facts.emplace_back("found", fmt::format("{},{},{}", h.x, h.y, h.z));
            return end(std::move(r), sp);
        }
        if (mLeg > mLegs)
            return end(JobStep::fail(fmt::format("no {} in sight after {} legs of {} blocks at y {}", mText, mLegs, kLeg, mDepth)), sp);
        auto c = spiralLeg(*mStart, mLeg, kLeg);
        ++mLeg;
        // Blocks with no ore height (logs) are looked for on the ground: a fixed height would put the
        // end of a leg inside a hill or in the air over a valley.
        int y = mDepth;
        if (mSurface) {
            int top = sp.getDimensionBlockSource().getAboveTopSolidBlock(c.x, c.z, false, false);
            if (top > -64) y = top;
        }
        mInner = makePathGoto(BlockPos{c.x, y, c.z}, 2.0f);
        return JobStep::running();
    }

private:
    static constexpr int kLeg  = 32; // twice the distance the bot sees through the ground
    static constexpr int kLook = 48; // what a gather that `obtain` runs looks over

    JobStep end(JobStep r, SimulatedPlayer& sp) {
        r.facts.emplace_back("legs", std::to_string(mLeg));
        r.facts.emplace_back("depth", std::to_string(mDepth));
        auto f = sp.getFeetPos();
        r.facts.emplace_back("bot_at", fmt::format("{},{},{}", (int)std::floor(f.x), (int)std::floor(f.y + 0.1f), (int)std::floor(f.z)));
        return r;
    }

    std::string             mText;
    BlockPattern            mPattern;
    int                     mLegs;
    int                     mLeg{0};
    int                     mDepth{0};
    int                     mFails{0};
    bool                    mSurface{false}, mAway;
    std::set<std::tuple<int, int, int>> mPassed; // in sight at the start, with `away`
    std::string             mWhy;
    std::optional<ColumnXZ> mStart;
    std::unique_ptr<Job>    mInner;
};

} // namespace

std::unique_ptr<Job> makeProspect(std::string pattern, int legs, bool away) { return std::make_unique<ProspectJob>(std::move(pattern), legs, away); }
std::unique_ptr<Job> makeMine(BlockPos pos, bool needDrop) { return std::make_unique<MineJob>(pos, needDrop); }
std::unique_ptr<Job> makePlace(BlockPos pos, std::string item) { return std::make_unique<PlaceJob>(pos, std::move(item)); }
std::unique_ptr<Job> makeEat() { return std::make_unique<EatJob>(); }
std::unique_ptr<Job> makeFireResistance() { return std::make_unique<FireResistanceJob>(); }
std::unique_ptr<Job> makeMilk() { return std::make_unique<MilkJob>(); }
std::unique_ptr<Job> makeRecover() { return std::make_unique<RecoverJob>(); }
std::unique_ptr<Job> makeCollect(float radius, std::string leaveOn, std::vector<BlockPos> around, bool leaveRubble) {
    return std::make_unique<CollectJob>(radius, std::move(leaveOn), std::move(around), leaveRubble);
}
std::unique_ptr<Job> makeGather(std::string pattern, int count, int radius, std::string item, bool stay) {
    return std::make_unique<GatherJob>(std::move(pattern), count, radius, std::move(item), stay);
}
std::unique_ptr<Job> makeFlee() { return std::make_unique<FleeJob>(); }
std::unique_ptr<Job> makeRest() { return std::make_unique<RestJob>(); }
std::unique_ptr<Job> makeAttack(std::optional<ActorUniqueID> target, float radius) {
    return std::make_unique<AttackJob>(target, radius);
}

} // namespace karakuri
