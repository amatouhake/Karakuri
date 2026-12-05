#pragma once

// Block name patterns for find_blocks. Pure. A pattern is one or more names separated by commas;
// each may use `*` for any run of characters, and `minecraft:` is implied when no namespace is
// given: "oak_log", "*_log", "oak_log,birch_log", "minecraft:*_ore".

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace karakuri {

// Glob match with `*` only.
inline bool globMatch(std::string_view s, std::string_view p) {
    size_t si = 0, pi = 0, star = std::string_view::npos, mark = 0;
    while (si < s.size()) {
        if (pi < p.size() && p[pi] == '*') {
            star = pi++;
            mark = si;
        } else if (pi < p.size() && p[pi] == s[si]) {
            ++pi;
            ++si;
        } else if (star != std::string_view::npos) {
            pi = star + 1;
            si = ++mark;
        } else {
            return false;
        }
    }
    while (pi < p.size() && p[pi] == '*') ++pi;
    return pi == p.size();
}

class BlockPattern {
public:
    explicit BlockPattern(std::string_view text) {
        size_t start = 0;
        while (start <= text.size()) {
            size_t end  = text.find(',', start);
            auto   item = text.substr(start, end == std::string_view::npos ? text.size() - start : end - start);
            while (!item.empty() && item.front() == ' ') item.remove_prefix(1);
            while (!item.empty() && item.back() == ' ') item.remove_suffix(1);
            if (!item.empty()) mParts.push_back(item.find(':') == std::string_view::npos ? "minecraft:" + std::string(item) : std::string(item));
            if (end == std::string_view::npos) break;
            start = end + 1;
        }
    }
    [[nodiscard]] bool empty() const { return mParts.empty(); }
    [[nodiscard]] bool matches(std::string_view name) const {
        for (auto const& p : mParts)
            if (globMatch(name, p)) return true;
        return false;
    }
    [[nodiscard]] std::vector<std::string> const& parts() const { return mParts; }

private:
    std::vector<std::string> mParts;
};

// The order a search lists blocks in, as offsets from its center: the nearer first; of two as
// near, the higher (taking it does not undermine the floor), then by x and z, so the order is the
// same every time.
struct BlockOffset {
    int x{0}, y{0}, z{0};
};
inline bool listedBefore(BlockOffset const& a, BlockOffset const& b) {
    int da = a.x * a.x + a.y * a.y + a.z * a.z, db = b.x * b.x + b.y * b.y + b.z * b.z;
    if (da != db) return da < db;
    if (a.y != b.y) return a.y > b.y;
    if (a.x != b.x) return a.x < b.x;
    return a.z < b.z;
}

// Which block a gather takes next: `fromStart` are the candidates as offsets from where the job
// started, `bot` is the cell the bot is in, as such an offset too. Returns an index, or -1.
//
// The blocks come in shells around the start, and within a shell the one nearest to the bot. The
// shells keep the bot near where it was sent: nearest to the bot alone, the block under its feet
// always won and it dug a shaft (seen: 16 stone, 15 blocks down). The bot's own distance within a
// shell lets it finish one tree before it walks to the next: nearest to the start alone, two trees
// as far away were taken a log at a time, back and forth (seen: 8 logs not done in 75 s).
//
// `radius` is how far the bot looks, from where it is now and from where it started: the order is
// around the start, the reach is not only. A tree at the edge of the radius around the start gave
// one log, the rest of it two blocks from the bot and out of the search (seen: 1 of 8); around the
// bot the search follows the tree, and the next one. What is near the start stays in reach for a
// bot that something has taken away from it (a flee): it walks back. `kGatherRange` is as far from
// the start as it ever goes.
inline constexpr float kGatherShell = 1.5f; // how much farther from the start than the nearest block a pick may be
inline constexpr int   kGatherRange = 64;   // a gather takes no block farther than this from where it started
// How far around the start to search so that everything within `radius` of the bot is found.
inline int gatherSearchRadius(int radius, BlockOffset const& bot) {
    float away = std::sqrt((float)(bot.x * bot.x + bot.y * bot.y + bot.z * bot.z));
    return std::min(kGatherRange, radius + (int)std::ceil(away));
}
//
// `sealed` marks candidates whose drop would lie where the bot cannot go without digging (core/Niche.h,
// OpenCells): of a shell, those come last. Dirt under grass was broken through the grass, eight
// blocks in 7 s, and every drop then took a block of grass dug to get at it (seen: 12 dirt in 21 s,
// as long as with a walk to each).
//
// `strands` says of a candidate that taking it leaves the bot where it cannot walk back up from
// (core/Niche.h, keepsWayOut): of a shell, one that does not comes before one that does, as long as
// it is not sealed either. It is asked of the shell's members only, the nearest to the bot first,
// until one passes (seen: 12 dirt, and the bot three blocks down in a pit with no way out).
//
// `need` is how many blocks the job still wants (0: not said, and the rule is the shells alone). With few blocks around (ore, logs: `kGatherTour`
// at most), "nearest to the bot" is measured as the walk that takes `need` of them beginning with
// this one, each next block the nearest to the last: a seam of two a little nearer than a seam of
// three gave two blocks and then a tunnel to the other seam for the third (seen: 42 to 45 s and 51
// to 54 blocks walked, against 22 s and 32 from the seam of three alone). The shells are not
// kept then: they are for a mass of blocks, and of a few they cut a seam in two (its upper block
// in the shell, the ones under it not, and the next pick on the other side of the start).
//
// Of those few, a block whose drop is closed in or that strands the bot is still taken before
// one that is neither when that one is `kStrandDetour` farther: the job walks out at its end
// anyway, a few blocks of pillar, and the walk to the other block is through stone (seen: two ore
// from a seam and the third, at the bot's feet, left for one 14 blocks off; with the shells gone,
// for one 8 off that lay open in a cave, 19 blocks broken on the way).
inline constexpr int   kGatherTour   = 48;
inline constexpr float kStrandDetour = 3.0f;
// More blocks than a few are still taken by the walk when they lie apart: a mass is more than this
// many within three blocks of one of them (stone fills that; a trunk two by two does not). The
// place the count is taken at is the densest, not the bot's: the search hands over the blocks
// nearest the start, and a bot at their edge has few beside it in the middle of stone.
inline constexpr int kGatherMass = 40;
inline int nextToGather(
    std::vector<BlockOffset> const& fromStart, BlockOffset const& bot, float radius = 1e30f, std::vector<char> const* sealed = nullptr,
    float shell = kGatherShell, std::function<bool(int)> const* strands = nullptr, int need = 0, BlockOffset const* last = nullptr
) {
    auto  len     = [](BlockOffset const& o) { return std::sqrt((float)(o.x * o.x + o.y * o.y + o.z * o.z)); };
    auto  between = [&](BlockOffset const& a, BlockOffset const& b) { return len({a.x - b.x, a.y - b.y, a.z - b.z}); };
    auto  toBot   = [&](BlockOffset const& c) { return between(c, bot); };
    float nearest = 1e30f;
    auto  inReach = [&](BlockOffset const& c) { return (toBot(c) <= radius || len(c) <= radius) && len(c) <= kGatherRange; };
    std::vector<int> reach;
    for (int i = 0; i < (int)fromStart.size(); ++i)
        if (inReach(fromStart[i])) {
            nearest = std::min(nearest, len(fromStart[i]));
            reach.push_back(i);
        }
    // A few blocks, or many that lie apart (a wood): not a mass of them around one place.
    bool tour = need >= 1 && (int)reach.size() <= kGatherTour;
    if (need >= 1 && !tour) {
        int densest = 0;
        for (int at : reach) {
            int beside = 0;
            for (int i : reach) {
                auto const& a = fromStart[i];
                auto const& b = fromStart[at];
                if (std::abs(a.x - b.x) <= 3 && std::abs(a.y - b.y) <= 3 && std::abs(a.z - b.z) <= 3) ++beside;
            }
            densest = std::max(densest, beside);
        }
        tour = densest <= kGatherMass;
    }
    // The walk from the bot that begins with this block.
    auto off = [&](BlockOffset const& c) {
        float d = toBot(c);
        if (!tour) return d;
        std::vector<int> left;
        for (int i : reach)
            if (fromStart[i].x != c.x || fromStart[i].y != c.y || fromStart[i].z != c.z) left.push_back(i);
        BlockOffset at = c;
        for (int n = 1; n < need && !left.empty(); ++n) {
            size_t best = 0;
            for (size_t k = 1; k < left.size(); ++k)
                if (between(fromStart[left[k]], at) < between(fromStart[left[best]], at)) best = k;
            d  += between(fromStart[left[best]], at);
            at  = fromStart[left[best]];
            left.erase(left.begin() + (std::ptrdiff_t)best);
        }
        return d;
    };
    if (tour) {
        // Of a few blocks: the shortest walk, unless its drop is closed in or it strands the bot
        // and one that does neither is a step or two farther.
        std::vector<std::pair<float, int>> order;
        for (int i : reach) order.emplace_back(off(fromStart[i]), i);
        if (order.empty()) return -1;
        // What touches the block just taken comes before the rest: the walk is chosen again at
        // each block for one fewer, and a shorter one may begin at the next tree (seen: the foot
        // of a tree, a log of the tree beside it, then the rest of the first).
        if (last) {
            auto touches = [&](int i) {
                auto const& c = fromStart[i];
                return std::abs(c.x - last->x) <= 1 && std::abs(c.y - last->y) <= 1 && std::abs(c.z - last->z) <= 1;
            };
            std::vector<std::pair<float, int>> on;
            for (auto const& o : order)
                if (touches(o.second)) on.push_back(o);
            if (!on.empty()) order = std::move(on);
        }
        std::sort(order.begin(), order.end(), [&](auto const& a, auto const& b) {
            if (std::abs(a.first - b.first) > 1e-4f) return a.first < b.first;
            return listedBefore(fromStart[a.second], fromStart[b.second]);
        });
        for (auto const& [d, i] : order) {
            if (d > order.front().first + kStrandDetour) break;
            if (sealed && i < (int)sealed->size() && (*sealed)[i]) continue;
            if (strands && (*strands)(i)) continue;
            return i;
        }
        return order.front().second;
    }
    if (strands) {
        std::vector<int> open;
        for (int i = 0; i < (int)fromStart.size(); ++i) {
            auto const& c = fromStart[i];
            if (len(c) > nearest + shell || !inReach(c)) continue;
            if (sealed && i < (int)sealed->size() && (*sealed)[i]) continue;
            open.push_back(i);
        }
        std::sort(open.begin(), open.end(), [&](int a, int b) {
            float da = off(fromStart[a]), db = off(fromStart[b]);
            if (std::abs(da - db) > 1e-4f) return da < db;
            return listedBefore(fromStart[a], fromStart[b]);
        });
        for (int i : open)
            if (!(*strands)(i)) return i;
    }
    int   best  = -1;
    float bestD = 1e30f;
    bool  bestSealed = true;
    for (int i = 0; i < (int)fromStart.size(); ++i) {
        auto const& c = fromStart[i];
        if (len(c) > nearest + shell || !inReach(c)) continue;
        float d = off(c);
        bool  s = sealed && i < (int)sealed->size() && (*sealed)[i];
        if (best >= 0 && s != bestSealed) {
            if (s) continue;
        } else if (best >= 0 && !(d < bestD - 1e-4f || (d < bestD + 1e-4f && listedBefore(c, fromStart[best])))) continue;
        best       = i;
        bestD      = d;
        bestSealed = s;
    }
    return best;
}

} // namespace karakuri
