// Tests for core/Niche.h: which block of the wall a closed-in bot breaks to put a station in.

#include "core/Niche.h"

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
}
