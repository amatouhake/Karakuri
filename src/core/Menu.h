#pragma once

// What a player types into a form (docs/DESIGN.md 6, manual control): an item or block name as
// people write it, turned into the name the jobs take.

#include <string>
#include <string_view>

namespace karakuri {

// "Iron Pickaxe " -> "iron_pickaxe", "minecraft:Oak Log" -> "minecraft:oak_log". Patterns and
// lists pass through ("*_log", "stone, cobblestone" -> "stone,cobblestone"). Empty when nothing
// but spaces was typed.
inline std::string typedName(std::string_view text) {
    std::string out;
    bool        gap = false;
    for (char c : text) {
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
            gap = !out.empty();
            continue;
        }
        if (c == ',') { // a space around a comma is not part of a name
            out += c;
            gap = false;
            continue;
        }
        if (gap && out.back() != ',') out += '_';
        gap = false;
        out += (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
    }
    return out;
}

// A count from a form's slider or text: at least 1, at most `most`.
inline int typedCount(double value, int most = 64) {
    if (!(value >= 1)) return 1;
    return value > most ? most : (int)(value + 0.5);
}

} // namespace karakuri
