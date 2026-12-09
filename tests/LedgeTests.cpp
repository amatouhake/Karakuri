// Tests for core/Ledge.h: whether the way a bot moves leads onto lava.

#include "core/Ledge.h"

#include <map>
#include <tuple>

void check(bool ok, char const* what);

namespace {

using namespace karakuri;
using path::Cell;
using path::CellKind;
using path::Pos;

// Air everywhere but the cells set.
struct Cells final : path::WorldView {
    std::map<std::tuple<int, int, int>, Cell> cells;
    Cell                                      rest{CellKind::Air, 0, false};
    void set(int x, int y, int z, CellKind k) { cells[{x, y, z}] = Cell{k, 10, false}; }
    Cell cell(Pos p) const override {
        auto it = cells.find({p.x, p.y, p.z});
        return it == cells.end() ? rest : it->second;
    }
};

// A stone floor at y -1 over x, z in [-4, 4].
Cells floorWorld() {
    Cells w;
    for (int x = -4; x <= 4; ++x)
        for (int z = -4; z <= 4; ++z) w.set(x, -1, z, CellKind::Solid);
    return w;
}

} // namespace

void ledgeTests() {
    {
        auto w = floorWorld();
        check(!dangerAhead(w, 0.5f, 0, 0.5f, 1, 0), "ledge: flat floor is safe");
        check(!dangerAhead(w, 0.5f, 0, 0.5f, 0, 0), "ledge: standing still is safe");
    }
    {
        auto w = floorWorld();
        w.set(2, -1, 0, CellKind::Danger); // a lava pool two blocks ahead
        check(dangerAhead(w, 0.5f, 0, 0.5f, 1, 0), "ledge: lava in the floor ahead");
        check(!dangerAhead(w, 0.5f, 0, 0.5f, -1, 0), "ledge: lava behind is not ahead");
        check(!dangerAhead(w, 0.5f, 0, 0.5f, 0, 1), "ledge: lava beside the way is not ahead");
        check(!dangerAhead(w, 0.5f, 0, 0.5f, 1, 0, 1.0f), "ledge: lava past the reach");
    }
    {
        auto w = floorWorld();
        w.set(1, 0, 1, CellKind::Danger); // at body height, diagonally
        check(dangerAhead(w, 0.5f, 0, 0.5f, 1, 1), "ledge: lava at the feet diagonally ahead");
    }
    {
        // A cliff: no floor from x 1 on, lava 6 down; then stone there instead, then water.
        auto w = floorWorld();
        for (int x = 1; x <= 4; ++x)
            for (int z = -4; z <= 4; ++z) w.set(x, -1, z, CellKind::Air);
        for (int x = 1; x <= 4; ++x) w.set(x, -7, 0, CellKind::Danger);
        check(dangerAhead(w, 0.5f, 0, 0.5f, 1, 0), "ledge: a drop onto lava");
        for (int x = 1; x <= 4; ++x) w.set(x, -7, 0, CellKind::Solid);
        check(!dangerAhead(w, 0.5f, 0, 0.5f, 1, 0), "ledge: a drop onto stone is not this check's");
        for (int x = 1; x <= 4; ++x) w.set(x, -7, 0, CellKind::Water);
        check(!dangerAhead(w, 0.5f, 0, 0.5f, 1, 0), "ledge: a drop into water");
        for (int x = 1; x <= 4; ++x) w.set(x, -7, 0, CellKind::Air), w.set(x, -10, 0, CellKind::Danger);
        check(!dangerAhead(w, 0.5f, 0, 0.5f, 1, 0, 2.0f, 8), "ledge: lava deeper than the depth looked");
        check(dangerAhead(w, 0.5f, 0, 0.5f, 1, 0, 2.0f, 10), "ledge: ...found when looked deep enough");
    }
    {
        // A step up onto stone, and lava above that step at the body.
        auto w = floorWorld();
        w.set(1, 0, 0, CellKind::Solid);
        check(!dangerAhead(w, 0.5f, 0, 0.5f, 1, 0, 1.0f), "ledge: a step up");
        w.set(1, 1, 0, CellKind::Danger);
        check(dangerAhead(w, 0.5f, 0, 0.5f, 1, 0, 1.0f), "ledge: lava on the step up");
    }
    {
        // Cells not loaded are not called danger.
        auto w = floorWorld();
        w.set(1, -1, 0, CellKind::Unknown);
        check(!dangerAhead(w, 0.5f, 0, 0.5f, 1, 0, 1.0f), "ledge: unloaded is not danger");
    }
}
