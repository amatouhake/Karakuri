// Tests for core/Ballistics.h: where to aim a bow.

#include "core/Ballistics.h"

#include <cstdlib>

void check(bool ok, char const* what);

void ballisticsTests() {
    using namespace karakuri;
    auto near = aimPitch(5, 0);
    check(near && *near > 0 && *near < 0.05f, "aim: close by, nearly straight");
    auto far = aimPitch(40, 0);
    check(far && *far > *near, "aim: farther, higher");
    auto h = far ? arrowHeightAt(40, *far) : std::nullopt;
    check(h && std::abs(*h) < 0.05f, "aim: the arrow passes through the point it was aimed at");
    auto up = aimPitch(20, 15);
    check(up && *up > std::atan2(15.0f, 20.0f), "aim: above a straight line to a target overhead");
    check(!aimPitch(400, 0), "aim: out of range");
}
