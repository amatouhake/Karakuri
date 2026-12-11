// Tests for core/Niche.h: which block of the wall a closed-in bot breaks to put a station in.

#include "core/BlockMatch.h"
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

// A gather of the solid blocks of a box under and around `start`, as the job runs it: the next
// block by nextToGather, with what the job leaves out (over a drop, beside a liquid) and what it
// takes last (closed in, or no way back from it). The bot goes to where each drop lies when it can
// stand there, and falls with its floor when that is what it took.
struct Dug {
    Pos  bot;
    int  taken{0};
    int  fell{0};        // the longest fall
    bool overDrop{false}; // a block was taken that had a drop under it
};
Dug gatherSim(Ground& w, Pos start, int count, int half = 8, int depth = 8) {
    Dug d{start};
    for (int n = 0; n < count; ++n) {
        std::vector<BlockOffset> from;
        std::vector<Pos>         at;
        std::vector<char>        sealed;
        OpenCells                open(w, d.bot);
        for (int x = -half; x <= half; ++x)
            for (int z = -half; z <= half; ++z)
                for (int y = start.y - depth; y < start.y; ++y) {
                    Pos p{start.x + x, y, start.z + z};
                    if (w.cell(p).kind != CellKind::Solid || overDrop(w, p) || letsLiquidIn(w, p)) continue;
                    from.push_back({x, y - start.y, z});
                    at.push_back(p);
                    sealed.push_back(open.sealed(p));
                }
        std::function<bool(int)> strands = [&](int i) { return at[i].y < start.y && !keepsWayOut(w, at[i], start.y); };
        int i = nextToGather(from, {d.bot.x - start.x, d.bot.y - start.y, d.bot.z - start.z}, 1e30f, &sealed, kGatherShell, &strands);
        if (i < 0) break;
        Pos p = at[i];
        d.overDrop = d.overDrop || overDrop(w, p);
        w.set(p, {CellKind::Air});
        ++d.taken;
        Pos lies = p;
        while (lies.y > start.y - 40 && path::canOccupy(w.cell(lies.down()))) lies = lies.down();
        if (path::canOccupy(w.cell(lies.up()))) d.bot = lies;
        int fall = 0;
        while (d.bot.y > start.y - 40 && path::canOccupy(w.cell(d.bot.down()))) d.bot = d.bot.down(), ++fall;
        d.fell = std::max(d.fell, fall);
    }
    return d;
}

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

    // A chest: the cell beside the feet and the one over it, with the hole still closed.
    auto shut = [](std::vector<Pos> const&) { return true; };
    check(chestNiche(mixed, feet, shut) == Pos{0, 60, -1}, "chest: the side quickest to break");
    check(chestNiche(mixed, feet, [](std::vector<Pos> const& taken) { return taken[0].x == 1; }) == Pos{1, 60, 0}, "chest: not a side that opens the hole");
    Ground lid = mixed;
    lid.set({0, 61, -1}, {CellKind::Solid, -1, false});
    check(chestNiche(lid, feet, shut)->z != -1, "chest: not under a block that cannot be broken");
    lid.set({0, 61, -1}, {CellKind::Air});
    check(chestNiche(lid, feet, shut) == Pos{0, 60, -1}, "chest: the cell over it open already");
    lid.set({0, 62, -1}, {CellKind::Solid, 15, true});
    check(chestNiche(lid, feet, shut)->z != -1, "chest: not under gravel");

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
    check(!letsLiquidIn(rock, b, false), "flood: water over it, only lava asked about");
    rock.set({4, 50, 5}, {CellKind::Danger});
    rock.set(b.up(), {CellKind::Solid, 30, false});
    check(letsLiquidIn(rock, b, false), "flood: lava beside it under the ground, only lava asked about");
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
    // A block with a room under it is over a drop; one with a floor three cells down is not.
    Ground roofed;
    for (int y = 50; y <= 55; ++y) roofed.set({0, y, 0}, {CellKind::Air});
    check(overDrop(roofed, {0, 56, 0}) && !overDrop(roofed, {1, 56, 0}), "drop: a room six high under the block");
    roofed.set({0, 50, 0}, {CellKind::Solid, 15, false});
    roofed.set({0, 51, 0}, {CellKind::Solid, 15, false});
    roofed.set({0, 52, 0}, {CellKind::Solid, 15, false});
    check(!overDrop(roofed, {0, 56, 0}), "drop: three cells down to a floor is a step, not a drop");
    roofed.set({0, 53, 0}, {CellKind::Water});
    check(overDrop(roofed, {0, 56, 0}), "drop: water down there");

    // Taking a block and standing where it was: from the ground's top layer the way back is a step;
    // from under a cover there is no room; a second block down a shaft leaves none.
    Ground turf;
    for (int x = -30; x <= 30; ++x)
        for (int z = -30; z <= 30; ++z)
            for (int y = 61; y <= 70; ++y) turf.set({x, y, z}, {CellKind::Air});
    check(keepsWayOut(turf, {0, 60, 0}, 61) && keepsWayOut(turf, {3, 60, 0}, 61), "keeps: the top layer of the ground");
    check(!keepsWayOut(turf, {0, 59, 0}, 61), "keeps: not a block from under the top layer, no room over it");
    turf.set({0, 60, 0}, {CellKind::Air});
    check(!keepsWayOut(turf, {0, 59, 0}, 61), "keeps: not the second block straight down");
    turf.set({1, 60, 0}, {CellKind::Air});
    check(keepsWayOut(turf, {0, 59, 0}, 61), "keeps: the second block down once there is a step beside it");

    // Whole gathers, block by block. Stone under the feet: the bot ends where it can walk back up,
    // never deep. (The order alone gave a bowl two deep for 16 blocks and the bot at its bottom
    // with no way out, three times in five.)
    for (int count : {12, 16, 130}) {
        Ground quarry;
        for (int x = -30; x <= 30; ++x)
            for (int z = -30; z <= 30; ++z)
                for (int y = 61; y <= 70; ++y) quarry.set({x, y, z}, {CellKind::Air});
        auto d = gatherSim(quarry, {0, 61, 0}, count);
        check(d.taken == count, "dig: all the blocks asked for");
        check(wayOut(quarry, d.bot, 61) == WayOut::Walk, "dig: the bot can walk back to the height it started at");
        check(61 - d.bot.y <= (count > 100 ? 6 : 3) && d.fell <= 1, "dig: not deep, and never a fall of more than a block");
    }
    // The same over a room six high under a roof of three: nothing is taken from over the room, and
    // the bot never comes down into it.
    Ground cave;
    for (int x = -30; x <= 30; ++x)
        for (int z = -30; z <= 30; ++z)
            for (int y = 61; y <= 70; ++y) cave.set({x, y, z}, {CellKind::Air});
    for (int x = -2; x <= 2; ++x)
        for (int z = -2; z <= 2; ++z)
            for (int y = 52; y <= 57; ++y) cave.set({x, y, z}, {CellKind::Air});
    auto over = gatherSim(cave, {0, 61, 0}, 40);
    check(over.taken == 40 && !over.overDrop && over.fell <= 1 && over.bot.y >= 58, "dig: over a cave, the roof's last layer is left and the bot stays out of the room");
    check(wayOut(cave, over.bot, 61) == WayOut::Walk, "dig: over a cave, the way back on foot");
    bool roofWhole = true;
    for (int x = -2; x <= 2; ++x)
        for (int z = -2; z <= 2; ++z) roofWhole = roofWhole && cave.cell({x, 58, z}).kind == CellKind::Solid;
    check(roofWhole, "dig: the layer over the room is whole");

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
