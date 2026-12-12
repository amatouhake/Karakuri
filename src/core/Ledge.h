#pragma once

// Whether the way a bot is moving leads onto danger: lava (or fire, magma...) a step or two ahead,
// or a drop onto it. The game's own navigation, which an attack follows, does not keep away from
// it: four bots in a warped forest walked after endermen into the Nether's lava sea within seconds
// of starting the attack (VALIDATION.md 2026-12-09). Pure: cells.

#include "core/Pathfinder.h"

#include <cmath>

namespace karakuri {

// What a bot stepping into column (x, z) with its feet at `y` comes to: danger at its body or feet
// there, or the first cell below that is not open (air, plants) being danger, up to `depth` below.
// Water, ground, a step up and cells not loaded are not danger.
inline bool landsOnDanger(path::WorldView const& w, int x, int y, int z, int depth = 8) {
    using path::CellKind;
    if (w.cell({x, y + 1, z}).kind == CellKind::Danger) return true;
    for (int dy = 0; dy <= depth; ++dy) {
        auto k = w.cell({x, y - dy, z}).kind;
        if (k == CellKind::Air || k == CellKind::Passable) continue;
        return k == CellKind::Danger;
    }
    return false;
}

// Whether a bot at (x, y, z) (feet) moving along (dx, dz) comes onto danger within `reach` blocks:
// the columns it crosses, sampled every half block, past its own.
inline bool dangerAhead(path::WorldView const& w, float x, int y, float z, float dx, float dz, float reach = 2.0f, int depth = 8) {
    float len = std::hypot(dx, dz);
    if (len < 1e-4f) return false;
    dx /= len;
    dz /= len;
    int ox = (int)std::floor(x), oz = (int)std::floor(z);
    for (float s = 0.5f; s <= reach + 1e-3f; s += 0.5f) {
        int cx = (int)std::floor(x + dx * s), cz = (int)std::floor(z + dz * s);
        if (cx == ox && cz == oz) continue;
        if (landsOnDanger(w, cx, y, cz, depth)) return true;
    }
    return false;
}

} // namespace karakuri
