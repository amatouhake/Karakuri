#pragma once

// Armor pieces by name: which slot each goes in and what it is worth there, so the bot can put on
// the best it carries. No game types.

#include <array>
#include <optional>
#include <string_view>

namespace karakuri {

enum class ArmorPart { Head = 0, Chest = 1, Legs = 2, Feet = 3 };

struct ArmorPiece {
    ArmorPart part;
    int       points; // the armor points the game gives it (all iron: 15, all diamond: 20)
};

namespace detail {
struct ArmorMaterial {
    std::string_view       name;
    std::array<int, 4>     points; // head, chest, legs, feet
};
inline constexpr ArmorMaterial kArmorMaterials[] = {
    {"leather", {1, 3, 2, 1}},  {"golden", {2, 5, 3, 1}},  {"chainmail", {2, 5, 4, 1}},
    {"iron", {2, 6, 5, 2}},     {"diamond", {3, 8, 6, 3}}, {"netherite", {3, 8, 6, 3}},
};
inline constexpr std::string_view kArmorSuffixes[] = {"_helmet", "_chestplate", "_leggings", "_boots"};
} // namespace detail

// `name` with or without the minecraft: namespace; nullopt for what is not armor (a carved pumpkin
// is worn on the head but gives no points, and is not listed).
inline std::optional<ArmorPiece> armorPiece(std::string_view name) {
    if (name.starts_with("minecraft:")) name.remove_prefix(10);
    if (name == "turtle_helmet") return ArmorPiece{ArmorPart::Head, 2};
    for (int part = 0; part < 4; ++part) {
        auto suffix = detail::kArmorSuffixes[part];
        if (!name.ends_with(suffix)) continue;
        auto material = name.substr(0, name.size() - suffix.size());
        for (auto const& m : detail::kArmorMaterials)
            if (m.name == material) return ArmorPiece{(ArmorPart)part, m.points[part]};
    }
    return std::nullopt;
}

// What a piece is worth worn, to choose between two for its slot: its points, but in the Nether a
// golden helmet over any other, since piglins leave a player wearing gold alone (they shot and struck
// bots in iron in four of the deaths in and by warped forests, VALIDATION.md 2026-12-10). The helmet:
// gold there gives what iron does, and all iron is what lets a bot stand and fight an enderman
// (kArmorAgainstDeadly); in golden boots bots fled them and got no pearls.
inline int armorWorth(std::string_view name, bool nether) {
    auto p = armorPiece(name);
    if (!p) return -1;
    if (name.starts_with("minecraft:")) name.remove_prefix(10);
    return nether && name == "golden_helmet" ? 100 + p->points : p->points;
}

// The iron piece for each slot: what a bot is to wear before it digs deep (core/Obtain.h).
inline constexpr std::string_view kIronArmor[] = {
    "minecraft:iron_chestplate", "minecraft:iron_leggings", "minecraft:iron_helmet", "minecraft:iron_boots",
};

} // namespace karakuri
