#pragma once

// Where a bot under the Nether's lava sea comes up (docs/DESIGN.md 8.3, task F). A tunnel at y 15 is the safe
// way across, but the sea's bed is over most of it, and the search for a way to a place over the sea gives
// up under that (20000 nodes and "no path" at y 21 to 25). Within 40 blocks of seven such places there
// were 66 to 571 columns of rock from the tunnel to over the sea: one is picked first. Pure.

#include "core/Pathfinder.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <utility>
#include <vector>

namespace karakuri {

inline constexpr int kOverLavaSea = 34; // the Nether's lava sea lies to y 31

// The height a bot comes up to at a fortress: y 60, its halls lying at about 48 to 75, but under a spawner
// that is lower. A bot that came up at 60 five blocks from a spawner at 56 was among 13 monsters, two of them
// wither skeletons, and dead 10 s after it left the hole; under spawners at 70 the bots came out on open
// ground below them and shot the blazes from there.
inline constexpr int kFortressHeight = 60;
inline int fortressComeUpHeight(std::optional<int> spawnerY) { return spawnerY ? std::min(kFortressHeight, *spawnerY - 10) : kFortressHeight; }

struct UpColumn {
    int  x, z;
    int  open{0}; // how many cells along its sides are open: where a cave looks into it
    bool operator==(UpColumn const&) const = default;
};

// Whether a bot can dig and pillar straight up column (x, z) with its feet from `from` to `top`: each cell its
// body passes is open or breaks with no lava or water beside it.
inline bool columnGoesUp(path::WorldView const& w, int x, int z, int from, int top) {
    for (int y = from; y <= top + 1; ++y) {
        path::Pos p{x, y, z};
        auto      c = w.cell(p);
        if (!path::canOccupy(c) && (!path::canBreak(c) || !path::safeToBreak(w, p))) return false;
    }
    return true;
}

// How many of the cells along the four sides of a climb from `from` to `to` are open.
inline int openSides(path::WorldView const& w, int x, int z, int from, int to) {
    int n = 0;
    for (int y = from; y <= to + 1; ++y)
        for (auto [dx, dz] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}})
            if (path::canOccupy(w.cell({x + dx, y, z + dz}))) ++n;
    return n;
}

// The columns around `center` worth climbing in, a few a tick: near, and with rock at its sides (the
// climb walls the open ones, two seconds a block; from a cave skeletons shot a bot in its climb from 20 to 8).
class ColumnSearch {
public:
    ColumnSearch(path::Pos center, int top, int radius) : mCenter(center), mTop(top), mRadius(radius) {}

    // Looks at up to `budget` columns; true once it has looked at all that could be better than the best found,
    // and far enough past it for others to go to when the way to that one fails.
    bool step(path::WorldView const& w, int budget) {
        while (mR <= mRadius && (mBest < 0 || (float)mR <= mBest + 16)) {
            int side = mR == 0 ? 1 : 8 * mR;
            for (; mI < side; ++mI) {
                if (budget-- <= 0) return false;
                auto [dx, dz] = onRing(mR, mI);
                UpColumn c{mCenter.x + dx, mCenter.z + dz};
                if (columnGoesUp(w, c.x, c.z, mCenter.y, mTop)) {
                    c.open = openSides(w, c.x, c.z, mCenter.y + 3, mTop); // (not the tunnel at its foot)
                    mFound.push_back(c);
                    if (mBest < 0 || cost(c) < mBest) mBest = cost(c);
                }
            }
            mI = 0;
            ++mR;
        }
        return true;
    }

    // The best first, each at least `apart` blocks from those before it.
    [[nodiscard]] std::vector<UpColumn> best(int limit, int apart) const {
        auto all = mFound;
        std::stable_sort(all.begin(), all.end(), [&](auto const& a, auto const& b) { return cost(a) < cost(b); });
        std::vector<UpColumn> out;
        for (auto const& c : all) {
            if ((int)out.size() >= limit) break;
            if (std::all_of(out.begin(), out.end(), [&](auto const& o) { return std::max(std::abs(o.x - c.x), std::abs(o.z - c.z)) >= apart; })) out.push_back(c);
        }
        return out;
    }

private:
    [[nodiscard]] float cost(UpColumn const& c) const {
        return std::hypot((float)(c.x - mCenter.x), (float)(c.z - mCenter.z)) + (float)c.open;
    }
    // Cell `i` of the square ring `r` out.
    static std::pair<int, int> onRing(int r, int i) {
        if (r == 0) return {0, 0};
        int side = i / (2 * r), k = i % (2 * r);
        switch (side) {
        case 0: return {-r + k, -r};
        case 1: return {r, -r + k};
        case 2: return {r - k, r};
        default: return {-r, r - k};
        }
    }

    path::Pos             mCenter;
    int                   mTop, mRadius;
    int                   mR{0}, mI{0};
    float                 mBest{-1};
    std::vector<UpColumn> mFound;
};

} // namespace karakuri
