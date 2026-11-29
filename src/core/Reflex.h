#pragma once

// L0 reflex arbitration (docs/DESIGN.md 5.2). Pure: the mod fills BodyState from the game each
// tick and acts on the chosen reflex. Hysteresis keeps a reflex from flickering on and off.

#include <algorithm>

namespace karakuri {

struct BodyState {
    float health{20};
    float hunger{20};
    bool  hasFood{false};
    bool  threatNear{false};      // a hostile mob within fighting range
    int   threats{0};             // how many (creepers aside)
    int   ticksSinceHurt{100000}; // ticks since the bot last took damage from an entity
    bool  armed{true};            // holds or can switch to a weapon better than the hand
    float creeper{1e9f};          // distance to the nearest creeper that can reach the bot
    bool  creeperFusing{false};   // ...and that creeper is about to explode
    bool  deadly{false};          // a monster after the bot that kills it in three hits (an angry enderman)
    bool  keepsUp{false};         // the nearest threat runs as fast as a sprinting bot (a spider)
    bool  pursued{false};         // a monster that is coming for the bot is within 16 blocks, not in reach yet
};

enum class Reflex { None, Flee, Fight, Eat };

inline char const* toString(Reflex r) {
    switch (r) {
    case Reflex::None:
        return "none";
    case Reflex::Flee:
        return "flee";
    case Reflex::Fight:
        return "fight";
    case Reflex::Eat:
        return "eat";
    }
    return "?";
}

struct ReflexConfig {
    float eatStartHunger{6};    // start eating at or below this (a full bar is 20)
    float eatStopHunger{17};    // keep eating until at least this
    int   fightAfterHurt{100};  // fight back if hurt by an entity within this many ticks
    int   fightCalmTicks{40};   // stop fighting after no threat for this long
    float fleeHealth{8};        // run from a nearby threat at or below this health (20 = full; a zombie hits for 3)
    float fleeHealthUnarmed{14}; // ...or this, without a weapon
    float fleeStopHealth{12};   // ...until health is back to this (at least 2 above the start), or
    int   fleeCalmTicks{100};   // ...no threat has been near for this long
    int   outnumberedArmed{3};   // run from this many monsters at once, at any health...
    int   outnumberedUnarmed{2}; // ...or this many without a weapon (each zombie hits for 3)
    float creeperStart{4};      // step away from a creeper this close (its fuse lights at about 3), at any
    float creeperStop{16};      // ...health; keep away until it is this far (a walking bot pulls away faster from there)
};

class ReflexArbiter {
public:
    explicit ReflexArbiter(ReflexConfig cfg = {}) : mCfg(cfg) {}

    Reflex choose(BodyState const& s) {
        // Fleeing wins over everything: at low health a fight is likely lost.
        if (mCurrent == Reflex::Flee) {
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
        } else if (creeperClose(s) || (s.threatNear && s.health <= fleeStart(s) && !standAndFight(s)) || anyHealthDanger(s)) {
            mCalm      = 0;
            mAnyHealth = anyHealthDanger(s);
            return mCurrent = Reflex::Flee;
        }

        // Fighting wins over eating: eating takes 1.6 s with no defense.
        bool provoked = s.threatNear && s.ticksSinceHurt <= mCfg.fightAfterHurt;
        if (mCurrent == Reflex::Fight) {
            mCalm = s.threatNear ? 0 : mCalm + 1;
            if (mCalm < mCfg.fightCalmTicks) return mCurrent;
        } else if (provoked) {
            mCalm = 0;
            return mCurrent = Reflex::Fight;
        }

        if (mCurrent == Reflex::Eat) {
            if (s.hasFood && s.hunger < mCfg.eatStopHunger) return mCurrent;
        } else if (s.hasFood && s.hunger <= mCfg.eatStartHunger) {
            return mCurrent = Reflex::Eat;
        }
        return mCurrent = Reflex::None;
    }

    [[nodiscard]] Reflex current() const { return mCurrent; }
    [[nodiscard]] float  fleeStart(BodyState const& s) const { return s.armed ? mCfg.fleeHealth : mCfg.fleeHealthUnarmed; }
    // Too many to fight: several zombies take a full bar faster than the bot can kill one by hand.
    [[nodiscard]] bool outnumbered(BodyState const& s) const {
        return s.threats >= (s.armed ? mCfg.outnumberedArmed : mCfg.outnumberedUnarmed);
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
    void                 reset() {
        mCurrent     = Reflex::None;
        mCalm        = 0;
        mAnyHealth = false;
    }

private:
    ReflexConfig mCfg;
    Reflex       mCurrent{Reflex::None};
    int          mCalm{0};
    bool         mAnyHealth{false}; // the current flee started because of numbers or a deadly monster, not health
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

// Same-rules reach check (docs/DESIGN.md 8.1). The engine does not enforce reach for simulated
// players (seen in spike 0: it broke and placed blocks 10 blocks away), so skills must.
inline bool withinReach(float eyeX, float eyeY, float eyeZ, float tx, float ty, float tz, float reach) {
    float dx = tx - eyeX, dy = ty - eyeY, dz = tz - eyeZ;
    return dx * dx + dy * dy + dz * dz <= reach * reach;
}

} // namespace karakuri
