#pragma once

// Where to point a bow so that the arrow comes down on a target (docs/DESIGN.md 8.3, tasks F and I:
// blazes, ghasts, crystals, the dragon). Pure.
//
// The arrow is stepped as the game moves projectiles, once a tick: position += velocity, then
// velocity *= drag and velocity.y -= gravity. The numbers are the game's for a fully drawn bow as
// commonly documented (3 blocks a tick, 0.05 gravity, 0.99 drag); the aim found here is checked
// against what an arrow did on the server before it is trusted (docs/VALIDATION.md).

#include <cmath>
#include <optional>

namespace karakuri {

struct ArrowModel {
    float speed{3.0f};
    float gravity{0.05f};
    float drag{0.99f};
};

// The height the arrow has when it has come `dist` blocks across, shot at `pitch` radians above the
// horizontal; nothing when it never gets that far (it falls first).
inline std::optional<float> arrowHeightAt(float dist, float pitch, ArrowModel m = {}) {
    float x = 0, y = 0, vx = m.speed * std::cos(pitch), vy = m.speed * std::sin(pitch);
    for (int t = 0; t < 200; ++t) {
        float nx = x + vx, ny = y + vy;
        if (nx >= dist) return y + (ny - y) * ((dist - x) / (nx - x));
        x = nx;
        y = ny;
        vx *= m.drag;
        vy = vy * m.drag - m.gravity;
        if (y < -64) break;
    }
    return std::nullopt;
}

// The lowest pitch (radians, up positive) at which the arrow passes through a point `dist` across
// and `rise` up from the bow; nothing when no pitch up to 86 degrees reaches it.
inline std::optional<float> aimPitch(float dist, float rise, ArrowModel m = {});

// The high arc to the same point: the arrow goes up steeply and comes down on it from above, over
// whatever hides it from the low one (the top edge of a pillar under a crystal). Up to 89 degrees;
// nothing when no arc reaches.
inline std::optional<float> aimPitchHigh(float dist, float rise, ArrowModel m = {}) {
    auto err = [&](float p) -> std::optional<float> {
        auto h = arrowHeightAt(dist, p, m);
        return h ? std::optional<float>(*h - rise) : std::nullopt;
    };
    // From steep down: steep arcs fall short, the first that reaches is on the high branch.
    float prev = 1.55f;
    for (float p = 1.55f; p > 0.2f; p -= 0.01f) {
        auto e = err(p);
        if (e && *e >= 0) {
            float lo = p, hi = prev; // err(lo) >= 0, err(hi) < 0 or short
            if (hi == lo) return p;
            for (int i = 0; i < 30; ++i) {
                float mid = (lo + hi) / 2;
                auto  em  = err(mid);
                if (em && *em >= 0) lo = mid;
                else hi = mid;
            }
            return lo;
        }
        prev = p;
    }
    return std::nullopt;
}

// Whether an arrow shot from `from` toward `to` at `pitch` gets there without going through a block
// (`solid(x, y, z)` on block coordinates). The arc is followed, not the straight line: a crystal on a
// pillar is hidden by the pillar's top edge from close below (seen: 24 arrows in the pillar's side,
// 2 blocks under the crystal). It ends at the target: within `margin` of it sideways and a block of
// it up or down (whose own block may be solid). Not before: a high arc comes down on a caged crystal
// through the cage's top (seen: every arrow stopped on it). With `room`, the arc must also pass that
// far over every block more than 1.5 blocks short of the target (not the one the target stands on):
// arrows whose modelled path went 0.1 over a pillar's edge hit its side (the arrow's own size, and a
// launch 1% slow or a few tenths of a degree low).
template <class Solid>
bool arrowPathClear(float fx, float fy, float fz, float tx, float ty, float tz, float pitch, Solid&& solid, float margin = 0.7f, float room = 0.0f,
                    ArrowModel m = {}) {
    float dx = tx - fx, dz = tz - fz, dist = std::sqrt(dx * dx + dz * dz);
    if (dist <= margin && std::abs(ty - fy) <= 1.0f) return true;
    float ux = dist > 0.01f ? dx / dist : 0, uz = dist > 0.01f ? dz / dist : 0;
    float rise = ty - fy;
    float x = 0, y = 0, vx = m.speed * std::cos(pitch), vy = m.speed * std::sin(pitch);
    for (int t = 0; t < 200; ++t) {
        float nx = x + vx, ny = y + vy;
        for (int k = 1; k <= 8; ++k) {
            float sx = x + (nx - x) * k / 8, sy = y + (ny - y) * k / 8;
            if (std::abs(sx - dist) <= margin && std::abs(sy - rise) <= 1.0f) return true;
            if (sx > dist + margin) return false;
            int bx = (int)std::floor(fx + ux * sx), bz = (int)std::floor(fz + uz * sx);
            if (solid(bx, (int)std::floor(fy + sy), bz)) return false;
            if (room > 0 && sx < dist - 1.5f && solid(bx, (int)std::floor(fy + sy - room), bz)) return false;
        }
        x = nx;
        y = ny;
        vx *= m.drag;
        vy = vy * m.drag - m.gravity;
    }
    return false;
}

inline std::optional<float> aimPitch(float dist, float rise, ArrowModel m) {
    if (dist < 0.5f) return std::atan2(rise, std::max(dist, 0.01f));
    // Up to 86: a blaze above a bot 1 across and 3 up was "out of the bow's range" at 60.
    float lo = -1.2f, hi = 1.5f; // about -69 to 86 degrees
    auto  err = [&](float p) -> std::optional<float> {
        auto h = arrowHeightAt(dist, p, m);
        return h ? std::optional<float>(*h - rise) : std::nullopt;
    };
    // The height at that distance grows with the pitch over the low branch: bisect on it.
    auto top = err(hi);
    if (!top || *top < 0) {
        // The highest arc may fall short at 60 degrees; look for the best reachable pitch.
        float best = -10;
        for (float p = lo; p <= hi; p += 0.02f)
            if (auto e = err(p); e && *e >= 0) {
                best = p;
                break;
            }
        if (best < -9) return std::nullopt;
        hi = best;
    }
    auto bottom = err(lo);
    if (bottom && *bottom > 0) return lo;
    for (int i = 0; i < 40; ++i) {
        float mid = (lo + hi) / 2;
        auto  e   = err(mid);
        if (e && *e >= 0) hi = mid;
        else lo = mid;
    }
    return hi;
}

} // namespace karakuri
