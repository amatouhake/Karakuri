// Tests for core/Portal.h: the frame of a Nether portal and the order it is built in.

#include "core/Portal.h"

#include <cstdlib>
#include <set>
#include <tuple>

void check(bool ok, char const* what);

void portalTests() {
    using namespace karakuri;
    auto frame = portalFrame();
    int  obsidian = 0, other = 0;
    for (auto const& c : frame) (c.obsidian ? obsidian : other)++;
    check(obsidian == 10 && other == 4 && frame.size() == 14, "portal: ten obsidian and four corners");
    // Every cell after the first row has one placed before it beside, under or over it.
    bool supported = true;
    for (size_t i = 0; i < frame.size(); ++i) {
        if (frame[i].dy == 0) continue;
        bool any = false;
        for (size_t j = 0; j < i; ++j) {
            int d = std::abs(frame[i].dx - frame[j].dx) + std::abs(frame[i].dy - frame[j].dy);
            if (d == 1) any = true;
        }
        supported = supported && any;
    }
    check(supported, "portal: every block has one to be placed against");
    check(portalInside().size() == 6, "portal: two by three inside");

    // Where the frame goes: dry ground everywhere, then lava where the nearest place was.
    std::set<std::tuple<int, int, int>> wet;
    auto liquid = [&](int x, int y, int z) { return wet.contains({x, y, z}); };
    auto floor  = [](int, int y, int) { return y <= 9; };
    auto site   = portalSite(0, 10, 0, liquid, floor);
    check(site.has_value() && site->y == 10, "portal site: at the bot's height on dry ground");
    check(site && (std::abs(site->z) >= 2 || site->x > 1 || site->x + 3 < -1), "portal site: not in the bot's column or beside it");
    auto first = *site;
    wet.insert({first.x + 1, first.y, first.z + 1}); // lava in front of the bottom row
    auto moved = portalSite(0, 10, 0, liquid, floor);
    check(moved.has_value() && !(*moved == first), "portal site: moves off lava beside the frame");
    for (int x = -8; x <= 8; ++x)
        for (int z = -8; z <= 8; ++z)
            for (int y = 8; y <= 18; ++y) wet.insert({x, y, z});
    check(!portalSite(0, 10, 0, liquid, floor).has_value(), "portal site: none in a lake");
    // On a ledge: ground only at x <= 1, a drop beyond. The frame goes on the ground, not over the drop.
    std::set<std::tuple<int, int, int>> none;
    auto dry    = [&](int x, int y, int z) { return none.contains({x, y, z}); };
    auto ledge  = [](int x, int y, int) { return y <= 9 && x <= 1; };
    auto onLedge = portalSite(0, 10, 0, dry, ledge);
    check(onLedge && onLedge->x + 3 <= 1 && onLedge->y == 10, "portal site: on the ground, not over a drop");
    // A hillside west of the bot (x < 0 solid up to y 20), flat ground east: the frame goes east.
    auto hill   = [](int x, int y, int) { return y <= 9 || (x < 0 && y <= 20); };
    auto east   = portalSite(0, 10, 0, dry, hill);
    check(east && east->x >= 0, "portal site: on open ground, not dug into a hill");
    // Rock on the +z side of every place (z >= 3 solid up to y 20): the bot steps in from -z.
    auto wall  = [](int, int y, int z) { return y <= 9 || (z >= 3 && y <= 20); };
    auto front = portalSite(0, 10, 0, dry, wall);
    check(front && (front->z + front->front < 3), "portal site: the side to step in from is open");
    auto air    = [](int, int, int) { return false; };
    check(portalSite(0, 10, 0, dry, air).has_value(), "portal site: over air when there is no ground at all");
}
