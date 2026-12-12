// Jobs about another player: follow one, hand one items (docs/DESIGN.md 3, helping players). The
// player is kept by name and looked up every tick; a bot counts as a player here.

#include "mod/Jobs.h"

#include "mod/Game.h"
#include "mod/Mod.h"

#include "ll/api/service/Bedrock.h"

#include "mc/server/SimulatedPlayer.h"
#include "mc/world/actor/player/Inventory.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/level/Level.h"

#include <algorithm>
#include <cmath>

namespace karakuri {

namespace {

std::string fullName(std::string name) {
    if (name.find(':') == std::string::npos) name = "minecraft:" + name;
    return name;
}
std::string shortName(std::string const& name) { return name.rfind("minecraft:", 0) == 0 ? name.substr(10) : name; }

// The player called `name` when in the bot's dimension, or nullptr with `why` filled.
Player* playerNamed(SimulatedPlayer& sp, std::string const& name, std::string& why) {
    auto    level = ll::service::getLevel();
    Player* found = nullptr;
    if (level)
        level->forEachPlayer([&](Player& p) {
            if (p.getRealName() != name) return true;
            found = &p;
            return false;
        });
    if (!found) {
        why = fmt::format("no player named {} in the world", name);
        return nullptr;
    }
    if (found == &sp) {
        why = "that is the bot itself";
        return nullptr;
    }
    if (found->getDimensionId() != sp.getDimensionId()) {
        why = fmt::format("{} is in another dimension", name);
        return nullptr;
    }
    return found;
}

BlockPos blockOf(Vec3 const& f) { return {(int)std::floor(f.x), (int)std::floor(f.y + 0.5f), (int)std::floor(f.z)}; }

int countOf(Player const& p, std::string const& name) {
    auto& inv = p.getInventory();
    int   n   = 0;
    for (int i = 0; i < inv.getContainerSize(); ++i)
        if (auto const& it = inv.getItem(i); !it.isNull() && it.getTypeName() == name) n += it.mCount;
    if (auto const& off = p.getOffhandSlot(); !off.isNull() && off.getTypeName() == name) n += off.mCount; // a shield
    return n;
}

// The same with what it wears: a piece taken off to be given is counted before and after alike.
int heldCount(Player const& p, std::string const& name) { return countOf(p, name) + carriedCounts(p)[name] - inventoryCounts(p)[name]; }

// Walks after a player: a goto to where the player stands, aimed again when the player has moved
// on. `near` is how close it gets.
class Chase {
public:
    explicit Chase(float near) : mNear(near) {}

    // True once within `near` of the player. `failed` gets the reason when a walk there failed.
    bool step(SimulatedPlayer& sp, Player& target, std::string* failed = nullptr) {
        auto  to   = target.getFeetPos();
        float dist = sp.getFeetPos().distanceTo(to);
        if (dist <= mNear) {
            stop(sp);
            return true;
        }
        auto cell = blockOf(to);
        if (mWalk && (std::abs(cell.x - mGoal.x) + std::abs(cell.y - mGoal.y) + std::abs(cell.z - mGoal.z)) > 2) stop(sp); // it moved on
        if (!mWalk) {
            mGoal = cell;
            mWalk = makePathGoto(cell, std::max(1.0f, mNear - 0.5f));
        }
        auto r = mWalk->step(sp);
        if (r.finished()) {
            mWalk.reset();
            if (r.state == JobState::Failed && failed) *failed = r.reason;
        }
        return false;
    }

    void stop(SimulatedPlayer& sp) {
        if (mWalk) mWalk->cancel(sp);
        mWalk.reset();
    }
    void pause(SimulatedPlayer& sp) {
        if (mWalk) mWalk->pause(sp);
    }

private:
    float                mNear;
    BlockPos             mGoal{};
    std::unique_ptr<Job> mWalk;
};

// Stays near a player until stopped.
class FollowJob final : public Job {
public:
    FollowJob(std::string player, float distance) : mPlayer(std::move(player)), mChase(distance) {}

    std::string describe() const override { return "follow " + mPlayer; }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        mChase.pause(sp);
    }
    void cancel(SimulatedPlayer& sp) override {
        mChase.stop(sp);
        Job::pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        std::string why;
        auto*       target = playerNamed(sp, mPlayer, why);
        if (!target) {
            // Gone for a moment (dead and not yet back, a reconnect): wait a little before giving up.
            mChase.stop(sp);
            if (++mGone > 20 * 15) return JobStep::fail(why);
            return JobStep::running();
        }
        mGone = 0;
        if (mWait > 0) {
            --mWait;
            return JobStep::running();
        }
        std::string failed;
        if (mChase.step(sp, *target, &failed)) {
            mFailures = 0;
            sp.simulateLookAt(*target, sim::LookDuration::Instant);
            return JobStep::running();
        }
        if (!failed.empty()) {
            // No way there now: the player may be in the air or across water. Try again shortly,
            // and say so when it keeps failing.
            mWait = 40;
            if (++mFailures >= 5) return JobStep::fail(fmt::format("cannot get to {}: {}", mPlayer, failed));
        }
        return JobStep::running();
    }

private:
    std::string mPlayer;
    Chase       mChase;
    int         mGone{0}, mWait{0}, mFailures{0};
};

// Walks up to a player and drops items at their feet, as a player hands things over.
class GiveJob final : public Job {
public:
    GiveJob(std::string player, std::string item, int count) : mPlayer(std::move(player)), mItem(fullName(std::move(item))), mCount(count) {}

    std::string describe() const override {
        return fmt::format("give {} {} to {}", mCount > 0 ? std::to_string(mCount) : "all", shortName(mItem), mPlayer);
    }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        mChase.pause(sp);
    }
    void cancel(SimulatedPlayer& sp) override {
        mChase.stop(sp);
        Job::pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        std::string why;
        auto*       target = playerNamed(sp, mPlayer, why);
        if (!target) return mDropped > 0 ? result(sp, nullptr, why) : JobStep::fail(why);
        if (mDropped > 0) {
            // Thrown: give the player a moment to pick it up, then say what arrived.
            if (++mSince < 60 && countOf(*target, mItem) - mTheirs < mDropped) return JobStep::running();
            return result(sp, target, "");
        }
        if (++mTicks > 20 * 120) return JobStep::fail(fmt::format("did not get to {} in two minutes", mPlayer));
        int have = heldCount(sp, mItem);
        if (have == 0) return JobStep::fail(fmt::format("no {} in the inventory", shortName(mItem)));
        if (mCount > have) return JobStep::fail(fmt::format("only {} {} in the inventory", have, shortName(mItem)));
        std::string failed;
        if (!mChase.step(sp, *target, &failed)) {
            if (!failed.empty() && ++mFailures >= 3) return JobStep::fail(fmt::format("cannot get to {}: {}", mPlayer, failed));
            return JobStep::running();
        }
        // In front of the player: face them and let go. The engine throws a dropped stack the way
        // the bot looks, so the look has to be in place first (it applies a tick late).
        sp.simulateLookAt(*target, sim::LookDuration::Instant);
        if (++mFacing < 3) return JobStep::running();
        mTheirs  = countOf(*target, mItem);
        mMine    = have;
        int want = mCount > 0 ? mCount : have;
        // Worn pieces off into the pack this tick, before the armor reflex puts them back on.
        if (int short_ = want - countOf(sp, mItem); short_ > 0) takeOffWorn(sp, mItem, short_);
        auto& inv = sp.getInventory();
        for (int i = 0; i < inv.getContainerSize() && mDropped < want; ++i) {
            ItemStack it = inv.getItem(i);
            if (it.isNull() || it.getTypeName() != mItem) continue;
            int n = std::min<int>(it.mCount, want - mDropped);
            ItemStack out = it;
            out.set(n);
            if (!sp.drop(out, false)) continue;
            inv.removeItem(i, n);
            mDropped += n;
        }
        // The off hand last: a bot's only shield is held there.
        if (ItemStack off = sp.getOffhandSlot(); mDropped < want && !off.isNull() && off.getTypeName() == mItem) {
            int n = std::min<int>(off.mCount, want - mDropped);
            ItemStack out = off;
            out.set(n);
            if (sp.drop(out, false)) {
                off.set(off.mCount - n);
                sp.setOffhandSlot(off.mCount > 0 ? off : ItemStack::EMPTY_ITEM());
                mDropped += n;
            }
        }
        sp.sendInventory(false);
        if (mDropped == 0) return JobStep::fail("the engine refused to drop the items");
        return JobStep::running();
    }

private:
    JobStep result(SimulatedPlayer& sp, Player* target, std::string const& why) {
        // Counted from the inventories: what left the bot's, and what the player's gained.
        int gone = mMine - heldCount(sp, mItem); // not a piece still worn
        int got  = target ? std::max(0, countOf(*target, mItem) - mTheirs) : 0;
        auto msg = fmt::format("dropped {} {} in front of {}; {} picked up {}", gone, shortName(mItem), mPlayer, mPlayer, got);
        if (!why.empty()) msg += ": " + why;
        return JobStep::done(msg).with("gave", std::to_string(gone)).with("received", std::to_string(got)).with("to", mPlayer);
    }

    std::string mPlayer, mItem;
    int         mCount; // <= 0: all of it
    Chase       mChase{2.5f};
    int         mFailures{0}, mFacing{0};
    int         mDropped{0}, mSince{0};
    int         mTheirs{0}, mMine{0}; // counts of the item before the drop
};

} // namespace

std::unique_ptr<Job> makeFollow(std::string player, float distance) { return std::make_unique<FollowJob>(std::move(player), distance); }
std::unique_ptr<Job> makeGive(std::string player, std::string item, int count) {
    return std::make_unique<GiveJob>(std::move(player), std::move(item), count);
}

} // namespace karakuri
