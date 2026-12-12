// Unit tests for the pure core (no game types). Run: xmake build KarakuriTests && xmake run KarakuriTests

#include "core/ToolChoice.h"
#include "core/BlockMatch.h"
#include "core/Crafting.h"
#include "core/Deaths.h"
#include "core/Events.h"
#include "core/HuntGround.h"
#include "core/Danger.h"
#include "core/Flee.h"
#include "core/Gaze.h"
#include "core/Inventory.h"
#include "core/Job.h"
#include "core/Observation.h"
#include "core/Pack.h"
#include "core/Reflex.h"
#include "core/Scaffold.h"

#include <cmath>
#include <cstdio>

void pathfinderTests();
void pocketTests();
void areaTests();
void farmTests();
void obtainTests();
void menuTests();
void nicheTests();
void prospectTests();
void portalTests();
void strongholdTests();
void ballisticsTests();
void cloudTests();
void arrowPathTests();
void highArcTests();
void cloudHysteresisTests();
void fireballTests();
void ledgeTests();
void wayUpTests();

namespace {
int gFailures = 0;
}

void check(bool ok, char const* what) {
    if (!ok) {
        ++gFailures;
        std::printf("FAIL: %s\n", what);
    }
}

namespace {

using namespace karakuri;

void progressWatch() {
    check(!resumeNow(true, 5000, 5000), "resume: not at night");
    check(!resumeNow(false, 5000, kResumeWait - 1) && !resumeNow(false, kResumeWait - 1, 5000), "resume: not before what burns has burnt, nor at once after the stop");
    check(resumeNow(false, kResumeWait, kResumeWait), "resume: by day, half a minute after both");
    check(!resumeNow(false, kResumeWait, 50000, 2) && resumeNow(false, 2 * kResumeWait, 50000, 2) && !resumeNow(false, 15 * kResumeWait, 50000, 5)
              && resumeNow(false, 16 * kResumeWait, 50000, 5),
          "resume: twice as long after every stop");
    ProgressWatch w(3, 0.5);
    w.reset(10);
    check(!w.update(9), "progress resets the window");
    check(!w.update(9), "no gain tick 1");
    check(!w.update(8.8), "gain below minGain is no progress (tick 2)");
    check(w.update(8.8), "stuck after window ticks without progress");
    w.reset(5);
    check(!w.update(5), "reset clears the stuck state");
}

void cooldown() {
    Cooldown c(2);
    check(c.ready(), "cooldown starts ready");
    c.trigger();
    check(!c.ready(), "not ready right after trigger");
    c.tick();
    c.tick();
    check(c.ready(), "ready after its ticks");
}

void reflexEat() {
    ReflexArbiter a;
    BodyState     s;
    s.hasFood = true;
    s.hunger  = 10;
    check(a.choose(s) == Reflex::None, "no eating while fairly fed");
    s.hunger = 6;
    check(a.choose(s) == Reflex::Eat, "eat at the start threshold");
    s.hunger = 12;
    check(a.choose(s) == Reflex::Eat, "keep eating until the stop threshold (hysteresis)");
    s.hunger = 17;
    check(a.choose(s) == Reflex::None, "stop eating at the stop threshold");
    s.hunger  = 2;
    s.hasFood = false;
    check(a.choose(s) == Reflex::None, "cannot eat without food");

    ReflexArbiter b;
    BodyState     h;
    h.hasFood = true;
    h.health  = 8;
    h.hunger  = 15;
    check(b.choose(h) == Reflex::Eat, "low health and under 18 hunger: eat, or health never comes back");
    h.hunger = 17.5f;
    check(b.choose(h) == Reflex::Eat, "...until 18, where it does");
    h.hunger  = 18;
    h.working = true;
    check(b.choose(h) == Reflex::Rest, "at 18 the bot heals by itself: it rests (dug in) rather than going on at 8");
    b.reset();
    h.hunger     = 15;
    h.threatNear = true;
    check(b.choose(h) != Reflex::Eat, "not with a monster in reach");
    h.threatNear = false;
    h.health     = 14;
    check(b.choose(h) == Reflex::Eat, "at 14 too: the way on is long");
    b.reset();
    h.health = 18;
    check(b.choose(h) == Reflex::None, "nor at 18 health: food is not spent on a scratch");
    h.health  = 8;
    h.jobEats = true;
    check(b.choose(h) == Reflex::None, "nor when the job eats for itself (the dragon fight)");

    // Low on health with nothing near and the hunger that heals: rest until 16. A bot whose obtain went
    // on at 9 after a creeper's blast walked down into two skeletons and died.
    ReflexArbiter r;
    BodyState     low;
    low.health  = 9;
    low.hunger  = 20;
    check(r.choose(low) == Reflex::None, "an idle bot does not rest: nothing waits on it");
    low.working = true;
    check(r.choose(low) == Reflex::Rest, "rest below 10 at full hunger");
    low.health = 15;
    check(r.choose(low) == Reflex::Rest, "...until 16");
    low.hunger  = 17;
    low.hasFood = true;
    check(r.choose(low) == Reflex::Eat, "a rest is broken off for a meal");
    low.hunger = 20;
    check(r.choose(low) == Reflex::Rest, "...and goes on after it");
    low.health = 16;
    check(r.choose(low) == Reflex::None, "back to the job at 16");
    low.health = 12;
    check(r.choose(low) == Reflex::None, "12 is no reason to start resting");
    low.health     = 9;
    low.threatNear = true;
    check(r.choose(low) != Reflex::Rest, "not with a monster in reach");
    low.threatNear = false;
    low.hunger     = 16;
    check(r.choose(low) != Reflex::Rest, "nor under 18 hunger, where health does not come back (eating comes first)");
    low.hunger = 20;
    low.heals  = false;
    check(r.choose(low) != Reflex::Rest, "nor where the world does not heal at all: the job would wait for ever");
    low.heals   = true;
    low.jobEats = true;
    check(r.choose(low) == Reflex::None, "nor in a job that sees to its own health (the dragon fight)");
}

void reflexFight() {
    ReflexConfig cfg;
    cfg.fightCalmTicks = 3;
    ReflexArbiter a(cfg);
    BodyState     s;
    s.threatNear = true;
    check(a.choose(s) == Reflex::None, "a nearby mob alone does not start a fight");
    s.ticksSinceHurt = 5;
    check(a.choose(s) == Reflex::Fight, "fight back when hurt with a threat near");
    s.threatNear     = false;
    s.ticksSinceHurt = 500;
    check(a.choose(s) == Reflex::Fight, "calm tick 1 keeps fighting");
    check(a.choose(s) == Reflex::Fight, "calm tick 2 keeps fighting");
    check(a.choose(s) == Reflex::None, "stop after calm ticks");

    s.threatNear     = true;
    s.ticksSinceHurt = 1;
    s.hasFood        = true;
    s.hunger         = 2;
    check(a.choose(s) == Reflex::Fight, "fighting wins over eating");

    ReflexArbiter b;
    BodyState     t;
    t.threatNear     = true;
    t.ticksSinceHurt = 1;
    check(b.choose(t) == Reflex::Fight, "hurt: fight");
    t.ticksSinceHurt = 200;
    check(b.choose(t) == Reflex::Fight, "ten seconds without a blow, the threat still there: fight on");
    t.ticksSinceHurt = 301;
    check(b.choose(t) == Reflex::None, "fifteen: one that cannot be got at; back to the job");
    check(b.choose(t) == Reflex::None, "and not again until it hurts");
    t.ticksSinceHurt = 1;
    check(b.choose(t) == Reflex::Fight, "hurt again: fight again");

    ReflexArbiter c;
    BodyState     u;
    u.toShoot = true;
    check(c.choose(u) == Reflex::Fight, "one that only strikes, coming at a bot with a bow: shot before it has hurt the bot");
    u.threatNear = true;
    check(c.choose(u) == Reflex::Fight, "...and fought once it is there, with no blow taken yet");
    u.toShoot = false, u.threatNear = false;
    for (int i = 0; i < 50; ++i) c.choose(u);
    check(c.choose(u) == Reflex::None, "...and no longer once it is gone");
}

void events() {
    EventLog log(3);
    log.push({.bot = "a", .kind = "job_started", .jobId = 1});
    log.push({.bot = "b", .kind = "hurt"});
    auto id3 = log.push({.bot = "a", .kind = "job_finished", .jobId = 1, .state = "done"});
    check(id3 == 3 && log.lastId() == 3, "event ids count up");
    auto onlyA = log.since(0, [](Event const& e) { return e.bot == "a"; });
    check(onlyA.size() == 2 && onlyA[1].state == "done", "filter by bot");
    log.push({.bot = "c", .kind = "died"});
    check(log.since(0).size() == 3 && log.since(0).front().id == 2, "capacity drops the oldest");
    auto none = log.wait(4, std::chrono::milliseconds(10));
    check(none.empty(), "wait times out with nothing new");
    auto got = log.wait(3, std::chrono::milliseconds(10));
    check(got.size() == 1 && got[0].kind == "died", "wait returns what is already there");
    log.shutdown();
    check(log.wait(4, std::chrono::seconds(5)).empty(), "shutdown wakes waiters");
    check(log.missedSince(0) == 0, "asking for everything kept misses nothing");
    check(log.missedSince(1) == 0 && log.missedSince(2) == 0, "a reader at the oldest kept event missed nothing");
    log.push({.bot = "d", .kind = "hurt"});
    log.push({.bot = "d", .kind = "hurt"});
    check(log.missedSince(1) == 2, "a reader two events behind the oldest kept one is told so");
}

void scaffoldPolicy() {
    check(spendable(5, 8, {}) == 5, "by default a path places plain blocks, not planks");
    check(spendable(0, 8, {}) == 0 && heldBack(0, 8, {}) == 8, "with only planks it places nothing, and says they are held back");
    check(spendable(5, 8, {.planks = true}) == 13, "planks count once allowed");
    check(spendable(5, 0, {.keep = 3}) == 2 && heldBack(5, 0, {.keep = 3}) == 3, "keep holds blocks back");
    check(spendable(2, 0, {.keep = 3}) == 0 && heldBack(2, 0, {.keep = 3}) == 2, "fewer than the reserve: nothing is placed");
    check(spendable(5, 8, {.keep = 64, .planks = true}) == 0, "a large keep places nothing at all");
}

void tickBudget() {
    TickBudget b(1200, 800);
    check(b.take(1, 800) == 800, "one planner gets its full share");
    check(b.take(2, 800) == 800, "and again the next tick");
    check(b.take(2, 800) == 400, "a second in the same tick gets what is left");
    check(b.take(3, 800) == 600 && b.take(3, 800) == 600, "from then on they split the tick evenly");
    check(b.take(3, 800) == 0, "a third that tick finds it spent");
    int sum = b.take(4, 800) + b.take(4, 800) + b.take(4, 800);
    check(sum == 1200, "three split it three ways the tick after");
    check(b.take(9, 50) == 50, "a small request is granted as asked");
}

void inventoryDiff() {
    ItemCounts before{{"minecraft:dirt", 5}, {"minecraft:oak_log", 1}, {"minecraft:stick", 2}};
    ItemCounts after{{"minecraft:dirt", 4}, {"minecraft:oak_log", 3}, {"minecraft:oak_sapling", 1}};
    auto       c = diffCounts(before, after);
    check(c.size() == 4, "diff lists every changed item");
    check(formatChange(c) == "-1 dirt, +2 oak_log, +1 oak_sapling, -2 stick", "diff is sorted and formatted");
    check(diffCounts(before, before).empty(), "no change, empty diff");
}

void crafting() {
    // Wooden pickaxe: 3 planks (any kind) + 2 sticks.
    std::vector<Requirement> pickaxe{{{"oak_planks", "birch_planks"}, 3}, {{"stick"}, 2}};
    auto mixed = allocate(pickaxe, {{"oak_planks", 2}, {"birch_planks", 2}, {"stick", 5}});
    check(mixed.has_value(), "pickaxe: mixed planks are accepted");
    check(mixed && (*mixed)["stick"] == 2 && (*mixed)["oak_planks"] + (*mixed)["birch_planks"] == 3, "pickaxe: takes 3 planks and 2 sticks");
    check(!allocate(pickaxe, {{"oak_planks", 3}, {"stick", 1}}).has_value(), "pickaxe: one stick short");
    check(!allocate(pickaxe, {{"oak_planks", 5}, {"stick", 4}}, 2).has_value(), "two pickaxes need 6 planks");
    check(allocate(pickaxe, {{"oak_planks", 6}, {"stick", 4}}, 2).has_value(), "two pickaxes with enough");

    // A flexible slot must not use up the item a strict slot needs.
    std::vector<Requirement> tricky{{{"coal", "charcoal"}, 1}, {{"coal"}, 1}};
    auto t = allocate(tricky, {{"coal", 1}, {"charcoal", 1}});
    check(t && (*t)["coal"] == 1 && (*t)["charcoal"] == 1, "strict slots are filled first");

    check(craftsFor(5, 4) == 2 && craftsFor(4, 4) == 1 && craftsFor(1, 1) == 1, "crafts needed round up");
}

void reflexFlee() {
    ReflexConfig cfg;
    cfg.fleeCalmTicks = 2;
    ReflexArbiter a(cfg);
    BodyState     s;
    s.threatNear     = true;
    s.ticksSinceHurt = 1;
    s.health         = 10;
    check(a.choose(s) == Reflex::Fight, "healthy and hurt: fight");
    s.health = 6;
    check(a.choose(s) == Reflex::Flee, "low health with a threat: flee, even mid-fight");
    s.health = 9;
    check(a.choose(s) == Reflex::Flee, "keep fleeing until health recovers (hysteresis)");
    s.threatNear = false;
    check(a.choose(s) == Reflex::Flee, "calm tick 1 keeps fleeing");
    check(a.choose(s) != Reflex::Flee, "stop fleeing after calm ticks");
    s.threatNear = true;
    s.health     = 12;
    check(a.choose(s) == Reflex::Fight, "recovered with a threat: fight again");
    s.health  = 11;
    s.hardHit = true;
    check(a.choose(s) == Reflex::Flee, "one that hits hard in reach: flee sooner");
    s.hardHit = false;

    ReflexArbiter b(cfg);
    BodyState     u;
    u.threatNear     = true;
    u.ticksSinceHurt = 1;
    u.health         = 14;
    u.armed          = false;
    check(b.choose(u) == Reflex::Flee, "unarmed: flee earlier instead of fighting");
    u.health = 14;
    check(b.choose(u) == Reflex::Flee, "unarmed: keeps fleeing at the start threshold");
    u.health = 15;
    check(b.choose(u) == Reflex::Flee, "unarmed: keeps fleeing just above it (no flicker)");
    u.health = 16;
    check(b.choose(u) != Reflex::Flee, "unarmed: stops 2 above the start threshold");
}

void reflexCreeper() {
    ReflexArbiter a;
    BodyState     s;
    s.health  = 20;
    s.creeper = 6;
    check(a.choose(s) == Reflex::None, "walking creeper at 6: keep working");
    s.creeper = 3.5f;
    check(a.choose(s) == Reflex::Flee, "creeper at 3.5: step away at full health");
    s.creeper = 12;
    check(a.choose(s) == Reflex::Flee, "keep away until it gives up the chase at 16 (hysteresis)");
    s.creeper = 17;
    check(a.choose(s) == Reflex::None, "creeper 17 off: stop");

    ReflexArbiter b;
    BodyState     f;
    f.creeper       = 5;
    f.creeperFusing = true;
    check(b.choose(f) == Reflex::Flee, "a fusing creeper is run from at once");

    ReflexArbiter c;
    BodyState     g;
    g.threatNear     = true;
    g.ticksSinceHurt = 1;
    check(c.choose(g) == Reflex::Fight, "provoked: fight");
    g.creeper = 3;
    check(c.choose(g) == Reflex::Flee, "a creeper comes close mid-fight: step away");
    g.creeper = 20;
    check(c.choose(g) == Reflex::Fight, "creeper gone, still provoked: fight again");
}

void reflexOutnumbered() {
    ReflexConfig cfg;
    cfg.fleeCalmTicks = 2;
    ReflexArbiter a(cfg);
    BodyState     s;
    s.armed      = false;
    s.threatNear = true;
    s.threats    = 1;
    check(a.choose(s) == Reflex::None, "unarmed, one zombie, not hurt: no reaction");
    s.threats = 2;
    check(a.choose(s) == Reflex::Flee, "unarmed, two zombies: flee at full health, before a hit");
    s.threats = 1;
    check(a.choose(s) == Reflex::Flee, "one left: calm tick 1 keeps fleeing");
    s.threats = 2;
    check(a.choose(s) == Reflex::Flee, "two again: calm resets");
    s.threats = 1;
    a.choose(s);
    s.ticksSinceHurt = 1;
    check(a.choose(s) == Reflex::Fight, "down to one and hurt: fight it");

    ReflexArbiter b(cfg);
    BodyState     t;
    t.threatNear     = true;
    t.ticksSinceHurt = 1;
    t.threats        = 2;
    check(b.choose(t) == Reflex::Fight, "armed against two: fight");
    t.threats = 3;
    check(b.choose(t) == Reflex::Flee, "armed against three: flee, even mid-fight");

    ReflexArbiter c(cfg);
    t.armored = true;
    check(c.choose(t) == Reflex::Fight, "armed and in iron or better against three: fight");
    t.threats = 4;
    check(c.choose(t) == Reflex::Flee, "...against four: flee");
    c.reset();
    t.onlyArchers = true;
    check(c.choose(t) == Reflex::Fight, "...against four skeletons: fight");
    t.threats = 7;
    check(c.choose(t) == Reflex::Flee, "...against seven: flee");
    c.reset();
    t.threats = 4;
    t.health  = cfg.fleeHealth;
    check(c.choose(t) == Reflex::Flee, "...at low health: flee");
    t.health      = 20;
    t.onlyArchers = false;
    c.reset();
    t.armed   = false;
    t.threats = 2;
    check(c.choose(t) == Reflex::Flee, "armor without a weapon: outnumbered by two as before");
}

void reflexKeepsUp() {
    ReflexConfig cfg;
    cfg.fleeCalmTicks = 2;
    ReflexArbiter a(cfg);
    BodyState     s;
    s.threatNear     = true;
    s.threats        = 1;
    s.health         = 6;
    s.keepsUp        = true;
    s.ticksSinceHurt = 1;
    check(a.choose(s) == Reflex::Fight, "armed, low health, one spider: keep fighting");
    s.armed = false;
    a.reset();
    check(a.choose(s) == Reflex::Flee, "unarmed, low health, one spider: flee");
    s.armed   = true;
    s.keepsUp = false;
    a.reset();
    check(a.choose(s) == Reflex::Flee, "armed, low health, one zombie: flee");
    s.keepsUp = true;
    check(a.choose(s) == Reflex::Fight, "fleeing a zombie when a spider becomes the nearest: turn and fight");
    a.reset();
    s.threats = 3;
    check(a.choose(s) == Reflex::Flee, "armed, a spider among three: outnumbered, flee");
}

// The tool a way is dug with.
void toolChoice() {
    std::vector<DigTool> t{{0, 8, true, 1561, 900}, {1, 4, true, 131, 100}, {2, 4, true, 131, 20}, {3, 1, true, 251, 251}};
    check(thriftyTool(t, 0.4f) == 2, "tools: netherrack with the stone pickaxe nearest its end (3 ticks against 2)");
    check(thriftyTool(t, 1.5f) == 0, "tools: blackstone with the diamond one (6 ticks against 12)");
    check(thriftyTool({{3, 1, true, 251, 251}}, 0.4f) == -1, "tools: a sword is none");
    check(thriftyTool({}, 0.4f) == -1, "tools: none");
    check(stonePickaxes(64, 64) == 4 && stonePickaxes(4, 64) == 2 && stonePickaxes(64, 37) == 1 && stonePickaxes(64, 20) == 0 && stonePickaxes(0, 99) == 0,
          "tools: as many stone pickaxes as the sticks and the stone allow, four at most");
}

// Milk against the Wither.
void reflexDrink() {
    ReflexArbiter a;
    BodyState     s;
    s.health = 6, s.withered = true;
    check(a.choose(s) == Reflex::Drink && a.current() == Reflex::Drink, "drink: withered at 6 with milk in the pack");
    s.threatNear = true, s.threats = 2;
    check(a.choose(s) == Reflex::Flee, "drink: not with a monster near");
    s.threatNear = false, s.threats = 0, s.pursued = true;
    check(a.choose(s) == Reflex::Flee, "drink: nor with one coming");
    s.pursued = false;
    check(a.choose(s) == Reflex::Drink, "drink: in a flee that has dug in, with none near");
    s.health = 13;
    check(a.choose(s) == Reflex::Drink, "drink: finished as health comes back");
    s.burning = s.canDouse = true;
    check(a.choose(s) == Reflex::Douse, "drink: the fire first");
    s.burning = false, s.health = 15;
    check(a.choose(s) != Reflex::Drink, "drink: not at 15");
    s.health = 6, s.withered = false;
    check(a.choose(s) != Reflex::Drink, "drink: nor with no Wither on");
}

// Drowning: the air supply is the game's (300 ticks full, damage at 0).
void reflexDouse() {
    ReflexArbiter a;
    BodyState     s;
    s.burning = true;
    check(a.choose(s) == Reflex::None, "douse: burning with no water bucket, out of the fire, nothing to do");
    s.inFire = true;
    check(a.choose(s) == Reflex::Douse, "douse: in the fire with no water bucket, step out");
    s.inFire = false;
    s.canDouse = true;
    check(a.choose(s) == Reflex::Douse && a.current() == Reflex::Douse, "douse: burning with a water bucket, put it out");
    s.threatNear = true;
    s.threats    = 3;
    s.armed      = false;
    check(a.choose(s) == Reflex::Douse, "douse: before running from a pack");
    s.burning = false;
    check(a.choose(s) == Reflex::Flee, "douse: once out, the flee it was under");
    s.burning = s.slowDouse = true;
    s.melee = 3;
    check(a.choose(s) == Reflex::Flee, "douse: a flee is not dropped for a cauldron with a monster in reach");
    s.melee = 7;
    check(a.choose(s) == Reflex::Flee, "douse: nor as that monster steps in and out of reach");
    s.melee = 13;
    check(a.choose(s) == Reflex::Douse, "douse: with none in reach it is");
    s.melee = 7;
    check(a.choose(s) == Reflex::Douse, "douse: and goes on until one is in reach");
    a.reset();
    s            = {};
    s.threatNear = true;
    s.threats    = 3;
    s.armed      = false;
    s.burning = s.slowDouse = s.canDouse = true;
    s.melee                             = 3;
    a.choose(s);
    s.burning = false;
    check(a.choose(s) == Reflex::Flee, "douse: (fleeing a pack)");
    s.burning = s.slowDouse = s.canDouse = true;
    check(a.choose(s) == Reflex::Flee, "douse: a cauldron waits for the monster in reach");
    s.slowDouse = s.canDouse = false;
    s.inFire                 = true; // knocked into lava: no cauldron, a step out
    check(a.choose(s) == Reflex::Douse, "douse: a step out of lava does not wait for it");
    s = {};
    s.burning = s.canDouse = true;
    s.creeper = 3;
    check(a.choose(s) == Reflex::Flee, "douse: not with a creeper close");
    a.reset();
    s = {};
    s.burning = s.canDouse = s.submerged = true;
    s.air = 100;
    check(a.choose(s) == Reflex::Surface, "douse: air first");
}

void deathSpots() {
    std::vector<DeathSpot> d;
    noteDeath(d, {1, 2, 3, 0, 0, 10});
    check(d.empty(), "a death with nothing on the bot is not gone back to");
    noteDeath(d, {1, 2, 3, 1, 90, 10});
    noteDeath(d, {5, 2, 3, 1, 4, 20});
    check(deathToRecover(d, 1)->items == 90, "the pile with the most in it, not the latest");
    noteDeath(d, {9, 2, 3, 0, 7, 30});
    check(deathToRecover(d, 0)->items == 7, "one in this dimension first");
    check(deathToRecover(d, 2)->items == 90, "with none here, the one with the most");
    forgetDeaths(d, d[0], 2, 2, 3, 12);
    check(d.size() == 1 && deathToRecover(d, 0)->items == 7, "picked up: both piles by it are done with");
    d.clear();
    noteDeath(d, {40, 2, 3, 0, 64, 40});
    noteDeath(d, {80, 2, 3, 0, 20, 50});
    check(deathToRecover(d, 0)->items == 64, "(the bigger pile first)");
    pickedUpPart(d, *deathToRecover(d, 0), 63);
    check(deathToRecover(d, 0)->items == 20, "a pile picked up at with one item out of reach: the other next");
    pickedUpPart(d, *deathToRecover(d, 0), 0);
    check(deathToRecover(d, 0)->items == 20, "both tried once: the one with more left in it");
    d.clear();
    noteDeath(d, {0, 0, 0, 0, 30, 60});
    noteDeath(d, {15, 0, 0, 0, 40, 70});
    forgetDeaths(d, d[1], 19, 0, 0, 12); // picked up at 15 from 19: the one at 0 was out of reach
    check(d.size() == 1 && d[0].x == 0, "picked up: a pile beyond the bot's reach is kept");
    for (int i = 0; i < 9; ++i) noteDeath(d, {0, 0, 0, 0, 1 + i, i});
    check(d.size() == kDeathsKept, "a few are kept");
}

void reflexBlock() {
    ReflexConfig cfg;
    cfg.blockTicks = 5;
    ReflexArbiter a(cfg);
    BodyState     s;
    s.creeper = 3;
    check(a.choose(s) == Reflex::Flee, "block: no shield, a creeper close is run from");
    a.reset();
    s.shield = true;
    check(a.choose(s) == Reflex::Block && a.current() == Reflex::Block, "block: with a shield, a creeper close is blocked");
    s.creeper       = 6;
    s.creeperFusing = true;
    check(a.choose(s) == Reflex::Block, "block: still while it fuses 6 blocks off");
    s.creeper       = 1e9f;
    s.creeperFusing = false;
    check(a.choose(s) == Reflex::None, "block: over once it has gone off");
    a.reset();
    s.creeper = 3;
    for (int i = 0; i < 5; ++i) a.choose(s);
    check(a.choose(s) == Reflex::Flee, "block: one that does not come on is run from after a while");
    s.creeper = 4;
    check(a.choose(s) == Reflex::Flee, "block: and not blocked again while it is near");
    s.creeper = 20;
    a.choose(s);
    s.creeper = 3;
    check(a.choose(s) == Reflex::Block, "block: blocked again once it was far");
    a.reset();
    s = {};
    s.shield    = true;
    s.creeper   = 3;
    s.submerged = true;
    s.air       = 100;
    check(a.choose(s) == Reflex::Surface, "block: air first");
    a.reset();
    s = {};
    s.shield = s.burning = s.canDouse = true;
    s.creeper = 3;
    check(a.choose(s) == Reflex::Block, "block: before putting a fire out");
    s.creeper = 7;
    s.creeperFusing = true;
    s.shield = false;
    check(a.choose(s) == Reflex::Flee, "block: a fusing creeper 7 off without a shield is run from");
    a.reset();
    s = {};
    s.shield        = true;
    s.creeper       = 8;
    s.creeperFusing = true;
    check(a.choose(s) == Reflex::Flee, "block: a fusing creeper 8 off, too far to block, is run from with a shield too");
    a.reset();
    s = {};
    s.shield = true;
    s.creeper = 3;
    s.threatNear = true;
    s.threats = 2;
    check(a.choose(s) == Reflex::Flee, "block: a creeper with zombies beside the bot is run from, shield or not");
    s.threatNear = false;
    s.threats    = 0;
    check(a.choose(s) == Reflex::Flee, "block: a zombie stepping out of reach does not turn the flee into a block");
    // A blaze's fireballs: blocked while one flies at the bot and a moment after, then the fight goes on.
    cfg.fireballHoldTicks = 2;
    ReflexArbiter f(cfg);
    s = {};
    s.fireball = true;
    check(f.choose(s) == Reflex::None, "block: no shield, a fireball is not blocked");
    s.shield = true;
    check(f.choose(s) == Reflex::Block, "block: with a shield, a fireball flying at the bot is blocked");
    for (int i = 0; i < 10; ++i) f.choose(s);
    check(f.choose(s) == Reflex::Block, "block: fireballs are blocked for as long as they come");
    s.fireball   = false;
    s.threatNear = true;
    s.threats    = 1;
    s.ticksSinceHurt = 5;
    check(f.choose(s) == Reflex::Block, "block: a moment after the last");
    f.choose(s);
    check(f.choose(s) == Reflex::Fight, "block: then back to the fight");
    s.fireball = s.burning = s.inFire = true;
    check(f.choose(s) == Reflex::Douse, "block: out of the fire before blocking a fireball");
    s.inFire  = false;
    s.canDouse = true;
    check(f.choose(s) == Reflex::Douse, "block: burning with water at hand, put out before blocking");
    {
        ReflexArbiter h(cfg);
        BodyState     b;
        b.shield = b.fireball = b.threatNear = b.armed = true;
        b.threats = 1;
        b.health  = 6;
        check(h.choose(b) == Reflex::Flee, "block: low on health, a flee starts rather than a block");
        check(h.choose(b) == Reflex::Flee, "block: and the flee does not stop to block");
    }
    s.burning = s.canDouse = false;
    s.threats = 3;
    s.armed = true;
    check(f.choose(s) == Reflex::Flee, "block: three that shoot are run from, not blocked");
    f.reset();
    s = {};
    s.shield = s.fireball = s.threatNear = s.armed = true;
    s.threats = 1;
    s.health  = 6;
    s.melee   = 2;
    check(f.choose(s) == Reflex::Flee, "block: no blocking fireballs with a monster at hand, low health runs");
    s.melee = 6;
    check(f.choose(s) == Reflex::Flee, "block: nor mid-flee with them 6 behind");
    s.melee = 1e9f;
    check(f.choose(s) == Reflex::Flee, "block: nor mid-flee at low health with none behind: the flee digs in");
    s.health = 14;
    check(f.choose(s) == Reflex::Block, "block: mid-flee with health back and none behind, the fireballs are blocked");
    // Blazes in sight counted 4, 3, 4: block and flee took turns each tick and the flee re-planned each time.
    ReflexArbiter g(cfg);
    s = {};
    s.shield = s.fireball = s.threatNear = s.armed = s.armored = true;
    s.threats = 4;
    check(g.choose(s) == Reflex::Flee, "block: outnumbered by four in armor, run");
    s.threats = 2;
    check(g.choose(s) == Reflex::Flee, "block: fewer in sight mid-flee keeps the flee");
    for (int i = 0; i < cfg.fleeCalmTicks; ++i) g.choose(s);
    check(g.choose(s) == Reflex::Block, "block: once the flee calms down, the fireballs are blocked");
}

void shooterArc() {
    check(arcSpan({0}) == 0, "arc: one direction");
    check(std::abs(arcSpan({-20, 20}) - 40) < 0.01f, "arc: two either side of ahead");
    check(std::abs(arcSpan({170, -170}) - 20) < 0.01f, "arc: two either side of behind");
    check(std::abs(arcSpan({0, 120, 240}) - 240) < 0.01f, "arc: three all round");
    Observation o;
    o.feetX = o.eyeX = 0.5f, o.feetY = 64, o.eyeY = 65.6f, o.feetZ = o.eyeZ = 0.5f;
    o.armor = 20, o.armed = true;
    for (auto [dx, dz] : {std::pair{10.0f, 0.0f}, {10.0f, 4.0f}, {10.0f, -4.0f}, {14.0f, 0.0f}}) {
        SeenMonster b{"blaze", 0.5f + dx, 66, 0.5f + dz};
        b.sees = true;
        o.monsters.push_back(b);
    }
    auto b = bodyState(o);
    check(b.threats == 4 && b.shotArc < 60, "arc: four blazes on one side");
    ReflexArbiter a;
    b.shield = b.fireball = true;
    check(a.choose(b) == Reflex::Block, "arc: four blazes on one side of a shield are blocked, not run from");
    b.shield = false;
    a.reset();
    check(a.choose(b) == Reflex::Flee, "arc: without the shield they are run from");
    o.monsters.push_back({"blaze", -9.5f, 66, 0.5f, true});
    check(bodyState(o).shotArc > 150, "arc: one more behind");
    o.monsters.back() = {"zombie", 2.5f, 64, 0.5f};
    check(bodyState(o).shotArc == 360, "arc: one that hits in hand is not faced by a shield");
    check(!bodyState(o).onlyShooters, "arc: nor is a zombie one that shoots");
    o.monsters.back() = {"blaze", 2.5f, 65, 0.5f, true};
    check(bodyState(o).shotArc == 360 && bodyState(o).onlyShooters, "arc: a blaze come close is not faced, but shoots");
    for (auto& m : o.monsters) m.type = "skeleton", m.x = std::abs(m.x) + 8;
    check(bodyState(o).shotArc == 360, "arc: skeletons on one side are not faced: the shield is raised only for fireballs");
}

void shotAtBot() {
    Observation o;
    o.feetX = 0.5f, o.feetY = 64, o.feetZ = 0.5f;
    o.shots.push_back({6.5f, 65, 0.5f, -0.5f, 0, 0});
    check(shotAt(o), "shot: a fireball flying straight at the body");
    o.shots[0].vz = 0.5f, o.shots[0].vx = 0;
    check(!shotAt(o), "shot: one flying past");
    o.shots[0] = {6.5f, 65, 0.5f, 0.5f, 0, 0};
    check(!shotAt(o), "shot: one flying away");
    o.shots[0] = {30.5f, 65, 0.5f, -0.5f, 0, 0};
    check(!shotAt(o), "shot: one still far off");
    check(bodyState(o).fireball == false, "shot: body state without one coming");
    o.shots[0] = {4.5f, 65, 0.5f, -0.5f, 0, 0};
    check(bodyState(o).fireball, "shot: body state with one coming");
    o.shots.clear();
    SeenMonster blaze{"blaze", 8.5f, 65, 0.5f};
    blaze.charging = true;
    o.monsters.push_back(blaze);
    o.eyeX = 0.5f, o.eyeY = 65.6f, o.eyeZ = 0.5f;
    check(!bodyState(o).fireball, "shot: a charging blaze that does not see the bot");
    o.monsters[0].sees = true;
    check(bodyState(o).fireball, "shot: a charging blaze that sees the bot");
    o.monsters[0].charging = false;
    check(!bodyState(o).fireball, "shot: a blaze between volleys");
    check(bodyState(o).melee > 100, "melee: a blaze 8 off does not hit in hand");
    o.monsters.push_back({"wither_skeleton", 2.5f, 64, 0.5f});
    check(bodyState(o).melee < 3, "melee: a wither skeleton 2 off does");
    o.monsters = {{"skeleton", 2.5f, 64, 0.5f}, {"wither_skeleton", 0.5f, 64, 2.5f}};
    o.monsters[1].after = true;
    check(!bodyState(o).onlyShooters, "a wither skeleton beside a skeleton: not only shooters (it strikes)");
    check(!bodyState(o).onlyArchers, "...nor only archers");
    check(fleeView(o).pursuer < 3, "a wither skeleton after the bot is raced for room to dig in");
    {
        Observation w;
        SeenMonster m;
        m.type  = "wither_skeleton";
        m.after = true;
        m.x     = 7.4f;
        w.monsters = {m};
        check(fleeView(w).pursuer < digInRoom(23), "a wither skeleton 7 off is too near to dig in from");
        w.monsters[0].x = 12;
        check(fleeView(w).pursuer > digInRoom(23), "...and one 12 off is not");
    }
    {
        Observation w;
        w.armed = w.bow = true;
        w.monsters      = {{"wither_skeleton", 12, 0, 0}};
        auto& m         = w.monsters.front();
        m.sees = m.after = true;
        check(bodyState(w).toShoot && !bodyState(w).threatNear, "a wither skeleton 12 blocks off, after the bot and in sight: shot");
        w.bow = false;
        check(!bodyState(w).toShoot, "...not without a bow");
        w.bow = true, m.after = false;
        check(!bodyState(w).toShoot, "...nor one that is not after the bot");
        m.after = true, m.x = 15;
        check(!bodyState(w).toShoot, "...nor from farther");
        m.x = 12, m.type = "zombie";
        check(!bodyState(w).toShoot, "...nor a zombie");
        m.x = 2, m.type = "wither_skeleton";
        check(bodyState(w).hardHit, "a wither skeleton in reach hits hard");
        m.x = 5;
        check(!bodyState(w).hardHit, "...not out of reach");
    }
    check(!profileOf("wither_skeleton").ranged && profileOf("skeleton").ranged && profileOf("stray").ranged, "the wither skeleton alone strikes");
}

void reflexSurface() {
    ReflexConfig cfg;
    cfg.surfaceHoldTicks = 2;
    cfg.fleeCalmTicks    = 3;
    ReflexArbiter a(cfg);
    BodyState     s;
    s.submerged = true;
    s.air       = 250;
    check(a.choose(s) == Reflex::None, "a dip under water with most of the air left: keep working (a swimming bot bobs)");
    s.submerged = false;
    s.air       = 100;
    check(a.choose(s) == Reflex::None, "little air but the head is out: nothing to do");
    s.submerged = true;
    s.air       = 200;
    check(a.choose(s) == Reflex::Surface, "under water with a third of the air gone: swim up");
    check(a.current() == Reflex::Surface, "...and it says so");
    s.air = 290;
    check(a.choose(s) == Reflex::Surface, "it does not stop for the air count alone (hysteresis)");
    s.submerged = false;
    check(a.choose(s) == Reflex::Surface, "head out, tick 1: keep at it (a surfacing bot bobs)");
    s.submerged = true;
    check(a.choose(s) == Reflex::Surface, "under again: the count starts over");
    s.submerged = false;
    check(a.choose(s) == Reflex::Surface, "head out again, tick 1");
    check(a.choose(s) == Reflex::None, "head out for long enough: done");
    s.submerged = true;
    check(a.choose(s) == Reflex::None, "under again with the air back: not yet");

    // Air comes before everything else, and what was decided underneath is still there afterwards.
    ReflexArbiter b(cfg);
    BodyState     t;
    t.threatNear = true;
    t.threats    = 1;
    t.health     = 7;
    check(b.choose(t) == Reflex::Flee, "low health with a threat: flee");
    t.health    = 11;
    t.submerged = true;
    t.air       = 120;
    check(b.choose(t) == Reflex::Surface, "running out of air mid-flee: swim up first");
    t.submerged = false;
    check(b.choose(t) == Reflex::Surface, "head out, tick 1");
    check(b.choose(t) == Reflex::Flee, "air again: the flee goes on at 11 HP, where a new one would not start");
    check(b.current() == Reflex::Flee, "...and it says so");
    ReflexArbiter fresh(cfg);
    check(fresh.choose(t) != Reflex::Flee, "(a new one does not start at 11 HP)");

    ReflexArbiter c(cfg);
    BodyState     u;
    u.submerged      = true;
    u.air            = 0;
    u.threatNear     = true;
    u.ticksSinceHurt = 1;
    u.hunger         = 2;
    u.hasFood        = true;
    check(c.choose(u) == Reflex::Surface, "hurt and hungry under water with no air: air first");
    c.reset();
    check(c.current() == Reflex::None, "reset clears it");

    check(cellOverHead(95.0f) == 97, "standing on a floor at 95: the body ends in cell 96, a block fits in 97");
    check(cellOverHead(95.2f) == 97, "feet at 95.2: the head just reaches 97, where the block goes");
    check(cellOverHead(95.4f) == 98, "feet at 95.4: the head is in cell 97, so the block goes in 98");

    // The two deaths of the second task C run: 0.2 from the west edge, a block over the column to the west.
    auto west = [](int dx, int dz) { return dx == -1 && dz == 0; };
    auto none = [](int, int) { return false; };
    auto all  = [](int, int) { return true; };
    auto side = clearOfLedges(6.2f, 1.5f, west);
    check(side.dx > 0.25f && side.dz == 0, "0.2 from the edge under the next column's block: toward the middle of the cell");
    check(clearOfLedges(5.2f, 0.5f, west).dx > 0.25f, "the same in the other column");
    check(!clearOfLedges(6.2f, 1.5f, none).any(), "nothing over the next column: no move");
    check(!clearOfLedges(6.5f, 1.5f, all).any(), "in the middle of the cell the body reaches into no other column");
    check(!clearOfLedges(6.36f, 1.64f, all).any(), "a little room from each edge is enough");
    check(!clearOfLedges(6.8f, 1.5f, west).any(), "the block is on the other side from the one the body reaches into");
    check(clearOfLedges(6.8f, 1.5f, all).dx < -0.25f, "near the east edge: west, toward the middle");
    side = clearOfLedges(6.2f, 1.9f, all);
    check(side.dx > 0 && side.dz < 0, "in a corner with blocks on both sides: clear of both");
    auto corner = [](int dx, int dz) { return dx == -1 && dz == 1; };
    side        = clearOfLedges(6.2f, 1.9f, corner);
    check(side.dx > 0 && side.dz == 0, "only the block over the corner: one axis, the one with less to move");
    side = clearOfLedges(6.1f, 1.7f, corner);
    check(side.dx == 0 && side.dz < 0, "the corner again, deeper on x: z is the shorter way out");
    side = clearOfLedges(6.3f, 1.95f, corner);
    check(side.dx > 0 && side.dz == 0, "the corner, deeper on z: x is the shorter way out");
    // No block to close falling water off with: one is broken out of the wall.
    check(wallCellToBreak({}) == -1, "no wall cell: nothing to break");
    check(wallCellToBreak({{0, true, false, 60}, {1, true, false, 60}}) == 1, "beside the head before beside the feet");
    check(wallCellToBreak({{1, true, false, 80}, {1, true, false, 60}, {0, true, false, 10}}) == 1, "of two beside the head, the quicker");
    check(wallCellToBreak({{1, false, false, 60}, {0, true, false, 60}}) == 1, "a cell that drops nothing is no use (stone by hand)");
    check(wallCellToBreak({{1, true, true, 60}, {0, true, false, 60}}) == 1, "not a cell with lava behind it");
    check(wallCellToBreak({{1, false, false, 60}, {0, true, true, 60}}) == -1, "none that will do");
    check(clearOfLedges(-40.8f, 36.5f, west).dx > 0.25f, "negative coordinates: 0.2 from the west edge of cell -41");
    check(!clearOfLedges(-40.2f, 36.5f, west).any(), "negative coordinates: near the east edge, the block is to the west");
}

void reflexYield() {
    check(!fleeYields(false, false, 1e9f, 1e9f), "a flee never yields to ordinary work");
    check(!fleeYields(false, true, 1e9f, 1e9f), "...even if it had yielded to an earlier job");
    check(fleeYields(true, false, 11, 1e9f), "a protective job gets the body with 11 blocks of room");
    check(!fleeYields(true, false, 10.9f, 1e9f), "not with a monster closer than that");
    check(digInRoom(57) > 10 && digInRoom(57) < 11, "three blocks of dirt by hand need about 11 blocks of room");
    check(digInRoom(0) < 4, "a hole that only needs its cap needs little");
    check(!fleeYields(true, false, 20, 11), "not with a creeper within 12");
    check(fleeYields(true, false, 20, 12), "a creeper 12 off leaves room");
    check(fleeYields(true, true, 1, 3), "once it has the body it keeps it: a half-dug hole is finished");
}

// The reflex input derived from one observation. These pin how the separate scans it replaced
// behaved on the server, so the swap changes nothing.
void observation() {
    Observation o;
    o.eyeY = 1.62f; // eyes above the feet at the origin
    auto at = [](char const* type, float x, float y, float z) {
        SeenMonster m;
        m.type = type;
        m.x = x, m.y = y, m.z = z;
        return m;
    };
    o.monsters = {at("zombie", 5.5f, 0, 0)};
    check(bodyState(o).threats == 1 && bodyState(o).threatNear, "a zombie within 6 blocks of the eyes is a threat");
    o.monsters = {at("zombie", 7, 0, 0)};
    check(bodyState(o).threats == 0 && !bodyState(o).threatNear, "a zombie 7 blocks off is not");
    check(!bodyState(o).pursued, "nor a pursuer, as long as it neither sees the bot nor is after it (one in a cave below)");
    o.monsters[0].sees = true;
    check(bodyState(o).pursued, "one that sees the bot will come");
    o.monsters[0].sees  = false;
    o.monsters[0].after = true;
    check(bodyState(o).pursued, "one that is after the bot is on its way, seen or not");
    o.monsters = {at("zombie", 17, 0, 0)};
    o.monsters[0].after = true;
    check(!bodyState(o).pursued, "one 17 blocks off is not");
    o.monsters = {at("skeleton", 13, 0, 0), at("stray", 0, 0, 13), at("zombie", 12, 0, 0), at("wither_skeleton", 0, 0, -12)};
    for (auto& m : o.monsters) m.sees = true;
    check(bodyState(o).threats == 2, "monsters that shoot count from 13 blocks (a stray too), a zombie or a wither skeleton there does not");
    for (auto& m : o.monsters) m.sees = false;
    check(bodyState(o).threats == 0, "...only those that see the bot: one in the next hall cannot shoot through the wall");
    o.monsters = {at("skeleton", 15.5f, 0, 0)};
    o.monsters[0].sees = o.monsters[0].after = true;
    check(bodyState(o).threats == 0, "unarmed, a skeleton 15.5 blocks off does not count: running on from it only keeps the bot in the open");
    o.armed = true;
    check(bodyState(o).threats == 1, "armed, it counts: one shot an armed bot ten times from 14.7 to 15.3");
    o.monsters = {at("skeleton", 16.5f, 0, 0)};
    o.monsters[0].sees = true;
    check(bodyState(o).threats == 0, "16.5 blocks off it does not");
    o.armed = false;
    o.monsters = {at("skeleton", 5, 0, 0)};
    check(bodyState(o).threats == 1, "one within melee reach counts, seen or not");
    o.monsters = {at("zombie", 3, 0, 0), at("spider", 2, 0, 0)};
    check(bodyState(o).keepsUp, "the nearest threat is a spider: it keeps up");
    o.monsters = {at("zombie", 2, 0, 0), at("cave_spider", 3, 0, 0)};
    check(!bodyState(o).keepsUp, "a spider behind a nearer zombie does not decide it");

    {
        Observation w;
        w.submerged = true;
        w.air       = 80;
        w.enclosed  = true;
        check(bodyState(w).submerged && bodyState(w).air == 80, "under water counts closed in or not: a flooded hole drowns");
        check(bodyState(Observation{}).air == 300 && !bodyState(Observation{}).submerged, "a full supply of air by default");
    }

    auto creeper = at("creeper", 3, 0, 0);
    o.monsters   = {creeper};
    check(bodyState(o).threats == 0 && bodyState(o).creeper > 1e8f, "a creeper that does not see the bot is ignored, and never a threat to fight");
    o.monsters = {at("creeper", 2, 0, 0)};
    check(bodyState(o).creeper < 2.1f, "...unless it is within 2.5 blocks: its sight of a bot in a shaft comes and goes");
    creeper.sees = true;
    creeper.y    = -4; // in a cave below: measured from the feet in 3D
    o.monsters   = {creeper};
    check(std::abs(bodyState(o).creeper - 5) < 1e-3f, "a creeper is measured from the feet in 3D");
    creeper.fusing = true;
    o.monsters     = {creeper, at("creeper", 30, 0, 0)};
    check(bodyState(o).creeperFusing, "the nearest creeper's fuse is reported");

    o.monsters = {at("enderman", 50, 0, 0)};
    check(bodyState(o).deadly && bodyState(o).threats == 0, "an angry enderman 50 blocks off is deadly but not in reach");
    o.monsters = {at("enderman", 70, 0, 0)};
    check(!bodyState(o).deadly, "past 64 blocks it is not");
    o.monsters = {at("enderman", 10, 0, 0)};
    o.armor    = 20;
    check(!bodyState(o).deadly, "in diamond armor an angry enderman is not deadly");
    check(bodyState(o).armored, "diamond armor is armored");
    o.armor = 14;
    check(!bodyState(o).armored, "less than all iron is not");
    o.armor = 0;

    o.monsters = {at("silverfish", 1, 0, 0), at("silverfish", 2, 0, 0), at("silverfish", 3, 0, 0), at("zombie", 3, 0, 0)};
    check(bodyState(o).threatNear && bodyState(o).threats == 1, "silverfish are fought but never make the bot outnumbered");
    o.monsters = {at("silverfish", 2, 0, 0)};
    check(bodyState(o).threatNear && bodyState(o).threats == 0, "one silverfish alone is near, and counts for nothing");

    {
        auto dragon  = at("ender_dragon", 3, 0, 0);
        dragon.after = true;
        o.monsters   = {dragon};
        auto b       = bodyState(o);
        check(b.threats == 0 && !b.pursued && !b.deadly, "the dragon is left to its own job: no threat to the reflexes");
        check(fleeView(o).threats.empty() && fleeView(o).monsters == 0, "and nothing to flee from");
        o.monsters = {dragon, at("zombie", 2, 0, 0), at("zombie", -2, 0, 0)};
        check(bodyState(o).threats == 2, "it does not make the bot outnumbered");
        check(fleeView(o).monsters == 2, "the flee counts the zombies");
    }

    o.monsters = {at("zombie", 2, 0, 0), creeper, at("enderman", 10, 0, 0)};
    o.enclosed = true;
    auto shut  = bodyState(o);
    check(!shut.threatNear && shut.threats == 0 && !shut.deadly && shut.creeper > 1e8f && !shut.pursued, "closed in, nothing counts");
    o.ticksSinceHurt = 5;
    auto struck      = bodyState(o);
    check(struck.threatNear && struck.threats > 0, "closed in but just hit by one: the hole did not keep it off, so they count");
    o.ticksSinceHurt = 100000;

    // The flee looks at everything within 16 sideways and 8 up or down, seen or not.
    o.enclosed = false;
    creeper    = at("creeper", 0, 0, 10);
    o.monsters = {at("zombie", 3, 0, 4), creeper, at("zombie", 17, 0, 0), at("zombie", 0, 10, 0)};
    auto v     = fleeView(o);
    check(v.threats.size() == 2 && std::abs(v.nearest - 5) < 1e-3f, "the flee sees the two within its box, by horizontal distance");
    check(v.threats[1].weight == 2 && std::abs(v.creeper - 10) < 1e-3f, "a creeper weighs double there, with no line of sight needed");
    check(v.pursuer > 1e8f, "none of them is coming: nothing races a dig-in");
    o.monsters[1].sees = true;
    check(std::abs(fleeView(o).pursuer - 10) < 1e-3f, "the room for a dig-in is measured to the one that is");
    auto archer = at("skeleton", 4, 0, 0);
    archer.sees = true;
    o.monsters.push_back(archer);
    check(std::abs(fleeView(o).pursuer - 10) < 1e-3f && std::abs(fleeView(o).nearest - 4) < 1e-3f, "one that shoots is no race: it need not arrive");
    check(fleeView(o).blaze > 100, "a skeleton at hand is no blaze: it does not strike");
    auto blaze = at("blaze", 4, 0, 0);
    o.monsters.push_back(blaze);
    check(fleeView(o).blaze > 100, "nor is a blaze behind a wall at hand");
    o.monsters.back().sees = true;
    check(std::abs(fleeView(o).blaze - 4) < 1e-3f, "one in sight is");
}

void reflexPursued() {
    ReflexConfig cfg;
    cfg.fleeCalmTicks = 3;
    ReflexArbiter a(cfg);
    BodyState     s;
    s.armed      = false;
    s.threatNear = true;
    s.threats    = 2;
    s.pursued    = true;
    check(a.choose(s) == Reflex::Flee, "outnumbered: flee");
    // Out of their reach, but they are still coming.
    s.threatNear = false;
    s.threats    = 0;
    for (int i = 0; i < 10; ++i) check(a.choose(s) == Reflex::Flee, "pursued: keep fleeing though none is in reach");
    s.pursued = false;
    check(a.choose(s) == Reflex::Flee && a.choose(s) == Reflex::Flee, "nothing within 16 blocks: calm ticks 1 and 2");
    check(a.choose(s) == Reflex::None, "then the flee is over");
    s.pursued = true;
    check(a.choose(s) == Reflex::None, "a monster 10 blocks off alone does not start a flee");
}

void reflexDeadly() {
    ReflexConfig cfg;
    cfg.fleeCalmTicks = 2;
    ReflexArbiter a(cfg);
    BodyState     s;
    s.threatNear = true;
    s.threats    = 1;
    s.deadly     = true;
    check(a.choose(s) == Reflex::Flee, "armed, full health, a deadly monster: flee before a hit");
    s.ticksSinceHurt = 1;
    check(a.choose(s) == Reflex::Flee, "hurt by it: keep fleeing, no fight");
    s.deadly = false;
    a.choose(s);
    a.choose(s);
    check(a.choose(s) == Reflex::Fight, "no longer deadly (calmed down) and hurt: fight back as usual");
}

void reach() {
    check(withinReach(0, 0, 0, 3, 4, 0, 5), "distance 5 is within reach 5");
    check(!withinReach(0, 0, 0, 3, 4, 0.1f, 5), "just over reach is out");
}

void danger() {
    std::vector<DangerSpot> spots;
    noteDanger(spots, 100, 30, 0, 1000);
    check(nearDanger(spots, 110, 25, 5, 1001), "danger: an ore 12 blocks from where the bot ran is left");
    check(!nearDanger(spots, 120, 30, 0, 1001), "danger: one 20 blocks off is not");
    check(!nearDanger(spots, 110, 25, 5, 1001, 1), "danger: nor the same place in another dimension");
    check(!nearDanger(spots, 110, 25, 5, 1000 + kDangerTicks), "danger: forgotten after a while");
    noteDanger(spots, 104, 30, 0, 2000);
    check(spots.size() == 1 && spots[0].x == 104 && spots[0].tick == 2000, "danger: a run close to a spot refreshes it");
    noteDanger(spots, 300, 30, 0, 1000 + kDangerTicks + 5);
    check(spots.size() == 2, "danger: another place is another spot");
    noteDanger(spots, 600, 30, 0, 2000 + kDangerTicks);
    check(spots.size() == 2 && spots[0].x == 300, "danger: expired spots are dropped");
    for (int i = 0; i < 20; ++i) noteDanger(spots, i * 100, 0, 1000, 5000 + i);
    check(spots.size() == kDangerSpots && spots.back().x == 1900, "danger: the newest few are kept");
}

void flee() {
    auto ring = fleeRing(0, 0, 10);
    // One zombie to the east: run west.
    auto i = chooseFlee(0, 0, ring, {{3, 0}});
    check(i && ring[*i].x < -9, "single threat east: flee west");
    // Zombies east and west: run north or south.
    i = chooseFlee(0, 0, ring, {{3, 0}, {-8, 0}});
    check(i && std::abs(ring[*i].z) > 9, "threats east and west: flee sideways");
    // A group waiting to the west: straight away from the attacker is not the best way.
    i = chooseFlee(0, 0, ring, {{2, 0}, {-9, 1}, {-9, -1}, {-8, 0}});
    check(i && ring[*i].x > -5, "does not run into the group behind");
    // Unusable ground is never chosen.
    for (auto& o : ring) o.usable = o.x > -9; // only due west (-10, 0) is unusable
    i = chooseFlee(0, 0, ring, {{3, 0}});
    check(i && ring[*i].x > -9.5f, "skips unusable options");
    for (auto& o : ring) o.usable = false;
    check(!chooseFlee(0, 0, ring, {{3, 0}}), "nothing usable: no choice");
    // A straight way that keeps clear comes before a better one through walls.
    ring = fleeRing(0, 0, 10);
    for (auto& o : ring) o.straight = o.z > 5; // only the ways north of the bot are open
    i = chooseFlee(0, 0, ring, {{3, 0}});
    check(i && ring[*i].z > 5, "a straight way before one through walls");
    // ... but not one that runs into the monsters.
    i = chooseFlee(0, 0, ring, {{3, 0}, {0, 9}, {3, 8}, {-3, 8}});
    check(i && ring[*i].z <= 5, "not a straight way into the monsters");
    // A creeper counts double.
    check(fleeClearance(0, 0, {10, 0}, {{10, 4, 2}}) < fleeClearance(0, 0, {10, 0}, {{10, 4, 1}}), "creeper weighs more");
}

void gaze() {
    V3 eye{0, 1.6f, 0};
    check(gazeAngle(eye, {0, 0, 1}, {0, 1.6f, 10}) < 0.01f, "straight ahead is 0 degrees");
    check(std::abs(gazeAngle(eye, {0, 0, 1}, {10, 1.6f, 0}) - 90) < 0.01f, "to the side is 90 degrees");
    check(tooCloseToGaze(eye, {0, 0, 1}, {1.5f, 1.6f, 5.5f}), "1.5 blocks beside a head 5.5 away is too close");
    check(!tooCloseToGaze(eye, {0, 0, 1}, {0, 1.6f, -10}), "a head behind is fine");
    // Looking away clears the margin wherever the head is: level, above, below, right overhead.
    for (V3 head : {V3{0, 2.6f, 10}, V3{3, 8, 3}, V3{-4, -2, 5}, V3{0, 4, 0}, V3{1, 0.5f, 0}}) {
        V3 at = avertedLook(eye, head);
        V3 view{at.x - eye.x, at.y - eye.y, at.z - eye.z};
        check(!tooCloseToGaze(eye, view, head), "averted look clears the margin");
    }
}

void blockMatch() {
    check(globMatch("minecraft:oak_log", "minecraft:*_log"), "*_log matches oak_log");
    check(!globMatch("minecraft:stripped_oak_wood", "minecraft:*_log"), "*_log does not match wood");
    check(globMatch("minecraft:deepslate_iron_ore", "minecraft:*iron_ore"), "*iron_ore matches the deepslate kind");
    check(globMatch("abc", "a*b*c") && !globMatch("abcd", "a*b*c"), "several stars");
    BlockPattern p("oak_log, birch_log");
    check(p.matches("minecraft:oak_log") && p.matches("minecraft:birch_log") && !p.matches("minecraft:spruce_log"), "list");
    check(BlockPattern("*_log").matches("minecraft:dark_oak_log"), "namespace implied");
    check(!BlockPattern("oak").matches("minecraft:oak_log"), "a bare name matches only exactly");
    check(BlockPattern(" , ").empty(), "empty items dropped");
}

void blockOrder() {
    check(listedBefore({0, -1, 0}, {1, -1, 0}), "the nearer block first");
    check(listedBefore({2, -1, 0}, {1, -2, 0}) && !listedBefore({1, -2, 0}, {2, -1, 0}), "as near: the higher one first");
    check(listedBefore({-1, 0, 2}, {1, 0, 2}) && listedBefore({1, 0, -2}, {1, 0, 2}), "as near and as high: by x, then z");
    check(!listedBefore({1, 2, 3}, {1, 2, 3}), "a block is not before itself");

    // Stone everywhere under the feet, as under a bot on a stone floor: what a gather takes, in
    // order. With the search around the bot instead of around the start it was a shaft, the block
    // under the feet every time (seen: 15 down for 16 blocks).
    std::vector<BlockOffset> stone;
    for (int x = -8; x <= 8; ++x)
        for (int z = -8; z <= 8; ++z)
            for (int y = -8; y <= -1; ++y) stone.push_back({x, y, z});
    std::sort(stone.begin(), stone.end(), listedBefore);
    auto lowest = [&](size_t n) {
        int y = 0;
        for (size_t i = 0; i < n; ++i) y = std::min(y, stone[i].y);
        return y;
    };
    check(stone[0].x == 0 && stone[0].y == -1 && stone[0].z == 0, "the first block is the one under the feet");
    check(lowest(16) == -2, "listed around the start, 16 blocks are a bowl two deep");

    // What a gather takes from that stone, the bot dropping into every hole it makes (the worst
    // case: it then stands as low as it can).
    auto dig = [&](int count) {
        auto        left = stone;
        BlockOffset at{0, 0, 0};
        int         low = 0;
        for (int n = 0; n < count; ++n) {
            int i = nextToGather(left, at);
            if (i < 0) return 99;
            at  = left[i];
            low = std::min(low, at.y);
            left.erase(left.begin() + i);
        }
        return -low;
    };
    check(nextToGather(stone, {0, 0, 0}) >= 0 && stone[nextToGather(stone, {0, 0, 0})].y == -1, "gather: the first block is under the feet");
    check(dig(16) <= 3, "gather: 16 blocks of stone, three deep at most");
    check(dig(128) <= 6, "gather: 128 blocks, six deep at most");
    check(dig(256) <= 7, "gather: 256 blocks, seven deep at most");
    check(nextToGather({}, {0, 0, 0}) == -1, "gather: nothing to take");

    // Two trees as far from the start, four logs each: one is finished before the other is begun.
    std::vector<BlockOffset> logs;
    for (int y = 0; y < 4; ++y) logs.push_back({4, y, 0}), logs.push_back({-4, y, 0});
    BlockOffset bot{0, 0, 0};
    int         walks = 0, side = 0;
    while (!logs.empty()) {
        int  i = nextToGather(logs, bot);
        auto c = logs[i];
        if (side != 0 && (c.x > 0) != (side > 0)) ++walks;
        side = c.x > 0 ? 1 : -1;
        bot  = {c.x > 0 ? 3 : -3, 0, 0}; // it stands next to the tree it works on
        logs.erase(logs.begin() + i);
    }
    check(walks == 1, "gather: two trees as far away, one walk between them");
    // A wood of more logs than a few (seen: 63 around, the bot under a trunk it had taken one log
    // of, the next log over its head left for a tree six blocks off that was nearer the start).
    {
        std::vector<BlockOffset> wood{{-22, 4, -4}, {-22, 5, -5}, {-22, 6, -6}, {-22, 7, -6}, {-21, 0, 2}, {-22, 1, 2}, {-22, 2, 2}};
        for (int k = 0; k < 12; ++k)
            for (int y = 0; y < 5; ++y) wood.push_back({-34 - 2 * (k % 4), y, -12 + 8 * (k / 4)});
        int i = nextToGather(wood, {-22, 1, -4}, 32, nullptr, kGatherShell, nullptr, 2);
        check(i == 0, "gather: in a wood, the log over the bot before a tree nearer the start");
    }
    // The watched place after the foot of the first tree: three logs known over it, four at the
    // tree six blocks off, four wanted. The shorter walk begins at the other tree; the tree being
    // cut comes first.
    {
        std::vector<BlockOffset> two{{-21, 0, 2}, {-21, 1, 2}, {-21, 2, 2}, {-21, 2, -4}, {-21, 3, -4}, {-21, 4, -5}, {-21, 5, -6}};
        BlockOffset foot{-20, -1, 2};
        check(nextToGather(two, {-17, -1, 0}, 32, nullptr, kGatherShell, nullptr, 4) == 3, "gather: the shorter walk for four begins at the other tree");
        check(nextToGather(two, {-17, -1, 0}, 32, nullptr, kGatherShell, nullptr, 4, &foot) == 0, "gather: the tree being cut before a log of the next");
        BlockOffset far{5, 0, 5};
        check(nextToGather(two, {-17, -1, 0}, 32, nullptr, kGatherShell, nullptr, 4, &far) == 3, "gather: nothing touches the last block, the walk as before");
    }
    // Stone under the start with ten blocks of it dug, the 96 nearest the start as the search hands
    // them over, and the bot at their edge: few of them are beside it, and it is a mass all the
    // same (the nearest block to the bot is 4.47 from the start, the nearest of all 2.83).
    {
        std::vector<BlockOffset> stone;
        for (int x = -9; x <= 9; ++x)
            for (int z = -9; z <= 9; ++z)
                for (int y = -2; y >= -10; --y) stone.push_back({x, y, z});
        auto len = [](BlockOffset const& o) { return o.x * o.x + o.y * o.y + o.z * o.z; };
        std::stable_sort(stone.begin(), stone.end(), [&](auto const& l, auto const& r) { return len(l) < len(r); });
        stone.erase(stone.begin(), stone.begin() + 10);
        stone.resize(96);
        int i = nextToGather(stone, {0, -1, -4}, 32, nullptr, kGatherShell, nullptr, 1);
        check(i >= 0 && std::sqrt((float)len(stone[i])) <= std::sqrt((float)len(stone[0])) + kGatherShell, "gather: stone is a mass from its edge too");
    }
    // A tree at the edge of the radius: one log inside it from the start, three beyond. From the
    // start only the first is in reach; standing at it, the next ones are.
    std::vector<BlockOffset> row{{22, 0, 22}, {23, 0, 23}, {24, 0, 24}, {25, 0, 25}};
    check(nextToGather(row, {0, 0, 0}, 32) == 0, "gather: from the start, the log inside the radius");
    check(nextToGather({{23, 0, 23}, {24, 0, 24}}, {0, 0, 0}, 32) == -1, "gather: nothing in reach from the start");
    check(nextToGather({{23, 0, 23}, {24, 0, 24}, {25, 0, 25}}, {21, 0, 21}, 32) == 0, "gather: from the tree, the rest of it");
    check(gatherSearchRadius(32, {0, 0, 0}) == 32, "gather: at the start the search is as wide as the radius");
    check(gatherSearchRadius(32, {21, 0, 21}) == 62, "gather: 30 blocks out, the search around the start is that much wider");
    check(gatherSearchRadius(32, {40, 0, 40}) == 64 && gatherSearchRadius(64, {0, 0, 0}) == 64, "gather: never wider than its range");
    check(nextToGather({{50, 0, 50}}, {48, 0, 48}, 32) == -1, "gather: no block beyond its range from the start, however near the bot");
    // A bot that a flee took 40 blocks from its pit still has the pit's stone to go back to.
    check(nextToGather({{1, -1, 0}, {2, -1, 0}}, {40, 0, 0}, 32) == 1, "gather: what is near the start stays in reach of a bot far from it (of one shell, the nearer to the bot)");
    check(nextToGather({{1, -1, 0}, {45, 0, 0}}, {40, 0, 0}, 32) == 0, "gather: and comes before what is near the bot, as the nearer shell");
    // A block far beyond the nearest is not taken while nearer ones are left, however near the bot is to it.
    std::vector<BlockOffset> two{{1, 0, 0}, {9, 0, 0}};
    check(nextToGather(two, {8, 0, 0}) == 0, "gather: the shell around the start comes before the bot's own distance");
    // Dirt under grass: the block under the bot's feet has no open face, one two blocks off at the foot of a bank has. Of one shell the open one comes first, however near the other.
    std::vector<BlockOffset> dirt{{0, -2, 0}, {2, -1, 0}};
    std::vector<char>        shut{1, 0};
    check(nextToGather(dirt, {0, 0, 0}) == 0 && nextToGather(dirt, {0, 0, 0}, 1e30f, &shut) == 1, "gather: a block whose drop the bot can get at before one that is closed in");
    std::vector<char> all{1, 1}, far{0, 1};
    check(nextToGather(dirt, {0, 0, 0}, 1e30f, &all) == 0, "gather: all closed in, the nearest as before");
    check(nextToGather(two, {8, 0, 0}, 1e30f, &far) == 0 && nextToGather({{1, 0, 0}, {9, 0, 0}}, {8, 0, 0}, 1e30f, &shut) == 0,
          "gather: the shell still comes first, closed in or not");
    // Two seams of ore under the start: two blocks a little nearer on one side, three on the other.
    // One block wanted, the nearer; three wanted, the seam that has them.
    std::vector<BlockOffset> seams{{-4, -8, 1}, {-4, -9, 1}, {6, -8, 0}, {6, -9, 0}, {6, -10, 0}};
    check(nextToGather(seams, {0, 0, 0}) == 0, "gather: one block wanted, the nearer seam");
    check(nextToGather(seams, {0, 0, 0}, 1e30f, nullptr, kGatherShell, nullptr, 3) == 2, "gather: three wanted, the seam of three");
    check(nextToGather(seams, {0, 0, 0}, 1e30f, nullptr, kGatherShell, nullptr, 2) == 0, "gather: two wanted, the nearer seam has them");
    // The first of the three taken: the next is under it, though the other seam is nearer to the start.
    std::vector<BlockOffset> after{{-4, -8, 1}, {-4, -9, 1}, {6, -9, 0}, {6, -10, 0}};
    check(nextToGather(after, {5, -8, 0}, 1e30f, nullptr, kGatherShell, nullptr, 2) == 2, "gather: and the seam is finished before the other is begun");
    std::vector<BlockOffset> last{{-4, -8, 1}, {-4, -9, 1}, {6, -10, 0}};
    check(nextToGather(last, {5, -9, 0}, 1e30f, nullptr, kGatherShell, nullptr, 1) == 2, "gather: down to its last block");
    check(nextToGather(last, {5, -9, 0}) != 2, "gather: with no count said, the shell as before");
    // The last of a seam strands the bot and the other seam does not: the one at its feet all the same.
    std::vector<BlockOffset> rest{{6, -10, 0}, {-4, -8, 1}};
    std::function<bool(int)> deep = [&](int i) { return rest[i].y <= -10; };
    check(nextToGather(rest, {6, -8, 1}, 1e30f, nullptr, 4.0f, &deep, 1) == 0, "gather: a block that strands the bot before a walk to one far off");
    std::vector<BlockOffset> near8{{6, -10, 0}, {14, -8, 1}};
    check(nextToGather(near8, {6, -8, 1}, 1e30f, nullptr, 4.0f, &deep, 1) == 0, "gather: or to one eight blocks off");
    std::vector<BlockOffset> pit{{0, -3, 0}, {2, -2, 0}};
    std::function<bool(int)> low = [&](int i) { return pit[i].y <= -3; };
    check(nextToGather(pit, {0, -1, 0}, 1e30f, nullptr, 4.0f, &low, 1) == 1, "gather: and one that does not, when it is a step away");
    std::vector<char> shut8{1, 0};
    check(nextToGather(near8, {6, -8, 1}, 1e30f, &shut8, 4.0f, nullptr, 1) == 0, "gather: a block closed in before one that lies open eight blocks off");
}

} // namespace

void craftPlan() {
    auto planks = [](char const* wood) {
        return RecipeInfo{std::string(wood) + "_planks", 0, 4, false, {{{std::string(wood) + "_log"}, 1}}};
    };
    std::vector<std::string> anyPlanks{"oak_planks", "birch_planks"};
    RecipeLookup             recipes = [&](std::string const& item) -> std::vector<RecipeInfo> {
        if (item == "oak_planks") return {planks("oak")};
        if (item == "birch_planks") return {planks("birch")};
        if (item == "stick") return {{"stick", 0, 4, false, {{anyPlanks, 2}}}};
        if (item == "crafting_table") return {{"crafting_table", 0, 1, false, {{anyPlanks, 4}}}};
        if (item == "wooden_pickaxe") return {{"wooden_pickaxe", 0, 1, true, {{anyPlanks, 3}, {{"stick"}, 2}}}};
        if (item == "iron_pickaxe") return {{"iron_pickaxe", 0, 1, true, {{{"iron_ingot"}, 3}, {{"stick"}, 2}}}};
        if (item == "iron_ingot") return {{"iron_ingot", 0, 9, false, {{{"iron_block"}, 1}}}, {"iron_ingot", 0, 1, false, {{{"iron_nugget"}, 9}}}};
        if (item == "iron_block") return {{"iron_block", 0, 1, true, {{{"iron_ingot"}, 9}}}};
        if (item == "iron_nugget") return {{"iron_nugget", 0, 9, false, {{{"iron_ingot"}, 1}}}};
        return {};
    };

    auto p = planCraft("wooden_pickaxe", 1, {{"birch_log", 2}}, recipes, true);
    check(p.ok() && p.steps.size() == 4 && p.steps.back().recipe.result == "wooden_pickaxe", "a pickaxe from two logs: planks, sticks, planks, pickaxe");
    check(p.steps.front().recipe.result == "birch_planks", "the planks are the kind the logs give");
    check(p.after["wooden_pickaxe"] == 1 && p.after["birch_planks"] == 3 && p.after["stick"] == 2 && !p.after.count("birch_log"), "what is left over is known");
    check(p.needsTable(), "and it needs a crafting table");

    auto shallow = planCraft("wooden_pickaxe", 1, {{"birch_log", 2}}, recipes, false);
    check(!shallow.ok() && shallow.missing["stick"] == 2 && shallow.missing["oak_planks"] == 3, "without ingredients it only says what the recipe lacks");
    auto ready = planCraft("wooden_pickaxe", 1, {{"oak_planks", 3}, {"stick", 2}}, recipes, false);
    check(ready.ok() && ready.steps.size() == 1, "with them it is one craft");

    auto iron = planCraft("iron_pickaxe", 1, {{"oak_log", 1}}, recipes, true);
    check(!iron.ok() && iron.missing.size() == 1 && iron.missing["iron_ingot"] == 3, "ingots are not made from blocks made of ingots: 3 ingots are missing");
    auto none = planCraft("wooden_pickaxe", 1, {}, recipes, true);
    check(!none.ok() && none.missing.size() == 1 && none.missing["oak_log"] == 2, "from nothing, the raw material is what is missing");
    check(none.either.count("oak_log") && none.either["oak_log"].empty(), "and it is said to stand for one of several (any planks)");
    check(shallow.either["oak_planks"].size() == 1 && shallow.either["oak_planks"][0] == "birch_planks" && !shallow.either.count("stick"),
          "what else a slot takes is listed with what is missing");
    check(iron.either.empty(), "nothing else does for an ingot");
    auto block = planCraft("iron_ingot", 9, {{"iron_block", 1}}, recipes, true);
    check(block.ok() && block.steps.size() == 1 && block.after["iron_ingot"] == 9, "an ingot from a block the bot has is fine");

    auto sticks = planCraft("stick", 5, {{"oak_planks", 4}}, recipes, false);
    check(sticks.ok() && sticks.steps[0].crafts == 2 && sticks.after["stick"] == 8, "five sticks take two crafts");
    auto table = planCraft("crafting_table", 1, {{"oak_planks", 2}, {"oak_log", 1}}, recipes, true);
    check(table.ok() && table.steps.size() == 2 && table.after["oak_planks"] == 2, "what is there is used before more is made");
    check(!planCraft("dirt", 1, {{"oak_log", 5}}, recipes, true).ok(), "no recipe, no plan");
}

void huntGround() {
    check(huntGoesToGround(12, 1), "at 12 with a blaze near: to ground");
    check(!huntGoesToGround(13, 4), "at 13: fights on (the flee reflex is for 8 and under)");
    check(!huntGoesToGround(5, 0), "none of the hunted near: not the hunt's to hide from");
    check(!huntComesOut(17, 20 * 30), "17 after 30 s: stays in");
    check(huntComesOut(18, 0), "18: out again");
    check(huntComesOut(9, kHuntWaitTicks), "90 s without healing: out anyway");
    check(huntWaitsInHole(15, true), "sent again in its hole at 15: heals first");
    check(!huntWaitsInHole(18, true), "at 18: out");
    check(!huntWaitsInHole(9, false), "in the open: the hunt goes on (going to ground is the other rule)");

    std::vector<ColumnXZ> bricks{{5, 0}, {20, 0}, {40, 0}, {0, 45}};
    check(newGround(bricks, {{0, 0}}, 32) == std::optional<size_t>{2}, "none in sight: on to the nearest ground not looked from");
    check(newGround(bricks, {{0, 0}, {36, 2}}, 32) == std::optional<size_t>{3}, "nor what the last walk saw");
    check(!newGround(bricks, {{0, 0}, {36, 2}, {0, 40}}, 32), "all of it looked from");

    check(huntTunnelsOut(3, true, 0), "three at the mouth of its hole: out by a tunnel");
    check(!huntTunnelsOut(2, true, 0), "two: fought at the mouth");
    check(!huntTunnelsOut(8, false, 0), "in the open: no hole to tunnel from");
    check(!huntTunnelsOut(8, true, kHuntTunnels), "tried enough");
    check(huntWalksTo(2, false), "a walk for a shot to a blaze with two others by it");
    check(!huntWalksTo(3, false), "...not among three");
    check(!huntWalksTo(0, true), "...nor back where it fled from lately");
    std::vector<Crowded> fled{{0, 56, 0, 1000}};
    check(huntFledNear(fled, 6, 54, 5, 2000), "fled from lately, 8 blocks off");
    check(!huntFledNear(fled, 12, 56, 0, 2000), "...not 12 off");
    check(!huntFledNear(fled, 0, 56, 0, 1000 + kHuntFledFor + 1), "...nor long ago");
    auto way = huntTunnelWay(-5, 2, 0);
    check(way.dx == -1 && way.dz == 0, "the crowd to the east: west first");
    way = huntTunnelWay(-5, 2, 1);
    check(way.dx == 0 && way.dz == 1, "then the other axis, away");
    way = huntTunnelWay(-5, 2, 3);
    check(way.dx == 1 && way.dz == 0, "toward them last");

    ChaseWatch under; // below a ledge: as near as the game's navigation gets
    bool       stalled = false;
    for (int i = 0; i < kChaseStall; ++i) stalled = under.tick(9.0f);
    check(!stalled, "8 s at 9 blocks, the first of them new: not yet");
    check(under.tick(8.8f), "a moment more and hardly nearer: the chase is getting nowhere");
    ChaseWatch nearing;
    stalled = false;
    for (int i = 0; i < 400; ++i) stalled = stalled || nearing.tick(45.0f - 0.1f * i);
    check(!stalled, "getting nearer all the time: goes on");
    ChaseWatch blows;
    stalled = false;
    for (int i = 0; i < 600; ++i) stalled = stalled || blows.tick(i % 100 < 5 ? 2.5f : 6.0f);
    check(!stalled, "in reach every 5 s: goes on");
    ChaseWatch gone;
    stalled = false;
    for (int i = 0; i < 400; ++i) stalled = stalled || gone.tick(i < 100 ? 9.0f : 26.0f - 0.05f * (i - 100));
    check(!stalled, "teleported off after 5 s, then nearer again: goes on");
}

void packRoom() {
    std::vector<PackSlot> held;
    for (int i = 9; i < 36; ++i) held.push_back({i, "minecraft:netherrack", i == 20 ? 64 : 60});
    check(rubbleToDrop(held).empty(), "nine slots free: nothing is dropped");
    for (int i = 0; i < 9; ++i) held.push_back({i, i == 4 ? "minecraft:cobblestone" : "minecraft:diamond_sword", 1});
    auto drop = rubbleToDrop(held);
    check(drop.size() == 26, "a full pack lets go of all its rubble but two stacks");
    check(std::find(drop.begin(), drop.end(), 4) == drop.end(), "...the one in the hotbar is kept, however small");
    check(std::find(drop.begin(), drop.end(), 20) == drop.end(), "...and the fullest");
    for (int s : drop) check(s >= 9, "...and nothing but rubble goes");
    std::vector<PackSlot> mixed;
    for (int i = 0; i < 36; ++i) mixed.push_back({i, i < 6 ? "minecraft:cobblestone" : "minecraft:netherrack", 64});
    check(rubbleToDrop(mixed).size() == 34 && rubbleToDrop(mixed, 4).size() == 30, "...and four stacks of stone for tools besides, when asked");
    std::vector<PackSlot> full;
    for (int i = 0; i < 36; ++i) full.push_back({i, "minecraft:water_bucket", 1});
    check(rubbleToDrop(full).empty(), "a pack full of other things keeps them");
    check(!isRubble("minecraft:blaze_rod") && !isRubble("minecraft:obsidian"), "a rod is no rubble");
}

int main() {
    packRoom();
    progressWatch();
    cooldown();
    reflexEat();
    reflexFight();
    reflexFlee();
    reflexCreeper();
    reflexOutnumbered();
    reflexDeadly();
    reflexKeepsUp();
    reflexYield();
    reflexDouse();
    toolChoice();
    reflexDrink();
    reflexBlock();
    deathSpots();
    shotAtBot();
    shooterArc();
    reflexSurface();
    huntGround();
    reflexPursued();
    observation();
    reach();
    danger();
    flee();
    gaze();
    blockMatch();
    blockOrder();
    events();
    tickBudget();
    scaffoldPolicy();
    inventoryDiff();
    crafting();
    craftPlan();
    pathfinderTests();
    pocketTests();
    areaTests();
    farmTests();
    obtainTests();
    menuTests();
    nicheTests();
    prospectTests();
    portalTests();
    strongholdTests();
    ballisticsTests();
    cloudTests();
    arrowPathTests();
    highArcTests();
    cloudHysteresisTests();
    fireballTests();
    ledgeTests();
    wayUpTests();
    if (gFailures == 0) std::printf("all tests passed\n");
    return gFailures == 0 ? 0 : 1;
}
