#pragma once

// A Nether portal frame (docs/DESIGN.md 8.3, task E): which cells get obsidian, which get any
// block, and the order they go in so that every block has one to be placed against. Pure.
//
// The frame stands in one plane, four wide and five high. Its four corners need not be obsidian
// (the game lights a frame without them), but a side column would otherwise have nothing under
// its first block, so they get a common block: 10 obsidian and 4 others.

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

} // namespace karakuri
