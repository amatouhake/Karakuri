// Which tool a way through rock is dug with (no game types).
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace karakuri {

struct DigTool {
    int   slot;
    float speed;  // how fast it digs the block: 1 for the bare hand
    bool  right;  // the block drops for it (or drops for anything)
    int   uses;   // a new one's
    int   left;   // ...and this one's
};

// Ticks to break a block of `hardness`.
inline int digTicks(float hardness, float speed, bool right) {
    if (hardness <= 0 || speed <= 0) return 1;
    return std::max(1, (int)std::ceil(hardness * (right ? 30.0f : 100.0f) / speed - 1e-4f));
}

// The slot of the tool to dig with: of those no more than a tick slower than the fastest, the one that lasts least,
// and of two alike the one nearer its end. -1 with none. Netherrack takes a diamond pickaxe 2 ticks and a stone one 3:
// a search for a fortress went through four diamond ones, 6244 blocks, in 48 minutes.
inline int thriftyTool(std::vector<DigTool> const& tools, float hardness) {
    int fastest = 1 << 20;
    for (auto const& t : tools)
        if (t.speed > 1) fastest = std::min(fastest, digTicks(hardness, t.speed, t.right));
    DigTool const* best = nullptr;
    for (auto const& t : tools) {
        if (t.speed <= 1 || digTicks(hardness, t.speed, t.right) > fastest + 1) continue;
        if (!best || t.uses < best->uses || (t.uses == best->uses && t.left < best->left)) best = &t;
    }
    return best ? best->slot : -1;
}

// How many stone pickaxes to make at a time: from `sticks` and `stone`, leaving the stone a bot bridges with.
inline int stonePickaxes(int sticks, int stone) {
    int n = std::min(sticks / 2, (stone - 32) / 3);
    return n < 0 ? 0 : n > 4 ? 4 : n;
}

} // namespace karakuri
