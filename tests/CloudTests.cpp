// Tests for clouds that hurt (the dragon's breath): seen in the observation, run out of by the flee.

#include "core/Observation.h"
#include "core/Reflex.h"

#include <cmath>

void check(bool ok, char const* what);

void cloudTests() {
    using namespace karakuri;
    Observation o;
    o.feetX = 0, o.feetY = 64, o.feetZ = 0;
    o.eyeX = 0, o.eyeY = 65.6f, o.eyeZ = 0;
    o.clouds.push_back({2.5f, 64, 0, 2});
    check(inCloud(o), "cloud: at its edge counts");
    check(bodyState(o).inCloud, "cloud: in the body state");
    o.clouds[0].x = 5;
    check(!inCloud(o), "cloud: a few blocks off does not");
    o.clouds[0].x = 1;
    o.clouds[0].y = 70;
    check(!inCloud(o), "cloud: one on a ledge above does not");
    o.clouds[0].y = 67.5f;
    check(inCloud(o), "cloud: one a block and a half over the head does");
    o.clouds[0].y = 68.5f;
    check(inCloud(o), "cloud: one 4.5 blocks over the feet does (seen: bots hurt there, five times)");

    o.clouds[0].y = 64;
    ReflexArbiter r;
    check(r.choose(bodyState(o)) == Reflex::Flee, "cloud: run out at full health");
    check(!fleeView(o).threats.empty(), "cloud: the flee runs from it");
    check(fleeView(o).monsters == 0, "cloud: but it is no monster (nothing to dig in from)");
    o.clouds.clear();
    check(r.choose(bodyState(o)) == Reflex::None, "cloud: out of it and healthy, the flee ends");

    o.health = 20;
    o.clouds.push_back({0, 64, 0, 3});
    r.choose(bodyState(o));
    o.clouds.clear();
    o.health = 6;
    o.monsters.push_back({"zombie", 3, 64, 0, true, false, true});
    check(r.choose(bodyState(o)) == Reflex::Flee, "cloud: out of it, low and a zombie near, still fleeing");

    Observation w;
    w.feetY = 64;
    check(cloudClearance(w, 0, 0, 10, 0, 64) > 1e8f, "clearance: no cloud, all clear");
    w.clouds.push_back({5, 64, 0, 2});
    check(cloudClearance(w, 0, 0, 10, 0, 64) < 0, "clearance: a way straight through a cloud crosses it");
    check(std::abs(cloudClearance(w, 0, 6, 10, 6, 64) - 3) < 1e-3f, "clearance: a way 6 blocks past its middle keeps 3 from its edge");
    check(std::abs(cloudClearance(w, 0, 0, 0, 0, 64) - 2) < 1e-3f, "clearance: a spot 5 from its middle keeps 2 from its edge");
    check(cloudClearance(w, 0, 0, 10, 0, 75) > 1e8f, "clearance: one far under the way does not count");
    check(cloudClearance(w, 0, 0, 10, 0, 59.5f) < 0, "clearance: one 4.5 over the way does");
}

void cloudHysteresisTests() {
    using namespace karakuri;
    Observation o;
    o.feetX = 0, o.feetY = 64, o.feetZ = 0;
    o.eyeX = 0, o.eyeY = 65.6f, o.eyeZ = 0;
    o.clouds.push_back({0, 64, 0, 2});
    ReflexArbiter r;
    check(r.choose(bodyState(o)) == Reflex::Flee, "cloud hysteresis: in it, fleeing");
    o.feetX = o.eyeX = 4.5f; // out of it (2 + 1), within 3 more
    check(r.choose(bodyState(o)) == Reflex::Flee, "cloud hysteresis: just out, still fleeing");
    o.feetX = o.eyeX = 7.0f;
    check(r.choose(bodyState(o)) == Reflex::None, "cloud hysteresis: 3 blocks clear, over");
    o.feetX = o.eyeX = 4.5f;
    check(r.choose(bodyState(o)) == Reflex::None, "cloud hysteresis: near one again but not in it, no new flee");
}

void fireballTests() {
    using namespace karakuri;
    Observation o;
    o.feetX = 0, o.feetY = 64, o.feetZ = 0;
    o.eyeX = 0, o.eyeY = 65.6f, o.eyeZ = 0;
    o.fireballs.push_back({20, 80, 0, -1, -0.8f, 0}); // comes down on the bot in 20 ticks
    auto in = incomingFireball(o);
    check(in && std::abs(in->x) < 1.5f, "fireball: one on its way at the bot is seen, landing near it");
    check(bodyState(o).inCloud, "fireball: run from before it lands");
    o.fireballs[0].vx = 1; // flying away
    check(!incomingFireball(o), "fireball: one flying away is not");
    o.fireballs[0] = {20, 80, 20, -1, -0.8f, 0}; // passes 20 blocks to the side
    check(!incomingFireball(o), "fireball: one passing far to the side is not");
    // Its cloud is 6 blocks across the middle (all 34 seen): one landing 6 off still covers the bot.
    o.fireballs[0] = {20, 80, 6, -1, -0.8f, 0};
    check(incomingFireball(o).has_value(), "fireball: one landing 6 blocks off is run from");
    auto ring = fleeRing(0, 0, 10, 16);
    auto out  = cloudEscape(o, ring);
    auto land = incomingFireball(o);
    check(out && land && std::hypot(ring[*out].x - land->x, ring[*out].z - land->z) > kFireballCloud,
          "fireball: run to past where its cloud reaches");

    o.fireballs.clear();
    o.clouds.push_back({1, 64, 0, 3}); // the bot is in it, a little west of the middle
    auto options = fleeRing(0, 0, 6, 16);
    auto pick    = cloudEscape(o, options);
    check(pick && options[*pick].x < -5.0f, "escape: straight away from the cloud's middle");
    options[*pick].usable = false;
    for (auto& op : options)
        if (op.x < -5.0f) op.usable = false;
    auto next = cloudEscape(o, options);
    check(next && options[*next].x < 0, "escape: the open side nearest that, where straight back is no ground");
    // The sitting dragon breathes away from its body, so the quickest way out is often toward it:
    // across the portal, against the knockback of each hit (seen: four bots died that way).
    o.clouds = {{-1, 64, 0, 3}};
    o.monsters.push_back({"ender_dragon", 8, 64, 0});
    options = fleeRing(0, 0, 6, 16);
    auto away = cloudEscape(o, options);
    check(away && options[*away].x < 0, "escape: away from the dragon even through more of the cloud");
    for (auto& op : options)
        if (op.x < 0) op.usable = false;
    auto toward = cloudEscape(o, options);
    check(toward && options[*toward].x > 0, "escape: toward the dragon when nothing else is open");
    // Each hit's knockback pushes away from the dragon wherever it is: a bot running from a
    // fireball's cloud toward one 30 blocks off went a block a second, and died.
    o.monsters[0].x = 40;
    options         = fleeRing(0, 0, 6, 16);
    auto far        = cloudEscape(o, options);
    check(far && options[*far].x < 0, "escape: away from a dragon far off too");
    o.monsters.clear();
    o.clouds.clear();
    check(!cloudEscape(o, options), "escape: nothing to escape");
}
