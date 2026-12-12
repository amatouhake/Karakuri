#pragma once

// Where a stronghold is, from eyes of ender thrown on the way (docs/DESIGN.md 8.3, task H). Pure.
//
// A thrown eye rises and flies about 12 blocks toward the nearest stronghold before it stops (seen
// within a few degrees of `locate`, SPIKE-1.md). One throw gives a line; two from places apart give
// a point where the lines cross. With more, the point nearest all of them (least squares).

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

namespace karakuri {

struct EyeSight {
    float x, z;   // where it was thrown from
    float dx, dz; // the way it flew (any length)
};

struct StrongholdGuess {
    float x, z;
    float spread; // root mean square of the lines' distances from the point: how well they agree
};

// The point nearest every line, if it lies ahead of each (an eye flies toward the stronghold, never
// away) and the lines are not near parallel (within `minAngleDeg` of each other).
inline std::optional<StrongholdGuess> strongholdGuess(std::vector<EyeSight> const& sights, float minAngleDeg = 2.0f) {
    if (sights.size() < 2) return std::nullopt;
    double a11 = 0, a12 = 0, a22 = 0, b1 = 0, b2 = 0;
    float  widest = 0;
    for (size_t i = 0; i < sights.size(); ++i) {
        auto const& s   = sights[i];
        double      len = std::hypot(s.dx, s.dz);
        if (len < 1e-6) return std::nullopt;
        double nx = -s.dz / len, nz = s.dx / len; // across the line
        double c  = nx * s.x + nz * s.z;
        a11 += nx * nx, a12 += nx * nz, a22 += nz * nz;
        b1 += nx * c, b2 += nz * c;
        for (size_t j = 0; j < i; ++j) {
            auto const& t   = sights[j];
            double      cos = (s.dx * t.dx + s.dz * t.dz) / (len * std::hypot(t.dx, t.dz));
            widest          = std::max(widest, (float)(std::acos(std::clamp(cos, -1.0, 1.0)) * 180.0 / 3.14159265358979));
        }
    }
    if (widest < minAngleDeg) return std::nullopt;
    double det = a11 * a22 - a12 * a12;
    if (std::abs(det) < 1e-9) return std::nullopt;
    double x = (b1 * a22 - b2 * a12) / det, z = (a11 * b2 - a12 * b1) / det;
    double sum = 0;
    for (auto const& s : sights) {
        double len = std::hypot(s.dx, s.dz);
        double ux = s.dx / len, uz = s.dz / len;
        if (ux * (x - s.x) + uz * (z - s.z) < 0) return std::nullopt; // behind a throw
        double across = -uz * (x - s.x) + ux * (z - s.z);
        sum += across * across;
    }
    return StrongholdGuess{(float)x, (float)z, (float)std::sqrt(sum / sights.size())};
}

// Where to throw the second eye from: `side` blocks across the first line (to its left looking
// along it, or right when `left` is false) and `ahead` blocks along it. Across gives the lines an
// angle to cross at; ahead gets the trip under way.
inline EyeSight secondThrowFrom(EyeSight const& first, float ahead, float side, bool left = true) {
    float len = std::hypot(first.dx, first.dz);
    float ux = first.dx / len, uz = first.dz / len;
    float sx = left ? -uz : uz, sz = left ? ux : -ux;
    return {first.x + ux * ahead + sx * side, first.z + uz * ahead + sz * side, 0, 0};
}

} // namespace karakuri
