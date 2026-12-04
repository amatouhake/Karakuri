// Tests for core/Niche.h: which block of the wall a closed-in bot breaks to put a station in.

#include "core/Niche.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>

void check(bool ok, char const* what);

namespace {

using namespace karakuri;
using path::Cell;
using path::CellKind;
using path::Pos;

// Solid dirt everywhere but the cells set otherwise.
struct Ground final : path::WorldView {
    std::map<std::tuple<int, int, int>, Cell> cells;
    Cell                                      rest{CellKind::Solid, 15, false};
    void set(Pos p, Cell c) { cells[{p.x, p.y, p.z}] = c; }
    Cell cell(Pos p) const override {
        auto it = cells.find({p.x, p.y, p.z});
        return it == cells.end() ? rest : it->second;
    }
};

} // namespace

void nicheTests() {
    Pos    feet{0, 60, 0};
    Ground hole;
    hole.set(feet, {CellKind::Air});
    hole.set(feet.up(), {CellKind::Air});
    auto n = nicheBeside(hole, feet);
    check(n && n->y == 60 && std::abs(n->x) + std::abs(n->z) == 1, "niche: a block of the wall at the feet's level");

    // Stone on three sides and dirt on one: the dirt.
    Ground mixed = hole;
    mixed.set({1, 60, 0}, {CellKind::Solid, 60, false});
    mixed.set({-1, 60, 0}, {CellKind::Solid, 60, false});
    mixed.set({0, 60, 1}, {CellKind::Solid, 60, false});
    check(nicheBeside(mixed, feet) == Pos{0, 60, -1}, "niche: the quickest block to break");

    // What rules a side out.
    Ground one = hole;
    one.set({-1, 60, 0}, {CellKind::Solid, -1, false}); // bedrock
    one.set({0, 60, 1}, {CellKind::Solid, 400, false}); // too slow by hand
    one.set({0, 60, -1}, {CellKind::Solid, 15, true});  // gravel
    check(nicheBeside(one, feet) == Pos{1, 60, 0}, "niche: not what cannot be broken, takes too long or falls");
    one.set({2, 60, 0}, {CellKind::Water});
    check(!nicheBeside(one, feet), "niche: not a block with water behind it");
    one.set({2, 60, 0}, {CellKind::Solid, 15, false});
    one.set({1, 61, 0}, {CellKind::Solid, 15, true});
    check(!nicheBeside(one, feet), "niche: not under sand or gravel");
    one.set({1, 61, 0}, {CellKind::Danger});
    check(!nicheBeside(one, feet), "niche: not under lava");
    one.set({1, 61, 0}, {CellKind::Solid, 15, false});
    one.set({1, 59, 0}, {CellKind::Air});
    check(!nicheBeside(one, feet), "niche: not over a gap (the station needs ground)");
    one.set({1, 59, 0}, {CellKind::Solid, 15, false});
    one.set({1, 60, 1}, {CellKind::Unknown});
    check(!nicheBeside(one, feet), "niche: not beside a cell that is not loaded");
    one.set({1, 60, 1}, {CellKind::Air});
    check(nicheBeside(one, feet) == Pos{1, 60, 0}, "niche: air behind the block is fine");

    // A free cell for a station. Flat ground: stone under y 60, air from there up.
    Ground flat;
    flat.rest = {CellKind::Air};
    for (int x = -3; x <= 3; ++x)
        for (int z = -3; z <= 3; ++z) flat.set({x, 59, z}, {CellKind::Solid, 15, false});
    auto s = spotBeside(flat, 0.5f, 60, 0.5f);
    check(s && s->y == 60 && std::max(std::abs(s->x), std::abs(s->z)) == 1, "spot: a cell beside the bot on its level");
    // Off the middle, the body is in the next cell too: not that one.
    auto off = spotBeside(flat, 0.2f, 60, 0.5f);
    check(off && !bodyReachesInto(0.2f, 60, 0.5f, *off) && !(*off == Pos{-1, 60, 0}), "spot: not a cell the body reaches into");
    check(bodyReachesInto(0.2f, 60, 0.5f, {-1, 60, 0}) && bodyReachesInto(0.2f, 60, 0.5f, {-1, 61, 0}) && !bodyReachesInto(0.2f, 60, 0.5f, {-1, 62, 0})
              && !bodyReachesInto(0.5f, 60, 0.5f, {-1, 60, 0}),
          "spot: the body is 0.6 wide and 1.8 high");
    // Up a tree: the bot on a leaf, air around and under the cells beside it, leaves a level up.
    Ground tree;
    tree.rest = {CellKind::Air};
    tree.set({0, 59, 0}, {CellKind::Partial, 4, false});
    tree.set({1, 60, 0}, {CellKind::Partial, 4, false});
    check(spotBeside(tree, 0.5f, 60, 0.5f) == Pos{1, 61, 0}, "spot: on the leaves beside the bot, a level up");
    // A step down beside the bot.
    Ground step;
    step.rest = {CellKind::Air};
    step.set({0, 59, 0}, {CellKind::Solid, 15, false});
    step.set({2, 58, 0}, {CellKind::Solid, 15, false});
    check(spotBeside(step, 0.5f, 60, 0.5f) == Pos{2, 59, 0}, "spot: a level down when the bot's own has none");
    // The hole of a dig-in has none: that is what the niche is for.
    check(!spotBeside(hole, 0.5f, 60, 0.5f), "spot: none in a hole one block wide");
    Ground grass = flat;
    for (int x = -3; x <= 3; ++x)
        for (int z = -3; z <= 3; ++z)
            if (x || z) grass.set({x, 60, z}, {CellKind::Passable});
    check(!spotBeside(grass, 0.5f, 60, 0.5f), "spot: not where a plant stands");

    // Breaking into water: beside or over the block, under cover.
    Ground rock;
    Pos    b{5, 50, 5};
    check(!letsLiquidIn(rock, b), "flood: stone all round");
    rock.set({6, 50, 5}, {CellKind::Water});
    check(letsLiquidIn(rock, b), "flood: water beside it under the ground");
    rock.set(b.up(), {CellKind::Air});
    check(!letsLiquidIn(rock, b), "flood: water beside it on open ground is left alone");
    rock.set(b.up(), {CellKind::Water});
    check(letsLiquidIn(rock, b), "flood: water over it");
    Ground log;
    log.set(b.down(), {CellKind::Water});
    log.set(b.up(), {CellKind::Solid, 30, false});
    check(!letsLiquidIn(log, b), "flood: water under it does not come up");

    // What is open to the bot: grass over dirt, the bot on the grass at y 61.
    Ground field;
    for (int x = -8; x <= 8; ++x)
        for (int z = -8; z <= 8; ++z)
            for (int y = 61; y <= 70; ++y) field.set({x, y, z}, {CellKind::Air});
    Pos       on{0, 61, 0};
    OpenCells sky(field, on);
    check(sky.open({3, 62, -2}) && !sky.open({0, 60, 0}), "open: the air over the ground, not the ground");
    check(!sky.sealed({1, 60, 0}), "open: the grass has a face on the air");
    check(sky.sealed({0, 59, 0}) && sky.sealed({2, 59, 1}), "open: the dirt under the grass has none");
    check(!sky.sealed({0, 53, 0}) && !sky.sealed({20, 59, 0}), "open: nothing is said of a block beyond what was looked at");
    // The block under the grass broken through it: a pocket the bot is not joined to.
    field.set({0, 59, 0}, {CellKind::Air});
    check(OpenCells(field, on).sealed({1, 59, 0}), "open: a pocket under the grass opens nothing");
    // The bot down in it: the dirt around its feet and under them is open to it, the next ring is not.
    field.set({0, 60, 0}, {CellKind::Air});
    OpenCells pit(field, {0, 59, 0});
    check(!pit.sealed({1, 59, 0}) && !pit.sealed({0, 58, 0}) && pit.sealed({2, 59, 0}), "open: in the pit, the blocks around the feet");
    field.set({1, 59, 0}, {CellKind::Water});
    check(!OpenCells(field, {0, 59, 0}).sealed({2, 59, 0}), "open: water joins cells as air does");

    // Where a shelter goes: where the bot stands, unless somebody is in a cell it has to close.
    Ground lawn;
    for (int x = -8; x <= 8; ++x)
        for (int z = -8; z <= 8; ++z)
            for (int y = 61; y <= 66; ++y) lawn.set({x, y, z}, {CellKind::Air});
    auto nobody = [](Pos) { return false; };
    check(shelterSpot(lawn, on, nobody) == on, "shelter: where the bot stands");
    Pos  other{1, 61, 0};
    auto beside = [&](Pos p) { return p == other || p == other.up(); };
    auto spot   = shelterSpot(lawn, on, beside);
    check(spot && !(*spot == on), "shelter: not with somebody in a cell of the wall");
    bool clear = spot.has_value();
    if (spot) {
        for (auto const& w : shelterCells(*spot)) clear = clear && !beside(w);
        clear = clear && !beside(*spot) && !beside(spot->up());
    }
    check(clear && spot && std::abs(spot->x) + std::abs(spot->z) <= 2 && spot->y == 61, "shelter: the nearest cell whose walls are free, the other left outside");
    auto crowd = [](Pos) { return true; };
    check(!shelterSpot(lawn, on, crowd), "shelter: nowhere in a crowd");
    lawn.set({0, 60, 1}, {CellKind::Air});
    auto west = [&](Pos p) { return p.x == 1 && p.y <= 62; };
    auto away = shelterSpot(lawn, on, west);
    check(away && away->x <= -1 + 0 && lawn.cell(away->down()).kind == CellKind::Solid, "shelter: on solid ground, away from the row they stand in");
    // Where a job leaves the bot: on the lawn it walks; two down in a pit it does not; a stair of one
    // block lets it out; on a pillar three high it drops, on one five high it does not.
    Ground yard;
    for (int x = -30; x <= 30; ++x)
        for (int z = -30; z <= 30; ++z)
            for (int y = 61; y <= 70; ++y) yard.set({x, y, z}, {CellKind::Air});
    check(wayOut(yard, on, 61) == WayOut::Walk, "way out: on the ground it started on");
    yard.set({0, 60, 0}, {CellKind::Air});
    yard.set({0, 59, 0}, {CellKind::Air});
    check(wayOut(yard, {0, 59, 0}, 61) == WayOut::None, "way out: none from a pit two deep");
    yard.set({1, 60, 0}, {CellKind::Air});
    check(wayOut(yard, {0, 59, 0}, 61) == WayOut::Walk, "way out: up a step cut into the side");
    yard.set({0, 59, 0}, {CellKind::Solid, 15, false});
    yard.set({0, 60, 0}, {CellKind::Solid, 15, false});
    yard.set({1, 60, 0}, {CellKind::Solid, 15, false});
    for (int y = 61; y <= 63; ++y) yard.set({5, y, 5}, {CellKind::Solid, 15, false});
    check(wayOut(yard, {5, 64, 5}, 61) == WayOut::Walk, "way out: down from a pillar three high");
    yard.set({5, 64, 5}, {CellKind::Solid, 15, false});
    yard.set({5, 65, 5}, {CellKind::Solid, 15, false});
    check(wayOut(yard, {5, 66, 5}, 61) == WayOut::None, "way out: not down from one five high");
    check(wayOut(yard, {0, 61, 0}, 40) == WayOut::Unsettled, "way out: a level that is not within what was looked at is not called none");
    check(wayOut(yard, {0, 63, 0}, 61) == WayOut::Unsettled, "way out: nothing said of a bot in the air");
    check(shelterCells(on).size() == 14 && shelterCells(on).back() == Pos{0, 63, 0}, "shelter: fourteen cells, the roof last");
    // The ground under a wall comes before the wall: at a ledge it is the only thing the wall can
    // be placed against, and it has the block the bot stands on beside it.
    bool footing = true;
    for (int i = 0; i < 4; ++i) {
        auto c  = shelterCells(on)[i];
        footing = footing && c.y == on.y - 1 && std::abs(c.x - on.x) + std::abs(c.z - on.z) == 1 && shelterCells(on)[i + 4] == c.up();
    }
    check(footing, "shelter: the ground under each wall first");
}
