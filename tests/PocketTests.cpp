// Tests for the closed-in check on ASCII maps: layers from y=0 upward, rows are z, characters x.
//   #  wall    .  open    W  water (a leak)    F  fence (a leak)
// Outside the map everything is unloaded, which is a leak too.

#include "core/Pocket.h"

#include <string>
#include <vector>

void check(bool ok, char const* what);

namespace {

using namespace karakuri;
using path::Pos;

using Map = std::vector<std::vector<std::string>>;

Pocket pocket(Map const& m, Pos feet, int maxCells = 48) {
    return findPocket(
        feet,
        [&](Pos p) {
            if (p.y < 0 || p.y >= (int)m.size()) return PocketCell::Leak;
            auto const& layer = m[p.y];
            if (p.z < 0 || p.z >= (int)layer.size()) return PocketCell::Leak;
            auto const& row = layer[p.z];
            if (p.x < 0 || p.x >= (int)row.size()) return PocketCell::Leak;
            switch (row[p.x]) {
            case '#':
                return PocketCell::Wall;
            case '.':
                return PocketCell::Open;
            default:
                return PocketCell::Leak;
            }
        },
        maxCells
    );
}

std::vector<std::string> solid() { return {"#####", "#####", "#####"}; }

void dugIn() {
    // The hole a dig-in leaves: two open cells at (2,1,1) and (2,2,1), a cap at y=3.
    Map m{solid(), {"#####", "##.##", "#####"}, {"#####", "##.##", "#####"}, solid()};
    auto p = pocket(m, {2, 1, 1});
    check(p.sealed && p.cells.size() == 2, "a capped 1x1 hole is closed");
    check(p.holdsBody({2, 1, 1}), "a monster standing in the hole is in it");
    check(!p.holdsBody({3, 1, 1}), "a monster in the wall's place next to it is not");

    Map open{solid(), {"#####", "##.##", "#####"}, {"#####", "##.##", "#####"}, {"#####", "##.##", "#####"}};
    check(!pocket(open, {2, 1, 1}).sealed, "without the cap it is open (the shaft leads out of the map)");
    // Still dropping in: the feet are a block above the floor, the cap not placed yet.
    check(!pocket(open, {2, 2, 1}).sealed, "a bot still dropping into an open shaft is not closed in");
}

void widened() {
    // Run 4: the agent dug sideways for dirt. Run 11: a niche at head height for a crafting table.
    Map side{solid(), {"#####", "#...#", "#####"}, {"#####", "#...#", "#####"}, solid()};
    auto p = pocket(side, {2, 1, 1});
    check(p.sealed && p.cells.size() == 6, "a hole widened sideways is still closed");
    Map niche{solid(), {"#####", "##.##", "#####"}, {"#####", "##..#", "#####"}, solid()};
    check(pocket(niche, {2, 1, 1}).sealed, "a niche in the wall keeps it closed");
    check(!pocket(side, {2, 1, 1}, 5).sealed, "a space past the size limit is not a pocket");
    // A hunt's tunnels out of its hole: two cells high, 64 blocks of them in all.
    std::string rock(68, '#'), way = "##" + std::string(64, '.') + "##";
    Map tunnel{{rock, rock, rock}, {rock, way, rock}, {rock, way, rock}, {rock, rock, rock}};
    check(findPocket({2, 1, 1}, [&](Pos p) {
              if (p.y < 0 || p.y >= 4 || p.z < 0 || p.z >= 3 || p.x < 0 || p.x >= 68) return PocketCell::Leak;
              return tunnel[p.y][p.z][p.x] == '.' ? PocketCell::Open : PocketCell::Wall;
          }).sealed, "four tunnels' length of sealed cells is closed");
}

void leaks() {
    Map water{solid(), {"#####", "##.W#", "#####"}, {"#####", "##.##", "#####"}, solid()};
    check(!pocket(water, {2, 1, 1}).sealed, "water in the wall is a leak");
    Map fence{solid(), {"#####", "##.##", "#####"}, {"#####", "##.F#", "#####"}, solid()};
    check(!pocket(fence, {2, 1, 1}).sealed, "a fence is not a wall (arrows pass)");
    Map edge{solid(), {"#####", "##.##", "#####"}, {"#####", "##.##", "##.##"}, solid()};
    check(!pocket(edge, {2, 1, 1}).sealed, "an opening to unloaded chunks is a leak");
    std::vector<std::string> wide{"#######", "#######", "#######"};
    Map gap{wide, {"#######", "##.#..#", "#######"}, {"#######", "##....#", "#######"}, wide};
    auto p = pocket(gap, {2, 1, 1});
    check(p.sealed && p.holdsBody({4, 1, 1}), "a gap at head height joins the next space: one pocket, monsters there are inside");
    check(!pocket(Map{solid(), solid(), solid()}, {2, 0, 1}).sealed, "a bot inside solid blocks has no pocket");
}

void shelter() {
    // Walls placed on open ground: sides at feet and head height and a roof, as the shelter job builds.
    std::vector<std::string> ground{"#####", "#####", "#####", "#####", "#####"};
    std::vector<std::string> ring{".....", "..#..", ".#.#.", "..#..", "....."};
    std::vector<std::string> roof{".....", ".....", "..#..", ".....", "....."};
    Map built{ground, ring, ring, roof};
    check(pocket(built, {2, 1, 2}).sealed, "a finished shelter is closed");
    Map noRoof{ground, ring, ring, {".....", ".....", ".....", ".....", "....."}};
    check(!pocket(noRoof, {2, 1, 2}).sealed, "without the roof it is open");
    // Zombies press against the walls from outside (run 10): their cells are not in the pocket.
    auto p = pocket(built, {2, 1, 2});
    check(!p.holdsBody({0, 1, 2}) && !p.holdsBody({2, 1, 0}), "monsters outside the walls are outside");
}

} // namespace

void pocketTests() {
    dugIn();
    widened();
    leaks();
    shelter();
}
