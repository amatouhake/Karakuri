#pragma once

// What a bot perceives in one tick, as plain data (docs/DESIGN.md 5.5 "snapshot"). The mod fills it
// from the game once per tick; the reflexes, the flee, status reports and the decision log all read
// this one summary, so they cannot disagree about what is near. Deriving the reflex input from it is
// pure and unit tested.
//
// Which monsters matter how is a table (profileOf), not code spread over the mod: a new monster
// gets a row.

#include "core/Flee.h"
#include "core/Reflex.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace karakuri {

inline constexpr float kWalkPace = 2.6f; // a zombie's or a creeper's, which digInRoom (Reflex.h) reckons with

struct ThreatProfile {
    bool ranged{false};   // shoots: counts as a threat from farther away
    bool explodes{false}; // kept away from, never fought, never counted among the threats (a creeper)
    bool keepsUp{false};  // runs as fast as a sprinting bot: fleeing only trades hits for nothing
    bool deadly{false};   // kills from full health in three hits once it is after the bot (an enderman)
    // Left to the job made for it: neither run from nor fought by the reflexes (the dragon flies,
    // so running opens no gap, and the fight reflex chased it until it got away, 13 times in a fight).
    bool ownJob{false};
    // Hits for 1 and comes in swarms from a spawner or a block it hides in (a silverfish in the
    // stronghold's portal room): fought when it hurts, never counted toward being outnumbered. Three
    // of them sent a bot in diamond armor running from the portal it was walking into.
    bool weak{false};
    // Shoots fireballs a raised shield stops, and shows when it is about to (a blaze, a ghast): the
    // shield goes up while one that sees the bot charges.
    bool shootsFire{false};
    // Only shoots arrows, and dies to three blows (a skeleton): one near is better struck than run from.
    bool archer{false};
    // Hits hard and only in hand, and walks up to do it (a wither skeleton): shot as it comes.
    bool shotFirst{false};
    // ...and two of its blows take 10 through iron: run from sooner when it is in reach.
    bool hitsHard{false};
    float pace{kWalkPace}; // blocks a second it closes at
};

// `type` is the entity type without the minecraft: namespace.
inline ThreatProfile profileOf(std::string_view type) {
    ThreatProfile p;
    // Substrings on purpose: the variants shoot or throw too. Not a wither skeleton: it only strikes
    // (15 of 15 of its hits seen were in hand), and counted among the shooters a flee neither raced it
    // for room nor kept from digging in beside it (seen: struck from 16 to dead at a fortress).
    for (std::string_view r : {"skeleton", "stray", "bogged", "pillager", "witch", "blaze", "ghast", "evoker"})
        if (type.find(r) != std::string_view::npos) p.ranged = true;
    if (type == "wither_skeleton") p.ranged = false;
    // Four dig-ins begun with one 5.6 to 7.4 blocks off each lost to it, 1.0 to 1.5 s later.
    if (type == "wither_skeleton") p.pace = 3.5f;
    p.explodes = type == "creeper";
    p.keepsUp  = type == "spider" || type == "cave_spider";
    p.deadly   = type == "enderman";
    p.ownJob   = type == "ender_dragon";
    p.weak     = type == "silverfish" || type == "endermite";
    p.shootsFire = type == "blaze" || type == "ghast";
    p.shotFirst = type == "wither_skeleton";
    p.hitsHard  = type == "wither_skeleton";
    p.archer   = type == "skeleton" || type == "stray" || type == "bogged";
    return p;
}

// A monster hostile to the bot (a calm enderman or zombie pigman is not listed).
struct SeenMonster {
    std::string type;           // without the minecraft: namespace
    float       x{0}, y{0}, z{0}; // its feet
    bool        sees{false};    // has a line of sight to the bot's eyes (checked within 16 blocks; creepers within 20)
    bool        fusing{false};  // a creeper about to explode
    bool        after{false};   // the bot is its target
    bool        charging{false}; // a blaze or a ghast about to shoot its fireballs
    // It is coming, or will be in a moment: after the bot already, or able to see it. A zombie sealed
    // in a cave under the bot is neither, and is within 16 blocks on any night; one summoned 3 blocks
    // away takes a second to pick its target, and a dig-in started in that second lost the race.
    [[nodiscard]] bool coming() const { return after || sees; }
};

// A lingering cloud that hurts whoever stands in it (the dragon's breath, a lingering potion).
struct SeenCloud {
    float x{0}, y{0}, z{0}; // its centre on the ground
    float radius{3};
};

// Something flying at the bot that leaves a cloud where it lands (the dragon's fireball).
struct SeenFireball {
    float x{0}, y{0}, z{0};
    float vx{0}, vy{0}, vz{0}; // blocks a tick
};

struct Observation {
    float health{20};
    float hunger{20};
    bool  heals{true}; // the world's natural regeneration is on
    bool  hasFood{false};
    bool  armed{false};
    bool  bow{false};              // a bow, and arrows for it
    int   armor{0};                // armor points worn (20: all diamond, 15: all iron)
    bool  enclosed{false};         // closed in with no monster inside: nothing can reach the bot
    int   ticksSinceHurt{100000};  // by an entity
    float eyeX{0}, eyeY{0}, eyeZ{0};
    float feetX{0}, feetY{0}, feetZ{0};
    bool  inWater{false};
    bool  submerged{false};        // the eyes are under water: the one test the surface reflex and the idle bot use
    int   air{300};                // ticks of air left (the game's supply: 300 full, drowning damage at 0)
    // Hazards no reflex acts on yet; recorded so the decision log shows them before a death.
    bool  onFire{false};
    float fallDistance{0};
    std::vector<SeenMonster> monsters; // within 64 blocks
    std::vector<SeenCloud>   clouds;   // within 16 blocks
    std::vector<SeenFireball> fireballs; // within 64 blocks
    std::vector<SeenFireball> shots;     // a blaze's or a ghast's fireballs within 16 blocks: a raised shield stops them
};

// Nearer than this a monster that shoots hits in hand too (a blaze came up to a blocking bot and did).
inline constexpr float kInHand = 3.0f;

// Hit by an entity within this many ticks, a bot closed in is not taken to be out of reach.
inline constexpr int kStruckInHole = 40;

// The smallest arc (degrees) that holds all these directions (degrees): 360 less the widest gap between them.
inline float arcSpan(std::vector<float> deg) {
    if (deg.size() < 2) return 0.0f;
    for (auto& d : deg) d = std::fmod(std::fmod(d, 360.0f) + 360.0f, 360.0f);
    std::sort(deg.begin(), deg.end());
    float gap = deg.front() + 360.0f - deg.back();
    for (size_t i = 1; i < deg.size(); ++i) gap = std::max(gap, deg[i] - deg[i - 1]);
    return 360.0f - gap;
}

// How near a charging blaze or ghast that sees the bot raises the shield (sight is checked within 16).
inline constexpr float kChargeSeen = 16.0f;

// Whether a shot (a blaze's fireball) will pass within `reach` of the middle of the body within
// `ticks`: a blaze 6 blocks off took bots in iron from 20 to a median of 9 in 20 s, and none of five
// sneaking behind a shield facing it was hurt.
inline bool shotAt(Observation const& o, float reach = 1.5f, int ticks = 20) {
    for (auto const& f : o.shots) {
        float v2 = f.vx * f.vx + f.vy * f.vy + f.vz * f.vz;
        if (v2 < 1e-6f) continue;
        float dx = o.feetX - f.x, dy = o.feetY + 0.9f - f.y, dz = o.feetZ - f.z;
        float t  = (dx * f.vx + dy * f.vy + dz * f.vz) / v2;
        if (t <= 0 || t > (float)ticks) continue;
        float px = f.x + f.vx * t - o.feetX, py = f.y + f.vy * t - o.feetY - 0.9f, pz = f.z + f.vz * t - o.feetZ;
        if (px * px + py * py + pz * pz <= reach * reach) return true;
    }
    return false;
}

// How far a fireball's cloud reaches from where it lands: its radius (6 in all 34 seen) and the
// margin inCloud gives a cloud. A bot that ran only 4 blocks from the landing was in the cloud once
// it lay there, and had to run out through it (seen: dead in 4 s from 14 health).
inline constexpr float kFireballCloud = 7.0f;

// Where a fireball passes closest to the feet within `ticks`, when that is within `reach`: the cloud
// it leaves lands there. Run from before it lands: inside one, each hit knocks the bot back into it
// (seen: a block forward and a block back every second, and dead in 4 s through diamond armor).
struct Incoming {
    float x{0}, z{0};
};
inline std::optional<Incoming> incomingFireball(Observation const& o, float reach = kFireballCloud, int ticks = 60) {
    std::optional<Incoming> best;
    float                   bestD = reach;
    for (auto const& f : o.fireballs) {
        float v2 = f.vx * f.vx + f.vy * f.vy + f.vz * f.vz;
        if (v2 < 1e-6f) continue;
        float dx = o.feetX - f.x, dy = o.feetY + 0.9f - f.y, dz = o.feetZ - f.z;
        float t  = std::clamp((dx * f.vx + dy * f.vy + dz * f.vz) / v2, 0.0f, (float)ticks);
        float px = f.x + f.vx * t, py = f.y + f.vy * t, pz = f.z + f.vz * t;
        float d  = std::sqrt((o.feetX - px) * (o.feetX - px) + (o.feetY + 0.9f - py) * (o.feetY + 0.9f - py) + (o.feetZ - pz) * (o.feetZ - pz));
        if (t > 0 && d < bestD) {
            bestD = d;
            best  = Incoming{px, pz};
        }
    }
    return best;
}

// Which way out of the clouds, and away from where a fireball is about to land: the usable option
// farthest clear of all of them, past their edge. Walked straight at, not pathed: every hit knocks
// the bot about, and a path whose next step is no longer under it is thrown away. Never toward the
// dragon while another way is open: each hit knocks the bot away from it, back into the cloud. The
// sitting one breathes away from its body, so the nearest edge is often across the portal under it
// (seen: four bots held in place there until dead, 3 a hit); and a bot running from a fireball's
// cloud toward one 24 blocks off and more went a block a second, its way picked anew every second,
// and died.
inline std::optional<size_t> cloudEscape(Observation const& o, std::vector<FleeOption> const& options) {
    struct Area {
        float x, z, r;
    };
    std::vector<Area> areas;
    for (auto const& c : o.clouds) areas.push_back({c.x, c.z, c.radius + 1.0f});
    if (auto f = incomingFireball(o)) areas.push_back({f->x, f->z, kFireballCloud});
    if (areas.empty()) return std::nullopt;
    SeenMonster const* dragon = nullptr;
    for (auto const& m : o.monsters)
        if (profileOf(m.type).ownJob) dragon = &m;
    std::optional<size_t> best;
    float                 bestClear = -1e9f;
    for (size_t i = 0; i < options.size(); ++i) {
        if (!options[i].usable) continue;
        float clear = 1e9f;
        for (auto const& a : areas) clear = std::min(clear, std::hypot(options[i].x - a.x, options[i].z - a.z) - a.r);
        if (dragon && (options[i].x - o.feetX) * (dragon->x - o.feetX) + (options[i].z - o.feetZ) * (dragon->z - o.feetZ) > 0) clear -= 1000.0f;
        if (clear > bestClear) {
            bestClear = clear;
            best      = i;
        }
    }
    return best;
}

// Whether a cloud hurts feet at height `y`: well over and under it too. One 4.5 blocks over the
// feet hurt (five bots in a dip under one, one of them killed), and one 3.5 under them (a bot
// bridging over one).
inline bool cloudReaches(SeenCloud const& c, float y) { return y >= c.y - 5.0f && y <= c.y + 4.0f; }

// Whether the feet are in a cloud, or at its edge: it reaches a little farther than its radius
// (the body is 0.6 wide), and the bot was hurt standing still beside a dragon's breath it did not
// see (seen: full diamond armor gone in 24 s).
// `margin` more: near enough that a flee out of it is not over yet.
inline bool inCloud(Observation const& o, float margin = 0) {
    for (auto const& c : o.clouds)
        if (std::hypot(o.feetX - c.x, o.feetZ - c.z) <= c.radius + 1.0f + margin && cloudReaches(c, o.feetY)) return true;
    return false;
}

// How far a straight way on the ground from (fx,fz) to (tx,tz) at height y keeps from the edge of
// every cloud that would hurt there (the margin inCloud gives it included): below 0 when the way
// crosses one. A walk to a place beside the sitting dragon went straight through its breath.
inline float cloudClearance(Observation const& o, float fx, float fz, float tx, float tz, float y) {
    float clear = 1e9f;
    float dx = tx - fx, dz = tz - fz, len2 = dx * dx + dz * dz;
    for (auto const& c : o.clouds) {
        if (!cloudReaches(c, y)) continue;
        float t = len2 > 1e-6f ? std::clamp(((c.x - fx) * dx + (c.z - fz) * dz) / len2, 0.0f, 1.0f) : 0.0f;
        clear   = std::min(clear, std::hypot(fx + dx * t - c.x, fz + dz * t - c.z) - (c.radius + 1.0f));
    }
    return clear;
}

inline constexpr int kArmorAgainstDeadly = 15; // all iron
inline constexpr float kCreeperBeside = 2.5f;   // a creeper this near counts, seen or not

struct Senses {
    float melee{6};    // a monster this close can hurt the bot...
    float ranged{14};  // ...one that shoots, from here
    // ...and from here when the bot is armed and goes for it: a skeleton shot an armed bot ten times from
    // 14.7 to 15.3 blocks. Not for an unarmed one, which only runs: counted to 16 it ran on in the open
    // instead of digging in (pack_unarmed: one dead and one at 4 in 20, against none on 14).
    float rangedArmed{16};
    float creeper{20}; // past where the creeper reflex lets go (16)
    float deadly{64};  // an angry enderman teleports back to its target: it lost the bot at 24 blocks and returned
};

namespace detail {
inline float dist(float ax, float ay, float az, SeenMonster const& m) {
    return std::sqrt((ax - m.x) * (ax - m.x) + (ay - m.y) * (ay - m.y) + (az - m.z) * (az - m.z));
}
} // namespace detail

// What the reflex arbiter decides on. Distances to threats are from the eyes, to a creeper from the
// feet in 3D (one in a cave below still blasts); only creepers that see the bot count (none lit its
// fuse at a walled-in bot).
inline BodyState bodyState(Observation const& o, Senses const& s = {}) {
    BodyState b;
    b.health         = o.health;
    b.hunger         = o.hunger;
    b.heals          = o.heals;
    b.hasFood        = o.hasFood;
    b.armed          = o.armed;
    b.armored        = o.armor >= kArmorAgainstDeadly;
    b.ticksSinceHurt = o.ticksSinceHurt;
    b.submerged      = o.submerged;
    b.air            = o.air;
    b.inCloud        = inCloud(o);
    b.cloudNear      = inCloud(o, 3.0f);
    b.inCloud        = b.inCloud || incomingFireball(o).has_value();
    b.fireball       = shotAt(o);
    for (auto const& m : o.monsters)
        if (m.charging && m.sees && detail::dist(o.eyeX, o.eyeY, o.eyeZ, m) <= kChargeSeen) b.fireball = true;
    // A monster outside a closed shelter or hole cannot reach the bot, unless one just did: an
    // enderman struck a bot dug in from beside its hole four times, while the reflexes counted no
    // threat and it rested, and killed it (VALIDATION.md 2026-12-10).
    if (o.enclosed && o.ticksSinceHurt > kStruckInHole) return b;

    float nearest = 1e30f;
    std::vector<float> shooters; // the directions of those counted that shoot from out of reach
    // ...and only of those whose shots a raised shield is for (the block reflex rises for fireballs, not arrows).
    bool               allShoot = true, allRanged = true, allArchers = true;
    for (auto const& m : o.monsters) {
        auto p = profileOf(m.type);
        if (p.ownJob) continue;
        if (p.explodes) {
            float d = detail::dist(o.feetX, o.feetY, o.feetZ, m);
            // One right beside the bot whether it sees it or not: in a shaft its sight came and went
            // every 7 ticks, the flee stopped each time, and after 13 s it blew (20 health to 2 in
            // diamond armor).
            if ((m.sees || d <= kCreeperBeside) && d <= s.creeper && d <= b.creeper) {
                b.creeper       = d;
                b.creeperFusing = m.fusing;
            }
            continue;
        }
        float d = detail::dist(o.eyeX, o.eyeY, o.eyeZ, m);
        // Deadly to a bot in little armor; all iron or better takes most of each hit (an enderman's 7
        // comes down to about 2 in diamond), and in the End, where endermen are everywhere, running
        // from every angry one left no time to fight.
        if (p.deadly && d <= s.deadly && o.armor < kArmorAgainstDeadly) b.deadly = true;
        if (p.shotFirst && o.bow && m.after && m.sees && d <= s.ranged) b.toShoot = true;
        // One that shoots, from farther than a hand reaches only if it sees the bot: three skeletons
        // in the stronghold's next halls, behind stone, made a bot in diamond armor run at full health.
        if (d > (p.ranged && m.sees ? (o.armed ? s.rangedArmed : s.ranged) : s.melee)) continue;
        b.threatNear = true;
        if (p.weak) continue;
        allRanged = allRanged && p.ranged;
        allArchers = allArchers && p.archer;
        if (p.hitsHard && d <= kInHand) b.hardHit = true;
        if (!p.ranged || d <= kInHand) {
            b.melee  = std::min(b.melee, d);
            allShoot = false;
        } else if (!p.shootsFire) {
            allShoot = false;
        } else {
            shooters.push_back(std::atan2(m.z - o.eyeZ, m.x - o.eyeX) * 57.29578f);
        }
        ++b.threats;
        if (d < nearest) {
            nearest   = d;
            b.keepsUp = p.keepsUp;
        }
    }
    if (allShoot && !shooters.empty()) b.shotArc = arcSpan(shooters);
    b.onlyShooters = allRanged && b.threats > 0;
    b.onlyArchers  = allArchers && b.threats > 0;
    for (auto const& m : o.monsters)
        if (m.coming() && !profileOf(m.type).ownJob && std::abs(m.x - o.eyeX) <= 16 && std::abs(m.y - o.eyeY) <= 8 && std::abs(m.z - o.eyeZ) <= 16) b.pursued = true;
    return b;
}

// What a flee runs from: every monster within 16 blocks sideways and 8 up or down, seen or not.
struct FleeView {
    std::vector<Threat> threats;       // creepers weigh double
    float               nearest{1e9f}; // horizontal distance to the nearest
    float               pursuer{1e9f}; // ...to the nearest that is walking up: the one a dig-in races (one faster than a zombie counts nearer)
    float               creeper{1e9f}; // 3D distance from the feet to the nearest creeper
    int                 monsters{0};   // of the threats, monsters (not clouds or a fireball's landing)
    float               blaze{1e9f};   // ...and to the nearest blaze in sight, which strikes as well as shoots
};

inline FleeView fleeView(Observation const& o) {
    FleeView v;
    for (auto const& m : o.monsters) {
        if (std::abs(m.x - o.eyeX) > 16 || std::abs(m.y - o.eyeY) > 8 || std::abs(m.z - o.eyeZ) > 16) continue;
        if (profileOf(m.type).ownJob) continue;
        bool isCreeper = profileOf(m.type).explodes;
        v.threats.push_back({m.x, m.z, isCreeper ? 2.0f : 1.0f});
        ++v.monsters;
        float flat = std::hypot(o.eyeX - m.x, o.eyeZ - m.z);
        v.nearest  = std::min(v.nearest, flat);
        if (m.type == "blaze" && m.sees) v.blaze = std::min(v.blaze, flat);
        // One that shoots does not have to arrive: running for room from it only gives it time
        // (seen: five arrows in 30 s of running, and no dig-in), and the hole stops its arrows.
        if (auto p = profileOf(m.type); m.coming() && !p.ranged)
            v.pursuer = std::min(v.pursuer, p.pace > kWalkPace ? std::max(0.0f, flat - 2.0f) * kWalkPace / p.pace : flat); // it strikes from 2 off
        if (isCreeper) v.creeper = std::min(v.creeper, detail::dist(o.feetX, o.feetY, o.feetZ, m));
    }
    // A cloud is run out of like a creeper is kept away from: the way out keeps clear of it, and of
    // its edge.
    for (auto const& c : o.clouds) v.threats.push_back({c.x, c.z, 2.0f});
    if (auto f = incomingFireball(o)) v.threats.push_back({f->x, f->z, 2.0f});
    return v;
}

} // namespace karakuri
