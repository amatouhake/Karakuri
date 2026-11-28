#pragma once

// Not provoking endermen (L0). Pure: an enderman turns on a player who looks at its head, and an
// angry one killed an unarmed bot from full health in about 2 s (docs/VALIDATION.md). Bots look
// wherever their skills point them, so each tick the mod checks the gaze and turns it away.

#include <cmath>

namespace karakuri {

struct V3 {
    float x{0}, y{0}, z{0};
};

// Angle in degrees between the direction `view` and the direction from `eye` to `target`.
inline float gazeAngle(V3 eye, V3 view, V3 target) {
    float dx = target.x - eye.x, dy = target.y - eye.y, dz = target.z - eye.z;
    float d  = std::sqrt(dx * dx + dy * dy + dz * dz);
    float v  = std::sqrt(view.x * view.x + view.y * view.y + view.z * view.z);
    if (d < 1e-4f || v < 1e-4f) return 0;
    float c = (dx * view.x + dy * view.y + dz * view.z) / (d * v);
    return std::acos(std::fmax(-1.0f, std::fmin(1.0f, c))) * 57.29578f;
}

// Seen on the server: looking at the head angered one at 10 blocks within 7 ticks, and so did
// looking at a point 1.5 blocks east of the head once it was 5.5 blocks away (how far off the head
// the view then was depends on its bearing, which was not logged); looking at its body or feet
// from 10 blocks (about 6 degrees off the head) for 15 s did not. Keep a wide margin.
inline constexpr float kEndermanGazeMargin = 25;

inline bool tooCloseToGaze(V3 eye, V3 view, V3 head) { return gazeAngle(eye, view, head) < kEndermanGazeMargin; }

// Where to look instead: at the ground about a block away on the far side from the head. That is
// at least 90 degrees off a head at the bot's height or above it, and well off one below it.
inline V3 avertedLook(V3 eye, V3 head) {
    float dx = eye.x - head.x, dz = eye.z - head.z;
    float h  = std::sqrt(dx * dx + dz * dz);
    if (h < 1e-3f) dx = 1, dz = 0, h = 1;
    return {eye.x + dx / h, eye.y - 2.6f, eye.z + dz / h};
}

} // namespace karakuri
