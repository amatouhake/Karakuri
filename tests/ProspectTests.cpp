// Tests for core/Prospect.h: where a block that is not around is looked for.

#include "core/Prospect.h"

#include <cstdlib>

void check(bool ok, char const* what);

void prospectTests() {
    using namespace karakuri;

    check(prospectDepth("diamond_ore,deepslate_diamond_ore") == -53, "prospect: diamonds deep, over the lava");
    check(prospectDepth("iron_ore,deepslate_iron_ore") == 16, "prospect: iron a little under the sea");
    check(prospectDepth("lit_redstone_ore") == -53, "prospect: any name with the ore in it");
    check(prospectDepth("obsidian,lava") == -53, "prospect: obsidian where the lava is");
    check(!prospectDepth("*_log") && !prospectDepth("stone,cobblestone"), "prospect: logs and stone are looked for where the bot is");

    ColumnXZ s{10, -4};
    check(spiralLeg(s, 0, 32) == s, "prospect: leg 0 is the start");
    check(strideToward({0, 0}, {30, -40}, 48) == ColumnXZ{29, -38}, "prospect: a stride along a long way");
    check(strideToward({0, 0}, {30, -30}, 48) == ColumnXZ{30, -30}, "prospect: the last stride ends at the end");
    check(spiralLeg(s, 1, 32) == ColumnXZ{42, -4}, "prospect: first east");
    check(spiralLeg(s, 2, 32) == ColumnXZ{42, 28}, "prospect: then south");
    check(spiralLeg(s, 3, 32) == ColumnXZ{-22, 28}, "prospect: then west twice as far");
    check(spiralLeg(s, 4, 32) == ColumnXZ{-22, -36}, "prospect: then north twice as far");
    check(spiralLeg(s, 5, 32) == ColumnXZ{74, -36}, "prospect: the spiral widens");
}
