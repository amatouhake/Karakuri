#pragma once

// Room for a station where there is none (docs/DESIGN.md 5.2, L1): a bot in the hole it dug in,
// or in a shaft, has no free cell beside it to put a crafting table or a furnace on. A player
// there breaks a block of the wall and puts it in the gap; this picks that block.

#include "core/Pathfinder.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace karakuri {

// Whether a body 0.6 wide and 1.8 high with its feet at (x, y, z) reaches into a cell. A little is
// added to the width: a block is not placed into a cell the body touches.
inline bool bodyReachesInto(float x, float y, float z, path::Pos c) {
    constexpr float half = 0.35f;
    return (float)c.x + 1 > x - half && (float)c.x < x + half && (float)c.z + 1 > z - half && (float)c.z < z + half
        && (float)c.y + 1 > y && (float)c.y < y + 1.8f;
}

// A free cell beside the bot for a station: air over something that can be stood on (leaves and
// slabs too: a bot up a tree it has just cut has nothing else), not a cell its body reaches into
// (seen: "nothing was placed" for a furnace, the bot 0.3 off the middle of its cell in a tunnel),
// and no farther than two blocks. The bot's own level first, then one down, then one up.
inline std::optional<path::Pos> spotBeside(path::WorldView const& world, float x, float y, float z) {
    using path::CellKind;
    path::Pos feet{(int)std::floor(x), (int)std::floor(y + 0.5f), (int)std::floor(z)};
    for (int dy : {0, -1, 1})
        for (int r = 1; r <= 2; ++r)
            for (int dx = -r; dx <= r; ++dx)
                for (int dz = -r; dz <= r; ++dz) {
                    if (std::max(std::abs(dx), std::abs(dz)) != r) continue;
                    path::Pos q{feet.x + dx, feet.y + dy, feet.z + dz};
                    if (world.cell(q).kind != CellKind::Air || bodyReachesInto(x, y, z, q)) continue;
                    auto under = world.cell(q.down()).kind;
                    if (under == CellKind::Solid || under == CellKind::Partial) return q;
                }
    return std::nullopt;
}

inline constexpr float kNicheTicks = 100; // the longest break a niche is worth (5 s)

// The block beside the bot's feet to break for a station, the quickest first. Only a full block
// that stays a floor-level gap once broken: solid under it, nothing over it that falls in, and no
// liquid, danger or unloaded cell on any of its other sides.
inline std::optional<path::Pos> nicheBeside(path::WorldView const& world, path::Pos feet) {
    using path::CellKind;
    static constexpr path::Pos kSides[] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}};
    auto                       bad      = [&](path::Pos p) {
        auto k = world.cell(p).kind;
        return k == CellKind::Water || k == CellKind::Danger || k == CellKind::Unknown;
    };
    std::optional<path::Pos> best;
    float                    bestTicks = kNicheTicks + 1;
    for (auto const& d : kSides) {
        auto p = feet + d;
        auto c = world.cell(p);
        if (c.kind != CellKind::Solid || c.falls || c.breakTicks < 0 || c.breakTicks >= bestTicks) continue;
        if (world.cell(p.down()).kind != CellKind::Solid) continue;
        auto over = world.cell(p.up());
        if (over.falls || bad(p.up())) continue;
        bool open = false;
        for (auto const& e : kSides) {
            auto q = p + e;
            if (!(q == feet) && bad(q)) open = true;
        }
        if (open) continue;
        best      = p;
        bestTicks = c.breakTicks;
    }
    return best;
}

// Whether breaking this block lets water (or lava) into the dig: liquid beside or over it, under
// cover (something solid or liquid over the block). A bot gathering stone under the ground broke
// into water twice at the same spot and drowned once; on open ground (sand on a beach) the water
// only runs over the surface, and that is left alone.
inline bool letsLiquidIn(path::WorldView const& world, path::Pos p) {
    using path::CellKind;
    auto wet = [&](path::Pos q) {
        auto k = world.cell(q).kind;
        return k == CellKind::Water || k == CellKind::Danger;
    };
    auto over = world.cell(p.up()).kind;
    if (wet(p.up())) return true;
    if (over != CellKind::Solid) return false;
    return wet({p.x + 1, p.y, p.z}) || wet({p.x - 1, p.y, p.z}) || wet({p.x, p.y, p.z + 1}) || wet({p.x, p.y, p.z - 1});
}

} // namespace karakuri
