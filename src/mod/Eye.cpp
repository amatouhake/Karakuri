// Eyes of ender (docs/DESIGN.md 8.3, task H): throwing one and reading where it flies.

#include "mod/Jobs.h"

#include "mod/Game.h"
#include "mod/Mod.h"

#include "mc/server/SimulatedPlayer.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/player/Inventory.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/level/BlockSource.h"

#include <cmath>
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
        Actor* eye = nullptr;
        for (auto* a : region.getEntities(box, 0.0f))
            if (a && a->isAlive() && a->getTypeName() == kSignal && !mOld.contains(a->getOrCreateUniqueID().rawID)) eye = a;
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

    std::set<int64_t>    mOld;
    Vec3                 mFrom, mStart, mLast;
    bool                 mSeen{false};
    int                  mEyesBefore{0};
    std::unique_ptr<Job> mInner;
};

} // namespace

std::unique_ptr<Job> makeThrowEye() { return std::make_unique<ThrowEyeJob>(); }

} // namespace karakuri
