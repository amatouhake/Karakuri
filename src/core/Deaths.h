// Where a bot died with things on it (no game types). What it dropped stays there while nobody is near:
// the game ages a dropped item (5 minutes) only while the chunk it lies in is loaded.
#pragma once

#include <optional>
#include <vector>

namespace karakuri {

struct DeathSpot {
    float     x{0}, y{0}, z{0};
    int       dimension{0};
    int       items{0}; // how many it had on it
    long long tick{0};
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
inline std::optional<DeathSpot> deathToRecover(std::vector<DeathSpot> const& deaths, int dimension) {
    std::optional<DeathSpot> best;
    bool                     here = false;
    for (auto const& d : deaths) {
        bool at = d.dimension == dimension;
        if (best && here && !at) continue;
        if (!best || (at && !here) || d.items >= best->items) {
            best = d;
            here = at;
        }
    }
    return best;
}

// Deaths within `r` blocks of a place the bot has picked up at are done with.
inline void forgetDeaths(std::vector<DeathSpot>& deaths, float x, float y, float z, int dimension, float r) {
    std::erase_if(deaths, [&](DeathSpot const& d) {
        float dx = d.x - x, dy = d.y - y, dz = d.z - z;
        return d.dimension == dimension && dx * dx + dy * dy + dz * dz <= r * r;
    });
}

} // namespace karakuri
