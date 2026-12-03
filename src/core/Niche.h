#pragma once

// Room for a station where there is none (docs/DESIGN.md 5.2, L1): a bot in the hole it dug in,
// or in a shaft, has no free cell beside it to put a crafting table or a furnace on. A player
// there breaks a block of the wall and puts it in the gap; this picks that block.

#include "core/Pathfinder.h"

#include <optional>

namespace karakuri {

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

} // namespace karakuri
