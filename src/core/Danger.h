#pragma once

// Places a bot ran from a pack, kept for a while so its gathers look elsewhere. A cave full of
// monsters killed bots that came back to the same ore after each flee: three runs died in the one
// cave, armored or not, and one was sent back four times. Pure: positions and ticks.

#include <algorithm>
#include <cstdlib>
#include <vector>

namespace karakuri {

struct DangerSpot {
    int       x{0}, y{0}, z{0};
    long long tick{0}; // when the bot last ran from here
    int       dim{0};
};

inline constexpr long long kDangerTicks  = 20LL * 60 * 15; // forgotten after 15 minutes
inline constexpr int       kDangerRadius = 16;             // blocks within this of the spot are left
inline constexpr size_t    kDangerSpots  = 16;

inline bool withinDanger(DangerSpot const& s, int x, int y, int z) {
    int dx = x - s.x, dy = y - s.y, dz = z - s.z;
    return dx * dx + dy * dy + dz * dz <= kDangerRadius * kDangerRadius;
}

inline bool nearDanger(std::vector<DangerSpot> const& spots, int x, int y, int z, long long now, int dim = 0) {
    return std::any_of(spots.begin(), spots.end(), [&](DangerSpot const& s) {
        return s.dim == dim && now - s.tick < kDangerTicks && withinDanger(s, x, y, z);
    });
}

// Notes a run from (x, y, z): forgets what has expired, refreshes a spot close to it, and keeps the
// newest few.
inline void noteDanger(std::vector<DangerSpot>& spots, int x, int y, int z, long long now, int dim = 0) {
    std::erase_if(spots, [&](DangerSpot const& s) { return now - s.tick >= kDangerTicks; });
    for (auto& s : spots) {
        int dx = x - s.x, dy = y - s.y, dz = z - s.z;
        if (s.dim == dim && dx * dx + dy * dy + dz * dz <= 8 * 8) {
            s = {x, y, z, now, dim};
            return;
        }
    }
    spots.push_back({x, y, z, now, dim});
    if (spots.size() > kDangerSpots) spots.erase(spots.begin());
}

} // namespace karakuri
