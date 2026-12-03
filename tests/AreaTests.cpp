// Tests for core/Area.h: the order a box is cleared and filled in, played out on small boxes.

#include "core/Area.h"

#include <vector>

void check(bool ok, char const* what);

namespace {

using namespace karakuri;

void boxes() {
    auto b = boxBetween({3, 70, -2}, {1, 64, 4});
    check(b.x1 == 1 && b.x2 == 3 && b.y1 == 64 && b.y2 == 70 && b.z1 == -2 && b.z2 == 4, "box: corners in any order");
    check(b.volume() == 3 * 7 * 7, "box: volume counts both ends");
    check(b.contains({1, 64, -2}) && b.contains({3, 70, 4}) && !b.contains({4, 70, 4}) && !b.contains({2, 63, 0}), "box: both ends are inside");
    check(boxBetween({0, 0, 0}, {15, 15, 15}).volume() == kAreaCells, "box: 16 cubed is the largest");
}

void clearing() {
    check(nextToClear({}, {0, 0, 0}) == -1, "clear: nothing left");
    std::vector<BlockOffset> two{{0, 0, 0}, {9, 1, 9}};
    check(nextToClear(two, {0, 1, 0}) == 1, "clear: the higher layer first, however far");
    std::vector<BlockOffset> row{{5, 0, 0}, {2, 0, 0}, {3, 0, 0}};
    check(nextToClear(row, {0, 0, 0}) == 1, "clear: in a layer, the nearest to the bot");
    check(nextToClear({{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}}, {0, 0, 0}) == 1, "clear: a tie goes by x, then z");

    // A 3x2x3 block cleared by a bot that goes to each block: no block is taken from under one
    // still there, and the way from block to block stays short.
    std::vector<BlockOffset> left;
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 3; ++x)
            for (int z = 0; z < 3; ++z) left.push_back({x, y, z});
    BlockOffset bot{-1, 2, 0};
    bool        topFirst = true;
    int         walked   = 0;
    while (!left.empty()) {
        int i = nextToClear(left, bot);
        auto c = left[i];
        for (auto const& o : left)
            if (o.x == c.x && o.z == c.z && o.y > c.y) topFirst = false;
        walked += std::abs(c.x - bot.x) + std::abs(c.z - bot.z);
        bot = {c.x, c.y + 1, c.z};
        left.erase(left.begin() + i);
    }
    check(topFirst, "clear: never a block under one that is still there");
    check(walked <= 2 * 12, "clear: the bot works along the layer (about a block of walking a block)");
}

void filling() {
    check(nextToFill({}, {0, 0, 0}, BlockOffset{0, 0, 0}).what == FillPick::Done, "fill: nothing left");

    // A pit 3x3, one deep, the bot beside it at the pit's level (0 is the pit's layer; the bot
    // stands at y 1 on the rim).
    std::vector<FillCell> pit;
    for (int x = 0; x < 3; ++x)
        for (int z = 0; z < 3; ++z) pit.push_back({{x, 0, z}, true});
    BlockOffset rim{-1, 1, 1};
    auto        first = nextToFill(pit, rim, rim);
    check(first.what == FillPick::Place && pit[first.index].at.x == 2, "fill: the far side first");

    // Two layers: the lower one is finished before the upper one starts.
    std::vector<FillCell> two{{{0, 1, 0}, true}, {{5, 0, 5}, true}, {{0, 0, 0}, true}};
    auto                  low = nextToFill(two, {0, 0, -1}, BlockOffset{0, 2, -1});
    check(low.what == FillPick::Place && two[low.index].at.y == 0 && two[low.index].at.x == 5, "fill: the lowest layer first, its far end first");

    // The bot stands in the pit: its own cell is passed over while the layer has others.
    BlockOffset in{1, 0, 1};
    auto        skip = nextToFill(pit, in, in);
    check(skip.what == FillPick::Place && !(pit[skip.index].at.x == 1 && pit[skip.index].at.z == 1), "fill: not the cell the bot is in");
    std::vector<FillCell> last{{{1, 0, 1}, true}, {{0, 1, 0}, true}};
    check(nextToFill(last, in, in).what == FillPick::MoveOff, "fill: the bot's cell is all the layer has left: it steps out first");
    check(nextToFill(last, in, BlockOffset{0, 1, 2}).what == FillPick::Place, "fill: and its old cell is filled once it has");
    // Its head counts too.
    std::vector<FillCell> head{{{1, 1, 1}, true}};
    check(nextToFill(head, in, in).what == FillPick::MoveOff, "fill: the cell its head is in counts as its own");

    // A bot off the middle of its cell is in the next column too.
    std::vector<FillCell> beside{{{2, 0, 1}, true}};
    check(nextToFill(beside, in, in).what == FillPick::Place, "fill: the cell beside a bot in the middle of its own");
    check(nextToFill(beside, in, BotBody{1, 2, 1, 1, 0}).what == FillPick::MoveOff, "fill: not beside one that reaches into it");
    check(nextToFill(beside, in, BotBody{1, 2, 1, 1, 1}).what == FillPick::Place, "fill: a bot standing a block higher is not in it");

    // Nothing to place against.
    std::vector<FillCell> air{{{0, 5, 0}, false}, {{1, 5, 0}, false}};
    check(nextToFill(air, in, in).what == FillPick::Stuck, "fill: cells in the air with nothing beside them");
    // A layer with nothing to place against lets the next one go first.
    std::vector<FillCell> shelf{{{0, 5, 0}, false}, {{0, 6, 0}, true}};
    auto                  up = nextToFill(shelf, in, in);
    check(up.what == FillPick::Place && shelf[up.index].at.y == 6, "fill: an unsupported layer does not hold the one above back");
    // But an unsupported cell beside a supported one waits its turn in the same layer.
    std::vector<FillCell> bridge{{{0, 5, 0}, true}, {{1, 5, 0}, false}};
    check(nextToFill(bridge, {9, 5, 0}, in).index == 0, "fill: of a layer, only cells with something to place against");

    // Played out: a 4x4 pit two deep, the bot walking to stand beside each cell it fills (as the
    // approach does) and stepping up when asked. Every cell is filled, lower layer first, and the
    // bot is never asked to fill its own cell.
    std::vector<FillCell> left;
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 4; ++x)
            for (int z = 0; z < 4; ++z) left.push_back({{x, y, z}, true});
    BlockOffset anchor{-1, 2, 0}, feet = anchor;
    int         placed = 0, moves = 0, lastY = 0;
    bool        ordered = true, ownCell = false;
    for (int guard = 0; guard < 100 && !left.empty(); ++guard) {
        auto c = nextToFill(left, anchor, feet);
        if (c.what == FillPick::MoveOff) {
            ++moves;
            feet = {feet.x, feet.y + 1, feet.z - 9}; // out of the box
            continue;
        }
        if (c.what != FillPick::Place) break;
        auto at = left[c.index].at;
        if (at.y < lastY) ordered = false;
        lastY = at.y;
        if (at.x == feet.x && at.z == feet.z && (at.y == feet.y || at.y == feet.y + 1)) ownCell = true;
        left.erase(left.begin() + c.index);
        ++placed;
        if (placed == 5) feet = {1, 0, 1}; // it walked into the pit to reach the far side
    }
    check(placed == 32 && left.empty(), "fill: a pit is filled whole");
    check(ordered, "fill: no layer before the one under it");
    check(!ownCell && moves >= 1, "fill: the bot in the pit is moved off, not built into");
}

} // namespace

void areaTests() {
    boxes();
    clearing();
    filling();
}
