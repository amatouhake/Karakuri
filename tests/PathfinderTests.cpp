// Pathfinder tests on ASCII maps. Each map is a list of horizontal layers from y=0 upward; in a
// layer, rows are z and characters are x. Outside the map everything is Unknown.
//   #  stone (breakable, 30 ticks)    B  bedrock (unbreakable)   .  air    g  grass (passable)
//   L  lava    W  water    F  fence    S  sand (falls)

#include "core/Pathfinder.h"

#include <cstdio>
#include <string>
#include <vector>

void check(bool ok, char const* what);

namespace {

using namespace karakuri::path;

class MapWorld final : public WorldView {
public:
    explicit MapWorld(std::vector<std::vector<std::string>> layers) : mLayers(std::move(layers)) {}

    Cell cell(Pos p) const override {
        if (p.y < 0 || p.y >= (int)mLayers.size()) return {};
        auto const& layer = mLayers[p.y];
        if (p.z < 0 || p.z >= (int)layer.size()) return {};
        auto const& row = layer[p.z];
        if (p.x < 0 || p.x >= (int)row.size()) return {};
        switch (row[p.x]) {
        case '#':
            return {CellKind::Solid, 30, false};
        case 'B':
            return {CellKind::Solid, -1, false};
        case 'S':
            return {CellKind::Solid, 10, true};
        case 'g':
            return {CellKind::Passable, 0, false};
        case 'L':
            return {CellKind::Danger, -1, false, true};
        case 'M': // magma: hurts to stand on, but no lava
            return {CellKind::Danger, -1, false};
        case 'C': // air by a creeper or in a cloud
            return {CellKind::Danger, -1, false, false, true};
        case 'W':
            return {CellKind::Water, -1, false};
        case 'F':
            return {CellKind::Obstacle, 30, false};
        default:
            return {CellKind::Air, 0, false};
        }
    }

private:
    std::vector<std::vector<std::string>> mLayers;
};

struct Result {
    SearchState       state;
    std::vector<Step> path;
};

Result run(MapWorld const& w, Pos start, Goal goal, Options opt = {}, int maxNodes = 40000) {
    Search s(start, goal, opt);
    s.setMaxNodes(maxNodes);
    while (s.step(w, 100) == SearchState::Running) {}
    return {s.state(), s.path()};
}

int count(std::vector<Step> const& path, Move m) {
    int n = 0;
    for (auto const& s : path) n += s.move == m;
    return n;
}

int breaks(std::vector<Step> const& path) {
    int n = 0;
    for (auto const& s : path) n += (int)s.breaks.size();
    return n;
}

bool touches(std::vector<Step> const& path, Pos p) {
    for (auto const& s : path) {
        if (s.to == p || s.to.up() == p) return true;
        for (auto const& b : s.breaks)
            if (b == p) return true;
    }
    return false;
}

// A 1-wide corridor (z = 1) with walls at z = 0 and z = 2 so the search cannot walk around.
std::vector<std::string> corridor(std::string const& middle, char wall = 'B') {
    return {std::string(middle.size(), wall), middle, std::string(middle.size(), wall)};
}

void walk() {
    MapWorld w({corridor("BBBBBBBB"), corridor("........"), corridor("........"), corridor("BBBBBBBB")});
    auto     r = run(w, {0, 1, 1}, {{7, 1, 1}});
    check(r.state == SearchState::Found, "walk: found");
    check(r.path.size() == 7 && count(r.path, Move::Walk) == 7, "walk: seven walk steps");
}

void stepUpAndDrop() {
    // Floor at y=0; a block at x=3 (y=1) to climb; then a 3-block drop at x=6.
    MapWorld deep({
        corridor("BBBBBBBBB"), // y0: landing floor
        corridor("BBBBBB..."), // y1
        corridor("BBBBBB..."), // y2
        corridor("BBBBBB..."), // y3: top floor ends at x=5
        corridor("...#....."), // y4: feet level, a step at x=3
        corridor("........."), // y5
        corridor(".........", '.'),
    });
    auto r = run(deep, {0, 4, 1}, {{8, 1, 1}}, {.allowDig = false});
    check(r.state == SearchState::Found, "step+drop: found");
    check(count(r.path, Move::Ascend) == 1, "step+drop: one ascend");
    check(count(r.path, Move::Descend) >= 1, "step+drop: descends");
}

void dropTooHigh() {
    MapWorld w({
        corridor("BBBBBBBB"), // y0: landing 5 below
        corridor("BBBB...."),
        corridor("BBBB...."),
        corridor("BBBB...."),
        corridor("BBBB...."),
        corridor("BBBB...."), // y5: top floor ends at x=3
        corridor("........"),
        corridor("........"),
        corridor("........", '.'),
    });
    auto r = run(w, {0, 6, 1}, {{7, 1, 1}}, {.allowDig = false});
    check(r.state != SearchState::Found, "drop of 5 is refused");
}

void digThroughWall() {
    MapWorld w({corridor("BBBBBBB"), corridor("...#..."), corridor("...#..."), corridor("BBBBBBB")});
    auto     dig = run(w, {0, 1, 1}, {{6, 1, 1}});
    check(dig.state == SearchState::Found, "wall: found with digging");
    check(breaks(dig.path) == 2, "wall: breaks the two wall blocks");
    auto noDig = run(w, {0, 1, 1}, {{6, 1, 1}}, {.allowDig = false});
    check(noDig.state != SearchState::Found, "wall: no path without digging");
}

void bedrockWall() {
    MapWorld w({corridor("BBBBBBB"), corridor("...B..."), corridor("...B..."), corridor("BBBBBBB")});
    auto     r = run(w, {0, 1, 1}, {{6, 1, 1}});
    check(r.state != SearchState::Found, "bedrock wall cannot be dug");
}

void pillarUp() {
    MapWorld w({corridor("BBBBB"), corridor("....."), corridor("....."), corridor("....."), corridor("....."), corridor(".....", '.')});
    auto     with = run(w, {2, 1, 1}, {{2, 4, 1}}, {.scaffoldBlocks = 5});
    check(with.state == SearchState::Found, "pillar: found with blocks");
    check(count(with.path, Move::Pillar) == 3, "pillar: three pillar steps");
    auto without = run(w, {2, 1, 1}, {{2, 4, 1}}, {.scaffoldBlocks = 2});
    check(without.state != SearchState::Found, "pillar: not enough blocks");
}

// A range of 1 around a cell holds the cell under it: a climb back to a height must not end there.
void climbToHeight() {
    MapWorld w({corridor("BBBBB"), corridor("....."), corridor("....."), corridor("....."), corridor("....."), corridor(".....", '.')});
    auto     loose = run(w, {2, 1, 1}, {{2, 3, 1}, 1.0f}, {.scaffoldBlocks = 5});
    check(loose.state == SearchState::Found && loose.path.back().to.y == 2, "climb: a range of one stops a block short");
    auto held = run(w, {2, 1, 1}, {{2, 3, 1}, 1.5f, false, 3}, {.scaffoldBlocks = 5});
    check(held.state == SearchState::Found && held.path.back().to.y == 3, "climb: the lowest height is kept");
}

// Out of a capped hole by a tunnel: no way over the top, though that breaks less.
void tunnelOut() {
    MapWorld w({corridor("BBBBBBB"), corridor(".######"), corridor(".######"), corridor("#######"), corridor("......."), corridor(".......")});
    auto     top = run(w, {0, 1, 1}, {{6, 2, 1}, 1.5f}, {.scaffoldBlocks = 5});
    check(top.state == SearchState::Found, "tunnel: the way out is found with no limit");
    auto held = run(w, {0, 1, 1}, {{6, 1, 1}, 1.0f, false, -100000, 1}, {.scaffoldBlocks = 5});
    check(held.state == SearchState::Found && breaks(held.path) >= 10, "tunnel: two blocks broken for each step of it");
    bool under = true;
    for (auto const& s : held.path) under = under && s.to.y <= 1;
    check(under, "tunnel: never over the height given");
    auto over = run(w, {0, 1, 1}, {{6, 4, 1}, 0.0f, false, -100000, 1}, {.scaffoldBlocks = 5});
    check(over.state != SearchState::Found, "tunnel: a goal over that height is not reached");
}

// A step that stands on what an earlier step of the same path broke is where the path ends.
void standsOnItsOwnBreak() {
    std::vector<Step> path{
        {{0, 1, 0}, {1, 1, 0}, Move::Walk, {{1, 2, 0}}, std::nullopt},  // into a column, its head room broken
        {{1, 1, 0}, {2, 2, 0}, Move::Ascend, {}, std::nullopt},
        {{2, 2, 0}, {1, 3, 0}, Move::Ascend, {}, std::nullopt},         // back over it: onto the block that is gone
        {{1, 3, 0}, {0, 3, 0}, Move::Walk, {}, std::nullopt},
    };
    check(soundSteps(path) == 2, "own break: the path holds up to the step onto the broken block");
    path[2] = {{2, 2, 0}, {2, 3, 0}, Move::Pillar, {}, Pos{2, 2, 0}};
    path[3] = {{2, 3, 0}, {1, 3, 0}, Move::Bridge, {}, Pos{1, 2, 0}};
    check(soundSteps(path) == 4, "own break: a block put back is a floor again");
    path[3] = {{2, 3, 0}, {1, 3, 0}, Move::Walk, {}, std::nullopt};
    check(soundSteps(path) == 3, "own break: and without it the walk does not hold");
}

void bridgeGap() {
    MapWorld w({
        corridor("BBBBBBBBBB"), // y0 deep floor (far below)
        corridor("BBB......."),
        corridor("BBB......."),
        corridor("BBB......."),
        corridor("BBB......."),
        corridor("BBB...BBBB"), // y5: gap x=3..5, 5 deep: no descend
        corridor(".........."),
        corridor(".........."),
        corridor("..........", '.'),
    });
    auto with = run(w, {0, 6, 1}, {{9, 6, 1}}, {.allowDig = false, .scaffoldBlocks = 5});
    check(with.state == SearchState::Found, "bridge: found with blocks");
    check(count(with.path, Move::Bridge) == 3, "bridge: three bridge steps");
    auto none = run(w, {0, 6, 1}, {{9, 6, 1}}, {.allowDig = false, .scaffoldBlocks = 0});
    check(none.state != SearchState::Found, "bridge: no path without blocks");
}

// No bridge over lava, however far down: two bots fell from bridges a hunt's paths built over the
// Nether's lava sea when a step went wrong, and burned.
void bridgeOverLava() {
    MapWorld w({
        corridor("BBBBBBBBBB"),
        corridor("BBBLLLBBBB"), // y1: lava at the gap's bottom, 4 under the bridge
        corridor("BBB......."),
        corridor("BBB......."),
        corridor("BBB......."),
        corridor("BBB...BBBB"), // y5
        corridor(".........."),
        corridor(".........."),
        corridor("..........", '.'),
    });
    auto r = run(w, {0, 6, 1}, {{9, 6, 1}}, {.allowDig = false, .scaffoldBlocks = 5});
    check(r.state != SearchState::Found && count(r.path, Move::Bridge) == 0, "bridge: none over lava");
    MapWorld dry({
        corridor("BBBBBBBBBB"),
        corridor("BBBMMMBBBB"), // y1: magma, not lava
        corridor("BBB......."),
        corridor("BBB......."),
        corridor("BBB......."),
        corridor("BBB...BBBB"),
        corridor(".........."),
        corridor(".........."),
        corridor("..........", '.'),
    });
    r = run(dry, {0, 6, 1}, {{9, 6, 1}}, {.allowDig = false, .scaffoldBlocks = 5});
    check(r.state == SearchState::Found && count(r.path, Move::Bridge) > 0, "bridge: over a magma floor, which is no lava");
    MapWorld marked({
        corridor("BBBBBBBBBB"),
        corridor("BBBLLLBBBB"),
        corridor("BBB......."),
        corridor("BBBCCC...."), // y3: a creeper's air over the lava
        corridor("BBB......."),
        corridor("BBB...BBBB"),
        corridor(".........."),
        corridor(".........."),
        corridor("..........", '.'),
    });
    r = run(marked, {0, 6, 1}, {{9, 6, 1}}, {.allowDig = false, .scaffoldBlocks = 5});
    check(r.state != SearchState::Found && count(r.path, Move::Bridge) == 0, "bridge: none over lava with a creeper's air between");
}

void lavaDetour() {
    // Open floor, lava pool in the middle of the straight line.
    std::vector<std::string> floor   = {"BBBBBBB", "BBBBBBB", "BBBBBBB", "BBBBBBB", "BBBBBBB"};
    std::vector<std::string> feet    = {".......", ".......", "...L...", ".......", "......."};
    std::vector<std::string> head    = {".......", ".......", ".......", ".......", "......."};
    MapWorld                 w({floor, feet, head, head});
    auto                     r = run(w, {0, 1, 2}, {{6, 1, 2}});
    check(r.state == SearchState::Found, "lava: found");
    check(!touches(r.path, {3, 1, 2}), "lava: never enters the lava cell");
}

void noDigNextToLava() {
    // The only way is through a wall block that touches lava: digging it is unsafe.
    MapWorld w({corridor("BBBBBBB"), corridor("...#..."), corridor("...#..."), {"BBBBBBB", "BBBLBBB", "BBBBBBB"}});
    auto     r = run(w, {0, 1, 1}, {{6, 1, 1}});
    check(r.state != SearchState::Found, "no digging into a block next to lava");
}

void keepsToTheRock() {
    std::vector<std::string> const bedrock{"BBBBBBBB", "BBBBBBBB", "BBBBBBBB", "BBBBBBBB"}, way{"BBBBBBBB", ".######.", "........", "BBBBBBBB"};
    MapWorld                       w({bedrock, way, way, bedrock});
    auto                           r = run(w, {0, 1, 1}, {{7, 1, 1}});
    check(r.state == SearchState::Found && breaks(r.path) == 0, "open cost: without it, by the cave");
    r = run(w, {0, 1, 1}, {{7, 1, 1}}, {.heuristicWeight = 3.5f, .openCost = 100});
    check(r.state == SearchState::Found && breaks(r.path) == 12, "open cost: with it, through the rock beside");
}

void noDigUnderSand() {
    // A sand column over the wall reaching past the top of the map: every block of it has sand
    // or unknown space above, so none of it may be broken.
    MapWorld w({corridor("BBBBBBB"), corridor("...#..."), corridor("...S..."), corridor("...S..."), corridor("...S...")});
    auto     r = run(w, {0, 1, 1}, {{6, 1, 1}});
    check(r.state != SearchState::Found, "no digging under falling blocks");
}

void reachGoal() {
    MapWorld w({corridor("BBBBBBBBBB"), corridor(".........#"), corridor(".........."), corridor("BBBBBBBBBB")});
    auto     r = run(w, {0, 1, 1}, {{9, 1, 1}, 4.5f, true}, {.allowDig = false});
    check(r.state == SearchState::Found, "reach goal: found");
    check(!r.path.empty() && r.path.back().to.x <= 8, "reach goal: stops within reach, not on the block");
}

void unreachableAndBudget() {
    MapWorld box({corridor("BBBBBBB"), corridor("B.BBB.B"), corridor("B.BBB.B"), corridor("BBBBBBB")});
    auto     r = run(box, {1, 1, 1}, {{5, 1, 1}});
    check(r.state == SearchState::NoPath, "sealed: no path");

    MapWorld open({corridor(std::string(60, 'B')), corridor(std::string(60, '.')), corridor(std::string(60, '.'))});
    auto     part = run(open, {0, 1, 1}, {{59, 1, 1}}, {}, 20);
    check(part.state == SearchState::Partial, "budget: partial result");
    check(!part.path.empty() && part.path.back().to.x > 5, "budget: partial path heads toward the goal");
}

void swimAcross() {
    // A water channel at feet level (x=3..5) over a deep floor: swim across it, never dive.
    MapWorld w({corridor("BBBBBBBBB"), corridor("BBBWWWBBB"), corridor("...WWW..."), corridor("........."), corridor(".........", '.')});
    auto     r = run(w, {0, 2, 1}, {{8, 2, 1}}, {.allowDig = false});
    check(r.state == SearchState::Found, "swim: found");
    check(count(r.path, Move::Swim) == 3, "swim: three swim steps across the channel");
}

void stepIntoAPond() {
    // A pond as the world makes them: its top level with the ground, so the feet stand a block over
    // the water. Off the bank, across, and up the other bank, digging nothing and placing nothing.
    MapWorld w({corridor("BBBBBBBBB"), corridor("###WWW###"), corridor("........."), corridor("........."), corridor(".........", '.')});
    auto     r = run(w, {0, 2, 1}, {{8, 2, 1}}, {.allowDig = false});
    check(r.state == SearchState::Found, "pond: found");
    check(count(r.path, Move::Swim) == 2 && count(r.path, Move::Descend) == 1 && count(r.path, Move::Ascend) == 1,
          "pond: off the bank into the water, two swim steps, up the other bank");
    check(count(r.path, Move::Bridge) == 0 && breaks(r.path) == 0, "pond: nothing placed or dug");
    // A log over the middle of it, out of reach from either bank: reached from the water.
    MapWorld t({corridor("BBBBBBBBBBBBB"), corridor("###WWWWWWW###"), corridor("......#......"), corridor("......#......"), corridor("......#......", '.')});
    auto     l = run(t, {0, 2, 1}, {{6, 3, 1}, 3.5f, true}, {.allowDig = false});
    check(l.state == SearchState::Found && !l.path.empty() && l.path.back().to.y == 1, "pond: a log over the water is reached by swimming");
}

void dropIntoWater() {
    // A 7-block drop into water is fine; onto stone it would not be.
    MapWorld w({
        corridor("BBBBBBBB"), // y0
        corridor("BBBBWWWW"), // y1: water x=4..7, right under the edge
        corridor("BBBB...."), corridor("BBBB...."), corridor("BBBB...."), corridor("BBBB...."), corridor("BBBB...."),
        corridor("BBBB...."), // y7: top floor ends at x=3
        corridor("........"), corridor("........"), corridor("........", '.'),
    });
    auto r = run(w, {0, 8, 1}, {{6, 1, 1}}, {.allowDig = false});
    check(r.state == SearchState::Found, "drop into deep water is allowed");
}

// A 1x1 shaft in stone with water at its bottom, the ground four blocks above the water: where a
// bot that dug down into water floats. `depth` cells of water over the bedrock floor.
MapWorld shaft(int depth) {
    std::vector<std::vector<std::string>> layers{corridor("BBBBB")};
    for (int y = 1; y <= 5; ++y) layers.push_back(corridor(y <= depth ? "#W###" : "#.###", '#'));
    for (int y = 6; y <= 8; ++y) layers.push_back(corridor(".....", '.'));
    return MapWorld(std::move(layers));
}

bool pillarsFromWater(MapWorld const& w, std::vector<Step> const& path) {
    for (auto const& s : path)
        if (s.move == Move::Pillar && w.cell(s.from).kind == CellKind::Water) return true;
    return false;
}

void outOfAFloodedShaft() {
    // Floating: a jump does not lift a body in water and no block goes under it (seen: "did not
    // land" every time, the bot sinking meanwhile). The way out is the wall: two blocks dug over
    // the water's edge and a climb onto it.
    auto w = shaft(2);
    auto r = run(w, {1, 2, 1}, {{4, 6, 1}}, {.scaffoldBlocks = 10});
    check(r.state == SearchState::Found, "flooded shaft: a way out is found");
    check(!pillarsFromWater(w, r.path), "flooded shaft: no pillar out of the water");
    check(!r.path.empty() && r.path[0].move == Move::Ascend && r.path[0].breaks.size() == 2,
          "flooded shaft: out by the wall, two blocks dug over the water's edge");
    check(!r.path.empty() && r.path[0].to == Pos{2, 3, 1}, "flooded shaft: onto the edge toward the goal");
    check(count(r.path, Move::Pillar) > 0, "flooded shaft: pillars once it stands on stone");

    // Wading in water one deep, a floor under the feet: no pillar there either.
    auto shallow = shaft(1);
    auto s       = run(shallow, {1, 1, 1}, {{4, 6, 1}}, {.scaffoldBlocks = 10});
    check(s.state == SearchState::Found, "shallow water in a shaft: a way out is found");
    check(!pillarsFromWater(shallow, s.path), "shallow water in a shaft: no pillar from the water cell");

    // Without digging there is no way out of the shaft, and none is made up.
    auto stuck = run(w, {1, 2, 1}, {{4, 6, 1}}, {.allowDig = false, .scaffoldBlocks = 10});
    check(stuck.state == SearchState::NoPath, "flooded shaft, no digging: no path");

    // A dry shaft is pillared out of as before.
    auto dry = shaft(0);
    auto d   = run(dry, {1, 1, 1}, {{4, 6, 1}}, {.scaffoldBlocks = 10});
    check(d.state == SearchState::Found && count(d.path, Move::Pillar) == 4 && count(d.path, Move::Ascend) == 1 && breaks(d.path) == 0,
          "dry shaft: four pillar steps and a step up onto the ground, nothing dug");
}

void unknownIsImpassable() {
    MapWorld w({corridor("BBBB"), corridor("...."), corridor("....")});
    auto     r = run(w, {0, 1, 1}, {{8, 1, 1}});
    check(r.state != SearchState::Found, "unknown cells are not entered");
}

} // namespace

void pathfinderTests() {
    walk();
    stepUpAndDrop();
    dropTooHigh();
    digThroughWall();
    bedrockWall();
    pillarUp();
    climbToHeight();
    tunnelOut();
    standsOnItsOwnBreak();
    bridgeGap();
    bridgeOverLava();
    lavaDetour();
    noDigNextToLava();
    noDigUnderSand();
    keepsToTheRock();
    reachGoal();
    unreachableAndBudget();
    unknownIsImpassable();
    swimAcross();
    dropIntoWater();
    stepIntoAPond();
    outOfAFloodedShaft();
}
