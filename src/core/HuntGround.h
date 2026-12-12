// When a hunt of monsters gives ground and when it takes it back, and when it sees that a chase is
// getting nowhere (no game types).
#pragma once

#include "core/Prospect.h"

#include <cstddef>
#include <optional>
#include <vector>

namespace karakuri {

// Where a hunt with none in sight looks next: the first of `places` (nearest first) at least `apart` from
// all it has looked from, nothing when there is none.
inline std::optional<size_t> newGround(std::vector<ColumnXZ> const& places, std::vector<ColumnXZ> const& seen, int apart) {
    for (size_t i = 0; i < places.size(); ++i) {
        bool fresh = true;
        for (auto const& s : seen) {
            int dx = places[i].x - s.x, dz = places[i].z - s.z;
            if (dx * dx + dz * dz < apart * apart) fresh = false;
        }
        if (fresh) return i;
    }
    return std::nullopt;
}

// At a fortress the bots that died had nearly all fought in the open down to the flee reflex's 8 and
// run from there with a hit to spare (a fireball and its burn take about 7 through iron), often
// alight or withering: 18 of 23 deaths came after such a flee. The bots that got all their rods had
// gone to ground at 13 to 20. So a hunt digs in while it still has more than a hit left, and comes
// out only with most of its health back.
inline constexpr float kHuntGroundAt   = 12; // dug in at or below this, with one of the hunted near
inline constexpr float kHuntResumeAt   = 18; // ...and out again from here
inline constexpr int   kHuntWaitTicks  = 20 * 90; // at most this long in the hole
// ...and not back into one for this long after the wait ran out short of health: with a blaze near it
// dug in again the next tick, and the hole it stood in counted as dug, so it never left.
inline constexpr int   kHuntOutTicks   = 20 * 30;

// Whether a hunt goes to ground now: at `health`, with `near` of the monsters it hunts close by.
inline bool huntGoesToGround(float health, int near) { return near > 0 && health <= kHuntGroundAt; }

// Whether a hunt sent while the bot is in a hole (the flee dug it, and the hunt was stopped for it)
// stays there first: under 18 it would walk out to what drove it in short of a hit or two.
inline bool huntWaitsInHole(float health, bool enclosed) { return enclosed && health < kHuntResumeAt; }

// Whether a hunt in its hole comes out: health back, or it has waited long enough (no food, say).
inline bool huntComesOut(float health, int waited) { return health >= kHuntResumeAt || waited >= kHuntWaitTicks; }

// A hunt in its hole with a crowd of monsters at the mouth (blazes over the cap: "no clear shot",
// and the walk for one dug the cap out; all eight came in and the bot was dead in 6 s) leaves by a
// tunnel: this far, to come out with them on one side and a bow's shot off.
inline constexpr int   kHuntCrowd   = 3;
inline constexpr float kHuntCrowdIn = 8.0f; // blocks
inline constexpr int   kHuntTunnel  = 16;   // blocks
inline constexpr int   kHuntTunnels = 4;    // tries in one hunt

inline bool huntTunnelsOut(int crowd, bool enclosed, int tried) {
    return enclosed && crowd >= kHuntCrowd && tried < kHuntTunnels;
}

// Where a walk for a shot or to a spawner does not go: among a crowd, or back where a flee or a dig-in
// lately drove the bot from. At fortresses whose spawners stand in halls, bots with no shot from below
// walked up into the spawner's room, met 6 to 23 monsters, ran, and walked back in once calm, four times
// in a row, until wither skeletons struck them from 20 to dead in 3 s (VALIDATION.md, nb12).
struct Crowded {
    float     x, y, z;
    long long at; // ticks
};
inline constexpr float     kHuntFledNear = 10.0f;    // blocks from a place fled
inline constexpr long long kHuntFledFor  = 20 * 180; // ticks it is kept away from

inline bool huntFledNear(std::vector<Crowded> const& fled, float x, float y, float z, long long now) {
    for (auto const& c : fled)
        if (now - c.at <= kHuntFledFor && (c.x - x) * (c.x - x) + (c.y - y) * (c.y - y) + (c.z - z) * (c.z - z) <= kHuntFledNear * kHuntFledNear)
            return true;
    return false;
}
// Whether to walk to a place with `crowd` monsters (other than the target) within kHuntCrowdIn of it.
inline bool huntWalksTo(int crowd, bool fledNear) { return crowd < kHuntCrowd && !fledNear; }

// Which way (dx, dz) the `nth` try goes: the axis leading most away from the crowd first. (awayX,
// awayZ) is the bot's place less the crowd's middle.
struct TunnelWay {
    int dx, dz;
};
inline TunnelWay huntTunnelWay(float awayX, float awayZ, int nth) {
    TunnelWay x{awayX >= 0 ? 1 : -1, 0}, z{0, awayZ >= 0 ? 1 : -1};
    bool      xFirst  = awayX * awayX >= awayZ * awayZ;
    TunnelWay ways[4] = {xFirst ? x : z, xFirst ? z : x, {}, {}};
    ways[2]           = {-ways[1].dx, -ways[1].dz};
    ways[3]           = {-ways[0].dx, -ways[0].dz};
    return ways[nth & 3];
}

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
