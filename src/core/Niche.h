#pragma once

// Room for a station where there is none (docs/DESIGN.md 5.2, L1): a bot in the hole it dug in,
// or in a shaft, has no free cell beside it to put a crafting table or a furnace on. A player
// there breaks a block of the wall and puts it in the gap; this picks that block.

#include "core/Pathfinder.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <unordered_set>
#include <vector>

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

// The cell beside the feet of a closed-in bot where a chest goes: it and the one over it, which a chest
// needs open to be opened, are the blocks to break (those that are not open already), and with both gone
// the hole is still closed (`sealedWith` says so for a list of cells taken out). The quickest first.
template <class SealedWith>
std::optional<path::Pos> chestNiche(path::WorldView const& world, path::Pos feet, SealedWith&& sealedWith) {
    using path::CellKind;
    static constexpr path::Pos kSides[] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}};
    std::optional<path::Pos>   best;
    float                      bestTicks = 2 * kNicheTicks + 1;
    for (auto const& d : kSides) {
        auto  p     = feet + d;
        float ticks = 0;
        bool  ok    = !world.cell(p.up(2)).falls;
        for (auto q : {p, p.up()}) {
            auto c = world.cell(q);
            if (c.kind == CellKind::Air) continue;
            if (c.kind != CellKind::Solid || c.falls || c.breakTicks < 0 || c.breakTicks > kNicheTicks) ok = false;
            else ticks += c.breakTicks;
        }
        if (!ok || ticks >= bestTicks || !sealedWith(std::vector<path::Pos>{p, p.up()})) continue;
        best      = p;
        bestTicks = ticks;
    }
    return best;
}

// Whether breaking this block lets water (or lava) into the dig: liquid beside or over it, under
// cover (something solid or liquid over the block). A bot gathering stone under the ground broke
// into water twice at the same spot and drowned once; on open ground (sand on a beach) the water
// only runs over the surface, and that is left alone. With `water` false only lava counts:
// obsidian is made where water met lava and nearly always has water at it (seen: 11 and 7 of it
// left under aquifers), and a little water let in beside it is no flood.
inline bool letsLiquidIn(path::WorldView const& world, path::Pos p, bool water = true) {
    using path::CellKind;
    auto wet = [&](path::Pos q) {
        auto k = world.cell(q).kind;
        return (water && k == CellKind::Water) || k == CellKind::Danger;
    };
    auto over = world.cell(p.up()).kind;
    if (wet(p.up())) return true;
    if (over != CellKind::Solid) return false;
    return wet({p.x + 1, p.y, p.z}) || wet({p.x - 1, p.y, p.z}) || wet({p.x, p.y, p.z + 1}) || wet({p.x, p.y, p.z - 1});
}

// The cells joined to the bot's own without a block between: air, plants and water, as far as
// `reach` blocks from its feet. What a gather asks before it takes a block: a block none of whose
// faces is on such a cell leaves its drop where the bot has to dig to get at it.
class OpenCells {
public:
    OpenCells(path::WorldView const& world, path::Pos feet, int reach = 6) : mFeet(feet), mReach(reach), mOpen((size_t)side() * side() * side(), 0) {
        using path::CellKind;
        std::vector<path::Pos> todo{feet, feet.up()};
        for (auto const& p : todo) mOpen[index(p)] = 1;
        static constexpr path::Pos kFaces[] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
        while (!todo.empty()) {
            auto p = todo.back();
            todo.pop_back();
            for (auto const& d : kFaces) {
                auto q = p + d;
                if (!covers(q) || mOpen[index(q)]) continue;
                auto k = world.cell(q).kind;
                if (k != CellKind::Air && k != CellKind::Passable && k != CellKind::Water) continue;
                mOpen[index(q)] = 1;
                todo.push_back(q);
            }
        }
    }

    [[nodiscard]] bool covers(path::Pos p) const {
        return std::abs(p.x - mFeet.x) <= mReach && std::abs(p.y - mFeet.y) <= mReach && std::abs(p.z - mFeet.z) <= mReach;
    }
    [[nodiscard]] bool open(path::Pos p) const { return covers(p) && mOpen[index(p)]; }
    // Whether the block at `p` has no face on an open cell. False for a block at the edge of what
    // was looked at or beyond it: nothing is known of it.
    [[nodiscard]] bool sealed(path::Pos p) const {
        static constexpr path::Pos kFaces[] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
        for (auto const& d : kFaces) {
            if (!covers(p + d)) return false;
            if (mOpen[index(p + d)]) return false;
        }
        return true;
    }

private:
    [[nodiscard]] int    side() const { return 2 * mReach + 1; }
    [[nodiscard]] size_t index(path::Pos p) const {
        return ((size_t)(p.x - mFeet.x + mReach) * side() + (size_t)(p.y - mFeet.y + mReach)) * side() + (size_t)(p.z - mFeet.z + mReach);
    }
    path::Pos         mFeet;
    int               mReach;
    std::vector<char> mOpen;
};

// ---- Where a shelter goes (docs/DESIGN.md 5.2, L1) ------------------------------------------------
//
// The cells a shelter closes around a bot with its feet in `f`, in an order where each one has
// something to be placed against: the ground under the four sides (open at a ledge, where the wall
// had nothing under or beside it and that side stayed open; the block the bot stands on is beside
// it), the four sides at the feet and at the head, a corner block for the roof to attach to, the
// roof.
inline std::vector<path::Pos> shelterCells(path::Pos f) {
    return {
        {f.x + 1, f.y - 1, f.z}, {f.x - 1, f.y - 1, f.z}, {f.x, f.y - 1, f.z + 1}, {f.x, f.y - 1, f.z - 1},
        {f.x + 1, f.y, f.z},     {f.x - 1, f.y, f.z},     {f.x, f.y, f.z + 1},     {f.x, f.y, f.z - 1},
        {f.x + 1, f.y + 1, f.z}, {f.x - 1, f.y + 1, f.z}, {f.x, f.y + 1, f.z + 1}, {f.x, f.y + 1, f.z - 1},
        {f.x + 1, f.y + 2, f.z}, {f.x, f.y + 2, f.z},
    };
}

// The cell to build a shelter in: the nearest to `feet` (its own first), on its level or one off it and
// within `reach` blocks, where the bot can stand and where nobody else is in its cells or in the
// ones to close. `taken` says whether a mob or a player other than the bot reaches into a cell: no
// block is placed there (seen: a player a block beside the bot, the shelter left open on that
// side). A shelter never takes the other's cell in: the other may be a zombie.
template <class Taken>
inline std::optional<path::Pos> shelterSpot(path::WorldView const& world, path::Pos feet, Taken const& taken, int reach = 3) {
    using path::CellKind;
    auto roomy = [&](path::Pos p) {
        auto k = world.cell(p).kind;
        return k == CellKind::Air || k == CellKind::Passable;
    };
    auto fits = [&](path::Pos c) {
        auto under = world.cell(c.down()).kind;
        if (!roomy(c) || !roomy(c.up()) || (under != CellKind::Solid && under != CellKind::Partial)) return false;
        if (!(c == feet) && (taken(c) || taken(c.up()))) return false;
        for (auto const& w : shelterCells(c))
            if (taken(w)) return false;
        return true;
    };
    std::optional<path::Pos> best;
    int                      bestD = 0;
    for (int dy : {0, -1, 1})
        for (int dx = -reach; dx <= reach; ++dx)
            for (int dz = -reach; dz <= reach; ++dz) {
                int d = dx * dx + dz * dz + 4 * dy * dy;
                if (best && d >= bestD) continue;
                path::Pos c{feet.x + dx, feet.y + dy, feet.z + dz};
                if (!fits(c)) continue;
                best  = c;
                bestD = d;
            }
    return best;
}

// A block with nothing under it for more than `maxFall` cells, or with a liquid or something that
// burns down there: breaking it drops what it gives, and a bot that stood on it, into a cave (seen:
// stone gathered from the roof of a room six high, three bots of five on its floor, two hurt).
inline bool overDrop(path::WorldView const& world, path::Pos p, int maxFall = 3) {
    using path::CellKind;
    for (int k = 1; k <= maxFall + 1; ++k) {
        auto c = world.cell(p.down(k));
        if (c.kind == CellKind::Water || c.kind == CellKind::Danger) return true;
        if (!path::canOccupy(c)) return false;
    }
    return true;
}

// The world with one block taken out.
struct Without final : path::WorldView {
    path::WorldView const& world;
    path::Pos              gone;
    Without(path::WorldView const& w, path::Pos p) : world(w), gone(p) {}
    path::Cell cell(path::Pos p) const override { return p == gone ? path::Cell{path::CellKind::Air} : world.cell(p); }
};

// ---- Where a job leaves the bot (docs/DESIGN.md 5.2, L1) -------------------------------------------
//
// Whether the bot can get from `feet` to ground at the height `level` on foot: walking, a step up
// of one block, a drop of at most `maxFall`, with nothing broken, placed or swum. What a job that
// dug or climbed is measured by (seen from a client: a gather that ended two blocks down in the
// pit it had dug, another at the bottom of a shaft). Looked at as far as `reach` blocks sideways
// and `maxCells` cells; beyond that nothing is said.
enum class WayOut { Walk, None, Unsettled };

inline char const* toString(WayOut w) { return w == WayOut::Walk ? "walk" : w == WayOut::None ? "none" : "unsettled"; }

inline WayOut wayOut(path::WorldView const& world, path::Pos feet, int level, int reach = 24, int maxCells = 6000, int maxFall = 3) {
    auto room  = [&](path::Pos p) { return path::canOccupy(world.cell(p)) && path::canOccupy(world.cell(p.up())); };
    auto stand = [&](path::Pos p) { return room(p) && path::canStandOn(world.cell(p.down())); };
    if (!stand(feet)) return WayOut::Unsettled; // in the air, in water: not something to walk from
    std::unordered_set<path::Pos, path::PosHash> seen{feet};
    std::vector<path::Pos>                       todo{feet};
    bool                   cut = false;
    auto                   visit = [&](path::Pos q) {
        if (seen.count(q)) return;
        if (std::abs(q.x - feet.x) > reach || std::abs(q.z - feet.z) > reach || (int)seen.size() >= maxCells) {
            cut = true;
            return;
        }
        seen.insert(q);
        todo.push_back(q);
    };
    static constexpr path::Pos kSides[] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}};
    while (!todo.empty()) {
        auto p = todo.back();
        todo.pop_back();
        if (p.y == level) return WayOut::Walk;
        for (auto const& d : kSides) {
            auto q = p + d;
            if (stand(q)) visit(q);
            else if (room(q)) { // a drop: the column under it is free down to a floor
                for (int k = 1; k <= maxFall; ++k) {
                    if (!path::canOccupy(world.cell(q.down(k)))) break;
                    if (path::canStandOn(world.cell(q.down(k + 1)))) {
                        visit(q.down(k));
                        break;
                    }
                }
            } else if (stand(q.up()) && path::canOccupy(world.cell(p.up(2)))) visit(q.up()); // a step up, the head clear
        }
    }
    return cut ? WayOut::Unsettled : WayOut::None;
}

// Whether a bot that has taken the block at `p`, and stands where its drop lies to pick it up, can
// still walk to ground at the height `level`. No: there is no room to stand there (a block taken
// from under a cover), or no way up on foot from there (the second block down a shaft). Where the
// look does not reach, nothing is known and it is not held against the block.
inline bool keepsWayOut(path::WorldView const& world, path::Pos p, int level, int reach = 10, int maxCells = 500) {
    Without   after(world, p);
    path::Pos at = p;
    for (int k = 0; k < 4 && path::canOccupy(after.cell(at.down())); ++k) at = at.down();
    if (path::canOccupy(after.cell(at.down()))) return false;            // the drop is gone down a hole
    if (!path::canOccupy(after.cell(at.up()))) return false;             // no room over it
    if (!path::canStandOn(after.cell(at.down()))) return false;          // it lies in a liquid
    return wayOut(after, at, level, reach, maxCells) != WayOut::None;
}

} // namespace karakuri
