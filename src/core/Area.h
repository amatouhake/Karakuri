#pragma once

// Work over a box of blocks (clear it, fill it): which cell comes next. Pure.
//
// A box is cleared from the top down, so nothing is dug out from under what is still to come, and
// filled from the bottom up, a layer at a time, so every block has one under or beside it to be
// placed against and the bot, two cells tall, is never walled in by the layer it stands in.

#include "core/BlockMatch.h"

#include <algorithm>
#include <cstdlib>
#include <vector>

namespace karakuri {

struct Box {
    int x1{0}, y1{0}, z1{0}, x2{0}, y2{0}, z2{0}; // inclusive, x1 <= x2 and so on

    [[nodiscard]] long long volume() const { return (long long)(x2 - x1 + 1) * (y2 - y1 + 1) * (z2 - z1 + 1); }
    [[nodiscard]] bool      contains(BlockOffset const& p) const {
        return p.x >= x1 && p.x <= x2 && p.y >= y1 && p.y <= y2 && p.z >= z1 && p.z <= z2;
    }
};

// The box between two corners, given in any order.
inline Box boxBetween(BlockOffset const& a, BlockOffset const& b) {
    return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z), std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)};
}

inline constexpr long long kAreaCells = 4096; // the largest box a job takes (16 x 16 x 16)

namespace area {
inline long long dist2(BlockOffset const& a, BlockOffset const& b) {
    long long dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return dx * dx + dy * dy + dz * dz;
}
// A fixed order for cells that tie: by x, then z.
inline bool before(BlockOffset const& a, BlockOffset const& b) { return a.x != b.x ? a.x < b.x : a.z < b.z; }
} // namespace area

// Which block of a box to break next: `blocks` are the ones still there, `bot` the cell of its
// feet. The highest layer first; in it the block nearest to the bot, so it works its way along
// instead of crossing the box for every block. Returns an index, or -1.
inline int nextToClear(std::vector<BlockOffset> const& blocks, BlockOffset const& bot) {
    int best = -1;
    for (int i = 0; i < (int)blocks.size(); ++i) {
        if (best < 0) {
            best = i;
            continue;
        }
        auto const& c = blocks[i];
        auto const& b = blocks[best];
        if (c.y != b.y) {
            if (c.y > b.y) best = i;
            continue;
        }
        auto dc = area::dist2(c, bot), db = area::dist2(b, bot);
        if (dc < db || (dc == db && area::before(c, b))) best = i;
    }
    return best;
}

// A cell of a box that is still to be filled.
struct FillCell {
    BlockOffset at;
    bool        supported{false}; // a solid block under or beside it to place against
};

enum class FillPick {
    Place,   // place a block in cells[index]
    MoveOff, // the lowest layer has only the cells the bot is in left: it has to step out of them
    Stuck,   // cells are left, but none has anything to place against
    Done,    // nothing left
};
struct FillChoice {
    FillPick what{FillPick::Done};
    int      index{-1};
};

// The cells a bot's body is in: the columns it reaches into (a body is 0.6 wide, so off the middle
// of its cell it is in two columns, or four) at the height of its feet and of its head. Nothing
// can be placed in those (seen: the cell beside a bot standing 0.3 from its edge stayed empty).
struct BotBody {
    int x1{0}, x2{0}, z1{0}, z2{0}; // columns, inclusive
    int y{0};                       // the cell of its feet

    BotBody() = default;
    BotBody(BlockOffset const& feet) : x1(feet.x), x2(feet.x), z1(feet.z), z2(feet.z), y(feet.y) {}
    BotBody(int x1, int x2, int z1, int z2, int y) : x1(x1), x2(x2), z1(z1), z2(z2), y(y) {}

    [[nodiscard]] bool holds(BlockOffset const& c) const { return c.x >= x1 && c.x <= x2 && c.z >= z1 && c.z <= z2 && (c.y == y || c.y == y + 1); }
};

// Which cell of a box to fill next. `anchor` is where the bot stood when the job started and
// `bot` the cells its body is in now.
//
// The lowest layer that has a cell left comes first. In it the cell farthest from the anchor: the
// work comes back toward where the bot started and ends there, not around the bot's feet. The
// anchor and not the bot, which walks: the farthest cell from a bot that has just crossed the box
// is the one it came from. Cells the bot is in are passed over until they are all the layer has
// left; a layer that has only cells with nothing to place against lets the next one up go first
// (a box in the air, built from the side that touches something).
inline FillChoice nextToFill(std::vector<FillCell> const& cells, BlockOffset const& anchor, BotBody const& bot) {
    if (cells.empty()) return {FillPick::Done, -1};
    auto inBot = [&](BlockOffset const& c) { return bot.holds(c); };
    std::vector<int> layers;
    for (auto const& c : cells) layers.push_back(c.at.y);
    std::sort(layers.begin(), layers.end());
    layers.erase(std::unique(layers.begin(), layers.end()), layers.end());
    for (int y : layers) {
        int  best    = -1;
        bool blocked = false;
        for (int i = 0; i < (int)cells.size(); ++i) {
            auto const& c = cells[i];
            if (c.at.y != y) continue;
            if (inBot(c.at)) {
                blocked = true;
                continue;
            }
            if (!c.supported) continue;
            if (best < 0) {
                best = i;
                continue;
            }
            auto dc = area::dist2(c.at, anchor), db = area::dist2(cells[best].at, anchor);
            if (dc > db || (dc == db && area::before(c.at, cells[best].at))) best = i;
        }
        if (best >= 0) return {FillPick::Place, best};
        if (blocked) return {FillPick::MoveOff, -1};
    }
    return {FillPick::Stuck, -1};
}

} // namespace karakuri
