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
// and `rise` up from the bow; nothing when no pitch up to 60 degrees reaches it.
inline std::optional<float> aimPitch(float dist, float rise, ArrowModel m = {}) {
    if (dist < 0.5f) return std::atan2(rise, std::max(dist, 0.01f));
    float lo = -1.2f, hi = 1.05f; // about -69 to 60 degrees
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
