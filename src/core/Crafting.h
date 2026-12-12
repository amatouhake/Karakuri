#pragma once

// Ingredient allocation for crafting (docs/DESIGN.md 8.1: same rules, direct means). Pure: the mod
// turns a game recipe into Requirements (one per ingredient slot, each accepting a set of item
// names) and asks whether the inventory covers them. Greedy: the scarcest choices are taken first,
// which is enough for vanilla recipes (alternatives are things like "any planks").

#include "core/Inventory.h"

#include <algorithm>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace karakuri {

struct Requirement {
    std::vector<std::string> accepts; // item names that satisfy this slot
    int                      count{1};
};

// Items to take from the inventory for `times` crafts, or nothing if the inventory falls short.
inline std::optional<ItemCounts> allocate(std::vector<Requirement> const& reqs, ItemCounts inv, int times = 1) {
    // Requirements with fewer alternatives first, so a flexible slot does not eat a scarce item.
    std::vector<Requirement const*> order;
    for (auto const& r : reqs) order.push_back(&r);
    std::stable_sort(order.begin(), order.end(), [](auto* a, auto* b) { return a->accepts.size() < b->accepts.size(); });

    ItemCounts take;
    for (auto const* r : order) {
        int need = r->count * times;
        // Prefer the alternative the inventory has most of.
        std::vector<std::string> alts = r->accepts;
        std::stable_sort(alts.begin(), alts.end(), [&](auto const& a, auto const& b) { return inv[a] > inv[b]; });
        for (auto const& name : alts) {
            int use = std::min(need, inv[name]);
            if (use <= 0) continue;
            inv[name] -= use;
            take[name] += use;
            need -= use;
            if (need == 0) break;
        }
        if (need > 0) return std::nullopt;
    }
    return take;
}

// Number of crafts needed for `wanted` items when one craft yields `perCraft`.
inline int craftsFor(int wanted, int perCraft) { return perCraft <= 0 ? 0 : (wanted + perCraft - 1) / perCraft; }

// ---- Planning a craft with its ingredients (docs/DESIGN.md 5.2, the exact part of L3) ----------
//
// "Make a wooden pickaxe" from two logs is four crafts: planks, planks, sticks, pickaxe. The
// dependencies are exact, so they are solved here instead of by an agent calling craft once per
// step. Pure: the mod supplies the game's recipes through a lookup.

struct RecipeInfo {
    std::string              result;
    int                      resultAux{0};
    int                      perCraft{1};
    bool                     needsTable{false};
    std::vector<Requirement> reqs;
};

// The recipes that make an item, the preferred one first. Empty for raw materials.
using RecipeLookup = std::function<std::vector<RecipeInfo>(std::string const&)>;

struct CraftStep {
    RecipeInfo recipe;
    int        crafts{1};
};

struct CraftPlan {
    std::vector<CraftStep> steps;   // in order; the last one makes the wanted item
    ItemCounts             missing; // what the inventory lacks for it, down to raw materials when planning deep
    ItemCounts             after;   // the inventory once every step is done (as if the missing items were there)
    // Missing items that stand for one of several: the others that would do as well, or none
    // listed when the choice was made further up (oak logs for "any planks").
    std::map<std::string, std::vector<std::string>> either;

    [[nodiscard]] bool ok() const { return missing.empty() && !steps.empty(); }
    [[nodiscard]] bool needsTable() const {
        for (auto const& s : steps)
            if (s.recipe.needsTable) return true;
        return false;
    }
};

namespace detail {

// The first requirement the inventory cannot cover for `times` crafts, and by how much. Same order
// and choices as allocate().
inline std::optional<std::pair<Requirement const*, int>>
firstShortfall(std::vector<Requirement> const& reqs, ItemCounts inv, int times) {
    std::vector<Requirement const*> order;
    for (auto const& r : reqs) order.push_back(&r);
    std::stable_sort(order.begin(), order.end(), [](auto* a, auto* b) { return a->accepts.size() < b->accepts.size(); });
    for (auto const* r : order) {
        int need = r->count * times;
        for (auto const& name : r->accepts) {
            int use = std::min(need, inv[name]);
            inv[name] -= use;
            need      -= use;
        }
        if (need > 0) return std::pair{r, need};
    }
    return std::nullopt;
}

struct CraftPlanner {
    RecipeLookup const&      recipes;
    bool                     deep;
    ItemCounts               inv;
    std::vector<CraftStep>   steps;
    ItemCounts               missing;
    std::vector<std::string> making; // the items being planned up the stack: a recipe must not need itself
    std::vector<std::string> loops;  // items up the stack this plan ran back into (ingot from block from ingot)

    std::map<std::string, std::vector<std::string>> either;
    int                      arbitrary{0}; // inside the first of several alternatives, taken for want of a better

    void lack(std::string const& item, int n, std::vector<std::string> const& accepts) {
        missing[item] += n;
        inv[item]     += n; // carry on as if it were there, so the list of what is missing is complete
        if (arbitrary > 0) either[item] = {};
        else if (accepts.size() > 1 && !either.count(item))
            for (auto const& a : accepts)
                if (a != item) either[item].push_back(a);
    }

    // Plans `count` more of `item`. False when no recipe can be planned at all (a raw material, or
    // only recipes that lead back to it: ingot from block from ingot).
    bool make(std::string const& item, int count, int depth) {
        if (depth > 6 || std::find(making.begin(), making.end(), item) != making.end()) {
            loops.push_back(item);
            return false;
        }
        auto options = recipes(item);
        if (options.empty()) return false;
        making.push_back(item);
        // Nor one that uses up an item being made up the stack, even one in the inventory: with two
        // ingots for boots that take four, nuggets from the two and the two back from the nuggets
        // made nothing, sixteen times over, and the boots had no plan (seen in a game).
        std::erase_if(options, [&](RecipeInfo const& r) {
            for (auto const& q : r.reqs)
                if (!q.accepts.empty() && std::all_of(q.accepts.begin(), q.accepts.end(), [&](std::string const& a) {
                        return std::find(making.begin(), making.end(), a) != making.end();
                    })) {
                    loops.push_back(q.accepts.front());
                    return true;
                }
            return false;
        });
        // The first recipe that works with what is there; else the first that only lacks raw
        // materials, noting them. One that leads back to an item being made is no way to make it.
        bool                     done = false;
        std::vector<std::string> outer; // loops back to items above this one: the caller's problem too
        for (int pass = 0; pass < 2 && !done; ++pass) {
            for (auto const& r : options) {
                CraftPlanner trial = *this;
                trial.loops.clear();
                if (!trial.use(r, craftsFor(count, r.perCraft), depth)) continue;
                if (!trial.loops.empty()) {
                    for (auto const& l : trial.loops)
                        if (l != item) outer.push_back(l);
                    continue;
                }
                if (pass == 0 && trial.missing.size() != missing.size()) continue;
                adopt(trial);
                done = true;
                break;
            }
        }
        if (!done) loops.insert(loops.end(), outer.begin(), outer.end());
        making.pop_back();
        return done;
    }

    void adopt(CraftPlanner const& t) {
        inv     = t.inv;
        steps   = t.steps;
        missing = t.missing;
        either  = t.either;
    }

    bool use(RecipeInfo const& r, int crafts, int depth) {
        for (int round = 0; round < 16; ++round) {
            auto shortfall = firstShortfall(r.reqs, inv, crafts);
            if (!shortfall) {
                auto take = allocate(r.reqs, inv, crafts);
                if (!take) return false;
                for (auto const& [name, n] : *take) inv[name] -= n;
                inv[r.result] += crafts * r.perCraft;
                steps.push_back({r, crafts});
                return true;
            }
            auto const& [req, need] = *shortfall;
            if (req->accepts.empty()) return false;
            bool made = false;
            if (deep) {
                // An alternative that can be made from what is there (birch planks from birch logs).
                for (auto const& alt : req->accepts) {
                    CraftPlanner trial = *this;
                    trial.loops.clear();
                    if (trial.make(alt, need, depth + 1) && trial.missing.size() == missing.size()) {
                        adopt(trial);
                        made = true;
                        break;
                    }
                }
                // None: plan the first, which records the raw materials it lacks.
                if (!made) {
                    bool several = req->accepts.size() > 1;
                    arbitrary   += several;
                    made         = make(req->accepts.front(), need, depth + 1);
                    arbitrary   -= several;
                }
            }
            if (!made) lack(req->accepts.front(), need, req->accepts);
        }
        return false;
    }
};

} // namespace detail

// Plans crafting `count` of `item` from `inv`. With `deep`, ingredients the inventory lacks are
// crafted first where a recipe allows; `missing` then lists the raw materials still lacking.
// Without it, `missing` lists the ingredients of the item's own recipe.
inline CraftPlan planCraft(std::string const& item, int count, ItemCounts inv, RecipeLookup const& recipes, bool deep) {
    detail::CraftPlanner p{recipes, deep, std::move(inv), {}, {}, {}, {}, {}, 0};
    CraftPlan            out;
    if (p.make(item, count, 0)) out.steps = std::move(p.steps);
    out.missing = std::move(p.missing);
    out.either  = std::move(p.either);
    out.after   = std::move(p.inv);
    for (auto it = out.after.begin(); it != out.after.end();) it = it->second == 0 ? out.after.erase(it) : std::next(it);
    return out;
}

} // namespace karakuri
