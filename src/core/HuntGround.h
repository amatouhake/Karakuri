// When a hunt of monsters gives ground and when it takes it back, and when it sees that a chase is
// getting nowhere (no game types).
#pragma once

namespace karakuri {

// At a fortress the bots that died had nearly all fought in the open down to the flee reflex's 8 and
// run from there with a hit to spare (a fireball and its burn take about 7 through iron), often
// alight or withering: 18 of 23 deaths came after such a flee. The bots that got all their rods had
// gone to ground at 13 to 20. So a hunt digs in while it still has more than a hit left, and comes
// out only with most of its health back.
inline constexpr float kHuntGroundAt   = 12; // dug in at or below this, with one of the hunted near
inline constexpr float kHuntResumeAt   = 18; // ...and out again from here
inline constexpr int   kHuntWaitTicks  = 20 * 90; // at most this long in the hole

// Whether a hunt goes to ground now: at `health`, with `near` of the monsters it hunts close by.
inline bool huntGoesToGround(float health, int near) { return near > 0 && health <= kHuntGroundAt; }

// Whether a hunt sent while the bot is in a hole (the flee dug it, and the hunt was stopped for it)
// stays there first: under 18 it would walk out to what drove it in short of a hit or two.
inline bool huntWaitsInHole(float health, bool enclosed) { return enclosed && health < kHuntResumeAt; }

// Whether a hunt in its hole comes out: health back, or it has waited long enough (no food, say).
inline bool huntComesOut(float health, int waited) { return health >= kHuntResumeAt || waited >= kHuntWaitTicks; }

// Whether a chase on foot gets nearer its target. The attack follows it by the game's own navigation,
// which neither digs nor builds: under an enderman on a ledge, bots stood 7 to 12 blocks off through
// 60 s an attack, four attacks in a row, without a blow.
inline constexpr int   kChaseStall = 20 * 8; // ticks without getting nearer that end a chase
inline constexpr float kChaseReach = 2.8f;   // blocks: this near the attack strikes, and is not chasing

class ChaseWatch {
public:
    // One tick at `dist` from the target; true once the chase has stalled.
    bool tick(float dist) {
        if (dist <= kChaseReach) {
            mLast  = dist;
            mBest  = dist + 2.0f; // knocked back, it is chased again from a little farther off
            mStall = 0;
            return false;
        }
        bool jumped = dist > mLast + 3.0f; // an enderman teleported off: a new chase
        mLast       = dist;
        if (jumped || dist <= mBest - 0.5f) {
            mBest  = dist;
            mStall = 0;
            return false;
        }
        return ++mStall >= kChaseStall;
    }

private:
    float mBest{1e9f}, mLast{1e9f};
    int   mStall{0};
};

} // namespace karakuri
