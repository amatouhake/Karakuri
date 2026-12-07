// Tests for core/Stronghold.h: a stronghold found from where eyes of ender flew.

#include "core/Stronghold.h"

#include <cmath>

void check(bool ok, char const* what);

void strongholdTests() {
    using namespace karakuri;
    float const sx = 1711, sz = -2555; // the lab world's, from `locate` (SPIKE-1.md)
    auto toward = [&](float x, float z, float turnDeg = 0) {
        float a = std::atan2(sz - z, sx - x) + turnDeg * 3.14159265f / 180;
        return EyeSight{x, z, std::cos(a) * 12, std::sin(a) * 12};
    };
    check(!strongholdGuess({toward(0, 0)}), "stronghold: one throw is a line, not a point");
    auto two = strongholdGuess({toward(0, 0), toward(300, 0)});
    check(two && std::hypot(two->x - sx, two->z - sz) < 1 && two->spread < 0.5f, "stronghold: two exact throws cross on it");
    check(!strongholdGuess({toward(0, 0), toward(5, 5)}), "stronghold: lines from nearly the same place are too near parallel");
    // A few degrees off each (as seen): far out, the cross is off by a lot, nearer much less.
    auto rough = strongholdGuess({toward(0, 0, 2), toward(300, 0, -2)});
    // 3000 blocks out, 2 degrees off and 300 apart: 1348 blocks off. So the trip follows the line and
    // throws again on the way, not a cross from the start.
    check(rough && std::hypot(rough->x - sx, rough->z - sz) > 500, "stronghold: two rough throws from far are no place to dig");
    auto near = strongholdGuess({toward(1500, -2300, 2), toward(1800, -2300, -2)});
    check(near && std::hypot(near->x - sx, near->z - sz) < 30, "stronghold: rough throws near it give the place within 30 blocks");
    auto three = strongholdGuess({toward(0, 0, 1), toward(300, 0, -1), toward(-200, -600, 1)});
    check(three && std::hypot(three->x - sx, three->z - sz) < 400, "stronghold: three throws, least squares");
    // An eye flies toward it: a cross behind a throw is no answer.
    check(!strongholdGuess({EyeSight{0, 0, -1, 0}, EyeSight{10, 10, 0, -1}}), "stronghold: a cross behind a throw is refused");
    auto from = secondThrowFrom(toward(0, 0), 100, 250);
    auto cross = strongholdGuess({toward(0, 0), toward(from.x, from.z)});
    check(cross && std::hypot(cross->x - sx, cross->z - sz) < 1, "stronghold: the second throw's place gives a crossing");
    check(std::abs(std::hypot(from.x, from.z) - std::hypot(100.0f, 250.0f)) < 0.5f, "stronghold: the second place is ahead and across");
}
