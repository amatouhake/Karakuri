// Where a bot died with things on it (no game types). What it dropped stays there while nobody is near:
// the game ages a dropped item (5 minutes) only while the chunk it lies in is loaded.
#pragma once

#include <algorithm>
#include <optional>
#include <vector>

namespace karakuri {

struct DeathSpot {
    float     x{0}, y{0}, z{0};
    int       dimension{0};
    int       items{0}; // how many it had on it
    long long tick{0};
    int       tries{0}; // pick-ups there that left something behind
};

inline constexpr size_t kDeathsKept = 4;

// A death with nothing on it leaves nothing to go back for, and does not push out one that did.
inline void noteDeath(std::vector<DeathSpot>& deaths, DeathSpot d) {
    if (d.items <= 0) return;
    deaths.push_back(d);
    if (deaths.size() > kDeathsKept) deaths.erase(deaths.begin());
}

// The death to go back to: of those in this dimension the one with the most on it (a bot that dies on the way
// back with a spare sword goes for the first pile), the latest of as many; with none here, the same of all.
// One already picked up at, with something left there out of reach, comes after those not yet tried.
inline std::optional<DeathSpot> deathToRecover(std::vector<DeathSpot> const& deaths, int dimension) {
    std::optional<DeathSpot> best;
    bool                     here = false;
    for (auto const& d : deaths) {
        bool at = d.dimension == dimension;
        if (best && here && !at) continue;
        if (!best || (at && !here) || d.tries < best->tries || (d.tries == best->tries && d.items >= best->items)) {
            best = d;
            here = at;
        }
    }
    return best;
}

// Picked up at, `got` of what lay there, the rest left behind (out of reach, or no room).
inline void pickedUpPart(std::vector<DeathSpot>& deaths, DeathSpot const& at, int got) {
    for (auto& d : deaths)
        if (d.tick == at.tick && d.dimension == at.dimension && d.x == at.x && d.y == at.y && d.z == at.z) {
            d.items = std::max(1, d.items - got);
            ++d.tries;
        }
}

// Picked up at `at` from where the bot stood (x, y, z) with nothing left there: that death is done with, and
// so are others within `r` of the bot, whose drops the pick-up reached too. Measured from the bot, not from
// the death: a pile 15 blocks past the one gone back to was beyond the pick-up's reach and was forgotten.
inline void forgetDeaths(std::vector<DeathSpot>& deaths, DeathSpot const& at, float x, float y, float z, float r) {
    std::erase_if(deaths, [&](DeathSpot const& d) {
        if (d.tick == at.tick && d.dimension == at.dimension && d.x == at.x && d.y == at.y && d.z == at.z) return true;
        float dx = d.x - x, dy = d.y - y, dz = d.z - z;
        return d.dimension == at.dimension && dx * dx + dy * dy + dz * dz <= r * r;
    });
}

} // namespace karakuri
