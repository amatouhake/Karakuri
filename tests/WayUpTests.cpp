// Tests for core/WayUp.h: the column a bot under the lava sea comes up in.

#include "core/WayUp.h"

#include <map>
#include <tuple>

void check(bool ok, char const* what);

namespace {

using namespace karakuri;
using path::Cell;
using path::CellKind;
using path::Pos;

// Rock everywhere but the cells set, and the lava sea over columns x < sea (y 22 to 31, air from 32 to 60).
struct Sea final : path::WorldView {
    std::map<std::tuple<int, int, int>, Cell> cells;
    int                                       sea{-100};
    void set(int x, int y, int z, CellKind k) { cells[{x, y, z}] = Cell{k, 10, false}; }
    Cell cell(Pos p) const override {
        if (auto it = cells.find({p.x, p.y, p.z}); it != cells.end()) return it->second;
        if (p.x < sea && p.y >= 22 && p.y <= 31) return Cell{CellKind::Danger, -1, false};
        if (p.x < sea && p.y >= 32 && p.y <= 60) return Cell{CellKind::Air, 0, false};
        return Cell{CellKind::Solid, 10, false};
    }
};

std::vector<UpColumn> found(Sea const& w, Pos at, int top = 48, int radius = 20) {
    ColumnSearch s({at.x, at.y, at.z}, top, radius);
    int          steps = 0;
    while (!s.step(w, 50) && ++steps < 1000) {}
    return s.best(4, 6);
}

} // namespace

void wayUpTests() {
    check(fortressComeUpHeight(std::nullopt) == 60, "way up: to y 60 at a fortress's bricks");
    check(fortressComeUpHeight(70) == 60, "way up: ...and under a spawner at 70");
    check(fortressComeUpHeight(56) == 46, "way up: under a lower one, 10 below it");
    {
        Sea w;
        check(columnGoesUp(w, 0, 0, 15, 48), "way up: rock all the way");
        auto f = found(w, {0, 15, 0});
        check(!f.empty() && f[0] == UpColumn{0, 0, 0}, "way up: in rock the bot's own column");
        check(f.size() == 4, "way up: others after it");
        for (size_t i = 1; i < f.size(); ++i) check(std::max(std::abs(f[i].x), std::abs(f[i].z)) >= 6, "way up: ...well apart");
    }
    {
        Sea w;
        w.sea = 5; // the sea over the bot, its shore at x 5
        check(!columnGoesUp(w, 0, 0, 15, 48), "way up: not into the sea");
        check(!columnGoesUp(w, 5, 0, 15, 48), "way up: not beside the sea");
        check(columnGoesUp(w, 6, 0, 15, 48), "way up: a block in from the shore");
        auto f = found(w, {0, 15, 0});
        check(!f.empty() && f[0] == UpColumn{6, 0, 0}, "way up: the nearest in from the shore");
    }
    {
        Sea w;
        for (int y = 30; y <= 50; ++y) w.set(0, y, 0, CellKind::Air); // a shaft open over the sea's height
        check(columnGoesUp(w, 0, 0, 15, 48), "way up: up an open shaft too");
        auto f = found(w, {0, 15, 0});
        check(!f.empty() && f[0].open == 0 && std::abs(f[0].x) + std::abs(f[0].z) <= 2, "way up: rather one with rock at its sides, beside it");
    }
    {
        Sea w;
        for (int y = 36; y <= 42; ++y)
            for (int x = 1; x <= 4; ++x)
                for (int z = -4; z <= 4; ++z) w.set(x, y, z, CellKind::Air); // a cave beside the bot's column
        auto f = found(w, {0, 15, 0});
        check(!f.empty() && f[0].open == 0 && f[0].x == -1, "way up: a block away from a cave");
    }
    {
        Sea w;
        w.sea = 100;
        check(found(w, {0, 15, 0}).empty(), "way up: none under the open sea");
    }
    {
        Sea w;
        w.set(0, 20, 0, CellKind::Unknown);
        check(!columnGoesUp(w, 0, 0, 15, 48), "way up: not through what is not loaded");
    }
}
