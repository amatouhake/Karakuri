#pragma once

// A Nether portal frame (docs/DESIGN.md 8.3, task E): which cells get obsidian, which get any
// block, and the order they go in so that every block has one to be placed against. Pure.
//
// The frame stands in one plane, four wide and five high. Its four corners need not be obsidian
// (the game lights a frame without them), but a side column would otherwise have nothing under
// its first block, so they get a common block: 10 obsidian and 4 others.

#include <algorithm>
#include <cstdlib>
#include <optional>
#include <vector>

namespace karakuri {

struct FrameCell {
    int  dx, dy;   // across the plane from the frame's lower left corner, and up
    bool obsidian; // false: a corner, any solid block
};

// In placing order: the bottom row from the ground, the two sides up, the top corners, the top.
inline std::vector<FrameCell> portalFrame() {
    return {
        {0, 0, false}, {1, 0, true}, {2, 0, true}, {3, 0, false},
        {0, 1, true},  {0, 2, true}, {0, 3, true},
        {3, 1, true},  {3, 2, true}, {3, 3, true},
        {0, 4, false}, {3, 4, false},
        {1, 4, true},  {2, 4, true},
    };
}

// The cells inside the frame, which must be empty for it to light: two wide, three high.
inline std::vector<FrameCell> portalInside() {
    std::vector<FrameCell> in;
    for (int dy = 1; dy <= 3; ++dy)
        for (int dx = 1; dx <= 2; ++dx) in.push_back({dx, dy, false});
    return in;
}

struct PortalSite {
    int x, y, z;   // the frame's lower left corner; the frame runs toward +x
    int front{1};  // the side (+1 or -1 in z) the bot steps in from: cleared, with ground under it
    bool operator==(PortalSite const&) const = default;
};

// Where a frame goes near a bot standing at (fx, fy, fz): the nearest place whose frame, the row
// under it and the cells in front of, behind and beside it hold no liquid; at the bot's height
// first (with its bottom row sunk into the ground, the bot stepped into the hole dug for it and
// stood where the next block went); with the fewest blocks to dig out of its place; and of
// those, one with solid ground under its bottom row if there is one. A frame at a fixed place
// two blocks ahead met lava beside a lake 56 blocks down, and on the surface had air under its
// bottom row with nothing to place the ground against. The bot's own column and the ones beside
// it are kept out of it: it would stand in what is cleared and built. `liquid(x, y, z)` says
// whether a cell holds water or lava, `solid(x, y, z)` whether it is a block to stand on.
template <class Liquid, class Solid>
std::optional<PortalSite> portalSite(int fx, int fy, int fz, Liquid&& liquid, Solid&& solid, int reach = 6) {
    auto clear = [&](int ox, int oy, int oz) {
        for (int dx = -1; dx <= 4; ++dx)
            for (int dy = -1; dy <= 5; ++dy)
                for (int dz = -1; dz <= 1; ++dz)
                    if (liquid(ox + dx, oy + dy, oz + dz)) return false;
        return true;
    };
    auto grounded = [&](int ox, int oy, int oz) {
        for (int dx = 0; dx <= 3; ++dx)
            if (!solid(ox + dx, oy - 1, oz)) return false;
        return true;
    };
    int                       base = fy;
    std::optional<PortalSite> best;
    int                       bestCost = 0;
    for (int oy : {base, base + 1, base - 1, base + 2})
        for (int ox = fx - reach; ox <= fx + reach; ++ox)
            for (int oz = fz - reach; oz <= fz + reach; ++oz) {
                // Nor beside it: the bot's body reaches 0.3 past its column (seen: "nothing was
                // placed" in the cell next to the one it stood in).
                if (std::abs(oz - fz) < 2 && ox - 1 <= fx && fx <= ox + 4) continue;
                // From the bot to the frame's middle, then the height: a frame a block off the
                // ground beats one three blocks away. Ground to build on beats any distance.
                int cost = std::abs(ox + 1 - fx) + std::abs(oz - fz) + 2 * std::abs(oy - base) + (grounded(ox, oy, oz) ? 0 : 1000);
                if (best && cost >= bestCost) continue;
                // A block to dig out costs as much as a step: in a hillside the walks up to the
                // top cells put blocks in the bottom ones.
                for (int dx = 0; dx <= 3; ++dx)
                    for (int dy = 0; dy <= 4; ++dy) cost += solid(ox + dx, oy + dy, oz) ? 1 : 0;
                // And the cells in front of the inside, where the bot stands to step in (a frame
                // dug into a hill had none, and the bot found nowhere to go in from): the side with
                // fewer to dig, and ground under them.
                int front = 1, frontCost = 1 << 20;
                for (int side : {1, -1}) {
                    int c = 0;
                    for (int dx = 1; dx <= 2; ++dx) {
                        for (int dy = 0; dy <= 2; ++dy) c += solid(ox + dx, oy + dy, oz + side) ? 1 : 0;
                        c += solid(ox + dx, oy - 1, oz + side) ? 0 : 2;
                    }
                    if (c < frontCost) {
                        front     = side;
                        frontCost = c;
                    }
                }
                cost += frontCost;
                if (best && cost >= bestCost) continue;
                if (!clear(ox, oy, oz)) continue;
                best     = PortalSite{ox, oy, oz, front};
                bestCost = cost;
            }
    return best;
}

} // namespace karakuri
