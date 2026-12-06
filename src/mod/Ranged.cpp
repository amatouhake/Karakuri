// Shooting a bow at a target (docs/DESIGN.md 8.3, tasks F and I): the aim allows for the arrow's
// drop (core/Ballistics.h) and leads a moving target by its speed.

#include "mod/Jobs.h"

#include "core/Ballistics.h"
#include "mod/Game.h"
#include "mod/Mod.h"
#include "mod/World.h"

#include "mc/server/SimulatedPlayer.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/phys/AABB.h"

#include <cmath>

namespace karakuri {

namespace {

class ShootJob final : public Job {
public:
    ShootJob(std::string type, float radius) : mType(std::move(type)), mRadius(radius) {
        if (!mType.empty() && mType.find(':') == std::string::npos) mType = "minecraft:" + mType;
    }

    std::string describe() const override { return mType.empty() ? "shoot" : fmt::format("shoot {}", mType); }
    JobTraits   traits() const override { return {.rawGaze = true}; }
    std::string doing() const override { return fmt::format("{} arrows", mShots); }
    void        pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        mDrawing = 0;
    }

    JobStep step(SimulatedPlayer& sp) override {
        if (++mTicks > 20 * 120) return finish(sp, JobStep::fail(fmt::format("timed out after {} arrows", mShots)));
        Actor* t = target(sp);
        if (!t) {
            if (mHadTarget) return finish(sp, JobStep::done(fmt::format("target gone after {} arrows", mShots)));
            return finish(sp, JobStep::fail(mType.empty() ? "no monster within range" : fmt::format("no {} within {:.0f} blocks", mType, mRadius)));
        }
        mHadTarget = true;
        if (inventoryCounts(sp)["minecraft:arrow"] == 0) return finish(sp, JobStep::fail(fmt::format("out of arrows after {}", mShots)));
        int slot = bringToHotbar(sp, "minecraft:bow");
        if (slot < 0) return finish(sp, JobStep::fail("no bow"));
        if (sp.getSelectedItemSlot() != slot) {
            sp.simulateStopUsingItem();
            sp.setSelectedSlot(slot);
            mDrawing = 0;
        }
        auto eye = sp.getEyePos();
        auto aim = aimPoint(sp, *t, eye);
        if (!aim) return finish(sp, JobStep::fail("target out of the bow's range"));
        sp.simulateLookAt(*aim, sim::LookDuration::Instant);
        if (mCooldown > 0) {
            --mCooldown;
            return JobStep::running();
        }
        if (mDrawing == 0) {
            sp.simulateUseItem();
            mDrawing = 1;
            return JobStep::running();
        }
        if (++mDrawing < kDraw) return JobStep::running();
        sp.simulateStopUsingItem();
        ++mShots;
        mDrawing  = 0;
        mCooldown = 3;
        return JobStep::running();
    }

private:
    static constexpr int kDraw = 22; // ticks: a full draw is 20

    JobStep finish(SimulatedPlayer& sp, JobStep r) {
        sp.simulateStopUsingItem();
        r.facts.emplace_back("arrows", std::to_string(mShots));
        return r;
    }

    Actor* target(SimulatedPlayer& sp) {
        auto   c = sp.getPosition();
        AABB   box{c - Vec3{mRadius, mRadius, mRadius}, c + Vec3{mRadius, mRadius, mRadius}};
        Actor* best = nullptr;
        float  bestD = mRadius * mRadius;
        for (auto* a : sp.getDimensionBlockSource().getEntities(box, 0.0f)) {
            if (!a || a == &sp || !a->isAlive()) continue;
            if (mType.empty() ? !hostileTo(*a, sp) : a->getTypeName() != mType) continue;
            float d = a->getPosition().distanceToSqr(c);
            if (d < bestD) {
                bestD = d;
                best  = a;
            }
        }
        return best;
    }

    // The point to look at: the target's middle where it will be when the arrow gets there, raised
    // for the drop.
    static std::optional<Vec3> aimPoint(SimulatedPlayer& sp, Actor& t, Vec3 const& eye) {
        auto  feet = t.getPosition();
        float h    = t.getEyePos().y - feet.y;
        Vec3  mid{feet.x, feet.y + h * 0.6f, feet.z};
        auto  v    = t.getPosDelta();
        for (int i = 0; i < 2; ++i) {
            float dist  = std::sqrt((mid.x - eye.x) * (mid.x - eye.x) + (mid.z - eye.z) * (mid.z - eye.z));
            float ticks = dist / 2.6f;
            mid         = Vec3{feet.x + v.x * ticks, feet.y + h * 0.6f + v.y * ticks, feet.z + v.z * ticks};
        }
        float dx = mid.x - eye.x, dz = mid.z - eye.z;
        float dist  = std::sqrt(dx * dx + dz * dz);
        auto  pitch = aimPitch(dist, mid.y - eye.y);
        if (!pitch) return std::nullopt;
        if (dist < 0.01f) return mid;
        float ux = dx / dist, uz = dz / dist;
        return Vec3{eye.x + ux * 10.0f, eye.y + std::tan(*pitch) * 10.0f, eye.z + uz * 10.0f};
    }

    std::string mType;
    float       mRadius;
    int         mTicks{0}, mDrawing{0}, mShots{0}, mCooldown{0};
    bool        mHadTarget{false};
};

} // namespace

std::unique_ptr<Job> makeShoot(std::string type, float radius) { return std::make_unique<ShootJob>(std::move(type), radius); }

} // namespace karakuri
