// Hunting: killing animals or monsters of one type until enough of a drop is in the inventory
// (feathers, string, ender pearls, blaze rods, meat). No recipe makes these.

#include "mod/Jobs.h"
#include "core/HuntGround.h"
#include "mod/World.h"

#include "mod/Game.h"
#include "mod/Mod.h"
#include "core/Prospect.h"

#include "mc/server/SimulatedPlayer.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/ShapeType.h"
#include "mc/world/phys/AABB.h"

#include <ll/api/service/Bedrock.h>

#include <algorithm>
#include <cmath>
#include <chrono>
#include <map>
#include <set>

namespace karakuri {

namespace {

std::string shortName(std::string const& name) { return name.rfind("minecraft:", 0) == 0 ? name.substr(10) : name; }

// A block search sees 16 blocks up and down: a hunt at y 53 of a fortress missed its spawner at 70 by one.
std::optional<BlockPos> nearestSpawner(SimulatedPlayer& sp) {
    auto c = feetCell(sp);
    for (int dy : {0, 33, -33})
        if (auto found = findBlocksAround(sp, {c.x, c.y + dy, c.z}, BlockPattern("mob_spawner"), 64, 1, nullptr, nullptr,
                                          [&](BlockPos const& p) { return spawnsOtherThan(sp.getDimensionBlockSource(), p, "blaze"); });
            !found.empty())
            return found[0].pos;
    return std::nullopt;
}

// Where each bot looked for blazes lately, by its name: a hunt is sent again after every stop.
std::vector<ColumnXZ>& looked(std::string const& bot) {
    static std::map<std::string, std::vector<ColumnXZ>> m;
    return m[bot];
}

// Where each bot met a crowd lately (a reflex took the body there), by its name: the hunt is sent again after
// every stop, and walked straight back.
std::vector<Crowded>& fledFrom(std::string const& bot) {
    static std::map<std::string, std::vector<Crowded>> m;
    return m[bot];
}
long long nowTicks() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count() / 50;
}

class HuntJob final : public Job {
public:
    HuntJob(std::string type, std::string item, int count, float radius)
    : mType(type.find(':') == std::string::npos ? "minecraft:" + type : std::move(type)),
      mItem(item.find(':') == std::string::npos ? "minecraft:" + item : std::move(item)),
      mCount(count),
      mRadius(radius) {}

    std::string describe() const override { return fmt::format("hunt {} for {} {}", shortName(mType), mCount, shortName(mItem)); }
    std::unique_ptr<Job> again() const override { return std::make_unique<HuntJob>(mType, mItem, std::max(1, mCount - mGot), mRadius); }
    std::string doing() const override { return fmt::format("{} killed, {} of {} {} so far", mKills, mGot, mCount, shortName(mItem)); }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mInner) mInner->pause(sp);
        if (int n = huntedNear(sp, kHuntCrowdIn, nullptr, true); n >= kHuntCrowd) {
            auto  f    = sp.getFeetPos();
            auto& fled = fledFrom(sp.getRealName());
            fled.push_back({f.x, f.y, f.z, nowTicks()});
            if (fled.size() > 16) fled.erase(fled.begin());
            logger().info("{} hunt: {} monsters about where a reflex took over, ({:.0f},{:.0f},{:.0f}): not walked back to for a while", sp.getRealName(), n, f.x, f.y, f.z);
        }
    }
    void cancel(SimulatedPlayer& sp) override {
        if (mInner) mInner->cancel(sp);
        mInner.reset();
        Job::cancel(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        int have = inventoryCounts(sp)[mItem];
        if (!mStarted) {
            mStarted = true;
            mFrom    = have;
            // Sent again in the hole a flee dug: heal there first (a probe sent it 15 s after each
            // dig-in, at whatever health, straight back out to the blazes).
            if (huntWaitsInHole((float)sp.getHealth(), sp.isOnGround() && enclosed(sp))) {
                mHid   = true;
                mHidAt = mTicks;
                logger().info("{} hunt: sent in a hole at {:.0f} health, waiting to heal", sp.getRealName(), (float)sp.getHealth());
            }
        }
        mGot = std::max(0, have - mFrom);
        // What the hunted drop needs a place in the pack: without one it stays on the ground.
        if (++mAge % 60 == 1 && sp.isOnGround() && !enclosed(sp))
            if (int n = dropRubble(sp); n > 0) logger().info("{} hunt: the pack is full, {} stacks of rubble thrown away", sp.getRealName(), n);
        if (!mStart) mStart = ColumnXZ{(int)std::floor(sp.getPosition().x), (int)std::floor(sp.getPosition().z)};
        // Gone to ground while there is more than a hit left, and out again with health back
        // (core/HuntGround.h): the hole is sealed, so the rest of the hunt waits in it.
        float hp = (float)sp.getHealth();
        if (mHiding) {
            auto r = mInner->step(sp);
            if (!r.finished()) return JobStep::running();
            mInner.reset();
            mHiding = false;
            if (r.state == JobState::Done) {
                mHid   = true;
                mHidAt = mTicks;
                logger().info("{} hunt: dug in at {:.0f} health, waiting to heal", sp.getRealName(), hp);
            } else {
                mGroundAgainAt = mTicks + 200;
                logger().info("{} hunt: could not dig in at {:.0f} health: {}", sp.getRealName(), hp, r.reason);
            }
            return JobStep::running();
        }
        if (mHid) {
            ++mTicks;
            if (mInner) { // eating in the hole
                if (!mInner->step(sp).finished()) return JobStep::running();
                mInner.reset();
            }
            // Health comes back only at 18 hunger or more, and the eat reflex tops it up only under 14:
            // a bot dug in at 16 with hunger 16 sat its 90 s out and came out at 17.
            if (hunger(sp) < 18 && hp < 20 && hasFood(sp)) {
                mInner = makeEat();
                return JobStep::running();
            }
            if (!huntComesOut(hp, mTicks - mHidAt)) return JobStep::running();
            mHid = false;
            if (hp <= kHuntGroundAt) mGroundAgainAt = mTicks + kHuntOutTicks;
            logger().info("{} hunt: out of the hole at {:.0f} health after {:.0f} s", sp.getRealName(), hp, (mTicks - mHidAt) / 20.0f);
        } else if (mTicks >= mGroundAgainAt && huntGoesToGround(hp, huntedNear(sp, 16.0f)) && digInTicks(sp)) {
            if (mInner) mInner->cancel(sp);
            mInner.reset();
            mAttacking = mWalking = mApproaching = false;
            mInner  = makeDigIn();
            mHiding = true;
            logger().info("{} hunt: going to ground at {:.0f} health, {} {} near", sp.getRealName(), hp, huntedNear(sp, 16.0f), shortName(mType));
            return JobStep::running();
        }
        // Walking a search leg: looked around every second, and the walk dropped for what is seen.
        if (mInner && mWalking) {
            ++mTicks;
            if (mTicks % 20 == 0 && nearest(sp)) {
                mInner->cancel(sp);
                mInner.reset();
                mWalking = false;
            } else {
                auto r = mInner->step(sp);
                if (!r.finished()) return JobStep::running();
                mInner.reset();
                mWalking = false;
                if (r.state == JobState::Failed && ++mLegFails >= 3)
                    return end(JobStep::fail(fmt::format("three search legs failed: {}", r.reason)));
                if (r.state != JobState::Failed) mLegFails = 0;
            }
        }
        // Walking up to one seen far off: the game's own navigation, which the attack follows, did
        // not get a bot to a cow 44 blocks off in a minute. Dropped once it is near or gone.
        if (mInner && mApproaching) {
            ++mTicks;
            auto   level = ll::service::getLevel();
            Actor* t     = level ? level->fetchEntity(ActorUniqueID{mTargetKey}, false) : nullptr;
            // A walk to get a shot ends at the first place the target sees the bot from: walked on
            // to 5 blocks, bots came within reach of the blaze and of four more beside it.
            bool sight = mApproachSight && t && t->canSee(sp.getEyePos(), ShapeType::Collision);
            if (mTicks % 10 == 0 && (!t || !t->isAlive() || sight || t->getPosition().distanceTo(sp.getPosition()) <= mApproachStop)) {
                mInner->cancel(sp);
                mInner.reset();
                mApproaching = false;
            } else {
                auto r = mInner->step(sp);
                if (!r.finished()) return JobStep::running();
                mInner.reset();
                mApproaching = false;
            }
        }
        if (mInner) {
            Actor* target = nullptr;
            if (mAttacking) {
                auto level = ll::service::getLevel();
                target     = level ? level->fetchEntity(ActorUniqueID{mTargetKey}, false) : nullptr;
                if (target && target->isAlive()) mLastPos = target->getPosition();
                // One has come to hand while the bow was drawn on it or another: the sword. A bot stood twelve
                // seconds with its bow up and three blazes beside it, no arrow loosed, until they set it alight.
                if (mShooting && mAge % 5 == 0)
                    if (auto* m = nearestMonster(sp, kSwordReach, false, mType); m && m->canSee(sp.getEyePos(), ShapeType::Collision)) {
                        mInner->cancel(sp);
                        sp.simulateStopUsingItem();
                        target     = m;
                        mTargetKey = m->getOrCreateUniqueID().rawID;
                        mLastPos   = m->getPosition();
                        mShooting  = false;
                        mChase     = {};
                        mInner     = makeAttack(m->getOrCreateUniqueID(), mRadius);
                        logger().info("{} hunt: a {} at hand, the sword", sp.getRealName(), shortName(mType));
                    }
                // The attack's navigation cannot get to it (it stands on a ledge, or across a gap):
                // up to it by the bot's own way, which digs and builds; passed over after two of those.
                if (!mShooting && target && target->isAlive() && mChase.tick(target->getPosition().distanceTo(sp.getPosition()))) {
                    mInner->cancel(sp);
                    mInner.reset();
                    mAttacking = false;
                    if (++mClimbs[mTargetKey] > 2) {
                        logger().info("{} hunt: let the {} go, no way to it", sp.getRealName(), shortName(mType));
                        mSkipped.insert(mTargetKey);
                        return JobStep::running();
                    }
                    auto p = target->getPosition();
                    mInner = makePathGoto(BlockPos{(int)std::floor(p.x), (int)std::floor(p.y), (int)std::floor(p.z)}, 1.5f);
                    mApproaching   = true;
                    mApproachStop  = kChaseReach - 0.3f; // short of it, the attack would stall again where the climb ended
                    mApproachSight = false;
                    logger().info("{} hunt: no nearer the {} for a while, {:.0f} blocks off: making a way to it", sp.getRealName(),
                                  shortName(mType), p.distanceTo(sp.getPosition()));
                    return JobStep::running();
                }
            }
            auto r = mInner->step(sp);
            if (!r.finished()) return JobStep::running();
            mInner.reset();
            if (mAttacking) {
                mAttacking = false;
                logger().info("{} hunt: the attack {}: {}", sp.getRealName(), r.state == JobState::Done ? "ended" : "failed", r.reason);
                // Killed whichever way it ended (a shot one is "gone"); not one that only walked off.
                bool dead = r.reason.rfind("target down", 0) == 0 || ((!target || !target->isAlive()) && r.reason.rfind("target gone", 0) == 0);
                if (r.state == JobState::Done && dead) {
                    ++mKills;
                    mMisses = 0;
                    // The drops fall where it died: beside the bot after a sword, under the target after arrows.
                    BlockPos at{(int)std::floor(mLastPos.x), (int)std::floor(mLastPos.y), (int)std::floor(mLastPos.z)};
                    // As far as the kill was: a blaze is shot from up to 48 blocks.
                    float to = std::max(24.0f, (float)mLastPos.distanceTo(sp.getPosition()) + 4.0f);
                    mInner = mShooting ? makeCollect(to, {}, {at, BlockPos{at.x, at.y - 1, at.z}, BlockPos{at.x, at.y - 2, at.z}}, true) : makeCollect(6.0f, {}, {}, true);
                    return JobStep::running();
                }
                // Shot at from behind a wall (a fortress's pillars, the rock a bot came through):
                // walked nearer, up to three times for one, rather than given up on.
                bool blocked = std::any_of(r.facts.begin(), r.facts.end(), [](auto const& f) { return f.first == "blocked"; });
                if (blocked && target && target->isAlive() && !walksTo(sp, target->getPosition(), mTargetKey)) {
                    mSkipped.insert(mTargetKey);
                    return JobStep::running();
                }
                if (blocked && target && target->isAlive() && ++mApproaches[mTargetKey] <= 3) {
                    auto p = target->getPosition();
                    // Nearer than it is now: one already within 5 blocks (a blaze over the hole of a dig-in)
                    // ended the walk at once, three times, and the hunt gave up from inside the hole.
                    float stop = std::clamp((float)p.distanceTo(sp.getPosition()) - 2.0f, 1.5f, 5.0f);
                    mInner = makePathGoto(BlockPos{(int)std::floor(p.x), (int)std::floor(p.y), (int)std::floor(p.z)}, stop);
                    mApproaching  = true;
                    mApproachStop = stop;
                    mApproachSight = true;
                    logger().info("{} hunt: no clear shot, walking nearer the {}", sp.getRealName(), shortName(mType));
                    return JobStep::running();
                }
                if (r.state != JobState::Done || !dead) {
                    // A hit enderman teleports off and comes back for the bot: not given up on.
                    bool returns = mType == "minecraft:enderman" && target && target->isAlive() && target->mTargetId == sp.getOrCreateUniqueID();
                    if (!returns) mSkipped.insert(mTargetKey);
                    else mWaitUntil = mTicks + 20 * 15;
                    // One beyond lava is passed over, not counted as got away: in a warped forest
                    // most endermen stand above the lava sea's shore.
                    bool danger = std::any_of(r.facts.begin(), r.facts.end(), [](auto const& f) { return f.first == "lava_ahead"; });
                    if (danger) logger().info("{} hunt: let the {} go, lava on the way", sp.getRealName(), shortName(mType));
                    else if (++mMisses >= 3) return end(JobStep::fail(fmt::format("three {} in a row got away or could not be reached ({})", shortName(mType), r.reason)));
                }
            }
        }
        if (mGot >= mCount) return end(JobStep::done(fmt::format("has {} {} more after {} killed", mGot, shortName(mItem), mKills)));
        if (++mTicks > 20 * 60 * 10) return end(JobStep::fail("not enough after 10 minutes"));

        auto*  best  = nearest(sp);
        float  bestD = best ? best->getPosition().distanceTo(sp.getPosition()) : 0.0f;
        if (!best) {
            if (mTicks < mWaitUntil) return JobStep::running(); // the enderman on its way back
            // What the fight reflex killed with the sword lies where it fell: two blazes down beside
            // a bot and the hunt ended with neither's rods picked up. Each time the last in sight is gone.
            if (!mSwept) {
                mSwept = true;
                mInner = makeCollect(16.0f, {}, {}, true);
                return JobStep::running();
            }
            // Blazes keep to their fortress and come from its spawner, while a player is within 16
            // blocks of it, a few at a time every 10 to 40 s: waited for there, up to 2 minutes, rather
            // than given up on (a bot shot the two in sight, found none and the obtain ended). From as far as
            // blocks are looked for: bots 30 to 55 blocks off it, led away by the fight, sat out the rest of
            // a 20-minute probe one rod short.
            if (mType == "minecraft:blaze" && mSpawnerWaits < kSpawnerWaits) {
                if (auto found = nearestSpawner(sp)) {
                    ++mSpawnerWaits;
                    auto at = *found;
                    Vec3 mid{at.x + 0.5f, (float)at.y, at.z + 0.5f};
                    if (mid.distanceTo(sp.getFeetPos()) > 12.0f && !walksTo(sp, mid, 0)) {
                        mSpawnerWaits = kSpawnerWaits; // on through the fortress instead
                        return JobStep::running();
                    }
                    if (mid.distanceTo(sp.getFeetPos()) > 12.0f) {
                        logger().info("{} hunt: walking to the blaze spawner at ({},{},{})", sp.getRealName(), at.x, at.y, at.z);
                        mInner   = makePathGoto(at, 8.0f);
                        mWalking = true;
                        return JobStep::running();
                    }
                    logger().info("{} hunt: waiting for blazes at the spawner at ({},{},{})", sp.getRealName(), at.x, at.y, at.z);
                    mWaitUntil = mTicks + 20 * 20;
                    return JobStep::running();
                }
            }
            // No spawner in sight either: on through the fortress, to bricks not looked from yet (a bot came up
            // at a fortress's edge, and each hunt ended at once with "no blaze within 48 blocks").
            if (mType == "minecraft:blaze" && mRoams < kRoams) {
                auto  f    = feetCell(sp);
                auto& seen = looked(sp.getRealName());
                seen.push_back({f.x, f.z});
                if (seen.size() > kRemembered) seen.erase(seen.begin());
                std::vector<BlockPos> halls;
                std::vector<ColumnXZ> at;
                for (auto const& h : findBlocks(sp, BlockPattern("nether_brick*"), 64, 20000))
                    if (h.pos.y >= kHalls) {
                        halls.push_back(h.pos);
                        at.push_back({h.pos.x, h.pos.z});
                    }
                if (!halls.empty()) {
                    ++mRoams;
                    if (auto i = newGround(at, seen, 32)) {
                        auto to = halls[*i];
                        logger().info("{} hunt: no blaze in sight, on through the fortress to ({},{},{})", sp.getRealName(), to.x, to.y + 1, to.z);
                        mInner   = makePathGoto(BlockPos{to.x, to.y + 1, to.z}, 4.0f);
                        mWalking = true;
                    } else { // all of it seen: blazes may have come since
                        seen.clear();
                        mWaitUntil = mTicks + 20 * 20;
                    }
                    return JobStep::running();
                }
            }
            // A walk across the Nether looking for one is not a hunt.
            if (mLeg >= kLegs || mType == "minecraft:blaze")
                return end(JobStep::fail(fmt::format(
                    "no {} within {:.0f} blocks after {} search legs{}", shortName(mType), mRadius, mLeg,
                    mKills > 0 ? fmt::format(" and {} killed", mKills) : std::string()
                )));
            // None in sight: walk out a spiral around where the hunt began, as a player would look for
            // endermen on a plain at night. On the ground in the overworld; at the bot's height under a
            // roof (the Nether) or over the void (the End).
            auto at = spiralLeg(*mStart, ++mLeg, kLeg);
            int  y  = (int)std::floor(sp.getPosition().y);
            if ((int)sp.getDimensionId() == 0) {
                int top = sp.getDimensionBlockSource().getAboveTopSolidBlock(at.x, at.z, false, false);
                if (top > -64) y = top;
            }
            logger().info("{} hunt: no {} in sight, search leg {} to ({},{},{})", sp.getRealName(), shortName(mType), mLeg, at.x, y, at.z);
            mInner   = makePathGoto(BlockPos{at.x, y, at.z}, 3.0f);
            mWalking = true;
            return JobStep::running();
        }
        mSwept     = false;
        // In a hole with a crowd at its mouth: out by a tunnel, not through them.
        if (hostileTo(*best, sp) && sp.isOnGround() && mTunnels < kHuntTunnels) {
            Vec3 middle{};
            // Whatever is after it counts: at a fortress bots came out to nine, blazes, skeletons and
            // wither skeletons, with a blaze or two of them near.
            int  crowd = huntedNear(sp, kHuntCrowdIn, &middle, true);
            if (huntTunnelsOut(crowd, enclosed(sp), mTunnels)) {
                auto f = sp.getFeetPos();
                // On the same way while it leads on, and the next where it did not: a way chosen anew
                // each time led the bot round in its own tunnels.
                if (mTunnels++ == 0) mTunnelAway = f - middle;
                else if (f.distanceTo(mTunnelFrom) < kHuntTunnel / 2) ++mTunnelWay;
                mTunnelFrom = f;
                auto way = huntTunnelWay(mTunnelAway.x, mTunnelAway.z, mTunnelWay);
                int  y   = (int)std::floor(f.y + 0.01f);
                BlockPos to{(int)std::floor(f.x) + way.dx * kHuntTunnel, y, (int)std::floor(f.z) + way.dz * kHuntTunnel};
                logger().info("{} hunt: {} monsters at the hole's mouth, tunnelling to ({},{},{})", sp.getRealName(), crowd, to.x, to.y, to.z);
                mInner = makePathTunnel(to, 2.0f, y);
                return JobStep::running();
            }
        }
        mTargetKey = best->getOrCreateUniqueID().rawID;
        mLastPos   = best->getPosition();
        // What flies and shoots fire is shot back when there is a bow: in reach of a sword a blaze
        // set a bot on fire and shot it from 20 health to dead.
        // But one already at hand and in sight gets the sword: in scenarios three such were killed in one
        // or two blows. (Drawn on blazes within 3 blocks the bow mostly loosed nothing, 265 of 373 times
        // over the fortress probes; after 157 of the 176 walks nearer that followed, the way out began
        // with a pillar step: the bot was in a hole, the blaze over its cap.)
        bool atHand = bestD <= kSwordReach && best->canSee(sp.getEyePos(), ShapeType::Collision);
        mShooting = (mType == "minecraft:blaze" || mType == "minecraft:ghast") && !atHand && hasItem(sp, "minecraft:bow") &&
                    hasItem(sp, "minecraft:arrow");
        if (!mShooting && bestD > kNear) {
            // A third walk to the same one that ends no nearer is one that cannot be reached.
            if (++mApproaches[mTargetKey] > 3 || !walksTo(sp, best->getPosition(), mTargetKey)) {
                mSkipped.insert(mTargetKey);
                return JobStep::running();
            }
            auto p = best->getPosition();
            mInner = makePathGoto(BlockPos{(int)std::floor(p.x), (int)std::floor(p.y), (int)std::floor(p.z)}, kNear / 2);
            mApproaching  = true;
            mApproachStop = kNear;
            mApproachSight = false;
            logger().info("{} hunt: walking to the nearest {}, {:.0f} blocks off", sp.getRealName(), shortName(mType), bestD);
            return JobStep::running();
        }
        // Against blazes a potion of fire resistance, when one is carried, before the fight: with the
        // effect on, bots at a fortress's spawner came back with their rods in 3 of 4 runs, against
        // about a quarter without (they mostly died burning). Not before one is within 24 blocks:
        // a bartered potion lasts 3 minutes.
        bool splash = false;
        if (mType == "minecraft:blaze" && bestD <= 24.0f && !fireResistant(sp) && fireResistanceSlot(sp, &splash) >= 0) {
            mInner = makeFireResistance();
            logger().info("{} hunt: a blaze {:.0f} blocks off, taking a potion of fire resistance", sp.getRealName(), bestD);
            return JobStep::running();
        }
        mInner    = mShooting ? makeShoot(shortName(mType), mRadius, {.target = best->getOrCreateUniqueID()}) : makeAttack(best->getOrCreateUniqueID(), mRadius);
        mAttacking = true;
        mChase     = {};
        logger().info("{} hunt: after the nearest {}, {:.0f} blocks off", sp.getRealName(), shortName(mType), bestD);
        return JobStep::running();
    }

private:
    static constexpr int kSpawnerWaits = 6; // 20 s each
    static constexpr int kRoams = 10;
    static constexpr size_t kRemembered = 12;
    static constexpr int kHalls = 45; // a fortress's bricks from here up are its halls and bridges, under it its pillars
    static constexpr float kSwordReach = 3.0f; // blocks: a blaze this near is struck, not shot
    static constexpr int kLegs = 8;  // about 1.5 km of walking, inside the 10 minutes
    static constexpr int kLeg  = 48; // the distance the bot looks for one
    static constexpr float kNear = 12.0f; // nearer than this the attack's own navigation goes the rest

    Actor* nearest(SimulatedPlayer& sp) {
        auto   c = sp.getPosition();
        AABB   box{c - Vec3{mRadius, 24.0f, mRadius}, c + Vec3{mRadius, 24.0f, mRadius}};
        Actor* best  = nullptr;
        float  bestD = 0;
        for (auto* a : sp.getDimensionBlockSource().getEntities(box, 0.0f)) {
            if (!a || !a->isAlive() || a->getTypeName() != mType || a->isBaby()) continue;
            if (mSkipped.contains(a->getOrCreateUniqueID().rawID)) continue;
            float d = a->getPosition().distanceTo(c);
            if (d > mRadius) continue;
            if (!best || d < bestD) {
                best  = a;
                bestD = d;
            }
        }
        return best;
    }

    // Whether a walk to `at` is taken (core/HuntGround.h): not among a crowd, nor back where one met the bot lately.
    bool walksTo(SimulatedPlayer& sp, Vec3 const& at, int64_t except) {
        AABB box{at - Vec3{kHuntCrowdIn, kHuntCrowdIn, kHuntCrowdIn}, at + Vec3{kHuntCrowdIn, kHuntCrowdIn, kHuntCrowdIn}};
        int  crowd = 0;
        for (auto* a : sp.getDimensionBlockSource().getEntities(box, 0.0f))
            if (a && a->isAlive() && a->getOrCreateUniqueID().rawID != except && hostileTo(*a, sp) && a->getPosition().distanceTo(at) <= kHuntCrowdIn) ++crowd;
        bool fled = huntFledNear(fledFrom(sp.getRealName()), at.x, at.y, at.z, nowTicks());
        if (huntWalksTo(crowd, fled)) return true;
        logger().info("{} hunt: not walking to ({:.0f},{:.0f},{:.0f}): {}", sp.getRealName(), at.x, at.y, at.z,
                      fled ? "a crowd met the bot there lately" : fmt::format("{} monsters there", crowd));
        return false;
    }

    // How many of the hunted, if they are after the bot's kind (monsters), are within `r` of it, and the
    // middle of them; with `any`, of all monsters.
    int huntedNear(SimulatedPlayer& sp, float r, Vec3* middle = nullptr, bool any = false) {
        auto f = sp.getFeetPos();
        AABB box{f - Vec3{r, r, r}, f + Vec3{r, r, r}};
        int  n = 0;
        for (auto* a : sp.getDimensionBlockSource().getEntities(box, 0.0f))
            if (a && a->isAlive() && (any || a->getTypeName() == mType) && hostileTo(*a, sp) && a->getPosition().distanceTo(f) <= r) {
                ++n;
                if (middle) *middle += a->getPosition();
            }
        if (middle && n > 0) *middle = *middle / (float)n;
        return n;
    }

    JobStep end(JobStep r) {
        r.facts.emplace_back("legs", std::to_string(mLeg));
        r.facts.emplace_back("killed", std::to_string(mKills));
        r.facts.emplace_back("dropped", std::to_string(mGot));
        return r;
    }

    std::string          mType, mItem;
    int                  mCount;
    float                mRadius;
    bool                 mStarted{false}, mAttacking{false}, mShooting{false}, mWalking{false}, mApproaching{false};
    std::map<int64_t, int> mApproaches, mClimbs;
    ChaseWatch           mChase; // the attack running: is it getting nearer?
    float                mApproachStop{kNear}; // the walk up to a target ends this near
    bool                 mSwept{false};          // looked for drops lying near once none was in sight
    bool                 mApproachSight{false}; // ...or where it sees the bot (a walk to get a shot)
    std::optional<ColumnXZ> mStart;
    int                  mLeg{0}, mLegFails{0};
    Vec3                 mLastPos;
    int                  mFrom{0}, mGot{0}, mKills{0}, mMisses{0}, mTicks{0}, mAge{0}, mWaitUntil{0};
    int                  mSpawnerWaits{0}, mRoams{0}, mTunnels{0}, mTunnelWay{0};
    Vec3                 mTunnelAway{}, mTunnelFrom{}; // off the crowd at the first tunnel, and where the last began
    bool                 mHiding{false}, mHid{false}; // digging in, dug in and waiting to heal
    int                  mHidAt{0}, mGroundAgainAt{0};
    int64_t              mTargetKey{0};
    std::set<int64_t>    mSkipped; // ones that got away or could not be reached
    std::unique_ptr<Job> mInner;
};

} // namespace

void forgetHuntPlaces(std::string const& bot) {
    looked(bot).clear();
    fledFrom(bot).clear();
}

std::unique_ptr<Job> makeHunt(std::string type, std::string item, int count, float radius) {
    return std::make_unique<HuntJob>(std::move(type), std::move(item), count, radius);
}

} // namespace karakuri
