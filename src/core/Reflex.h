#pragma once

// L0 reflex arbitration (docs/DESIGN.md 5.2). Pure: the mod fills BodyState from the game each
// tick and acts on the chosen reflex. Hysteresis keeps a reflex from flickering on and off.

#include <algorithm>
#include <cmath>

namespace karakuri {

struct BodyState {
    float health{20};
    float hunger{20};
    bool  heals{true};            // health comes back with a full hunger bar (the naturalregeneration rule)
    bool  hasFood{false};
    bool  threatNear{false};      // a hostile mob within fighting range
    int   threats{0};             // how many (creepers aside)
    int   ticksSinceHurt{100000}; // ticks since the bot last took damage from an entity
    bool  armed{true};            // holds or can switch to a weapon better than the hand
    bool  armored{false};         // wears all iron or better: a zombie's 3 comes down to about 1
    float creeper{1e9f};          // distance to the nearest creeper that can reach the bot
    bool  creeperFusing{false};   // ...and that creeper is about to explode
    bool  deadly{false};          // a monster after the bot that kills it in three hits (an angry enderman)
    bool  keepsUp{false};         // the nearest threat runs as fast as a sprinting bot (a spider)
    bool  pursued{false};         // a monster that is coming for the bot is within 16 blocks, not in reach yet
    bool  submerged{false};       // the eyes are under water: the air supply runs down
    int   air{300};               // ticks of air left, as the game counts them: 300 full, drowning damage at 0
    bool  inCloud{false};         // standing in a cloud that hurts (the dragon's breath)
    bool  cloudNear{false};       // ...or within 3 blocks of one
    bool  jobEats{false};         // the job eats for itself: no eating for health from the reflexes
    bool  working{false};         // a job is running (or paused under a reflex): only then is there a reason to rest
    bool  burning{false};         // on fire
    bool  withered{false};        // the Wither is on it, with milk in the pack to end it
    bool  canDouse{false};        // ...with a water bucket, out of lava and water, where water stays (not the Nether)
    bool  slowDouse{false};       // ...but only in a cauldron (the Nether): seconds of walking and filling, not a pour
    bool  inFire{false};          // standing in fire or lava: a step out is the least to do
    bool  shield{false};          // a shield in the off hand: raised by sneaking
    bool  fireball{false};        // a blaze's fireball flying at the bot, or a blaze that sees it about to shoot
    float melee{1e9f};            // distance to the nearest threat that hits in hand: one that does not shoot, or any within 3
    float shotArc{360.0f};        // the arc (degrees, sideways) the threats are in when all shoot from out of reach; 360 otherwise
    bool  onlyShooters{false};    // every threat is one that shoots (a blaze come close too): none can be outrun
    bool  onlyArchers{false};     // every threat is a skeleton with a bow
    bool  hardHit{false};         // one that hits hard (a wither skeleton) is in reach
    bool  toShoot{false};         // one that only strikes is coming for a bot with a bow: shot on its way, not let strike first
};

enum class Reflex { None, Surface, Flee, Fight, Eat, Rest, Douse, Block, Drink };

inline char const* toString(Reflex r) {
    switch (r) {
    case Reflex::None:
        return "none";
    case Reflex::Surface:
        return "surface";
    case Reflex::Flee:
        return "flee";
    case Reflex::Fight:
        return "fight";
    case Reflex::Eat:
        return "eat";
    case Reflex::Rest:
        return "rest";
    case Reflex::Douse:
        return "douse";
    case Reflex::Block:
        return "block";
    case Reflex::Drink:
        return "drink";
    }
    return "?";
}

struct ReflexConfig {
    // Milk against the Wither at or below this health: one blow's takes about 5 over ten seconds, in a hole as
    // well (a bot that had dug in at 3 died of it there). Only with nothing near or coming: it takes 1.6 s, and drunk
    // with two wither skeletons five blocks off it left 20 of 20 bots dead where 18 had lived.
    float drinkHealth{12};
    float eatStartHunger{6};    // start eating at or below this (a full bar is 20)
    float eatStopHunger{17};    // keep eating until at least this
    // ...or, below this health with nothing in reach, until the hunger that heals: health comes back
    // only at 18 or more (seen: a bot dug in at 8 health with hunger 15 sat there unhealed; one at 14 with hunger 17
    // tunnelled on so for 14 minutes, into the pack that killed it). One meal does it.
    float healEatHealth{18};
    float healHunger{18};
    // Below this with nothing in reach and the hunger that heals, dig in and wait to this before the job
    // goes on: an obtain that went on at 9 after a creeper's blast walked into two skeletons and died.
    float restHealth{10};
    float restUntil{16};
    int   fightAfterHurt{100};  // fight back if hurt by an entity within this many ticks
    int   fightCalmTicks{40};   // stop fighting after no threat for this long
    // ...or after no blow for this long, the threat still there: a bot stood for 15 minutes on a cauldron in a
    // slot, by a blaze under the lip of the next room that it did not get at and that did not hurt it.
    int   fightStaleTicks{300};
    float fleeHealth{8};        // run from a nearby threat at or below this health (20 = full; a zombie hits for 3)
    float fleeHealthUnarmed{14}; // ...or this, without a weapon
    // ...or this with one that hits hard in reach: wither skeletons took bots at a spawner from 15 to 4 and from 17 to 7
    // in two blows, about a second, both dead before their dig-in was done.
    float fleeHealthHard{12};
    float fleeStopHealth{12};   // ...until health is back to this (at least 2 above the start), or
    int   fleeCalmTicks{100};   // ...no threat has been near for this long
    int   outnumberedArmed{3};   // run from this many monsters at once, at any health...
    int   outnumberedUnarmed{2}; // ...or this many without a weapon (each zombie hits for 3)
    // ...or this many armed and armored. A stronghold's dark halls held eight zombies round a bot in
    // diamond armor, three of them in reach: running from three made it dig in, and its job stopped.
    // In iron with an iron sword it beat three standing (10 of 10, 14 health left or more); against
    // four or five it fought down to 10 to 14 and dug in all the same (17 of 20).
    int   outnumberedArmored{4};
    float creeperStart{4};      // step away from a creeper this close (its fuse lights at about 3), at any
    float creeperStop{16};      // ...health; keep away until it is this far (a walking bot pulls away faster from there)
    // Swim up once this little air is left with the eyes under water. A full supply is 300 ticks and
    // falls by one a tick, so this is 5 s under: longer than a swimming bot's head dips, and it leaves
    // 10 s of air and then 10 s of damage (2 HP a second) to get up, at about 1.5 blocks a second.
    int   surfaceAir{200};
    int   surfaceHoldTicks{10}; // ...until the eyes have been out for this long (a surfacing bot bobs)
    // With a shield, a creeper this close (or fusing nearer than blockFusing) is blocked, not run
    // from: a blast 2 blocks off left bots in iron at 6 of 20, and none of five sneaking behind a
    // shield took any. Until it is gone or this far, for at most blockTicks (a creeper that does not
    // come on is run from after all, and not blocked again until it is creeperStop away).
    float blockFusing{7};
    float blockStop{8};
    int   blockTicks{100};
    // A blaze shoots three fireballs in a row: the shield stays up this long after the last one seen
    // coming, and the fight goes on between volleys.
    int   fireballHoldTicks{10};
    // ...and not with a monster at hand: a bot blocking with wither skeletons beside it went from 18 to
    // dead in 3 s, and one blocking a blaze that came to hit it in hand took 3 a hit without hitting back.
    float blockMeleeClear{4};
    // Nor a flee dropped for a cauldron with a monster this close: all seven douses that took a flee's
    // body among wither skeletons ended dead within 8 s.
    float douseMeleeClear{6};
    // Skeletons alone are too many only from here for a bot in armor: one that ran from four a few blocks
    // off and dug in among them took ten arrows, from 16 to dead.
    int   outnumberedArchers{7};
    float shieldArc{60};      // shooters all within this arc (degrees) are faced behind a shield, however many
};

class ReflexArbiter {
public:
    explicit ReflexArbiter(ReflexConfig cfg = {}) : mCfg(cfg) {}

    // Air comes first: a drowning bot dies wherever the monsters are. It is decided on top of the
    // rest, which goes on underneath, so a flee that was interrupted to swim up is still a flee
    // afterwards, with its hysteresis as it was.
    Reflex choose(BodyState const& s) {
        // A creeper close with a shield in hand: sneak behind it, on top of whatever else goes on
        // (decided first: one given up on is run from by the flee below, this same tick).
        if (s.creeper >= mCfg.creeperStop) mBlockSpent = false;
        // Not from the middle of a flee: with zombies stepping in and out of reach, block and flee took
        // turns every few ticks and the bot neither ran nor dug in (one of ten died where none had).
        bool creeper = !s.inCloud && shielded(s) && (mCreeperBlock ? s.creeper < mCfg.blockStop : blocksCreeper(s) && mCurrent != Reflex::Flee);
        if (creeper && ++mBlockTicks > mCfg.blockTicks) {
            creeper     = false;
            mBlockSpent = true;
        }
        if (!creeper) mBlockTicks = 0;
        // A blaze's fireballs, for as long as they come: a shield taken from the off hand ends it.
        mShotQuiet = s.fireball ? 0 : std::min(mShotQuiet + 1, 1 << 20);
        // Mid-flee only with what it runs from well behind: blocking stands the bot still. Not among
        // more than a shield faces (a bot blocking among five blazes was hit from the side until dead),
        // nor standing in fire, which lights the bot again each moment (out of it first), nor burning with
        // the water at hand: blocking cut a cauldron douse short each time, and the bot burned on. Nor
        // low on health: blocking three blazes from 14 to dead, a bot never ran, and one that blocked on
        // the way of its flee burned to death there; the flee digs in at once from them.
        // Nor in a flee from too many until it calms down: blazes in sight counted 4, 2, 4 within half a
        // second, and block and flee took turns each tick.
        bool  fleeing = mCurrent == Reflex::Flee;
        float clear   = fleeing ? 2 * mCfg.blockMeleeClear : mCfg.blockMeleeClear;
        bool  many    = outnumbered(s) || (fleeing && mAnyHealth);
        bool  shot    = !s.inCloud && s.shield && mShotQuiet <= mCfg.fireballHoldTicks && s.melee > clear && !many && !s.inFire && !(s.burning && s.canDouse) &&
                      s.health > fleeStart(s);
        bool block = creeper || shot;
        mBlocksCreeper = creeper;
        Reflex onLand  = chooseOnLand(s);
        if (mSurfacing) {
            mAirTicks = s.submerged ? 0 : mAirTicks + 1;
            if (mAirTicks >= mCfg.surfaceHoldTicks) mSurfacing = false;
        } else if (s.submerged && s.air <= mCfg.surfaceAir) {
            mSurfacing = true;
            mAirTicks  = 0;
        }
        // Then fire: the water bucket at the feet puts it out in a moment, where burning on took 1 a
        // second (seen: a bot set alight in a fight by a lava lake burned from 9 to 0). Not in a
        // cloud or by a creeper: those are run from first.
        // Without the water, out of the fire it stands in (seen: bots stood in a fire block until dead).
        // Until it is twice as far: with one stepping in and out of reach flee and douse took turns every few
        // ticks, seven times in 1.4 s, and the bot neither ran nor put the fire out.
        mCaught  = s.slowDouse && s.burning && mCurrent == Reflex::Flee && s.melee <= mCfg.douseMeleeClear * (mCaught ? 2 : 1);
        mDousing = !mSurfacing && s.burning && (s.canDouse || s.inFire) && !s.inCloud && !creeperClose(s) && !mCaught;
        mDrinking = !mSurfacing && s.withered && (mDrinking || s.health <= mCfg.drinkHealth) && !s.inCloud && !s.inFire && !(s.burning && s.canDouse) &&
                    !creeperClose(s) && !s.threatNear && !s.pursued && !s.fireball;
        mBlocking     = block && !mSurfacing && !mDrinking;
        mCreeperBlock = creeper && !mSurfacing;
        return mSurfacing ? Reflex::Surface : mDrinking ? Reflex::Drink : mBlocking ? Reflex::Block : mDousing ? Reflex::Douse : onLand;
    }

    [[nodiscard]] Reflex current() const {
        return mSurfacing ? Reflex::Surface : mDrinking ? Reflex::Drink : mBlocking ? Reflex::Block : mDousing ? Reflex::Douse : mCurrent;
    }

    // Flee, fight or eat: what the bot does while it has air.
    Reflex chooseOnLand(BodyState const& s) {
        // Out of a cloud that hurts first, at any health: it does 3 a second through any armor.
        // Until 3 blocks clear of it: stopping at its edge let the job walk straight back in (seen:
        // flee and none four times a second).
        if (s.inCloud || (mCloud && s.cloudNear && mCurrent == Reflex::Flee)) {
            if (mCurrent != Reflex::Flee) {
                mCalm      = 0;
                mAnyHealth = false;
            }
            mCloud = true;
            return mCurrent = Reflex::Flee;
        }
        mCloud = false;
        // Fleeing wins over the other two: at low health a fight is likely lost.
        if (mCurrent == Reflex::Flee) {
            // A creeper near keeps a flee going, shield or not (block only starts outside a flee).
            if (s.creeper < mCfg.creeperStop) return mCurrent;
            // Stop a little above where fleeing starts, or it flickers on and off at the threshold.
            float stop      = std::max(mCfg.fleeStopHealth, fleeStart(s) + 2);
            bool  lowHealth = s.health < stop;
            // Calm once no monster that is coming is left within 16 blocks. Counting only those in reach let the
            // flee end with the zombies it ran from still walking after the bot: it stood still, and
            // they caught up and killed it (three zombies against an unarmed bot: 4 of 10 survived).
            bool danger = s.pursued || (lowHealth ? s.threatNear : (mAnyHealth && anyHealthDanger(s)));
            mCalm       = danger ? 0 : mCalm + 1;
            if ((lowHealth || mAnyHealth) && !standAndFight(s) && mCalm < mCfg.fleeCalmTicks) return mCurrent;
            mCalm      = 0;
            mAnyHealth = false;
            mCurrent     = Reflex::None; // fall through: maybe fight or eat now
        } else if ((creeperClose(s) && !mBlocksCreeper) || (s.threatNear && s.health <= fleeStart(s) && !standAndFight(s)) || anyHealthDanger(s)) {
            mCalm      = 0;
            mAnyHealth = anyHealthDanger(s);
            return mCurrent = Reflex::Flee;
        }

        // Fighting wins over eating: eating takes 1.6 s with no defense.
        bool provoked = s.toShoot || (s.threatNear && s.ticksSinceHurt <= mCfg.fightAfterHurt);
        if (mCurrent == Reflex::Fight) {
            mCalm = s.threatNear || s.toShoot ? 0 : mCalm + 1;
            if (mCalm < mCfg.fightCalmTicks && (!s.threatNear || s.toShoot || s.ticksSinceHurt <= mCfg.fightStaleTicks)) return mCurrent;
        } else if (provoked) {
            mCalm = 0;
            return mCurrent = Reflex::Fight;
        }

        // A rest goes on after the meal in the middle of it: half of those at a fortress ended with the
        // meal, at 10 to 13 health, and the bot went back out among the monsters so.
        if (s.threatNear || !s.working || s.health >= mCfg.restUntil) mResting = false;
        bool toHeal = s.health < (mResting ? mCfg.restUntil : mCfg.healEatHealth) && !s.threatNear && !s.jobEats && s.hunger < mCfg.healHunger;
        if (mCurrent == Reflex::Eat) {
            if (s.hasFood && (s.hunger < mCfg.eatStopHunger || toHeal)) return mCurrent;
        } else if (s.hasFood && (s.hunger <= mCfg.eatStartHunger || toHeal)) {
            return mCurrent = Reflex::Eat;
        }
        bool canRest = s.working && !s.threatNear && !s.jobEats && s.hunger >= mCfg.healHunger && s.heals;
        if (canRest && s.health < (mResting ? mCfg.restUntil : mCfg.restHealth)) {
            mResting = true;
            return mCurrent = Reflex::Rest;
        }
        return mCurrent = Reflex::None;
    }

    [[nodiscard]] float  fleeStart(BodyState const& s) const { return !s.armed ? mCfg.fleeHealthUnarmed : s.hardHit ? mCfg.fleeHealthHard : mCfg.fleeHealth; }
    // Too many to fight: several zombies take a full bar faster than the bot can kill one by hand.
    // Not by those that shoot from one side of a shield: it faces them all (four blazes in front of a bot
    // made it dig in at once, and no blaze was killed).
    [[nodiscard]] bool outnumbered(BodyState const& s) const {
        if (s.shield && s.shotArc <= mCfg.shieldArc) return false;
        if (s.armed && s.armored && s.onlyArchers && s.threats < mCfg.outnumberedArchers) return false;
        return s.threats >= (!s.armed ? mCfg.outnumberedUnarmed : s.armored ? mCfg.outnumberedArmored : mCfg.outnumberedArmed);
    }
    // Armed against one that keeps up (a spider): running from it only trades hits for nothing, so
    // keep fighting at low health. Not unarmed: there the fight was lost too (3 of 4 died).
    [[nodiscard]] bool standAndFight(BodyState const& s) const {
        return s.armed && s.keepsUp && !anyHealthDanger(s) && !mAnyHealth;
    }
    // Run at any health: too many to fight, or one that kills the bot before it can kill it.
    [[nodiscard]] bool anyHealthDanger(BodyState const& s) const { return outnumbered(s) || s.deadly; }
    // A creeper hurts only by exploding, and that can take most of a full bar: keep out of its blast
    // rather than fight it. One that is already fusing is run from wherever it is.
    [[nodiscard]] bool creeperClose(BodyState const& s) const {
        return s.creeper <= mCfg.creeperStart || (s.creeperFusing && s.creeper < mCfg.creeperStop);
    }
    [[nodiscard]] bool blocksCreeper(BodyState const& s) const {
        return s.creeper <= mCfg.creeperStart || (s.creeperFusing && s.creeper < mCfg.blockFusing);
    }
    // A shield that will be raised for the creeper: no flee for it (one given up on is run from). Not
    // with other monsters near: a bot standing behind its shield with two zombies beside it went from
    // 20 to 2, where without a shield, running, none fell under 17.
    [[nodiscard]] bool shielded(BodyState const& s) const { return s.shield && !mBlockSpent && !s.threatNear; }
    // Whether this tick's choice blocks the creeper: only then is it not run from (a shield in hand is not
    // enough: a fusing one 7 to 16 off is too far to block, and was neither blocked nor run from).
    bool mBlocksCreeper{false};
    void                 reset() {
        mCurrent     = Reflex::None;
        mCalm        = 0;
        mAnyHealth = false;
        mCloud     = false;
        mSurfacing = false;
        mDousing   = false;
        mDrinking  = false;
        mAirTicks  = 0;
        mBlocking  = false;
        mCreeperBlock = false;
        mShotQuiet = 1 << 20;
        mBlockSpent = false;
        mBlockTicks = 0;
        mResting    = false;
    }

private:
    ReflexConfig mCfg;
    Reflex       mCurrent{Reflex::None}; // flee, fight or eat, also while the bot swims up
    int          mCalm{0};
    bool         mAnyHealth{false}; // the current flee started because of numbers or a deadly monster, not health
    bool         mCloud{false};     // ...or because of a cloud that hurts
    bool         mSurfacing{false};
    bool         mDousing{false};
    bool         mDrinking{false};
    bool         mCaught{false}; // burning in a flee, with a monster too near to leave it for a cauldron
    int          mAirTicks{0};      // ticks the eyes have been out of the water while surfacing
    bool         mBlocking{false};
    bool         mCreeperBlock{false}; // ...for a creeper (its own hysteresis and time limit)
    int          mShotQuiet{1 << 20};  // ticks since a fireball was last seen coming
    bool         mBlockSpent{false}; // blocked as long as it may: run from that creeper instead
    int          mBlockTicks{0};
    bool         mResting{false}; // a rest is not over: not for a meal either
};

// A dig-in takes its digging time plus about 25 ticks to step to the middle, drop and cap, and a
// monster that arrives before the cap hits the bot in an open hole it cannot leave. A zombie or a
// creeper closes about 2.6 blocks a second, so that is the room it needs: 11 blocks for three
// blocks of dirt by hand, 3 where only the cap is missing. With 7 the cap lost the race: of the
// unarmed bots that died to one zombie, each died in its hole.
inline float digInRoom(int digTicks) { return 2.6f * (float)(digTicks + 25) / 20.0f; }
// The same room for a job that closes the bot in (dig in, shelter, sleep), and for a creeper, which
// also needs 3 blocks to light its fuse.
inline constexpr float kDigInGap        = 11;
inline constexpr float kDigInCreeperGap = 12;

// Whether a flee leaves the body to the bot's own job. An agent that sent dig_in, shelter or sleep
// has decided how to get out of danger; running on instead made that job wait unseen until the bot
// died (docs/VALIDATION.md, run 13). The job gets the body once there is the room the flee's own
// dig-in waits for, and keeps it until it ends: stopping a half-dug hole is worse than finishing it.
inline bool fleeYields(bool protectiveJob, bool yieldedAlready, float nearestMonster, float creeper) {
    if (!protectiveJob) return false;
    return yieldedAlready || (nearestMonster >= kDigInGap && creeper >= kDigInCreeperGap);
}

// The lowest whole cell over a body 1.8 high whose feet are at `feetY`: where a block can go over
// the bot's head without touching it (the surface reflex closes falling water off there).
inline int cellOverHead(float feetY) { return (int)std::ceil(feetY + 1.8f - 1e-3f); }

// Which way a rising body has to move to come clear of blocks over the columns next to its own. A
// body 0.6 wide that stands off the middle of its cell reaches into the next column, and when that
// one has a block at the height the head comes up to, the head stops under its edge with air over
// the bot's own column (seen: 0.1 of the body under the edge was enough, and the bot drowned a block
// under open air). `solidOver(dx, dz)` says whether the column at that offset has something solid
// there. The answer is the way to the middle of the cell on each axis that has to be cleared.
struct Sidestep {
    float dx{0}, dz{0};
    bool  any() const { return dx != 0 || dz != 0; }
};
template <class SolidOver>
Sidestep clearOfLedges(float x, float z, SolidOver&& solidOver) {
    constexpr float kNear = 0.3f + 0.05f; // half the body, and a little room
    float           fx = x - std::floor(x), fz = z - std::floor(z);
    int             sx = fx < kNear ? -1 : fx > 1 - kNear ? 1 : 0;
    int             sz = fz < kNear ? -1 : fz > 1 - kNear ? 1 : 0;
    Sidestep        s;
    if (sx && solidOver(sx, 0)) s.dx = 0.5f - fx;
    if (sz && solidOver(0, sz)) s.dz = 0.5f - fz;
    if (!s.any() && sx && sz && solidOver(sx, sz)) { // only the corner is in the way: the shorter way out
        float needX = sx < 0 ? kNear - fx : fx - (1 - kNear);
        float needZ = sz < 0 ? kNear - fz : fz - (1 - kNear);
        if (needX <= needZ) s.dx = 0.5f - fx;
        else s.dz = 0.5f - fz;
    }
    return s;
}

// A cell of the wall beside a bot that stands in falling water with no block to close it off with.
struct WallCell {
    int   level{0};      // 0: beside the feet, 1: beside the head
    bool  drops{false};  // a solid block that leaves a block behind when broken with what the bot holds
    bool  danger{false}; // lava or another hazard is behind it
    float ticks{0};      // how long it takes to break
};
// Which of them to break for that block, as an index, or -1. Only one that drops something and has
// no danger behind it. Beside the head before beside the feet: falling water does not spread into
// a hole in the wall above the floor, so what falls out of it lies still within reach, while at
// the floor the water runs into the hole and carries the drop along. Then the quickest to break.
// The cells are those beside the bot where it stands when the choice is made; the block is then
// placed against the ones beside the cell over its head, a level higher.
inline int wallCellToBreak(std::vector<WallCell> const& cells) {
    int best = -1;
    for (int i = 0; i < (int)cells.size(); ++i) {
        auto const& c = cells[i];
        if (!c.drops || c.danger) continue;
        if (best < 0 || c.level > cells[best].level || (c.level == cells[best].level && c.ticks < cells[best].ticks)) best = i;
    }
    return best;
}

// Same-rules reach check (docs/DESIGN.md 8.1). The engine does not enforce reach for simulated
// players (seen in spike 0: it broke and placed blocks 10 blocks away), so skills must.
inline bool withinReach(float eyeX, float eyeY, float eyeZ, float tx, float ty, float tz, float reach) {
    float dx = tx - eyeX, dy = ty - eyeY, dz = tz - eyeZ;
    return dx * dx + dy * dy + dz * dz <= reach * reach;
}

} // namespace karakuri
