// Fighting the Ender Dragon (docs/DESIGN.md 8.3, task I). Seen on the server: a fresh End has a
// crystal on each of its ten pillars, and the dragon sits on the portal in the middle for about
// 6 s every 20 s (docs/VALIDATION.md). So: the crystals first, each from a place on the ground the
// arrow's arc clears the pillar from, then the dragon: with the sword while it sits (arrows glance
// off it then: seen, ten through its head's box and no damage), with arrows when it flies near.
// Its breath is the flee reflex's business (a cloud that hurts, or a fireball's landing, is run from).

#include "mod/Jobs.h"

#include "core/Ballistics.h"
#include "mod/BotManager.h"
#include "mod/Game.h"
#include "mod/Mod.h"
#include "mod/World.h"

#include "mc/server/SimulatedPlayer.h"
#include "mc/world/actor/monster/EnderDragon.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/phys/AABB.h"

#include <ll/api/service/Bedrock.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>

namespace karakuri {

namespace {

constexpr float kSight = 160; // what the fight looks over: the pillars stand 42 blocks from the middle

struct Seen {
    ActorUniqueID id;
    Vec3          pos;
    float         health{0};
};

std::vector<Seen> entitiesOf(SimulatedPlayer& sp, std::string const& type) {
    auto              c = sp.getPosition();
    AABB              box{c - Vec3{kSight, kSight, kSight}, c + Vec3{kSight, kSight, kSight}};
    std::vector<Seen> r;
    for (auto* a : sp.getDimensionBlockSource().getEntities(box, 0.0f))
        if (a && a->isAlive() && a->getTypeName() == type) r.push_back({a->getOrCreateUniqueID(), a->getPosition(), (float)a->getHealth()});
    std::sort(r.begin(), r.end(), [&](Seen const& a, Seen const& b) { return a.pos.distanceToSqr(c) < b.pos.distanceToSqr(c); });
    return r;
}

class DragonFightJob final : public Job {
public:
    explicit DragonFightJob(bool openCages) : mOpenCages(openCages) {}
    std::string describe() const override { return "fight the dragon"; }
    JobTraits   traits() const override { return {.outlastsDigIn = true, .eatsItself = true}; }
    std::string doing() const override {
        return fmt::format(
            "{}, {} arrows, dragon at {:.0f} of 200, bot at {:.0f} (lowest {:.0f})",
            mPhase == Phase::Crystals ? "crystals" : "dragon",
            mArrowsUsed,
            mDragonHealth,
            mHealth,
            mLowest
        );
    }
    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mInner) mInner->pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        if (++mTicks > 20 * 60 * 40) return end(JobStep::fail("not dead after 40 minutes"));
        if ((int)sp.getDimensionId() != 2) return end(JobStep::fail("not in the End"));
        if (mTicks == 1) {
            // Endermen turn on a player who looks at them, and in the End they are everywhere: under
            // a carved pumpkin none did in four fights, against 9 to 51 hits from them in each fight
            // without one. Worn for the fight, the helmet back once the dragon is dead.
            if (auto helmet = putOnPumpkin(sp)) {
                mHelmet = *helmet;
                logger().info("{} dragon fight: a carved pumpkin on, for the endermen", sp.getRealName());
            }
            mPumpkin = wearsPumpkin(sp);
        }
        if (mTicks % 10 == 1) arrowsUsed(sp);
        // The lowest health goes into the result; the note at 8 or less comes from BotManager::onHurt.
        mHealth = (float)sp.getHealth();
        mLowest = std::min(mLowest, mHealth);
        if (mTicks % 400 == 0) {
            auto [angry, after] = angryEndermen(sp, 32);
            if (angry > 0) logger().info("{} dragon fight: {} angry endermen within 32 blocks, {} after the bot", sp.getRealName(), angry, after);
            mEndermenAfter = std::max(mEndermenAfter, after);
        }
        // Health only comes back with hunger at 18 or more, and the eat reflex waits for 6: a bot
        // left at 11 health and 16 hunger after an enderman stayed at 11 until the breath killed it,
        // and one at 7 died on its 27 s way back to its place. So it eats whenever it can, even on
        // the way somewhere (not up a cage's column, where a walk cut short is a fall).
        if (!mEating && hunger(sp) <= 17 && sp.getHealth() < 20 && findFoodSlot(sp) >= 0 && (!mInner || sp.getHealth() < 14) && sp.isOnGround()) {
            if (mInner) {
                mInner->cancel(sp);
                mInner.reset();
            }
            mToSit       = false;
            mCrystalWalk = false;
            mApproach    = false; // or the next inner job's result is taken for the walk's end
            mInner    = makeEat();
            mEating = true;
            return JobStep::running();
        }
        if (mInner && mToSit && mTicks % 10 == 0) {
            // A path to the sitting dragon is dropped once it flies off.
            auto d = entitiesOf(sp, "minecraft:ender_dragon");
            if (d.empty() || std::hypot(d.front().pos.x, d.front().pos.z) >= 6 || d.front().pos.y >= 75) {
                mInner->cancel(sp);
                mInner.reset();
                mToSit = false;
            }
        }
        if (mInner && mCrystalWalk && mTicks % 10 == 0 && sp.getHealth() < 12 && mTicks >= mNoWaitBefore) {
            // Low, not on across the island to the next crystal: one at 10 walked past the middle
            // with the dragon there and died in its breath, the dragon still at 200.
            mInner->cancel(sp);
            mInner.reset();
            mCrystalWalk = false;
        }
        if (mInner) {
            auto r = mInner->step(sp);
            if (!r.finished()) return JobStep::running();
            mInner.reset();
            mCrystalWalk = false;
            if (mEating) {
                mEating = false;
                return JobStep::running();
            }
            if (mToSit) {
                mToSit = false;
                return JobStep::running();
            }
            if (mApproach) {
                mApproach = false;
                return JobStep::running();
            }
            onInner(sp, r);
            if (mNoBow) return end(JobStep::fail("out of arrows, or no bow"));
        }
        auto dragons = entitiesOf(sp, "minecraft:ender_dragon");
        if (dragons.empty()) {
            if (mSawDragon) {
                mDragonHealth = 0;
                takeOffPumpkin(sp, mHelmet);
                return end(JobStep::done(fmt::format("the dragon is dead ({} arrows)", arrowsUsed(sp))));
            }
            // The game only moves things within 4 chunks of a player (tick-distance): from the End
            // portal's platform, 100 blocks out, two crystals were seen and no dragon, so the fight
            // walks toward the middle first, up to 40 blocks a leg, and looks again.
            auto f = sp.getFeetPos();
            if (float d = std::hypot(f.x, f.z); d > 30 && mApproaches < 6) {
                ++mApproaches;
                float to = std::max(25.0f, d - 40), k = to / d;
                int   x = (int)std::floor(f.x * k), z = (int)std::floor(f.z * k);
                int   y = sp.getDimensionBlockSource().getAboveTopSolidBlock(x, z, false, false);
                if (y > 40) {
                    logger().info("{} dragon fight: no dragon in sight {:.0f} blocks from the middle, toward ({},{},{})", sp.getRealName(), d, x, y, z);
                    mInner    = makePathGoto(BlockPos{x, y, z}, 3.0f);
                    mApproach = true;
                    return JobStep::running();
                }
            }
            return end(JobStep::fail(fmt::format("no dragon within {:.0f} blocks", kSight)));
        }
        auto const& dragon = dragons.front();
        mSawDragon         = true;
        mDragonHealth      = dragon.health;


        if (mPhase == Phase::Crystals) {
            // Low on health it waits to get back to 16 before the next crystal, out from the middle
            // where the dragon sits and breathes (health comes back with hunger at 18 or more, and
            // the bot eats above when it is lower).
            // Not for ever: with hunger under 18 and no food, health does not come back.
            if (mLowWait && mTicks - mLowWaitFrom > 20 * 60) {
                note(fmt::format("health did not come back in a minute ({:.0f}, hunger {}), on with the crystals", (float)sp.getHealth(), hunger(sp)));
                mLowWait      = false;
                mNoWaitBefore = mTicks + 20 * 60;
            }
            if (mTicks >= mNoWaitBefore && (sp.getHealth() < 12 || (mLowWait && sp.getHealth() < 16))) {
                auto f = sp.getFeetPos();
                if (float d = std::hypot(f.x, f.z); d < 24 && d > 0.5f && mRetreats < 6) {
                    ++mRetreats;
                    float k = 32 / d;
                    int   x = (int)std::floor(f.x * k), z = (int)std::floor(f.z * k);
                    int   y = sp.getDimensionBlockSource().getAboveTopSolidBlock(x, z, false, false);
                    if (y > 40) {
                        logger().info("{} dragon fight: at {:.0f} health {:.0f} blocks from the middle, out to ({},{},{})", sp.getRealName(), (float)sp.getHealth(), d, x, y, z);
                        mInner    = makePathGoto(BlockPos{x, y, z}, 3.0f);
                        mApproach = true;
                        return JobStep::running();
                    }
                }
                if (!mLowWait) {
                    mLowWait     = true;
                    mLowWaitFrom = mTicks;
                    note(fmt::format("the bot waits at {:.0f} health to get back to 16 before the next crystal", (float)sp.getHealth()));
                }
                sp.simulateLookAt(dragon.pos, sim::LookDuration::Instant);
                return JobStep::running();
            }
            mLowWait = false;
            // The open ones first: a cage is climbed to, which is better done once the dragon has
            // fewer crystals to heal from and the bot knows the island.
            std::optional<Seen> next, caged;
            auto                crystals = entitiesOf(sp, "minecraft:ender_crystal");
            if (mCrystalsSeen >= 0 && (int)crystals.size() < mCrystalsSeen)
                note(fmt::format("{} down, {} left in sight", mCrystalsSeen - (int)crystals.size() == 1 ? "a crystal is" : "crystals are", crystals.size()));
            else if (mCrystalsSeen >= 0 && (int)crystals.size() > mCrystalsSeen) // an agent read the count going back up as the fight going backwards
                note(fmt::format("{} more crystals in sight, {} standing", (int)crystals.size() - mCrystalsSeen, crystals.size()));
            mCrystalsSeen = (int)crystals.size();
            // The one it went for, until it is down or given up: nearest first anew each tick, a bot
            // between two went back and forth between their places for 3 to 19 minutes, no arrow shot.
            std::stable_partition(crystals.begin(), crystals.end(), [&](Seen const& c) { return c.id.rawID == mTarget; });
            for (auto const& c : crystals) {
                if (mSkipped.contains(c.id.rawID)) continue;
                auto cage = cageOf(sp, c.pos, mWiden.contains(c.id.rawID));
                if (cage && !cage->bars.empty()) {
                    if (!mOpenCages) {
                        logger().info("{} dragon fight: the crystal at ({:.0f},{:.0f},{:.0f}) is left in its cage", sp.getRealName(), c.pos.x, c.pos.y, c.pos.z);
                        mSkipped.insert(c.id.rawID);
                        mCaged.insert(c.id.rawID);
                        continue;
                    }
                    if (!caged) caged = c;
                    continue;
                }
                next = c;
                break;
            }
            if (!next) next = caged;
            if (!next && mMiddleTicks < 40) {
                // Only crystals within 4 chunks of the bot are seen: come through the portal and
                // with no ticking area, a bot shot the 3 on its side, called the crystals done and
                // fought a dragon that healed from the other 6. Near the middle every pillar is in
                // range, so it looks once from there (2 s for them to show) before it is done.
                auto f = sp.getFeetPos();
                if (float d = std::hypot(f.x, f.z); d <= 20) {
                    ++mMiddleTicks;
                    return JobStep::running();
                } else if (mMiddleLegs < 3) {
                    ++mMiddleLegs;
                    float k = 12 / d;
                    int   x = (int)std::floor(f.x * k), z = (int)std::floor(f.z * k);
                    int   y = sp.getDimensionBlockSource().getAboveTopSolidBlock(x, z, false, false);
                    if (y > 40) {
                        logger().info("{} dragon fight: no crystal in sight {:.0f} blocks from the middle, a look from ({},{},{})", sp.getRealName(), d, x, y, z);
                        mInner    = makePathGoto(BlockPos{x, y, z}, 3.0f);
                        mApproach = true;
                        return JobStep::running();
                    }
                }
                mMiddleTicks = 40;
            }
            if (!next) {
                auto left = fmt::format("{} left standing: {} in cages, {} missed", mSkipped.size(), mCaged.size(), mSkipped.size() - mCaged.size());
                logger().info("{} dragon fight: crystals done ({})", sp.getRealName(), left);
                note(fmt::format("crystals done ({}), now the dragon (health {:.0f}); it heals from those left", left, dragon.health));
                mPhase = Phase::Dragon;
            } else {
                mTarget  = next->id.rawID;
                Vec3 aim = crystalAim(next->pos);
                // In a cage of iron bars (two of the ten): opened on the side that looks at the
                // middle of the island, from a column of blocks built beside it, then shot through
                // the hole from the ground like the rest.
                if (auto cage = cageOf(sp, next->pos, mWiden.contains(next->id.rawID)); cage && !cage->bars.empty()) {
                    if (++mCageSteps[next->id.rawID] > 24) {
                        logger().info("{} dragon fight: could not open the cage at ({:.0f},{:.0f},{:.0f})", sp.getRealName(), aim.x, aim.y, aim.z);
                        mSkipped.insert(next->id.rawID);
                        return JobStep::running();
                    }
                    if (withinReach(sp, Vec3{cage->bars.front().x + 0.5f, cage->bars.front().y + 0.5f, cage->bars.front().z + 0.5f})) {
                        // Walled in up there first, on the sides and behind: the dragon flying by
                        // knocked a bot off its column twice (17 blocks down, dead both times); a hit
                        // takes only 2 or 3 in diamond armor when it stays on.
                        auto& region = sp.getDimensionBlockSource();
                        for (auto const& w : cage->walls) {
                            if (isSolid(region, w) || mUnplaceable.contains(w.hash())) continue;
                            auto item = wallBlock(sp);
                            if (item.empty()) break;
                            if (++mPlaceTries[w.hash()] > 2) {
                                mUnplaceable.insert(w.hash());
                                continue;
                            }
                            mInner = makePlace(w, item);
                            return JobStep::running();
                        }
                        mInner = makeMine(cage->bars.front(), false);
                        return JobStep::running();
                    }
                    // Up there the dragon flying by knocks the bot off (seen: 17 blocks down, dead at
                    // 13 health), and the fall takes about 14: only at nearly full health, and not
                    // with the dragon on its way round the pillars near it.
                    auto  f        = sp.getFeetPos();
                    bool  started  = f.y > cage->stand.y - 12;
                    float dragonAt = std::hypot(dragon.pos.x - cage->stand.x, dragon.pos.z - cage->stand.z);
                    if (!started && (sp.getHealth() < 18 || (dragonAt < 40 && ++mCageWait[next->id.rawID] < 20 * 60))) {
                        --mCageSteps[next->id.rawID];
                        sp.simulateLookAt(dragon.pos, sim::LookDuration::Instant);
                        return JobStep::running();
                    }
                    mInner = makePathGoto(cage->stand, 0.0f);
                    return JobStep::running();
                }
                if (mTries[next->id.rawID] >= 3) {
                    mSkipped.insert(next->id.rawID);
                    return JobStep::running();
                }
                auto spot = shotSpot(sp, aim, 24, 56, mUsedSpots[next->id.rawID]);
                if (!spot && cageOf(sp, next->pos, false) && !mWiden.contains(next->id.rawID)) {
                    // The hole in its cage is too narrow to shoot through from anywhere: wider.
                    mWiden.insert(next->id.rawID);
                    return JobStep::running();
                }
                if (!spot) {
                    logger().info("{} dragon fight: no place to shoot the crystal at ({:.0f},{:.0f},{:.0f}) from", sp.getRealName(), aim.x, aim.y, aim.z);
                    mSkipped.insert(next->id.rawID);
                    return JobStep::running();
                }
                if (at(sp, *spot)) {
                    // Each volley from another place: from the same one the next six went where the
                    // first six did (seen: all twelve into the same face of the pillar).
                    ++mTries[next->id.rawID];
                    mUsedSpots[next->id.rawID].push_back(*spot);
                    mInner = makeShoot("ender_crystal", 128, {next->id, 6});
                } else {
                    mInner       = makePathGoto(*spot, 1.0f);
                    mCrystalWalk = true;
                }
                return JobStep::running();
            }
        }

        // The dragon: sitting on the portal (in the middle, low), or flying near enough to hit.
        float flat    = std::hypot(dragon.pos.x, dragon.pos.z);
        bool  perched = flat < 6 && dragon.pos.y < 75;
        float dist    = dragon.pos.distanceTo(sp.getPosition());
        // Low on health it keeps off: the breath takes 3 a hit, twice a second, through any armor.
        if (perched && dist < 36 && sp.getHealth() >= 12) {
            auto  level = ll::service::getLevel();
            auto* a     = level ? level->fetchEntity(dragon.id, false) : nullptr;
            if (a) {
                melee(sp, *a);
                return JobStep::running();
            }
        }
        if (mSitting) {
            // Where the bot was, when it never got a hit in: the reason to look for.
            std::string why, said;
            if (mHitsThisSit == 0) {
                auto  f   = sp.getFeetPos();
                float off = std::hypot(f.x - dragon.pos.x, f.z - dragon.pos.z);
                // For the agent: whether to step in (it could not tell from "0 hits" alone).
                said = mSpot ? fmt::format("; the bot was still on its way, {:.0f} blocks off", off)
                             : fmt::format("; no place by it out of its breath, the bot kept off ({:.0f} blocks)", off);
                why  = fmt::format("; the bot {:.1f} blocks from it at ({:.0f},{:.0f},{:.0f}), {}", std::hypot(f.x - dragon.pos.x, f.z - dragon.pos.z), f.x, f.y, f.z,
                                     mSpot ? "a place behind it found" : "no place behind it out of its breath");
            }
            logger().info("{} dragon fight: it flew off after {} hits (health {:.0f}){}", sp.getRealName(), mHitsThisSit, dragon.health, why);
            note(fmt::format("it flew off after {} hits (health {:.0f}){}", mHitsThisSit, dragon.health, said));
            mSitting = false;
        }
        if (!perched && dist < 28) {
            mInner = makeShoot("ender_dragon", 64, {dragon.id, 2});
            return JobStep::running();
        }
        if (!mStage || mStageFailures >= 2) {
            mStage         = shotSpot(sp, Vec3{0, 70, 0}, 14, 22);
            mStageFailures = 0;
            if (!mStage) return end(JobStep::fail("no place on the ground to shoot at the portal from"));
        }
        if (!at(sp, *mStage)) {
            mInner = makePathGoto(*mStage, 1.0f);
            return JobStep::running();
        }
        sp.simulateLookAt(dragon.pos, sim::LookDuration::Instant);
        return JobStep::running();
    }

private:
    enum class Phase { Crystals, Dragon };

    void onInner(SimulatedPlayer& sp, JobStep const& r) {
        std::string health;
        int         shot = 0;
        for (auto const& [k, v] : r.facts) {
            if (k == "arrows") shot = std::atoi(v.c_str());
            if (k == "target_health") health = v;
        }
        if (shot > 0)
            logger().info("{} dragon fight: {} arrows at the {} ({}): {}", sp.getRealName(), shot, mPhase == Phase::Crystals ? "crystal" : "dragon",
                          health.empty() ? "?" : "health " + health, r.reason);
        if (r.state == JobState::Failed) {
            logger().info("{} dragon fight: {}", sp.getRealName(), r.reason);
            if (r.reason.find("no clear shot") != std::string::npos) ++mStageFailures;
            if (r.reason.find("out of arrows") != std::string::npos || r.reason.find("no bow") != std::string::npos) mNoBow = true;
            if (r.reason.rfind("no progress", 0) == 0 || r.reason.find("no path") != std::string::npos) ++mStageFailures;
        }
    }

    // Behind it, hitting whatever part of it is in reach: every part took 3 a hit from a diamond
    // sword (seen, head and neck alike), and the one in front of its head is where it breathes (seen:
    // under the head, the breath took 15 health in 2.5 s). A player's reach: 3 blocks from the eyes.
    static float reachOf(Vec3 const& eye, AABB const* const* parts, int n, Vec3* point = nullptr, int* which = nullptr) {
        float best = 1e9f;
        for (int i = 0; i < n; ++i) {
            auto const* p = parts[i];
            if (!p || p->max.y <= p->min.y) continue;
            Vec3  q{std::clamp(eye.x, p->min.x, p->max.x), std::clamp(eye.y, p->min.y, p->max.y), std::clamp(eye.z, p->min.z, p->max.z)};
            float dd = q.distanceTo(eye);
            if (dd < best) {
                best = dd;
                if (point) *point = q;
                if (which) *which = i;
            }
        }
        return best;
    }

    void melee(SimulatedPlayer& sp, Actor& d) {
        auto&       dr      = static_cast<EnderDragon&>(d);
        AABB const* parts[] = {dr.mHead, dr.mNeck, dr.mBody, dr.mWing1, dr.mWing2, dr.mTail1, dr.mTail2};
        if (!mSitting) {
            mSitting     = true;
            mHitsThisSit = 0;
            mSpotAt      = 0;
            auto box     = [](AABB const* b) {
                return b ? fmt::format("({:.1f},{:.1f},{:.1f})-({:.1f},{:.1f},{:.1f})", b->min.x, b->min.y, b->min.z, b->max.x, b->max.y, b->max.z) : std::string("-");
            };
            note(fmt::format("it sits on the portal (health {:.0f}), to the sword", (float)d.getHealth()));
            logger().info("{} dragon fight: it sits (health {:.0f}), to the sword; head {}, body {}", sp.getRealName(), (float)d.getHealth(),
                          box(dr.mHead), box(dr.mBody));
        }
        auto eye = sp.getEyePos();
        Vec3 point;
        int  part = -1;
        mStrike.tick();
        if (reachOf(eye, parts, 7, &point, &part) <= kReach) {
            sp.setSelectedSlot(bestWeaponSlot(sp));
            sp.simulateLookAt(point, sim::LookDuration::Instant);
            if (mStrike.ready() && sp.simulateAttack(&d)) {
                mStrike.trigger();
                ++mHitsThisSit;
                ++mHits;
                if (mHitsThisSit % 4 == 1)
                    logger().info("{} dragon fight: hit {} on the {} (health {:.0f})", sp.getRealName(), mHitsThisSit,
                                  std::array{"head", "neck", "body", "wing", "wing", "tail", "tail"}[part], (float)d.getHealth());
            }
        }
        // Where to stand: on the ground behind it (away from where the head points), in reach of a
        // part. It turns to face the bot, so this is looked for again every half second.
        if (!mSpot || mTicks >= mSpotAt) {
            mSpotAt = mTicks + 10;
            mSpot   = behind(sp, dr, parts);
        }
        auto f = sp.getFeetPos();
        if (!mSpot || std::hypot(f.x - mSpot->x, f.z - mSpot->z) < 0.4f) return;
        // From afar by a path: walked straight from up to 36 blocks off, a bot spent a whole sit of
        // 50 s without a hit (pillars, the island's bumps and dips are in the way).
        if (std::hypot(f.x - mSpot->x, f.z - mSpot->z) > 6 || mStuck >= 3) {
            mStuck = 0;
            mToSit = true;
            mInner = makePathGoto(BlockPos{(int)std::floor(mSpot->x), (int)std::floor(mSpot->y), (int)std::floor(mSpot->z)}, 1.5f);
            return;
        }
        sp.setSprinting(hunger(sp) > 6);
        sp.simulateMoveToLocation(*mSpot, 1.0f, false);
        if (++mMoveTicks % 10 == 0) {
            if (std::hypot(f.x - mMoveFrom.x, f.z - mMoveFrom.z) < 0.5f) {
                sp.simulateJump();
                ++mStuck;
            } else {
                mStuck = 0;
            }
            mMoveFrom = f;
        }
    }

    std::optional<Vec3> behind(SimulatedPlayer& sp, EnderDragon& dr, AABB const* const* parts) {
        AABB const* body = dr.mBody ? dr.mBody : dr.mNeck;
        AABB const* head = dr.mHead;
        if (!body || !head) return std::nullopt;
        Vec3  b  = (body->min + body->max) * 0.5f, h = (head->min + head->max) * 0.5f;
        float dx = h.x - b.x, dz = h.z - b.z, len = std::hypot(dx, dz);
        if (len < 0.1f) return std::nullopt;
        dx /= len;
        dz /= len;
        auto& region = sp.getDimensionBlockSource();
        auto  me     = sp.getFeetPos();
        auto const& seen = BotManager::instance().observation(sp);
        std::optional<Vec3> best;
        float               bestScore = 1e9f;
        for (float r = 2.0f; r <= 7.0f; r += 1.0f) {
            for (int k = 0; k < 16; ++k) {
                float a = 6.2831853f * k / 16;
                float ux = std::cos(a), uz = std::sin(a);
                float facing = ux * dx + uz * dz; // 1: in front of the head, -1: behind
                if (facing > 0.3f) continue;
                float x = b.x + ux * r, z = b.z + uz * r;
                int   bx = (int)std::floor(x), bz = (int)std::floor(z);
                int   y  = region.getAboveTopSolidBlock(bx, bz, false, false);
                if (y < 55 || y > 72 || !isSolid(region, {bx, y - 1, bz}) || !isAir(region, {bx, y, bz}) || !isAir(region, {bx, y + 1, bz})) continue;
                Vec3 spot{bx + 0.5f, (float)y, bz + 0.5f};
                if (reachOf(Vec3{spot.x, spot.y + 1.62f, spot.z}, parts, 7) > kReach - 0.3f) continue;
                // Out of its breath, and not walked to through it (the walk is straight, not a path):
                // a bot that went for a place by its head lost 15 health in 2 s to two clouds there.
                if (cloudClearance(seen, spot.x, spot.z, spot.x, spot.z, spot.y) < 1.0f) continue;
                bool through = cloudClearance(seen, me.x, me.z, spot.x, spot.z, spot.y) < 0;
                // Behind first, then near the bot.
                float score = facing * 10 + std::hypot(spot.x - me.x, spot.z - me.z) * 0.5f + (through ? 20.0f : 0.0f);
                if (score < bestScore) {
                    bestScore = score;
                    best      = spot;
                }
            }
        }
        return best;
    }

    // The cage round a crystal, if it has one: the bars of a window in the wall that faces the middle
    // of the island (one wide and three high, or three wide when `wide`), and the cell beside it to
    // break them from. Seen in a
    // fresh End: the crystal on bedrock on the pillar's top, bars round it two blocks out on every
    // side for three blocks up, and a layer of bars over that.
    struct Cage {
        BlockPos              stand;
        std::vector<BlockPos> bars, walls;
    };
    std::optional<Cage> cageOf(SimulatedPlayer& sp, Vec3 const& crystal, bool wide) {
        auto&    region = sp.getDimensionBlockSource();
        BlockPos c{(int)std::floor(crystal.x), (int)std::floor(crystal.y), (int)std::floor(crystal.z)};
        auto     bars = [&](BlockPos const& p) { return blockName(region, p) == "minecraft:iron_bars"; };
        if (!bars({c.x, c.y + 3, c.z}) && !bars({c.x, c.y + 2, c.z})) return std::nullopt;
        Cage cage;
        bool alongX = std::abs(c.x) > std::abs(c.z);
        int  sx = alongX ? (c.x > 0 ? -1 : 1) : 0, sz = alongX ? 0 : (c.z > 0 ? -1 : 1);
        cage.stand = {c.x + sx * 3, c.y, c.z + sz * 3};
        // The cells round the stand but the cage's side, at the feet and the head, each on a block
        // under it (placed first, against the column).
        int px = sz != 0 ? 1 : 0, pz = sx != 0 ? 1 : 0; // across the wall
        BlockPos const& t = cage.stand;
        for (BlockPos off : {BlockPos{sx, 0, sz}, BlockPos{px, 0, pz}, BlockPos{-px, 0, -pz}}) {
            BlockPos at{t.x + off.x, t.y, t.z + off.z};
            cage.walls.push_back({at.x, at.y - 1, at.z});
            cage.walls.push_back(at);
            cage.walls.push_back({at.x, at.y + 1, at.z});
        }
        for (int dy = 0; dy <= 2; ++dy)
            for (int k = wide ? -1 : 0; k <= (wide ? 1 : 0); ++k) {
                BlockPos p{c.x + sx * 2 + (alongX ? 0 : k), c.y + dy, c.z + sz * 2 + (alongX ? k : 0)};
                if (bars(p)) cage.bars.push_back(p);
            }
        return cage;
    }

    static std::string wallBlock(SimulatedPlayer& sp) {
        auto inv = inventoryCounts(sp);
        for (char const* b : {"minecraft:cobblestone", "minecraft:end_stone", "minecraft:cobbled_deepslate", "minecraft:dirt"})
            if (inv[b] > 0) return b;
        return {};
    }

    // Arrows used, from the inventory going down (arrows picked up are not taken off): the shoot
    // jobs' own counts missed those of a shot stopped when the dragon sat down (30 counted, 33 gone).
    int arrowsUsed(SimulatedPlayer& sp) {
        int n = inventoryCounts(sp)["minecraft:arrow"];
        if (mArrowsHeld >= 0 && n < mArrowsHeld) mArrowsUsed += mArrowsHeld - n;
        mArrowsHeld = n;
        return mArrowsUsed;
    }

    JobStep end(JobStep r) {
        r.facts.emplace_back("arrows", std::to_string(mArrowsUsed));
        r.facts.emplace_back("dragon_health", fmt::format("{:.0f}", mDragonHealth));
        r.facts.emplace_back("crystals_skipped", std::to_string(mSkipped.size()));
        r.facts.emplace_back("crystals_caged", std::to_string(mCaged.size()));
        r.facts.emplace_back("hits", std::to_string(mHits));
        r.facts.emplace_back("lowest_health", fmt::format("{:.0f}", mLowest));
        r.facts.emplace_back("pumpkin", mPumpkin ? "worn" : "none");
        r.facts.emplace_back("endermen_after_bot", std::to_string(mEndermenAfter));
        return r;
    }

    bool at(SimulatedPlayer& sp, BlockPos const& p) {
        auto f = sp.getFeetPos();
        return std::hypot(f.x - (p.x + 0.5f), f.z - (p.z + 0.5f)) < 1.5f && std::abs(f.y - p.y) < 1.5f;
    }

    // A cell on the ground from which an arrow reaches `target` along a clear way, `rMin` to `rMax`
    // blocks from it sideways, the nearest to the bot. Ground only (y 50 to 80): not a pillar top.
    // The low arc where there is one: a high arc goes about 5 blocks long or short for each degree
    // its pitch is off (seen: 8 to 12 blocks over a crystal at 71 degrees).
    // A place on the ground to shoot at `target` from, nearest to the bot: one whose low arc passes a
    // block over every edge first, then one whose arc only just clears, then a high arc. None within
    // 4 blocks of the places in `avoid`, none in or beside a cloud of breath, and one by the portal
    // only when nothing farther out will do: the dragon breathes there whenever it comes down, and
    // bots sent to places beside it fled clouds every few seconds for minutes, two arrows shot.
    std::optional<BlockPos> shotSpot(SimulatedPlayer& sp, Vec3 const& target, float rMin, float rMax, std::vector<BlockPos> const& avoid = {}) {
        auto&                   region = sp.getDimensionBlockSource();
        auto                    me     = sp.getFeetPos();
        auto const&             seen   = BotManager::instance().observation(sp);
        std::optional<BlockPos> best;
        float                   bestD = 1e9f;
        for (float r = rMin; r <= rMax; r += 4) {
            for (int i = 0; i < 32; ++i) {
                float a = 6.2831853f * i / 32;
                int   x = (int)std::floor(target.x + std::cos(a) * r), z = (int)std::floor(target.z + std::sin(a) * r);
                int   y = region.getAboveTopSolidBlock(x, z, false, false);
                if (y < 50 || y > 80) continue;
                if (!isSolid(region, {x, y - 1, z}) || !isAir(region, {x, y, z}) || !isAir(region, {x, y + 1, z})) continue;
                if (std::any_of(avoid.begin(), avoid.end(), [&](BlockPos const& a) { return std::hypot(float(a.x - x), float(a.z - z)) < 4; })) continue;
                if (cloudClearance(seen, x + 0.5f, z + 0.5f, x + 0.5f, z + 0.5f, (float)y) < 2.0f) continue;
                Vec3  eye{x + 0.5f, y + 1.62f, z + 0.5f};
                float dist  = std::hypot(target.x - eye.x, target.z - eye.z);
                auto  clearAt = [&](std::optional<float> p, float room) {
                    return p && arrowPathClear(eye.x, eye.y, eye.z, target.x, target.y, target.z, *p, [&](int bx, int by, int bz) {
                        return stopsArrow(region, BlockPos{bx, by, bz});
                    }, 0.7f, room);
                };
                auto lowPitch = aimPitch(dist, target.y - eye.y);
                bool roomy    = clearAt(lowPitch, 1.0f);
                bool low      = roomy || clearAt(lowPitch, 0.0f);
                if (!low && !clearAt(aimPitchHigh(dist, target.y - eye.y), 0.0f)) continue;
                float d = std::hypot(me.x - eye.x, me.z - eye.z) + (roomy ? 0 : low ? 300 : 1000) + (std::hypot(eye.x, eye.z) < 16 ? 150 : 0);
                if (d < bestD) {
                    bestD = d;
                    best  = BlockPos{x, y, z};
                }
            }
        }
        return best;
    }

    Phase                   mPhase{Phase::Crystals};
    std::unique_ptr<Job>    mInner;
    std::set<int64_t>       mSkipped, mCaged, mWiden;
    std::set<size_t>        mUnplaceable;
    std::map<size_t, int>   mPlaceTries;
    std::map<int64_t, int>  mTries, mCageSteps, mCageWait;
    int64_t                 mTarget{-1};
    std::map<int64_t, std::vector<BlockPos>> mUsedSpots;
    std::optional<BlockPos> mStage;
    int                     mStageFailures{0};
    int                     mTicks{0}, mArrowsHeld{-1}, mArrowsUsed{0}, mCrystalsSeen{-1};
    bool                    mOpenCages;
    bool                    mSawDragon{false}, mNoBow{false}, mSitting{false}, mEating{false};
    int                     mHits{0}, mHitsThisSit{0}, mMoveTicks{0}, mStuck{0};
    bool                    mToSit{false}, mApproach{false};
    int                     mApproaches{0}, mMiddleLegs{0}, mMiddleTicks{0}, mRetreats{0};
    bool                    mCrystalWalk{false}, mLowWait{false};
    int                     mLowWaitFrom{0}, mNoWaitBefore{0};
    std::string            mHelmet; // what the pumpkin replaced, put back after the fight
    bool                    mPumpkin{false};
    int                     mEndermenAfter{0}; // the most seen after the bot at once, sampled every 20 s
    Vec3                    mMoveFrom;
    std::optional<Vec3>     mSpot;
    int                     mSpotAt{0};
    Cooldown                mStrike{10};
    static constexpr float  kReach = 3.0f;
    float                   mDragonHealth{0}, mHealth{20}, mLowest{20};
};

} // namespace

std::unique_ptr<Job> makeDragonFight(bool openCages) { return std::make_unique<DragonFightJob>(openCages); }

} // namespace karakuri
