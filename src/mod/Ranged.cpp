// Shooting a bow at a target (docs/DESIGN.md 8.3, tasks F and I): the aim allows for the arrow's
// drop (core/Ballistics.h) and leads a moving target by its speed.

#include "mod/Jobs.h"

#include "core/Ballistics.h"
#include "mod/Game.h"
#include "mod/Mod.h"
#include "mod/World.h"

#include "mc/server/SimulatedPlayer.h"
#include "mc/world/actor/monster/EnderDragon.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/Level.h"
#include "mc/world/phys/AABB.h"

#include <ll/api/service/Bedrock.h>

#include <algorithm>
#include <cmath>
#include <set>

namespace karakuri {

namespace {

class ShootJob final : public Job {
public:
    ShootJob(std::string type, float radius, ShootOptions opt) : mType(std::move(type)), mRadius(radius), mOpt(opt) {
        if (!mType.empty() && mType.find(':') == std::string::npos) mType = "minecraft:" + mType;
    }

    std::string describe() const override { return mType.empty() ? "shoot" : fmt::format("shoot {}", mType); }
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
        if (!mHadTarget) mStartHealth = (float)t->getHealth();
        mHadTarget = true;
        mHealth    = (float)t->getHealth();
        follow(sp, *t);
        if (mOpt.maxArrows > 0 && mShots >= mOpt.maxArrows) {
            // The last arrow is still on its way: what it did is part of the answer.
            if (!mFlying.empty() && mTicks - mLastShot < 60) return JobStep::running();
            return finish(sp, JobStep::done(fmt::format("{} arrows shot", mShots)));
        }
        if (inventoryCounts(sp)["minecraft:arrow"] == 0) {
            // The last arrow still on its way (or not seen yet, a tick or two after it left): it may yet
            // hit, and a kill is no failure.
            if (mShots > 0 && mTicks - mLastShot < 60 && (!mFlying.empty() || mTicks - mLastShot < 5)) return JobStep::running();
            return finish(sp, JobStep::fail(fmt::format("out of arrows after {}", mShots)));
        }
        int slot = bringToHotbar(sp, "minecraft:bow");
        if (slot < 0) return finish(sp, JobStep::fail("no bow"));
        if (sp.getSelectedItemSlot() != slot) {
            sp.simulateStopUsingItem();
            sp.setSelectedSlot(slot);
            mDrawing = 0;
        }
        auto eye  = sp.getEyePos();
        auto shot = aim(sp, *t, eye);
        if (!shot) return finish(sp, JobStep::fail("target out of the bow's range"));
        sp.simulateLookAt(shot->look, sim::LookDuration::Instant);
        // Only released along a clear way: an arrow into the pillar under a crystal is lost. A
        // moving target may come clear; one that stays hidden for 3 s is reported.
        if (!shot->clear) {
            if (++mBlocked > 60) return finish(sp, JobStep::fail(fmt::format("no clear shot from here after {} arrows", mShots)).with("blocked", "true"));
        } else {
            mBlocked = 0;
            // Clear, and still none loosed: a bot in a hole aimed two minutes at a blaze a block from its eyes.
            if (++mHeld > 200) return finish(sp, JobStep::fail(fmt::format("no clear shot from here after {} arrows: none loosed in 10 s", mShots)).with("blocked", "true"));
        }
        if (mCooldown > 0) {
            --mCooldown;
            return JobStep::running();
        }
        if (mDrawing == 0) {
            sp.simulateUseItem();
            mDrawing = 1;
            return JobStep::running();
        }
        if (++mDrawing < kDraw || !shot->clear) return JobStep::running();
        // Held while the head points elsewhere: the gaze guard turns it from an enderman the aim
        // passes near (the End is full of them), and an arrow loosed then goes astray.
        auto  view = sp.getViewVector();
        Vec3  want = shot->look - eye;
        float len  = want.length();
        // Within a degree: a high arc goes 5 blocks farther or shorter for each degree of pitch, and
        // 0.998 (3.6 degrees) let arrows go 4 blocks wide of a crystal 40 off.
        if (len > 0.01f && (view.x * want.x + view.y * want.y + view.z * want.z) / len < 0.99985f) return JobStep::running();
        mAimPitch  = len > 0.01f ? std::asin(std::clamp(want.y / len, -1.0f, 1.0f)) * 57.2958f : 0;
        mViewPitch = std::asin(std::clamp(view.y, -1.0f, 1.0f)) * 57.2958f;
        sp.simulateStopUsingItem();
        ++mShots;
        mHeld     = 0;
        mLastShot = mTicks;
        mLooking  = 3;
        mDrawing  = 0;
        mCooldown = 3;
        return JobStep::running();
    }

private:
    static constexpr int kDraw = 22; // ticks: a full draw is 20

    struct Shot {
        Vec3 look;
        bool clear{true};
    };

    // Each arrow from leaving the bow until it stops or is gone: how near it came to the point aimed
    // at, logged, so that a miss says where it went (short, long, wide, into something).
    struct Flying {
        ActorUniqueID id;
        int           n{0}, ticks{0};
        float         nearest{1e9f};
        Vec3          at, aim;
        std::string   speeds; // its first few ticks' velocity: what core/Ballistics.h assumes, checked
        float         pitch{0}, viewPitch{0}, launch{-99};
        Vec3          from;
    };

    void follow(SimulatedPlayer& sp, Actor& t) {
        auto level = ll::service::getLevel();
        if (!level) return;
        if (mLooking > 0) {
            --mLooking;
            auto c = sp.getEyePos();
            AABB box{c - Vec3{4, 4, 4}, c + Vec3{4, 4, 4}};
            for (auto* a : sp.getDimensionBlockSource().getEntities(box, 0.0f)) {
                if (!a || a->getTypeName() != "minecraft:arrow" || a->getOwnerId() != sp.getOrCreateUniqueID()) continue;
                auto id = a->getOrCreateUniqueID();
                if (std::any_of(mFlying.begin(), mFlying.end(), [&](Flying const& f) { return f.id == id; }) || mSeenArrows.contains(id.rawID)) continue;
                mSeenArrows.insert(id.rawID);
                mFlying.push_back({id, mShots});
                mFlying.back().pitch     = mAimPitch;
                mFlying.back().viewPitch = mViewPitch;
                mFlying.back().from      = sp.getEyePos();
                mLooking = 0;
                break;
            }
        }
        auto aim = aimAt(t);
        for (auto it = mFlying.begin(); it != mFlying.end();) {
            auto* a    = level->fetchEntity(it->id, false);
            bool  done = !a || ++it->ticks > 100;
            if (a) {
                auto p = a->getPosition();
                if (it->ticks <= 4) {
                    auto v = a->getPosDelta();
                    if (it->launch < -90) it->launch = std::atan2(v.y, std::hypot(v.x, v.z)) * 57.2958f;
                    it->speeds += fmt::format(" ({:.3f},{:.3f},{:.3f})", v.x, v.y, v.z);
                }
                float d = p.distanceTo(aim);
                if (d < it->nearest) {
                    it->nearest = d;
                    it->at      = p;
                    it->aim     = aim;
                }
                done = done || (it->ticks > 2 && a->getPosDelta().lengthSqr() < 1e-4f);
            }
            if (!done) {
                ++it;
                continue;
            }
            auto stop = a ? a->getPosition() : it->at;
            logger().info("{} arrow {}: nearest {:.1f} from the aim at ({:.1f},{:.1f},{:.1f}), aim ({:.1f},{:.1f},{:.1f}); {} at ({:.1f},{:.1f},{:.1f}); pitch {:.2f} view {:.2f} launch {:.2f} from ({:.1f},{:.1f},{:.1f}); v{}",
                          sp.getRealName(), it->n, it->nearest, it->at.x, it->at.y, it->at.z, it->aim.x, it->aim.y, it->aim.z,
                          a ? "stopped" : "gone", stop.x, stop.y, stop.z, it->pitch, it->viewPitch, it->launch, it->from.x, it->from.y, it->from.z, it->speeds);
            it = mFlying.erase(it);
        }
    }

    JobStep finish(SimulatedPlayer& sp, JobStep r) {
        sp.simulateStopUsingItem();
        r.facts.emplace_back("arrows", std::to_string(mShots));
        if (mHadTarget) {
            r.facts.emplace_back("target_health", fmt::format("{:.0f}", mHealth));
            r.facts.emplace_back("target_health_before", fmt::format("{:.0f}", mStartHealth));
        }
        return r;
    }

    Actor* target(SimulatedPlayer& sp) {
        if (mOpt.target) {
            auto  level = ll::service::getLevel();
            auto* a     = level ? level->fetchEntity(*mOpt.target, false) : nullptr;
            return a && a->isAlive() && a->getPosition().distanceTo(sp.getPosition()) <= mRadius ? a : nullptr;
        }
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
        if (best) mOpt.target = best->getOrCreateUniqueID();
        return best;
    }

    // The point the arrow is to pass through: the dragon's head (its body takes a quarter), or
    // another target's middle, where it will be when the arrow gets there.
    static Vec3 aimAt(Actor& t) {
        if (t.getTypeName() == "minecraft:ender_crystal") return crystalAim(t.getPosition());
        if (t.getTypeName() == "minecraft:ender_dragon")
            if (AABB* h = static_cast<EnderDragon&>(t).mHead; h && h->max.y > h->min.y) return (h->min + h->max) * 0.5f;
        auto  feet = t.getPosition();
        float h    = t.getEyePos().y - feet.y;
        return Vec3{feet.x, feet.y + std::max(0.5f, h * 0.6f), feet.z};
    }

    // Where to look so that the arrow comes down on the target, and whether its way is clear.
    std::optional<Shot> aim(SimulatedPlayer& sp, Actor& t, Vec3 const& eye) {
        auto base = aimAt(t);
        // A crystal never moves (whatever its delta says): no lead.
        auto v = t.getTypeName() == "minecraft:ender_crystal" ? Vec3{0, 0, 0} : t.getPosDelta();
        Vec3 mid  = base;
        for (int i = 0; i < 2; ++i) {
            float dist  = std::sqrt((mid.x - eye.x) * (mid.x - eye.x) + (mid.z - eye.z) * (mid.z - eye.z));
            float ticks = dist / 2.6f;
            mid         = Vec3{base.x + v.x * ticks, base.y + v.y * ticks, base.z + v.z * ticks};
        }
        float dx = mid.x - eye.x, dz = mid.z - eye.z;
        float dist   = std::sqrt(dx * dx + dz * dz);
        auto& region = sp.getDimensionBlockSource();
        auto  clearAt = [&](float p) {
            return arrowPathClear(eye.x, eye.y, eye.z, mid.x, mid.y, mid.z, p, [&](int x, int y, int z) { return stopsArrow(region, BlockPos{x, y, z}); });
        };
        // The low arc where it is clear, else the high one over what is in the way.
        auto pitch = aimPitch(dist, mid.y - eye.y);
        bool clear = pitch && clearAt(*pitch);
        if (!clear)
            if (auto high = aimPitchHigh(dist, mid.y - eye.y); high && clearAt(*high)) {
                pitch = high;
                clear = true;
            }
        if (!pitch) return std::nullopt;
        if (dist < 0.01f) return Shot{mid, clear};
        float ux = dx / dist, uz = dz / dist;
        return Shot{Vec3{eye.x + ux * 10.0f, eye.y + std::tan(*pitch) * 10.0f, eye.z + uz * 10.0f}, clear};
    }

    std::string  mType;
    float        mRadius;
    ShootOptions mOpt;
    int          mTicks{0}, mDrawing{0}, mShots{0}, mCooldown{0}, mBlocked{0}, mHeld{0}, mLastShot{0}, mLooking{0};
    std::vector<Flying>  mFlying;
    std::set<int64_t>    mSeenArrows;
    bool         mHadTarget{false};
    float        mAimPitch{0}, mViewPitch{0};
    float        mHealth{0}, mStartHealth{0};
};

} // namespace

std::unique_ptr<Job> makeShoot(std::string type, float radius, ShootOptions opt) {
    return std::make_unique<ShootJob>(std::move(type), radius, opt);
}

} // namespace karakuri
