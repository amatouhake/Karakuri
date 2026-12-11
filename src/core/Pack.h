// What a full pack lets go of, so that what a job is after still fits (no game types).
#pragma once

#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace karakuri {

struct PackSlot {
    int         slot{0}; // 0 to 8: the hotbar
    std::string item;    // minecraft:netherrack
    int         count{0};
};

inline constexpr int kPackSlots  = 36;
inline constexpr int kPackRoom   = 4; // free slots a hunt keeps
inline constexpr int kRubbleKept = 2; // stacks of rubble kept, to bridge and wall with

// What a bot digs through and has far more of than it can use.
inline bool isRubble(std::string_view item) {
    static constexpr std::array kRubble{
        std::string_view{"minecraft:netherrack"},
        std::string_view{"minecraft:blackstone"},
        std::string_view{"minecraft:basalt"},
        std::string_view{"minecraft:soul_sand"},
        std::string_view{"minecraft:soul_soil"},
        std::string_view{"minecraft:gravel"},
        std::string_view{"minecraft:dirt"},
        std::string_view{"minecraft:cobblestone"},
        std::string_view{"minecraft:cobbled_deepslate"},
        std::string_view{"minecraft:andesite"},
        std::string_view{"minecraft:diorite"},
        std::string_view{"minecraft:granite"},
        std::string_view{"minecraft:tuff"},
    };
    return std::find(kRubble.begin(), kRubble.end(), item) != kRubble.end();
}

// What stone tools are made from.
inline bool isToolStone(std::string_view item) {
    return item == "minecraft:cobblestone" || item == "minecraft:blackstone" || item == "minecraft:cobbled_deepslate";
}

inline bool packCrowded(size_t slotsHeld) { return kPackSlots - (int)slotsHeld < kPackRoom; }

// The slots to drop: none while there is room, else all rubble but kRubbleKept stacks (those in the
// hotbar first, where a path takes its blocks from, then the fullest). At fortresses bots had some
// 1000 netherrack in a full pack from the way there, killed blaze after blaze, and got no rod. `stone`: as many stacks
// of what tools are made from are kept besides.
inline std::vector<int> rubbleToDrop(std::vector<PackSlot> held, int stone = 0) {
    if (!packCrowded(held.size())) return {};
    std::erase_if(held, [](PackSlot const& s) { return !isRubble(s.item); });
    std::stable_sort(held.begin(), held.end(), [](PackSlot const& a, PackSlot const& b) {
        bool ha = a.slot < 9, hb = b.slot < 9;
        return ha != hb ? ha : a.count > b.count;
    });
    std::erase_if(held, [&](PackSlot const& s) { return isToolStone(s.item) && stone-- > 0; });
    std::vector<int> out;
    for (size_t i = kRubbleKept; i < held.size(); ++i) out.push_back(held[i].slot);
    return out;
}

} // namespace karakuri
