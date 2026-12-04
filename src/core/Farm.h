#pragma once

// Tending a field: what the crops are and what one cell of a field needs. Pure.

#include <string_view>

namespace karakuri {

// A crop that grows on farmland: its block, the item that plants it, and the `growth` state at
// which it is ripe.
struct Crop {
    std::string_view block;
    std::string_view seed;
    int              ripe;
};

inline constexpr Crop kCrops[] = {
    {"minecraft:wheat", "minecraft:wheat_seeds", 7},
    {"minecraft:carrots", "minecraft:carrot", 7},
    {"minecraft:potatoes", "minecraft:potato", 7},
    {"minecraft:beetroot", "minecraft:beetroot_seeds", 7},
};

inline Crop const* cropOfBlock(std::string_view block) {
    for (auto const& c : kCrops)
        if (c.block == block) return &c;
    return nullptr;
}
inline Crop const* cropOfSeed(std::string_view item) {
    for (auto const& c : kCrops)
        if (c.seed == item) return &c;
    return nullptr;
}

// One column of a field: the ground block and what is in the cell over it.
enum class FieldGround { Farmland, Tillable, Other }; // Tillable: dirt and grass, what a hoe turns
enum class FieldTop {
    Empty,   // air
    Crop,    // one of kCrops
    Weed,    // a plant without collision that is no crop (grass, a flower): in the way of a hoe's work
    Blocked, // anything else
};
struct FieldCell {
    FieldGround ground{FieldGround::Other};
    FieldTop    top{FieldTop::Blocked};
    int         growth{0}; // of a crop
    int         ripe{7};
};

enum class FieldWork { None, Harvest, Weed, Plant, Till };

// What a cell needs from a bot that has, or has not, a hoe and something to plant.
//
// A ripe crop is taken whatever the bot holds; a growing one is left. Ground is only opened for a
// seed that is there to go in: farmland with nothing on it turns back to dirt, and a hoe wears.
inline FieldWork fieldWork(FieldCell const& c, bool hasHoe, bool hasSeed) {
    if (c.ground == FieldGround::Other) return FieldWork::None;
    switch (c.top) {
    case FieldTop::Crop:
        return c.ground == FieldGround::Farmland && c.growth >= c.ripe ? FieldWork::Harvest : FieldWork::None;
    case FieldTop::Blocked:
        return FieldWork::None;
    case FieldTop::Weed:
        if (!hasSeed) return FieldWork::None;
        return c.ground == FieldGround::Farmland || hasHoe ? FieldWork::Weed : FieldWork::None;
    case FieldTop::Empty:
        if (!hasSeed) return FieldWork::None;
        if (c.ground == FieldGround::Farmland) return FieldWork::Plant;
        return hasHoe ? FieldWork::Till : FieldWork::None;
    }
    return FieldWork::None;
}

} // namespace karakuri
