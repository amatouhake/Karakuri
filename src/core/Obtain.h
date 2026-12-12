#pragma once

// Getting an item from nothing (docs/DESIGN.md 5.2, L3): which one skill to run next toward
// "have `count` of `item`". Pure: the mod supplies the recipes, and this file knows where raw
// materials come from (which blocks, with which tool; which item out of a furnace).
//
// It is asked again after every skill with the inventory as it is then, so it holds no plan: a
// gather that came back short, a tool that broke or a death on the way only change the answer.

#include "core/Armor.h"
#include "core/Crafting.h"

#include <cmath>
#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace karakuri {

// Where a raw material comes from.
struct Source {
    enum class Kind { Gather, Smelt, Fill, Carve, Hunt };
    Kind             kind;
    std::string_view item;    // what it gives; with a leading *, every item whose name ends so
    std::string_view from;    // Gather, Fill: a block pattern for find_blocks; Smelt, Carve: the item that goes in;
                              // Hunt: the entity type that drops it
    int              tier{0}; // Gather: the pickaxe it takes (0 none, 1 wooden, 2 stone, 3 iron, 4 diamond);
                              // Hunt: 1 when it is a monster, which wants a sword first; 2 when
                              // it hits hard enough to want iron armor too (endermen, blazes)
    std::string_view needs{}; // an item the inventory must hold first (Fill: what is filled; Carve: the tool)
};

inline constexpr Source kSources[] = {
    // Any log makes planks, and a craft plan asks for the first alternative of "any planks",
    // whichever wood that is: a log of any name comes from any tree.
    {Source::Kind::Gather, "*_log", "*_log", 0},
    {Source::Kind::Gather, "minecraft:dirt", "dirt,grass_block", 0},
    {Source::Kind::Gather, "minecraft:sand", "sand", 0},
    {Source::Kind::Gather, "minecraft:gravel", "gravel", 0},
    {Source::Kind::Gather, "minecraft:cobblestone", "stone,cobblestone", 1},
    {Source::Kind::Gather, "minecraft:cobbled_deepslate", "deepslate,cobbled_deepslate", 1},
    {Source::Kind::Gather, "minecraft:coal", "coal_ore,deepslate_coal_ore", 1},
    {Source::Kind::Gather, "minecraft:raw_iron", "iron_ore,deepslate_iron_ore", 2},
    {Source::Kind::Gather, "minecraft:raw_copper", "copper_ore,deepslate_copper_ore", 2},
    {Source::Kind::Gather, "minecraft:lapis_lazuli", "lapis_ore,deepslate_lapis_ore", 2},
    {Source::Kind::Gather, "minecraft:raw_gold", "gold_ore,deepslate_gold_ore", 3},
    {Source::Kind::Gather, "minecraft:redstone", "redstone_ore,deepslate_redstone_ore,lit_redstone_ore,lit_deepslate_redstone_ore", 3},
    {Source::Kind::Gather, "minecraft:diamond", "diamond_ore,deepslate_diamond_ore", 3},
    // Gravel drops flint one time in ten: a gather that comes back short breaks more, and the next
    // answer asks again.
    {Source::Kind::Gather, "minecraft:flint", "gravel", 0},
    {Source::Kind::Gather, "minecraft:pumpkin", "pumpkin", 0},
    // Shears on a placed pumpkin: no recipe makes one. Worn, endermen do not turn on whoever looks at
    // them (the dragon's fight wears it).
    {Source::Kind::Carve, "minecraft:carved_pumpkin", "minecraft:pumpkin", 0, "minecraft:shears"},
    // Obsidian in sight is mined; where there is none, the mod makes it out of lava with the water
    // the bucket holds (task E). Either way it takes a diamond pickaxe.
    {Source::Kind::Gather, "minecraft:obsidian", "obsidian", 4, "minecraft:water_bucket"},
    {Source::Kind::Fill, "minecraft:water_bucket", "water", 0, "minecraft:bucket"},
    {Source::Kind::Fill, "minecraft:lava_bucket", "lava", 0, "minecraft:bucket"},
    // Drops: killed until enough have dropped (a kill drops none to a few). Animals by day in the
    // open; spiders and endermen mostly at night; blazes only in a Nether fortress.
    {Source::Kind::Hunt, "minecraft:feather", "chicken", 0},
    {Source::Kind::Hunt, "minecraft:beef", "cow", 0},
    {Source::Kind::Hunt, "minecraft:leather", "cow", 0},
    {Source::Kind::Hunt, "minecraft:porkchop", "pig", 0},
    {Source::Kind::Hunt, "minecraft:mutton", "sheep", 0},
    {Source::Kind::Hunt, "minecraft:chicken", "chicken", 0},
    {Source::Kind::Hunt, "minecraft:string", "spider", 1},
    {Source::Kind::Hunt, "minecraft:ender_pearl", "enderman", 2},
    {Source::Kind::Hunt, "minecraft:blaze_rod", "blaze", 2},
    {Source::Kind::Smelt, "minecraft:cooked_beef", "minecraft:beef"},
    {Source::Kind::Smelt, "minecraft:cooked_porkchop", "minecraft:porkchop"},
    {Source::Kind::Smelt, "minecraft:cooked_mutton", "minecraft:mutton"},
    {Source::Kind::Smelt, "minecraft:cooked_chicken", "minecraft:chicken"},
    {Source::Kind::Smelt, "minecraft:iron_ingot", "minecraft:raw_iron"},
    {Source::Kind::Smelt, "minecraft:copper_ingot", "minecraft:raw_copper"},
    {Source::Kind::Smelt, "minecraft:gold_ingot", "minecraft:raw_gold"},
    {Source::Kind::Smelt, "minecraft:stone", "minecraft:cobblestone"},
    {Source::Kind::Smelt, "minecraft:glass", "minecraft:sand"},
    {Source::Kind::Smelt, "minecraft:charcoal", "minecraft:oak_log"},
};

inline Source const* sourceOf(std::string_view item) {
    for (auto const& s : kSources) {
        if (s.item == item) return &s;
        if (s.item.front() == '*' && item.size() >= s.item.size() - 1 && item.substr(item.size() - (s.item.size() - 1)) == s.item.substr(1)) return &s;
    }
    return nullptr;
}

inline constexpr std::string_view kPickaxes[] = {
    "minecraft:wooden_pickaxe", "minecraft:stone_pickaxe", "minecraft:iron_pickaxe", "minecraft:diamond_pickaxe", "minecraft:netherite_pickaxe",
};
// The best pickaxe in the inventory as a tier: 0 none, 1 wooden, 2 stone, 3 iron, 4 diamond and better.
inline int pickaxeTier(ItemCounts const& inv) {
    int best = 0;
    for (int i = 0; i < 5; ++i)
        if (auto it = inv.find(std::string(kPickaxes[i])); it != inv.end() && it->second > 0) best = std::min(4, i + 1);
    return best;
}

// The first iron piece the bot lacks, when it does not have iron or better for every slot. `inv`
// counts what it wears too.
inline std::optional<std::string> ironArmorMissing(ItemCounts const& inv) {
    for (auto const& want : kIronArmor) {
        auto need = armorPiece(want);
        bool ok   = false;
        for (auto const& [name, n] : inv)
            if (auto p = armorPiece(name); n > 0 && p && p->part == need->part && p->points >= need->points) ok = true;
        if (!ok) return std::string(want);
    }
    return std::nullopt;
}

// What a bot is to carry before it digs deep or hunts what fights back, the first it lacks: iron
// armor, then a shield, which the block reflex raises at a creeper or a blaze's fireballs
// (core/Reflex.h). The shield only with the wood and the iron for it in the pack: its planks are on
// the surface, and a bot at the bottom of a mine or in the Nether is not sent back for them. `inv` counts what it
// wears and holds in its off hand.
inline std::optional<std::string> gearMissing(ItemCounts const& inv) {
    if (auto piece = ironArmorMissing(inv)) return piece;
    if (auto it = inv.find("minecraft:shield"); it != inv.end() && it->second > 0) return std::nullopt;
    int wood = 0;
    for (auto const& [name, n] : inv) {
        std::string_view v(name);
        if (v.ends_with("_planks")) wood += n;
        else if (v.ends_with("_log") || v.ends_with("_stem")) wood += 4 * n;
    }
    auto ingot = inv.find("minecraft:iron_ingot");
    if (wood >= 6 && ingot != inv.end() && ingot->second > 0) return std::string("minecraft:shield");
    return std::nullopt;
}

// Whether the inventory holds a sword.
inline bool armed(ItemCounts const& inv) {
    for (auto const& [name, n] : inv)
        if (n > 0 && name.size() >= 6 && std::string_view(name).substr(name.size() - 6) == "_sword") return true;
    return false;
}

// What burns in a furnace, and how many items one of it smelts (the game's burn times over 200).
struct Fuel {
    std::string_view suffix; // matched at the end of the item's name
    float            smelts;
};
inline constexpr Fuel kFuels[] = {
    {":coal", 8}, {":charcoal", 8}, {"_log", 1.5f}, {"_planks", 1.5f}, {":stick", 0.5f},
};
inline float fuelIn(ItemCounts const& inv) {
    float total = 0;
    for (auto const& [name, n] : inv)
        for (auto const& f : kFuels)
            if (name.size() >= f.suffix.size() && std::string_view(name).substr(name.size() - f.suffix.size()) == f.suffix) {
                total += f.smelts * (float)n;
                break;
            }
    return total;
}

// What a smelt is planned on: coal, charcoal and logs. A furnace takes one kind of fuel at a time,
// and loaded with what was left over it burned the planks and the sticks the last craft was to be
// made of (seen: a walk back to the trees for one more log, after the smelt, every time).
inline float stockFuel(ItemCounts const& inv) {
    float total = 0;
    for (auto const& [name, n] : inv)
        for (auto const& f : kFuels)
            if (f.suffix != "_planks" && f.suffix != ":stick" && name.size() >= f.suffix.size() && std::string_view(name).substr(name.size() - f.suffix.size()) == f.suffix) {
                total += f.smelts * (float)n;
                break;
            }
    return total;
}

inline constexpr int kLogBatch = 4; // logs a gather for wood takes at least
// Blocks from which a dig is not started with a wooden pickaxe when a stone one can be made.
inline constexpr int kWoodenDig = 32;

// What is around the bot that the inventory does not show.
struct Nearby {
    bool furnace{false}; // a furnace within the smelt job's search
    bool table{false};   // a crafting table within the craft job's search
    bool obsidian{false}; // obsidian in sight: mined as it is, with no water to cast it from lava
};

// The next skill toward the goal.
struct ObtainStep {
    enum class Kind {
        Have,   // the inventory holds it: nothing to do
        Craft,  // craft `count` of `item`, with its ingredients
        Gather, // gather `count` blocks matching `item` (a pattern)
        Smelt,  // smelt `count` of `item`
        Fill,   // fill a bucket from a block matching `item` (a pattern), `count` times
        Carve,  // carve `count` of `item` (a pumpkin) with shears
        Hunt,   // kill entities of type `item` until `count` more of `toward` have dropped
        Stuck,  // no way known: `why`
    };
    Kind        kind{Kind::Stuck};
    std::string item;
    int         count{0};
    std::string why;
    std::string toward; // the item this step is for (the goal, or something on the way to it)
};

namespace detail {

struct Obtainer {
    ItemCounts const&   inv;
    RecipeLookup const& recipes;
    Nearby              nearby;
    bool                batch{true}; // a gather for wood takes kLogBatch at least (not when adding up ahead)

    int have(std::string const& item) const {
        auto it = inv.find(item);
        return it == inv.end() ? 0 : it->second;
    }

    ObtainStep stuck(std::string const& item, std::string why) const { return {ObtainStep::Kind::Stuck, item, 0, std::move(why), item}; }

    // The next step toward having `count` of `item` in all.
    ObtainStep need(std::string const& item, int count, int depth) const {
        if (have(item) >= count) return {ObtainStep::Kind::Have, item, count, {}, item};
        if (depth > 8) return stuck(item, "the way to " + item + " goes in a circle");
        int more = count - have(item);

        // A raw material with a known source comes from there, also when a recipe makes it too
        // (an ingot out of a block of ingots is no way to get the first one).
        if (auto const* s = sourceOf(item)) {
            if (s->kind == Source::Kind::Fill) {
                if (have(std::string(s->needs)) == 0) return need(std::string(s->needs), 1, depth + 1);
                return {ObtainStep::Kind::Fill, std::string(s->from), 1, {}, item};
            }
            if (s->kind == Source::Kind::Carve) {
                if (have(std::string(s->needs)) == 0) return need(std::string(s->needs), 1, depth + 1);
                if (have(std::string(s->from)) < more) return need(std::string(s->from), more, depth + 1);
                return {ObtainStep::Kind::Carve, std::string(s->from), more, {}, item};
            }
            if (s->kind == Source::Kind::Hunt) {
                if (s->tier >= 1 && !armed(inv)) return need("minecraft:stone_sword", 1, depth + 1);
                if (s->tier >= 2)
                    if (auto piece = gearMissing(inv)) return need(*piece, 1, depth + 1);
                return {ObtainStep::Kind::Hunt, std::string(s->from), more, {}, item};
            }
            if (s->kind == Source::Kind::Gather) {
                // With stone for it in hand the pickaxe to make is a stone one: when there is none, and
                // before a long dig with a wooden one, which lasts 59 blocks (seen: three wooden
                // pickaxes worn out toward 128 cobblestone, 91 of it in hand, and the order failed).
                if (s->tier >= 1 && pickaxeTier(inv) < 2 && have("minecraft:cobblestone") >= 3 && (pickaxeTier(inv) == 0 || more >= kWoodenDig))
                    return need("minecraft:stone_pickaxe", 1, depth + 1);
                if (pickaxeTier(inv) < s->tier) return need(std::string(kPickaxes[s->tier - 1]), 1, depth + 1);
                bool minedAsItIs = item == "minecraft:obsidian" && nearby.obsidian;
                if (!s->needs.empty() && have(std::string(s->needs)) == 0 && !minedAsItIs) return need(std::string(s->needs), 1, depth + 1);
                // Ore is under the ground, where it is dark by day too: not without a weapon (seen: a
                // bot with the raw iron in its hands, killed by three zombies in the cave it came from).
                if (s->tier >= 2 && !armed(inv)) return need("minecraft:stone_sword", 1, depth + 1);
                // Deep down, where diamonds, gold and lava lie, the caves are wide and full: a bot with
                // a stone sword and no armor, looking for diamonds at y -12, was blown from 20 to 8 by
                // a creeper and shot dead by skeletons. Iron armor and a shield first, as a player gets them.
                if (s->tier >= 3)
                    if (auto piece = gearMissing(inv)) return need(*piece, 1, depth + 1);
                // Wood goes into nearly everything on the way (planks, sticks, a table, fuel): a
                // walk to a tree for the one log the next craft lacks was made five times over.
                if (batch && s->from == "*_log") more = std::max(more, kLogBatch);
                return {ObtainStep::Kind::Gather, std::string(s->from), more, {}, item};
            }
            std::string input(s->from);
            // Everything a smelt needs before it starts: the furnace, the fuel, then what goes in.
            if (!nearby.furnace && have("minecraft:furnace") == 0) return need("minecraft:furnace", 1, depth + 1);
            if (stockFuel(inv) < (float)more) {
                // Wood burns and is everywhere; what is smelted is not counted as its own fuel.
                int logs = have("minecraft:oak_log") + (int)std::ceil(((float)more - stockFuel(inv)) / 1.5f);
                if (input == "minecraft:oak_log") logs += more;
                return need("minecraft:oak_log", logs, depth + 1);
            }
            if (have(input) < more) return need(input, more, depth + 1);
            return {ObtainStep::Kind::Smelt, input, more, {}, item};
        }

        auto plan = planCraft(item, more, inv, recipes, true);
        if (plan.ok()) {
            // A 3x3 recipe and no crafting table around: the craft makes one first when there is
            // material for both. When there is not, the table comes first, as its own goal.
            std::string const table = "minecraft:crafting_table";
            if (plan.needsTable() && !nearby.table && have(table) == 0 && item != table) {
                auto first = planCraft(table, 1, inv, recipes, true);
                if (!first.ok() || !planCraft(item, more, first.after, recipes, true).ok()) return need(table, 1, depth + 1);
            }
            return {ObtainStep::Kind::Craft, item, more, {}, item};
        }
        if (plan.steps.empty() && plan.missing.empty()) return stuck(item, "no recipe makes " + item + ", and no block or furnace is known to give it");
        // Short of raw materials: get the first of them. `missing` counts what is lacking on top
        // of the inventory.
        for (auto const& [raw, n] : plan.missing) {
            if (raw == item) continue;
            auto step = need(raw, have(raw) + n, depth + 1);
            if (step.kind != ObtainStep::Kind::Have) return step;
        }
        return stuck(item, "no recipe makes " + item + " from what can be gathered");
    }
};

// Whether an item can be had from nothing: it has a source, or a recipe all of whose slots have an
// alternative that can.
struct Reach {
    RecipeLookup const&         recipes;
    std::map<std::string, bool> memo;
    std::vector<std::string>    stack;

    bool item(std::string const& name, int depth) {
        if (sourceOf(name)) return true;
        if (auto it = memo.find(name); it != memo.end()) return it->second;
        if (depth > 6 || std::find(stack.begin(), stack.end(), name) != stack.end()) return false; // not remembered: true of this way only
        stack.push_back(name);
        bool ok = false;
        for (auto const& r : recipes(name))
            if (recipe(r, depth + 1)) {
                ok = true;
                break;
            }
        stack.pop_back();
        if (stack.empty()) memo[name] = ok;
        return ok;
    }
    bool recipe(RecipeInfo const& r, int depth) {
        for (auto const& q : r.reqs) {
            bool any = false;
            for (auto const& a : q.accepts)
                if (item(a, depth)) {
                    any = true;
                    break;
                }
            if (!any) return false;
        }
        return true;
    }
    // 0: gathered as it is; 1: out of a furnace; 2: can be made; 3: none of these.
    int rank(std::string const& name) {
        if (auto const* s = sourceOf(name)) return s->kind == Source::Kind::Gather ? 0 : 1;
        return item(name, 0) ? 2 : 3;
    }
    // How far a recipe is from what can be gathered: each slot's best alternative, added up.
    int rank(RecipeInfo const& r) {
        int sum = 0;
        for (auto const& q : r.reqs) {
            int best = 3;
            for (auto const& a : q.accepts) best = std::min(best, rank(a));
            sum += best;
        }
        return sum;
    }
};

} // namespace detail

// The recipes with what leads back to something with a source first. The craft plan takes an
// item's first recipe and a slot's first alternative when it has nothing to go on, and names that
// as what is missing: sticks out of bamboo (seen: "no recipe makes bamboo" for a stone pickaxe, and
// "short of 2 bamboo, 1 charcoal" for a torch), "any stone" as blackstone. So of the recipes those
// that can be had from nothing come first, the nearer to what is gathered before the farther; and
// of each slot's alternatives one that is gathered, then one out of a furnace, then one to be made.
inline RecipeLookup sourcedFirst(RecipeLookup recipes) {
    struct State {
        RecipeLookup  recipes;
        detail::Reach reach;
        explicit State(RecipeLookup r) : recipes(std::move(r)), reach{recipes, {}, {}} {}
    };
    auto st = std::make_shared<State>(std::move(recipes));
    return [st](std::string const& name) {
        auto& reach = st->reach;
        auto  list  = st->recipes(name);
        for (auto& r : list)
            for (auto& q : r.reqs)
                std::stable_sort(q.accepts.begin(), q.accepts.end(), [&](std::string const& a, std::string const& b) {
                    return reach.rank(a) < reach.rank(b);
                });
        std::vector<std::pair<int, RecipeInfo>> ranked;
        for (auto& r : list) {
            int k = reach.recipe(r, 0) ? reach.rank(r) : 1000;
            ranked.emplace_back(k, std::move(r));
        }
        std::stable_sort(ranked.begin(), ranked.end(), [](auto const& a, auto const& b) { return a.first < b.first; });
        list.clear();
        for (auto& [k, r] : ranked) list.push_back(std::move(r));
        return list;
    };
}

namespace detail {

// What a step leaves behind, as the jobs do it, for looking ahead: a gather gives what it is for;
// a craft that needs a table makes and places one; a smelt places the furnace and burns what burns.
// False when the step cannot be played (the look ahead ends there, nothing more).
inline bool pretend(ObtainStep const& s, ItemCounts& inv, Nearby& near, RecipeLookup const& recipes) {
    std::string const table = "minecraft:crafting_table";
    switch (s.kind) {
    case ObtainStep::Kind::Gather:
        inv[s.toward] += s.count;
        return true;
    case ObtainStep::Kind::Craft: {
        auto plan = planCraft(s.item, s.count, inv, recipes, true);
        if (!plan.ok()) return false;
        if (plan.needsTable() && !near.table && inv[table] == 0) {
            auto first = planCraft(table, 1, inv, recipes, true);
            if (!first.ok()) return false;
            plan = planCraft(s.item, s.count, first.after, recipes, true);
            if (!plan.ok()) return false;
        }
        inv = plan.after;
        if (plan.needsTable() && !near.table) {
            if (--inv[table] < 0) return false;
            near.table = true;
        }
        return true;
    }
    case ObtainStep::Kind::Fill: {
        auto const* src = sourceOf(s.toward);
        if (!src || --inv[std::string(src->needs)] < 0) return false;
        inv[s.toward] += 1;
        return true;
    }
    case ObtainStep::Kind::Hunt:
        inv[s.toward] += s.count;
        return true;
    case ObtainStep::Kind::Carve:
        if ((inv[s.item] -= s.count) < 0) return false;
        inv[s.toward] += s.count;
        return true;
    case ObtainStep::Kind::Smelt: {
        if (!near.furnace) {
            if (--inv["minecraft:furnace"] < 0) return false;
            near.furnace = true;
        }
        if (inv[s.item] < s.count) return false;
        inv[s.item] -= s.count;
        float left = (float)s.count;
        for (auto const& f : kFuels) // the best fuel first
            for (auto& [name, n] : inv)
                if (name != s.item && name.size() >= f.suffix.size() && std::string_view(name).substr(name.size() - f.suffix.size()) == f.suffix)
                    while (n > 0 && left > 0) {
                        --n;
                        left -= f.smelts;
                    }
        if (left > 0) return false;
        inv[s.toward] += s.count;
        return true;
    }
    default:
        return false;
    }
}

} // namespace detail

inline constexpr int kGatherBatch = 64; // a gather is not made longer than this by what comes after it
inline constexpr int kLookAhead   = 40; // steps played ahead to add the gathers up

// How many blocks of each pattern the steps from here to the goal gather in all, when each step is
// taken as it comes (the inventory of every later step is pretended). The first gather of a kind
// then takes that many (seen: 8 stone for a furnace, then 3 for a pickaxe, then 2 for a sword,
// three digs from one place; and logs at the start and again at the end). Each gather is counted
// as what its step lacks, not as the few logs a walk to a tree takes at least: added up, those
// made eight logs of the five an iron pickaxe takes (three for the crafts, two for the fire).
inline std::map<std::string, int> gathersAhead(std::string const& item, int count, ItemCounts inv, RecipeLookup const& known, Nearby nearby) {
    std::map<std::string, int> total;
    bool                       moved = false;
    for (int i = 0; i < kLookAhead; ++i) {
        auto s = detail::Obtainer{inv, known, nearby, false}.need(item, count, 0);
        if (s.kind == ObtainStep::Kind::Have || s.kind == ObtainStep::Kind::Stuck) break;
        if (s.kind == ObtainStep::Kind::Gather) total[s.item] += s.count;
        if (!detail::pretend(s, inv, nearby, known)) break;
        // The first gather is a walk: what stood beside the bot when it was asked does not stand
        // beside it after (seen: a table at the spawn counted on, a new one made twenty blocks off
        // out of a log the fire was to have, and a second walk for logs). A station the bot puts
        // down on the way is where it works, and stays counted.
        if (s.kind == ObtainStep::Kind::Gather && !moved) {
            nearby = {};
            moved  = true;
        }
    }
    return total;
}

// The next skill to run toward having `count` of `item`, from the inventory as it is. A gather
// takes what the later steps will ask of the same blocks too, as far as the tool in hand lasts.
// `known` is the recipes as sourcedFirst gives them: a job keeps one, so what it has worked out
// about the recipes is not worked out again for every step (seen: 44 ms for one answer).
inline ObtainStep nextToObtainKnown(std::string const& item, int count, ItemCounts const& inv, RecipeLookup const& known, Nearby nearby = {}) {
    auto step = detail::Obtainer{inv, known, nearby}.need(item, count, 0);
    if (step.kind != ObtainStep::Kind::Gather) return step;
    auto ahead = gathersAhead(item, count, inv, known, nearby);
    int  all   = std::min(ahead[step.item], kGatherBatch);
    // A wooden pickaxe lasts 59 blocks, and a long dig waits for a stone one (kWoodenDig).
    if (auto const* s = sourceOf(step.toward); s && s->tier >= 1 && pickaxeTier(inv) < 2) all = std::min(all, kWoodenDig - 1);
    step.count = std::max(step.count, all);
    return step;
}
inline ObtainStep nextToObtain(std::string const& item, int count, ItemCounts const& inv, RecipeLookup const& recipes, Nearby nearby = {}) {
    return nextToObtainKnown(item, count, inv, sourcedFirst(recipes), nearby);
}

} // namespace karakuri
