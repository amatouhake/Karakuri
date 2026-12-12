// Eyes of ender (docs/DESIGN.md 8.3, task H): throwing one and reading where it flies.

#include "mod/Jobs.h"

#include <optional>

#include "core/BlockMatch.h"
#include "core/Stronghold.h"
#include "mod/Game.h"
#include "mod/World.h"
#include "mod/Mod.h"

#include "mc/server/SimulatedPlayer.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/player/Inventory.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/level/block/BlockType.h"
#include "mc/world/level/block/states/BlockState.h"
#include "mc/world/level/block/states/BlockStateInstance.h"

#include <cmath>
#include <map>
#include <set>

namespace karakuri {

namespace {

constexpr char const* kEye    = "minecraft:ender_eye";
constexpr char const* kSignal = "minecraft:eye_of_ender_signal";

int countItem(Player const& p, std::string const& name) {
    auto& inv = p.getInventory();
    int   n   = 0;
    for (int i = 0; i < inv.getContainerSize(); ++i)
        if (auto const& it = inv.getItem(i); !it.isNull() && it.getTypeName() == name) n += it.mCount;
    return n;
}


// A block state read by its name (the game's accessor for the eye bit is not in the SDK).
std::optional<int> stateNamed(Block const& b, std::string_view name) {
    for (auto const& [id, inst] : *b.getBlockType().mStates)
        if (inst.mState->mName->getString() == name) return inst.get<int>(b.getData());
    return std::nullopt;
}

bool hasEye(BlockSource& region, BlockPos const& p) { return stateNamed(region.getBlock(p), "end_portal_eye_bit").value_or(0) != 0; }

// Puts an eye of ender into every frame within 16 that has none, from where the bot can reach it,
// until the portal opens. Done when end_portal blocks are there.
class FillPortalJob final : public Job {
public:
    std::string describe() const override { return "fill the portal"; }
    std::string doing() const override { return fmt::format("{} eyes put in", mPut); }
    JobStep     step(SimulatedPlayer& sp) override {
        if (mInner) {
            auto r = mInner->step(sp);
            if (!r.finished()) return JobStep::running();
            mInner.reset();
        }
        auto& region = sp.getDimensionBlockSource();
        // Uses 2 ticks apart: 4 took and the next 24 did nothing (all in 3 s). A player's are slower.
        if (mCool > 0) {
            --mCool;
            return JobStep::running();
        }
        if (mUsed) { // after a use: did it take?
            mUsed = false;
            if (hasEye(region, mFrame)) ++mPut;
            else if (++mTries[mFrame.hash()] >= 3) mSkip.insert(mFrame.hash());
        }
        auto frames = findBlocks(sp, BlockPattern("end_portal_frame"), 48, 12);
        if (frames.empty()) return JobStep::fail("no end_portal_frame within 48");
        int empty = 0;
        std::optional<BlockPos> next;
        for (auto const& h : frames) {
            if (hasEye(region, h.pos)) continue;
            ++empty;
            if (!next && !mSkip.contains(h.pos.hash())) next = h.pos;
        }
        auto portal = findBlocks(sp, BlockPattern("end_portal"), 48, 1);
        if (empty == 0) {
            if (!portal.empty())
                return JobStep::done(fmt::format("the portal is open: {} eyes put in, {} frames", mPut, frames.size()))
                    .with("portal_x", std::to_string(portal[0].pos.x))
                    .with("portal_y", std::to_string(portal[0].pos.y))
                    .with("portal_z", std::to_string(portal[0].pos.z))
                    .with("eyes_put", std::to_string(mPut));
            if (++mWait > 40) return JobStep::fail(fmt::format("all {} frames have eyes and no portal opened (12 make a ring)", frames.size()));
            return JobStep::running();
        }
        if (!next) return JobStep::fail(fmt::format("{} frames still without an eye, none of them took one", empty));
        if (countItem(sp, kEye) <= 0) return JobStep::fail(fmt::format("out of ender_eye with {} frames still empty", empty)).with("frames_empty", std::to_string(empty));
        Vec3 top{next->x + 0.5f, next->y + 0.9f, next->z + 0.5f};
        // A frame that did not take an eye from 5 blocks is tried again from beside it (seen: 4 of 12
        // took one from where the bot stood, 8 across the portal's pit did not).
        bool  again = mTries[next->hash()] > 0;
        float reach = again ? 2.5f : kReach;
        if (!withinReach(sp, top, reach)) {
            if (++mWalks > 60) return JobStep::fail("could not get within reach of the frames");
            mInner = makeApproach(*next, again ? 1.5f : 4.0f);
            return JobStep::running();
        }
        int slot = bringToHotbar(sp, kEye);
        if (slot < 0) return JobStep::fail("could not bring an ender_eye to the hotbar");
        sp.setSelectedSlot(slot);
        sp.simulateLookAt(top, sim::LookDuration::Instant);
        sp.simulateUseItemInSlotOnBlock(slot, *next, ScriptModuleMinecraft::ScriptFacing::Up, {0.5f, 1.0f, 0.5f});
        mFrame = *next;
        mUsed  = true;
        mCool  = 8;
        return JobStep::running();
    }

private:
    int                  mPut{0}, mWait{0}, mWalks{0}, mCool{0};
    bool                 mUsed{false};
    BlockPos             mFrame;
    std::map<size_t, int> mTries;
    std::set<size_t>     mSkip;
    std::unique_ptr<Job> mInner;
};

// Throws one eye, follows it until it is gone (about 4 s: it drops as an item or shatters) and picks
// it up when it dropped. Done with the way it flew from where it was thrown: a line toward the
// nearest stronghold (seen within a few degrees of `locate`, SPIKE-1.md).
class ThrowEyeJob final : public Job {
public:
    std::string describe() const override { return "throw an eye of ender"; }
    JobStep     step(SimulatedPlayer& sp) override {
        if (mInner) {
            auto r = mInner->step(sp);
            if (!r.finished()) return JobStep::running();
            mInner.reset();
            return finish(sp);
        }
        auto& region = sp.getDimensionBlockSource();
        auto  c      = sp.getPosition();
        AABB  box{c - Vec3{24, 24, 24}, c + Vec3{24, 24, 24}};
        if (mTicks++ == 0) {
            if (!hasItem(sp, kEye)) return JobStep::fail("no ender_eye in the inventory");
            int slot = bringToHotbar(sp, kEye);
            if (slot < 0) return JobStep::fail("could not bring an ender_eye to the hotbar");
            sp.setSelectedSlot(slot);
            for (auto* a : region.getEntities(box, 0.0f))
                if (a && a->getTypeName() == kSignal) mOld.insert(a->getOrCreateUniqueID().rawID);
            auto f = sp.getFeetPos();
            mFrom  = f;
            sp.simulateLookAt(Vec3{f.x + 4, f.y + 6, f.z}, sim::LookDuration::Instant);
            return JobStep::running();
        }
        if (mTicks == 2) {
            mEyesBefore = countItem(sp, kEye);
            if (!sp.simulateUseItem()) return JobStep::fail("the throw did nothing");
            return JobStep::running();
        }
        // The first new eye is this throw's (the nearest, if two came at once); after that only that one is
        // followed, so another bot's throw nearby is not taken for its end.
        Actor* eye = nullptr;
        for (auto* a : region.getEntities(box, 0.0f)) {
            if (!a || !a->isAlive() || a->getTypeName() != kSignal) continue;
            auto id = a->getOrCreateUniqueID().rawID;
            if (mEye ? id != *mEye : mOld.contains(id)) continue;
            if (!eye || a->getPosition().distanceTo(c) < eye->getPosition().distanceTo(c)) eye = a;
        }
        if (eye && !mEye) mEye = eye->getOrCreateUniqueID().rawID;
        if (eye) {
            if (!mSeen) mStart = eye->getPosition();
            mSeen = true;
            mLast = eye->getPosition();
            return mTicks > 200 ? finish(sp) : JobStep::running();
        }
        if (!mSeen) return mTicks > 40 ? JobStep::fail("no eye seen in the air after the throw") : JobStep::running();
        // Gone: dropped as an item where it stopped, or shattered. Only what lies under where it
        // stopped: a collect of every item around walked off after stone and dirt and dug 12 down.
        mInner = makeCollect(16.0f, {}, {BlockPos{(int)std::floor(mLast.x), (int)std::floor(mLast.y) - 2, (int)std::floor(mLast.z)}});
        return JobStep::running();
    }

private:
    JobStep finish(SimulatedPlayer& sp) {
        float dx = mLast.x - mStart.x, dz = mLast.z - mStart.z, dy = mLast.y - mStart.y;
        float len = std::hypot(dx, dz);
        if (len < 1.0f) return JobStep::fail(fmt::format("the eye did not fly sideways ({:.1f} blocks; {:.1f} up or down)", len, dy));
        float ux = dx / len, uz = dz / len;
        // Degrees as a compass reads them: 0 north (-z), 90 east (+x).
        float heading = std::fmod(std::atan2(ux, -uz) * 57.29578f + 360.0f, 360.0f);
        int   back    = countItem(sp, kEye) - (mEyesBefore - 1);
        auto  r       = JobStep::done(fmt::format(
            "it flew {:.0f} blocks toward heading {:.0f} (0 north, 90 east) from ({:.0f},{:.0f}){}; {}", len, heading, mFrom.x, mFrom.z,
            dy < -3 ? ", going down: the stronghold is near or under" : "", back > 0 ? "picked it up again" : "it shattered"
        ));
        return std::move(r)
            .with("from_x", fmt::format("{:.1f}", mFrom.x))
            .with("from_z", fmt::format("{:.1f}", mFrom.z))
            .with("dir_x", fmt::format("{:.3f}", ux))
            .with("dir_z", fmt::format("{:.3f}", uz))
            .with("heading", fmt::format("{:.0f}", heading))
            .with("flew", fmt::format("{:.1f}", len))
            .with("dy", fmt::format("{:.1f}", dy))
            .with("eye_back", back > 0 ? "true" : "false");
    }

    std::set<int64_t>      mOld;
    std::optional<int64_t> mEye;
    Vec3                 mFrom, mStart, mLast;
    bool                 mSeen{false};
    int                  mEyesBefore{0};
    std::unique_ptr<Job> mInner;
};


// Follows eyes of ender to a stronghold and digs down to its portal room. A thrown eye flies straight
// at the stronghold (seen: heading 34 from three places 300 blocks apart, `locate` 33.8), so the
// trip walks a line beside the first eye's, 48 blocks a leg, throws again on the way and heads for
// where the lines cross; there it digs down 15 blocks at a time, looking for the portal's frames
// (seen in the lab world: 12 frames at y 13, 17 blocks from where `locate` points, under bricks from
// y 44). It keeps `keep` eyes for the frames and throws only what it has over that.
// Where a bot's last search saw the lines cross, by its name: a search a reflex stopped is sent again.
std::map<std::string, StrongholdGuess>& rememberedGuess() {
    static std::map<std::string, StrongholdGuess> m;
    return m;
}

class FindStrongholdJob final : public Job {
public:
    explicit FindStrongholdJob(int keep) : mKeep(keep) {}
    std::string describe() const override { return "find the stronghold"; }
    std::string doing() const override {
        if (mDown) return fmt::format("digging down at ({:.0f},{:.0f}), {} throws", mTarget.x, mTarget.y, mSights.size());
        return fmt::format("{} throws, {:.0f} blocks to {}", mSights.size(), mLeft, mGuess ? "where the lines cross" : "go along the line");
    }
    JobStep step(SimulatedPlayer& sp) override {
        if (mInner) {
            auto r = mInner->step(sp);
            if (!r.finished()) return JobStep::running();
            mInner.reset();
            if (mRoom) { // the walk to the frames is over
                auto f = sp.getFeetPos();
                auto d = std::hypot(f.x - mRoom->x, f.z - mRoom->z);
                if (r.state != JobState::Done) note(fmt::format("the walk to the frames stopped {:.0f} blocks off: {}", d, r.reason));
                // Again from where it stopped: a creeper in the halls turned a walk back three times
                // in a row, and the bot ended 31 blocks off, out of fill_portal's search.
                if (d > 8 && ++mRoomWalks < 4) {
                    mInner = makeApproach(mRoomFrame, 4.0f);
                    return JobStep::running();
                }
                mFound = std::move(mFound).with("room_off", fmt::format("{:.0f}", d));
                if (d > 8) mFound.reason += fmt::format("; the bot stopped {:.0f} blocks from it", d);
                return std::move(mFound);
            }
            if (mThrowing) {
                mThrowing = false;
                onThrow(sp, r);
            } else if (r.state != JobState::Done && !mDown) {
                ++mFails;
            } else {
                mFails = 0;
            }
            if (mDown) return looked(sp);
        }
        if (mFails >= 8) return JobStep::fail(fmt::format("8 legs in a row went nowhere ({} throws)", mSights.size()));
        auto f = sp.getFeetPos();
        if (mDown) return dig(sp);
        bool canThrow = countItem(sp, kEye) > mKeep;
        // Sent again after a reflex stopped it at the room's door: an eye thrown underground there and
        // walks along its line went nowhere (8 legs), with the frames 20 blocks off.
        if (!mLookedFirst) {
            mLookedFirst = true;
            auto r       = looked(sp);
            if (mRoom) return r;
            // ...and goes back to where the lines crossed before, not along a new line from one
            // throw (seen: 200 blocks the wrong way from the room's door).
            if (auto it = rememberedGuess().find(sp.getRealName()); it != rememberedGuess().end() && (int)sp.getDimensionId() == 0) {
                mGuess     = it->second;
                mLastThrow = {f.x, f.z};
                note(fmt::format("back to where the lines crossed before, ({:.0f},{:.0f})", mGuess->x, mGuess->z));
            }
        }
        if (mSights.empty() && !mGuess) {
            if (!canThrow) return JobStep::fail(fmt::format("needs more than {} ender_eye: those are kept for the frames", mKeep));
            return throwEye(sp);
        }
        // Where to walk: where the lines cross, or along a line 60 blocks beside the first (lines
        // from on the first would be the same line).
        if (!mGuess && !canThrow)
            return JobStep::fail(fmt::format(
                "{} line(s) and no crossing, and no ender_eye to throw over the {} kept for the frames: one line alone does not lead to the stronghold",
                mSights.size(), mKeep
            ));
        if (mGuess) {
            mTarget = {mGuess->x, mGuess->z};
        } else {
            // A search sent again may have its crossing and no throws of its own: the line is read only here.
            auto const& first = mSights.front();
            float       ux = first.dx, uz = first.dz;
            float along = (f.x - first.x) * ux + (f.z - first.z) * uz + 400;
            mTarget     = {first.x + ux * along - uz * 60, first.z + uz * along + ux * 60};
        }
        float dx = mTarget.x - f.x, dz = mTarget.y - f.z;
        mLeft = std::hypot(dx, dz);
        float since = std::hypot(f.x - mLastThrow.x, f.z - mLastThrow.y);
        // Again on the way: every 200 blocks until the lines cross, then as the place gets nearer.
        if (canThrow && ((!mGuess && since >= 200) || (mGuess && since >= std::max(48.0f, mLeft / 2) && mLeft > 12))) return throwEye(sp);
        if (mGuess && mLeft < 8) {
            mDown = true;
            note(fmt::format("at the crossing ({:.0f},{:.0f}) after {} throws, digging down", mTarget.x, mTarget.y, mSights.size()));
            return looked(sp);
        }
        if (++mLegs > 400) return JobStep::fail("400 legs without getting there");
        float step = std::min(48.0f, mLeft);
        float ax = dx / mLeft, az = dz / mLeft;
        if (mFails > 0) { // round what stopped the last leg: off to one side, then the other
            float turn = (mFails % 2 ? 1.0f : -1.0f) * 0.9f;
            float c = std::cos(turn), s = std::sin(turn);
            float rx = ax * c - az * s, rz = ax * s + az * c;
            ax = rx, az = rz, step = 24;
        }
        int x = (int)std::floor(f.x + ax * step), z = (int)std::floor(f.z + az * step);
        auto& region = sp.getDimensionBlockSource();
        int   y      = region.getChunkAt(BlockPos{x, 64, z}) ? region.getAboveTopSolidBlock(x, z, false, false) : (int)f.y;
        if (y < -60 || y > 300) y = (int)f.y;
        // Over the sea, its top and not its floor (water is not solid).
        for (int i = 0; i < 64 && blockName(region, {x, y, z}).find("water") != std::string::npos; ++i) ++y;
        mInner = makePathGoto(BlockPos{x, y, z}, 4.0f);
        return JobStep::running();
    }

private:
    JobStep throwEye(SimulatedPlayer& sp) {
        auto f     = sp.getFeetPos();
        mLastThrow = {f.x, f.z};
        mThrowing  = true;
        mInner     = makeThrowEye();
        return JobStep::running();
    }
    void onThrow(SimulatedPlayer& sp, JobStep const& r) {
        if (r.state != JobState::Done) {
            note("a throw failed: " + r.reason);
            return;
        }
        auto get = [&](char const* k) {
            for (auto const& [key, v] : r.facts)
                if (key == k) return std::stof(v);
            return 0.0f;
        };
        mSights.push_back({get("from_x"), get("from_z"), get("dir_x"), get("dir_z")});
        // A shattered eye is one fewer for the frames: said as it goes (an agent saw three of four
        // gone only from the inventory afterwards).
        bool back = std::any_of(r.facts.begin(), r.facts.end(), [](auto const& kv) { return kv.first == "eye_back" && kv.second == "true"; });
        if (!back) {
            ++mShattered;
            note(fmt::format("the eye shattered, {} ender_eye left", countItem(sp, kEye)));
        }
        auto g = strongholdGuess(mSights, 1.0f);
        if (g && g->spread < 16) {
            bool first = !mGuess;
            mGuess     = g;
            rememberedGuess()[sp.getRealName()] = *g;
            auto f     = sp.getFeetPos();
            note(fmt::format("the lines cross at ({:.0f},{:.0f}), {:.0f} blocks off{}", g->x, g->z, std::hypot(g->x - f.x, g->z - f.z), first ? "" : " (again, nearer)"));
        } else if (mSights.size() == 1) {
            note(fmt::format("the eye flew toward heading {:.0f}", std::fmod(std::atan2(mSights[0].dx, -mSights[0].dz) * 57.29578f + 360.0f, 360.0f)));
        }
    }
    // Down 15 at a time where the lines cross, looking for the frames each time.
    JobStep looked(SimulatedPlayer& sp) {
        auto hits = findBlocks(sp, BlockPattern("end_portal_frame"), 48, 12);
        // The search reaches 16 up and down: also 20 lower (seen: the frames 17 under a bot dug in
        // beside the room, and the job sent again went off along a new line).
        if (hits.empty()) {
            BlockPos f{sp.getFeetPos()};
            hits = findBlocksAround(sp, {f.x, f.y - 20, f.z}, BlockPattern("end_portal_frame"), 48, 12);
        }
        if (!hits.empty()) {
            float x = 0, y = 0, z = 0;
            for (auto const& h : hits) x += h.pos.x, y += h.pos.y, z += h.pos.z;
            float n = (float)hits.size();
            note(fmt::format("{} portal frames in sight, walking to them", hits.size()));
            // There, not where it saw them from (seen: 22 blocks off, through the stronghold's walls).
            mRoom  = Vec3{x / n, y / n, z / n};
            mRoomFrame = hits.front().pos;
            mInner     = makeApproach(mRoomFrame, 4.0f);
            mFound = JobStep::done(fmt::format("found the portal room: {} frames round ({:.0f},{:.0f},{:.0f}) after {} throws", hits.size(), x / n, y / n, z / n, mSights.size()))
                .with("frames", std::to_string(hits.size()))
                .with("room_x", fmt::format("{:.0f}", x / n))
                .with("room_y", fmt::format("{:.0f}", y / n))
                .with("room_z", fmt::format("{:.0f}", z / n))
                .with("throws", std::to_string(mSights.size()))
                .with("eyes_shattered", std::to_string(mShattered))
                .with("eyes_left", std::to_string(countItem(sp, kEye)));
            return JobStep::running();
        }
        return JobStep::running();
    }
    JobStep dig(SimulatedPlayer& sp) {
        auto f = sp.getFeetPos();
        if (f.y < -40 || ++mDigs > 10) return JobStep::fail(fmt::format("no portal frames down to y {:.0f} at ({:.0f},{:.0f})", f.y, mTarget.x, mTarget.y));
        mInner = makePathGoto(BlockPos{(int)std::floor(mTarget.x), (int)std::floor(f.y) - 15, (int)std::floor(mTarget.y)}, 2.0f);
        return JobStep::running();
    }

    int                            mKeep;
    std::vector<EyeSight>          mSights;
    std::optional<StrongholdGuess> mGuess;
    struct XZ {
        float x{0}, y{0};
    };
    XZ                   mTarget, mLastThrow;
    float                mLeft{0};
    bool                 mThrowing{false}, mDown{false};
    int                  mFails{0}, mLegs{0}, mDigs{0};
    std::optional<Vec3>  mRoom;
    BlockPos             mRoomFrame;
    int                  mRoomWalks{0};
    bool                 mLookedFirst{false};
    int                  mShattered{0};
    JobStep              mFound;
    std::unique_ptr<Job> mInner;
};

} // namespace

std::unique_ptr<Job> makeThrowEye() { return std::make_unique<ThrowEyeJob>(); }
std::unique_ptr<Job> makeFindStronghold(int keep) { return std::make_unique<FindStrongholdJob>(keep); }
std::unique_ptr<Job> makeFillPortal() { return std::make_unique<FillPortalJob>(); }

} // namespace karakuri
