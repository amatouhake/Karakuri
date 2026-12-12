#pragma once

// Looking for a block that is not around (docs/DESIGN.md 8.3, task D): the height its ore is
// common at, and the legs of a walk that covers new ground there. Pure.
//
// The bot sees ores through the ground within 16 blocks (mod/World.h, findBlocks), so a walk at
// the right height looks through a band 33 blocks across and 33 high as it goes: legs of 32
// blocks in a square spiral never look at the same ground twice.

#include <cmath>
#include <optional>
#include <string_view>

namespace karakuri {

// The feet height to look for a block pattern at, or nothing for one that is looked for where the
// bot is (logs, sand, stone). Heights from the game's ore spread as it is generated since 1.18,
// kept a little over where lava lies in deep caves (y -55 and under); the search reaches 16 under
// the feet, so -53 still sees the bottom of the world's ore.
inline std::optional<int> prospectDepth(std::string_view pattern) {
    struct Row {
        std::string_view ore;
        int              y;
    };
    static constexpr Row kRows[] = {
        {"diamond_ore", -53}, {"redstone_ore", -53}, {"gold_ore", -16}, {"lapis_ore", 0},
        {"iron_ore", 16},     {"copper_ore", 48},    {"coal_ore", 48},
        // Lava lies in pools at the bottom of deep caves; obsidian is made out of it.
        {"obsidian", -53},    {"lava", -53},
    };
    for (auto const& r : kRows)
        if (pattern.find(r.ore) != std::string_view::npos) return r.y;
    return std::nullopt;
}

struct ColumnXZ {
    int  x, z;
    bool operator==(ColumnXZ const&) const = default;
};

// Where leg `n` of a square spiral of legs `leg` long around `start` ends (leg 0 is the start
// itself): east 1, south 1, west 2, north 2, east 3, south 3, ... legs' worth.
inline ColumnXZ spiralLeg(ColumnXZ start, int n, int leg) {
    static constexpr int dx[] = {1, 0, -1, 0}, dz[] = {0, 1, 0, -1};
    ColumnXZ at = start;
    for (int i = 0; i < n; ++i) {
        int len = (i / 2 + 1) * leg;
        at.x += dx[i % 4] * len;
        at.z += dz[i % 4] * len;
    }
    return at;
}

// The next stop on a straight way too long for one path: `stride` blocks on from `at` toward `end`, or `end`.
inline ColumnXZ strideToward(ColumnXZ at, ColumnXZ end, int stride) {
    float dx = (float)(end.x - at.x), dz = (float)(end.z - at.z), len = std::sqrt(dx * dx + dz * dz);
    if (len <= (float)stride) return end;
    float k = (float)stride / len;
    return {at.x + (int)std::lround(dx * k), at.z + (int)std::lround(dz * k)};
}

} // namespace karakuri
