// Tests for core/Menu.h: names and counts as a player types them into a form.

#include "core/Menu.h"

void check(bool ok, char const* what);

void menuTests() {
    using namespace karakuri;
    check(typedName("Iron Pickaxe ") == "iron_pickaxe", "menu: words become one lower-case name");
    check(typedName("  minecraft:Oak   Log") == "minecraft:oak_log", "menu: a namespace stays, runs of spaces are one gap");
    check(typedName("*_log") == "*_log", "menu: a pattern passes through");
    check(typedName("stone , Cobble Stone") == "stone,cobble_stone", "menu: no space is kept around a comma");
    check(typedName("   ").empty() && typedName("").empty(), "menu: nothing typed");
    check(typedCount(0) == 1 && typedCount(-3) == 1 && typedCount(3.6) == 4 && typedCount(900) == 64 && typedCount(900, 128) == 128, "menu: a count is 1 to the most");
    double nan = 0.0;
    nan = nan / nan;
    check(typedCount(nan) == 1, "menu: not a number counts as 1");
}
