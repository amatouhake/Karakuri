#pragma once

// Choosing where to run (L0 flee reflex). Pure: the mod lists the monsters around the bot and a
// ring of candidate destinations it checked for safe ground, and this picks the one whose way out
// keeps farthest from every monster. Running straight away from the nearest attacker is not
// enough: it can lead into the next group (seen on the server, docs/VALIDATION.md).

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <vector>

namespace karakuri {

struct Threat {
    float x{0}, z{0};
    float weight{1}; // > 1 keeps farther away (creepers)
};

struct FleeOption {
    float x{0}, z{0};
    bool  usable{true}; // safe ground there (no water, lava or long drop)
    // Walked to in a straight line, a block up or down at a time. One past a wall takes a path that
    // breaks through it: in a cave a bot among seven monsters kept picking a point 10 blocks off
    // through rock, planning a second each time (15 blocks to break) and standing while it did.
    bool  straight{true};
};

// The least clearance a straight way must keep to be taken over a better one through walls.
inline constexpr float kFleeStraightClearance = 3.0f;

// Distance from point (px,pz) to segment (ax,az)-(bx,bz).
inline float segmentDistance(float px, float pz, float ax, float az, float bx, float bz) {
    float vx = bx - ax, vz = bz - az;
    float len2 = vx * vx + vz * vz;
    float t    = len2 > 0 ? std::clamp(((px - ax) * vx + (pz - az) * vz) / len2, 0.0f, 1.0f) : 0.0f;
    return std::hypot(px - (ax + t * vx), pz - (az + t * vz));
}

// How far the way to `o`, and `o` itself, keep from the monsters (weighted). The first `skip` blocks are left out:
// every route starts at the bot, next to whatever is chasing it.
inline float fleeClearance(float botX, float botZ, FleeOption const& o, std::vector<Threat> const& threats, float skip = 3) {
    float dx = o.x - botX, dz = o.z - botZ, len = std::hypot(dx, dz);
    if (len < 1e-4f) return 0;
    float sx = botX + dx / len * std::min(skip, len), sz = botZ + dz / len * std::min(skip, len);
    float best = std::numeric_limits<float>::infinity();
    for (auto const& t : threats) {
        // Monsters follow: ending up near one is bad even if the way there passes it widely, so
        // the distance at the destination counts too, at half weight.
        float way = segmentDistance(t.x, t.z, sx, sz, o.x, o.z);
        float end = std::hypot(t.x - o.x, t.z - o.z) * 0.5f;
        best      = std::min(best, std::min(way, end) / t.weight);
    }
    return best;
}

// Index of the best usable option, or nothing when none is usable. A straight way that keeps
// clear of the monsters comes before any way through walls.
inline std::optional<size_t> chooseFlee(float botX, float botZ, std::vector<FleeOption> const& options, std::vector<Threat> const& threats) {
    std::optional<size_t> best, bestStraight;
    float                 bestScore = -1, bestStraightScore = -1;
    for (size_t i = 0; i < options.size(); ++i) {
        if (!options[i].usable) continue;
        float s = fleeClearance(botX, botZ, options[i], threats);
        if (s > bestScore) {
            bestScore = s;
            best      = i;
        }
        if (options[i].straight && s >= kFleeStraightClearance && s > bestStraightScore) {
            bestStraightScore = s;
            bestStraight      = i;
        }
    }
    return bestStraight ? bestStraight : best;
}

// A ring of `n` destinations `radius` blocks around the bot, starting east and going round.
inline std::vector<FleeOption> fleeRing(float botX, float botZ, float radius, int n = 16) {
    std::vector<FleeOption> r;
    for (int i = 0; i < n; ++i) {
        float a = 6.2831853f * i / n;
        r.push_back({botX + std::cos(a) * radius, botZ + std::sin(a) * radius, true});
    }
    return r;
}

} // namespace karakuri
