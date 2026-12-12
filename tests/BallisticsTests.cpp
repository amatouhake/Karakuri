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
    // A blaze nearly overhead, 1 across and 2.8 up: steeper than 60 degrees.
    auto steep = aimPitch(1, 2.8f);
    auto sh    = steep ? arrowHeightAt(1, *steep) : std::nullopt;
    check(steep && sh && std::abs(*sh - 2.8f) < 0.05f, "aim: steep up at a target nearly overhead");
}

void arrowPathTests() {
    using namespace karakuri;
    // A pillar 3 blocks wide (x 39..41) up to y 76, the target on top at x 42 (the far edge), y 78.
    auto pillar = [](int x, int y, int) { return x >= 39 && x <= 45 && y <= 76; };
    auto low  = aimPitch(42 - 26, 78 - 66.6f);
    check(low && !arrowPathClear(26, 66.6f, 0, 42.5f, 78, 0, *low, pillar, 0.7f), "arrow path: the pillar's edge hides the top from close below");
    auto far = aimPitch(42 - 5, 78 - 66.6f);
    check(far && arrowPathClear(5, 66.6f, 0, 42.5f, 78, 0, *far, [](int x, int y, int) { return x >= 41 && x <= 45 && y <= 76; }, 0.7f),
          "arrow path: from farther off it clears");
    check(arrowPathClear(0, 64, 0, 20, 64, 0, 0.0f, [](int, int y, int) { return y < 60; }), "arrow path: open air is clear");
    check(!arrowPathClear(0, 64, 0, 20, 64, 0, 0.0f, [](int x, int, int) { return x == 10; }), "arrow path: a wall between is not");
    check(!arrowPathClear(0, 64, 0, 20, 70, 0, 0.0f, [](int, int y, int) { return y < 60; }), "arrow path: a flat shot under the target misses it");

    // Room under the arc (the arrow's own size, and a launch a little slow or low): seen, arrows whose
    // modelled path went 0.1 over the edge of a crystal's pillar hit its side. A pillar x 40..45 up to
    // y 76, bedrock under the crystal at x 42 y 77, the crystal's middle at (42.5, 79).
    auto top = [](int x, int y, int) { return (x >= 40 && x <= 45 && y <= 76) || (x == 42 && y == 77); };
    int  tight = 0, roomy = 0;
    for (int d = 12; d <= 56; ++d) {
        auto p = aimPitch((float)d, 79 - 66.6f);
        if (!p) continue;
        bool bare = arrowPathClear(42.5f - d, 66.6f, 0, 42.5f, 79, 0, *p, top, 0.7f);
        bool room = arrowPathClear(42.5f - d, 66.6f, 0, 42.5f, 79, 0, *p, top, 0.7f, 1.0f);
        check(bare || !room, "arrow path: what is blocked without room is blocked with it");
        if (bare && !room) ++tight;
        if (room) ++roomy;
    }
    check(tight > 0, "arrow path: some low arcs clear the edge by less than a block");
    check(roomy > 0, "arrow path: from farther off there is a block of room (the bedrock under the crystal does not count)");
}

void highArcTests() {
    using namespace karakuri;
    auto low = aimPitch(30, 10), high = aimPitchHigh(30, 10);
    check(low && high && *high > *low + 0.3f, "high arc: steeper than the low one");
    auto h = arrowHeightAt(30, *high);
    check(h && std::abs(*h - 10) < 0.2f, "high arc: comes down on the point");
    auto pillar = [](int x, int y, int) { return x >= 39 && x <= 45 && y <= 76; };
    auto steep = aimPitchHigh(42.5f - 26, 78 - 66.6f);
    check(steep && arrowPathClear(26, 66.6f, 0, 42.5f, 78, 0, *steep, pillar, 0.7f), "high arc: clears the pillar's edge from close below");
    // The same crystal in a cage: bars round it from y 77 to 79 and a full layer on top at 80.
    auto cage = [](int x, int y, int z) {
        if (x >= 39 && x <= 45 && y <= 76) return true;
        bool ring = (x == 40 || x == 44 || z == -2 || z == 2) && x >= 40 && x <= 44 && z >= -2 && z <= 2;
        return (y >= 77 && y <= 79 && ring) || (y == 80 && x >= 40 && x <= 44 && z >= -2 && z <= 2);
    };
    check(!arrowPathClear(26, 66.6f, 0, 42.5f, 78, 0, *steep, cage, 0.7f), "high arc: not through a cage's top");
}
