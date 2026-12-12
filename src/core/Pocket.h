#pragma once

// Whether the bot is closed in: the open cells around it form a small pocket with walls on every
// side, so no monster can walk or drop in. Pure: the mod says what each cell is.
//
// This gates the reflexes (a bot that is closed in does not run or fight), so it has to hold for
// every shape a hole takes: the 1x1 column a dig-in leaves, one an agent widened for dirt or dug a
// niche into for a crafting table, and a shelter of placed blocks. Checking only the column around
// the bot called the wider ones open, and the reflexes then walked bots out of sealed holes
// (docs/VALIDATION.md, runs 4 and 11).

#include "core/Pathfinder.h"

#include <algorithm>
#include <unordered_set>
#include <vector>

namespace karakuri {

enum class PocketCell {
    Open, // air, grass, torches: a body fits and moves through
    Wall, // a block nothing gets through
    Leak, // anything else: water, lava, fences and doors, unloaded chunks. Never counted as closed
};

struct Pocket {
    bool                   sealed{false};
    std::vector<path::Pos> cells; // the open cells, when sealed

    [[nodiscard]] bool holds(path::Pos p) const { return std::find(cells.begin(), cells.end(), p) != cells.end(); }
    // A body standing at `feet` (two cells tall) is in the pocket. A monster pressed against the
    // outside of a wall is not: its own cell is what counts, not how close it is (run 10).
    [[nodiscard]] bool holdsBody(path::Pos feet) const { return sealed && (holds(feet) || holds(feet.up())); }
};

// Floods the open cells from the bot's feet and head cells (the six neighbors of each). Sealed when
// the flood ends at walls on every side within `maxCells` (a hole and four tunnels out of it of 16
// blocks; at 48 a bot safe in its second one took flight up through the roof): a cave, the open sky and a room with a
// door all run past that or meet a leak.
template <class CellAt>
Pocket findPocket(path::Pos feet, CellAt&& at, int maxCells = 144) {
    Pocket                                          out;
    std::unordered_set<path::Pos, path::PosHash>    seen;
    std::vector<path::Pos>                          open;
    auto                                            add = [&](path::Pos p) {
        if (seen.insert(p).second) open.push_back(p);
    };
    for (auto seed : {feet, feet.up()}) {
        auto k = at(seed);
        if (k == PocketCell::Leak) return out;
        if (k == PocketCell::Open) add(seed);
    }
    if (open.empty()) return out;
    static constexpr path::Pos kSides[] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, 1, 0}, {0, -1, 0}};
    for (size_t i = 0; i < open.size(); ++i) {
        for (auto const& d : kSides) {
            auto n = open[i] + d;
            if (seen.count(n)) continue;
            auto k = at(n);
            if (k == PocketCell::Leak) return out;
            if (k != PocketCell::Open) continue;
            if ((int)open.size() >= maxCells) return out;
            add(n);
        }
    }
    out.sealed = true;
    out.cells  = std::move(open);
    return out;
}

} // namespace karakuri
