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

#include <cmath>
#include <string>
#include <string_view>
#include <vector>

namespace karakuri {

struct ThreatProfile {
    bool ranged{false};   // shoots: counts as a threat from farther away
    bool explodes{false}; // kept away from, never fought, never counted among the threats (a creeper)
    bool keepsUp{false};  // runs as fast as a sprinting bot: fleeing only trades hits for nothing
    bool deadly{false};   // kills from full health in three hits once it is after the bot (an enderman)
};

// `type` is the entity type without the minecraft: namespace.
inline ThreatProfile profileOf(std::string_view type) {
    ThreatProfile p;
    // Substrings on purpose: wither_skeleton and the like shoot or throw too.
    for (std::string_view r : {"skeleton", "stray", "bogged", "pillager", "witch", "blaze", "ghast", "evoker"})
        if (type.find(r) != std::string_view::npos) p.ranged = true;
    p.explodes = type == "creeper";
    p.keepsUp  = type == "spider" || type == "cave_spider";
    p.deadly   = type == "enderman";
    return p;
}

// A monster hostile to the bot (a calm enderman or zombie pigman is not listed).
struct SeenMonster {
    std::string type;           // without the minecraft: namespace
    float       x{0}, y{0}, z{0}; // its feet
    bool        sees{false};    // has a line of sight to the bot's eyes (checked within 16 blocks; creepers within 20)
    bool        fusing{false};  // a creeper about to explode
    bool        after{false};   // the bot is its target
    // It is coming, or will be in a moment: after the bot already, or able to see it. A zombie sealed
    // in a cave under the bot is neither, and is within 16 blocks on any night; one summoned 3 blocks
    // away takes a second to pick its target, and a dig-in started in that second lost the race.
    [[nodiscard]] bool coming() const { return after || sees; }
};

struct Observation {
    float health{20};
    float hunger{20};
    bool  hasFood{false};
    bool  armed{false};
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
};

struct Senses {
    float melee{6};    // a monster this close can hurt the bot...
    float ranged{14};  // ...one that shoots, from here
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
    b.hasFood        = o.hasFood;
    b.armed          = o.armed;
    b.ticksSinceHurt = o.ticksSinceHurt;
    b.submerged      = o.submerged;
    b.air            = o.air;
    if (o.enclosed) return b; // a monster outside a closed shelter or hole cannot reach the bot

    float nearest = 1e30f;
    for (auto const& m : o.monsters) {
        auto p = profileOf(m.type);
        if (p.explodes) {
            float d = detail::dist(o.feetX, o.feetY, o.feetZ, m);
            if (m.sees && d <= s.creeper && d <= b.creeper) {
                b.creeper       = d;
                b.creeperFusing = m.fusing;
            }
            continue;
        }
        float d = detail::dist(o.eyeX, o.eyeY, o.eyeZ, m);
        if (p.deadly && d <= s.deadly) b.deadly = true;
        if (d > (p.ranged ? s.ranged : s.melee)) continue;
        ++b.threats;
        if (d < nearest) {
            nearest   = d;
            b.keepsUp = p.keepsUp;
        }
    }
    b.threatNear = b.threats > 0;
    for (auto const& m : o.monsters)
        if (m.coming() && std::abs(m.x - o.eyeX) <= 16 && std::abs(m.y - o.eyeY) <= 8 && std::abs(m.z - o.eyeZ) <= 16) b.pursued = true;
    return b;
}

// What a flee runs from: every monster within 16 blocks sideways and 8 up or down, seen or not.
struct FleeView {
    std::vector<Threat> threats;       // creepers weigh double
    float               nearest{1e9f}; // horizontal distance to the nearest
    float               pursuer{1e9f}; // ...to the nearest that is walking up: the one a dig-in races
    float               creeper{1e9f}; // 3D distance from the feet to the nearest creeper
};

inline FleeView fleeView(Observation const& o) {
    FleeView v;
    for (auto const& m : o.monsters) {
        if (std::abs(m.x - o.eyeX) > 16 || std::abs(m.y - o.eyeY) > 8 || std::abs(m.z - o.eyeZ) > 16) continue;
        bool isCreeper = profileOf(m.type).explodes;
        v.threats.push_back({m.x, m.z, isCreeper ? 2.0f : 1.0f});
        float flat = std::hypot(o.eyeX - m.x, o.eyeZ - m.z);
        v.nearest  = std::min(v.nearest, flat);
        // One that shoots does not have to arrive: running for room from it only gives it time
        // (seen: five arrows in 30 s of running, and no dig-in), and the hole stops its arrows.
        if (m.coming() && !profileOf(m.type).ranged) v.pursuer = std::min(v.pursuer, flat);
        if (isCreeper) v.creeper = std::min(v.creeper, detail::dist(o.feetX, o.feetY, o.feetZ, m));
    }
    return v;
}

} // namespace karakuri
