// Tests for core/Obtain.h: the next skill toward an item, played out against a small fake world
// that gives what each skill would give.

#include "core/Obtain.h"

#include <cstdio>
#include <string>
#include <vector>

void check(bool ok, char const* what);

namespace {

using namespace karakuri;

std::string mc(char const* name) { return std::string("minecraft:") + name; }

std::vector<RecipeInfo> recipesOf(std::string const& item) {
    // The game's order has things first that lead nowhere here: planks of bamboo, sticks out of
    // bamboo, blackstone.
    std::vector<std::string> planks{mc("bamboo_planks"), mc("acacia_planks"), mc("oak_planks"), mc("birch_planks")};
    std::vector<std::string> stones{mc("blackstone"), mc("cobblestone"), mc("cobbled_deepslate")};
    auto one = [&](int per, bool table, std::vector<Requirement> reqs) { return std::vector<RecipeInfo>{{item, 0, per, table, std::move(reqs)}}; };
    if (item == mc("oak_planks")) return one(4, false, {{{mc("oak_log")}, 1}});
    if (item == mc("acacia_planks")) return one(4, false, {{{mc("acacia_log")}, 1}});
    if (item == mc("birch_planks")) return one(4, false, {{{mc("birch_log")}, 1}});
    if (item == mc("bamboo_planks")) return one(2, false, {{{mc("bamboo_block")}, 1}});
    if (item == mc("bamboo_block")) return one(1, true, {{{mc("bamboo")}, 9}});
    if (item == mc("stick"))
        return {{item, 0, 1, false, {{{mc("bamboo")}, 2}}}, {item, 0, 4, false, {{planks, 2}}}};
    if (item == mc("crafting_table")) return one(1, false, {{planks, 4}});
    if (item == mc("wooden_pickaxe")) return one(1, true, {{planks, 3}, {{mc("stick")}, 2}});
    if (item == mc("stone_pickaxe")) return one(1, true, {{stones, 3}, {{mc("stick")}, 2}});
    if (item == mc("furnace")) return one(1, true, {{stones, 8}});
    if (item == mc("stone_sword")) return one(1, true, {{stones, 2}, {{mc("stick")}, 1}});
    if (item == mc("iron_pickaxe")) return one(1, true, {{{mc("iron_ingot")}, 3}, {{mc("stick")}, 2}});
    if (item == mc("iron_ingot"))
        return {{item, 0, 9, false, {{{mc("iron_block")}, 1}}}, {item, 0, 1, true, {{{mc("iron_nugget")}, 9}}}};
    if (item == mc("iron_nugget")) return one(9, false, {{{mc("iron_ingot")}, 1}});
    if (item == mc("iron_block")) return one(1, true, {{{mc("iron_ingot")}, 9}});
    if (item == mc("diamond_pickaxe")) return one(1, true, {{{mc("diamond")}, 3}, {{mc("stick")}, 2}});
    if (item == mc("bucket")) return one(1, true, {{{mc("iron_ingot")}, 3}});
    if (item == mc("flint_and_steel")) return one(1, false, {{{mc("iron_ingot")}, 1}, {{mc("flint")}, 1}});
    if (item == mc("shears")) return one(1, false, {{{mc("iron_ingot")}, 2}});
    if (item == mc("torch")) return one(4, false, {{{mc("coal"), mc("charcoal")}, 1}, {{mc("stick")}, 1}});
    if (item == mc("iron_helmet")) return one(1, true, {{{mc("iron_ingot")}, 5}});
    if (item == mc("iron_chestplate")) return one(1, true, {{{mc("iron_ingot")}, 8}});
    if (item == mc("iron_leggings")) return one(1, true, {{{mc("iron_ingot")}, 7}});
    if (item == mc("iron_boots")) return one(1, true, {{{mc("iron_ingot")}, 4}});
    if (item == mc("shield")) return one(1, true, {{planks, 6}, {{mc("iron_ingot")}, 1}});
    if (item == mc("arrow")) return one(4, true, {{{mc("flint")}, 1}, {{mc("stick")}, 1}, {{mc("feather")}, 1}});
    if (item == mc("bow")) return one(1, true, {{{mc("stick")}, 3}, {{mc("string")}, 3}});
    if (item == mc("blaze_powder")) return one(2, false, {{{mc("blaze_rod")}, 1}});
    if (item == mc("ender_eye")) return one(1, false, {{{mc("ender_pearl")}, 1}, {{mc("blaze_powder")}, 1}});
    return {};
}

// What a skill gives, as the jobs do it: a gather of logs gives oak; a craft that needs a table
// makes and places one; a smelt places the furnace and burns fuel.
struct World {
    ItemCounts inv;
    Nearby     near;
    int        gathers{0}, crafts{0}, smelts{0}, fills{0}, carves{0}, hunts{0};
    std::vector<std::string> log;
    bool       shortGather{false}; // every gather comes back one block short

    bool run(ObtainStep const& s) {
        RecipeLookup recipes = recipesOf;
        log.push_back((s.kind == ObtainStep::Kind::Gather ? "gather " : s.kind == ObtainStep::Kind::Craft ? "craft " : s.kind == ObtainStep::Kind::Fill ? "fill " : s.kind == ObtainStep::Kind::Carve ? "carve " : s.kind == ObtainStep::Kind::Hunt ? "hunt " : "smelt ") + s.item + " x"
                      + std::to_string(s.count));
        switch (s.kind) {
        case ObtainStep::Kind::Gather: {
            ++gathers;
            std::string gives;
            for (auto const& src : kSources)
                if (src.kind == Source::Kind::Gather && src.from == s.item) gives = src.item.front() == '*' ? mc("oak_log") : std::string(src.item);
            if (gives.empty()) return false;
            inv[gives] += std::max(1, s.count - (shortGather ? 1 : 0));
            return true;
        }
        case ObtainStep::Kind::Craft: {
            ++crafts;
            auto plan = planCraft(s.item, s.count, inv, recipes, true);
            if (!plan.ok()) return false;
            if (plan.needsTable() && !near.table && inv[mc("crafting_table")] == 0) {
                auto first = planCraft(mc("crafting_table"), 1, inv, recipes, true);
                if (!first.ok()) return false;
                plan = planCraft(s.item, s.count, first.after, recipes, true);
                if (!plan.ok()) return false;
            }
            inv = plan.after;
            if (plan.needsTable() && !near.table) {
                if (--inv[mc("crafting_table")] < 0) return false;
                near.table = true;
            }
            return true;
        }
        case ObtainStep::Kind::Smelt: {
            ++smelts;
            if (!near.furnace) {
                if (--inv[mc("furnace")] < 0) return false;
                near.furnace = true;
            }
            if (inv[s.item] < s.count || fuelIn(inv) < (float)s.count) return false;
            inv[s.item] -= s.count;
            // Burns whatever burns, whole items at a time, sticks included.
            float left = (float)s.count;
            for (auto& [name, n] : inv)
                for (auto const& f : kFuels)
                    if (name != s.item && name.ends_with(f.suffix))
                        while (n > 0 && left > 0) {
                            --n;
                            left -= f.smelts;
                        }
            if (left > 0) return false;
            for (auto const& src : kSources)
                if (src.kind == Source::Kind::Smelt && src.from == s.item) {
                    inv[std::string(src.item)] += s.count;
                    return true;
                }
            return false;
        }
        case ObtainStep::Kind::Carve:
            ++carves;
            if (inv[mc("shears")] == 0 || (inv[s.item] -= s.count) < 0) return false;
            inv[s.toward] += s.count;
            return true;
        case ObtainStep::Kind::Hunt:
            ++hunts;
            inv[s.toward] += s.count;
            return true;
        case ObtainStep::Kind::Fill:
            ++fills;
            if (--inv[mc("bucket")] < 0) return false;
            inv[s.toward] += 1;
            return true;
        default:
            return false;
        }
    }

    // Runs steps until the inventory holds the goal. Returns the last step asked for.
    ObtainStep play(std::string const& item, int count, int limit = 40) {
        RecipeLookup recipes = recipesOf;
        for (int i = 0; i < limit; ++i) {
            auto s = nextToObtain(item, count, inv, recipes, near);
            if (s.kind == ObtainStep::Kind::Have || s.kind == ObtainStep::Kind::Stuck) return s;
            if (!run(s)) return {ObtainStep::Kind::Stuck, s.item, s.count, "the fake world could not do: " + log.back(), s.toward};
        }
        return {ObtainStep::Kind::Stuck, item, count, "too many steps", item};
    }
};

void sources() {
    check(sourceOf(mc("oak_log")) && sourceOf(mc("oak_log"))->from == "*_log", "obtain: a log comes from any tree");
    check(sourceOf(mc("acacia_log")) && sourceOf(mc("cherry_log")), "obtain: whatever wood the recipe names");
    check(sourceOf(mc("raw_iron")) && sourceOf(mc("raw_iron"))->tier == 2, "obtain: iron ore takes a stone pickaxe");
    check(sourceOf(mc("iron_ingot")) && sourceOf(mc("iron_ingot"))->kind == Source::Kind::Smelt, "obtain: an ingot comes out of a furnace");
    check(!sourceOf(mc("oak_planks")) && !sourceOf(mc("blackstone")), "obtain: planks are crafted; blackstone has no source here");
    check(pickaxeTier({}) == 0 && pickaxeTier({{mc("stone_pickaxe"), 1}}) == 2 && pickaxeTier({{mc("diamond_pickaxe"), 1}, {mc("wooden_pickaxe"), 1}}) == 4,
          "obtain: the best pickaxe counts");
    check(fuelIn({{mc("coal"), 1}, {mc("oak_log"), 2}, {mc("dirt"), 64}}) == 11.0f, "obtain: coal smelts 8, a log 1.5, dirt nothing");
}

void steps() {
    RecipeLookup recipes = recipesOf;
    auto         have    = nextToObtain(mc("stick"), 2, {{mc("stick"), 3}}, recipes);
    check(have.kind == ObtainStep::Kind::Have, "obtain: already there");

    auto first = nextToObtain(mc("wooden_pickaxe"), 1, {}, recipes);
    check(first.kind == ObtainStep::Kind::Gather && first.item == "*_log", "obtain: a pickaxe from nothing starts at a tree");
    check(first.count == kLogBatch, "obtain: and takes a few logs while it is there, not the one the next craft lacks");
    check(first.toward.ends_with("_log"), "obtain: and says what the step is for");

    auto craft = nextToObtain(mc("wooden_pickaxe"), 1, {{mc("oak_log"), 3}}, recipes);
    check(craft.kind == ObtainStep::Kind::Craft && craft.item == mc("wooden_pickaxe") && craft.count == 1, "obtain: with the logs, the craft (it makes its table)");
    // Two logs are 8 planks: the pickaxe takes 5 and a table 4. The table comes first, and the
    // log then lacking after it.
    auto table = nextToObtain(mc("wooden_pickaxe"), 1, {{mc("oak_log"), 2}}, recipes);
    check(table.kind == ObtainStep::Kind::Craft && table.item == mc("crafting_table"), "obtain: logs for the pickaxe but not for a table too: the table first");
    auto near = nextToObtain(mc("wooden_pickaxe"), 1, {{mc("oak_log"), 2}}, recipes, {.table = true});
    check(near.kind == ObtainStep::Kind::Craft, "obtain: a table nearby is enough");

    auto stone = nextToObtain(mc("cobblestone"), 3, {}, recipes);
    check(stone.kind == ObtainStep::Kind::Gather && stone.item == "*_log", "obtain: stone without a pickaxe: the pickaxe first, from a tree");
    auto mine = nextToObtain(mc("cobblestone"), 3, {{mc("wooden_pickaxe"), 1}, {mc("cobblestone"), 1}}, recipes);
    check(mine.kind == ObtainStep::Kind::Gather && mine.item == "stone,cobblestone" && mine.count == 2, "obtain: with one, the stone still lacking");

    // A wooden pickaxe lasts 59 blocks: with stone in hand, the stone one before a long dig, and
    // instead of another wooden one when the last wore out.
    ItemCounts dig{{mc("cobblestone"), 59}, {mc("oak_planks"), 4}, {mc("stick"), 2}};
    auto       worn = nextToObtain(mc("cobblestone"), 128, dig, recipes, {.table = true});
    check(worn.kind == ObtainStep::Kind::Craft && worn.item == mc("stone_pickaxe"), "obtain: the pickaxe wore out with stone in hand: a stone one");
    dig[mc("wooden_pickaxe")] = 1;
    auto far = nextToObtain(mc("cobblestone"), 128, dig, recipes, {.table = true});
    check(far.kind == ObtainStep::Kind::Craft && far.item == mc("stone_pickaxe"), "obtain: a long dig ahead: the stone pickaxe first");
    auto few = nextToObtain(mc("cobblestone"), 64, dig, recipes, {.table = true});
    check(few.kind == ObtainStep::Kind::Gather && few.count == 5, "obtain: a few more blocks: with the wooden one");
    dig[mc("stone_pickaxe")] = 1;
    auto on = nextToObtain(mc("cobblestone"), 128, dig, recipes, {.table = true});
    check(on.kind == ObtainStep::Kind::Gather && on.count == 69, "obtain: with the stone pickaxe, the dig");

    // "Any stone" names blackstone first; the plan asks for the one with a source.
    auto furnace = nextToObtain(mc("furnace"), 1, {{mc("wooden_pickaxe"), 1}}, recipes, {.table = true});
    check(furnace.kind == ObtainStep::Kind::Gather && furnace.item == "stone,cobblestone" && furnace.count == 8, "obtain: a furnace is 8 cobblestone, not blackstone");

    // A smelt wants its furnace, its fuel and its input, in that order.
    ItemCounts ore{{mc("stone_pickaxe"), 1}, {mc("raw_iron"), 3}};
    auto       s1 = nextToObtain(mc("iron_ingot"), 3, ore, recipes, {.table = true});
    check(s1.kind == ObtainStep::Kind::Gather && s1.item == "stone,cobblestone", "obtain: no furnace: stone for one");
    auto s2 = nextToObtain(mc("iron_ingot"), 3, ore, recipes, {.furnace = true});
    check(s2.kind == ObtainStep::Kind::Gather && s2.item == "*_log" && s2.count >= 2, "obtain: no fuel: wood");
    ore[mc("coal")] = 1;
    auto s3 = nextToObtain(mc("iron_ingot"), 3, ore, recipes, {.furnace = true});
    check(s3.kind == ObtainStep::Kind::Smelt && s3.item == mc("raw_iron") && s3.count == 3, "obtain: then the smelt");
    ore[mc("raw_iron")] = 1;
    auto s4 = nextToObtain(mc("iron_ingot"), 3, ore, recipes, {.furnace = true});
    check(s4.kind != ObtainStep::Kind::Gather || s4.item != "iron_ore,deepslate_iron_ore", "obtain: no ore without a sword in hand");
    check(s4.toward == mc("stone_sword") || s4.toward == mc("cobblestone") || s4.toward == mc("stick") || s4.toward.ends_with("_planks") || s4.toward.ends_with("_log") || s4.toward == mc("crafting_table"),
          "obtain: the sword first");
    ore[mc("wooden_sword")] = 1;
    s4 = nextToObtain(mc("iron_ingot"), 3, ore, recipes, {.furnace = true});
    check(s4.kind == ObtainStep::Kind::Gather && s4.item == "iron_ore,deepslate_iron_ore" && s4.count == 2, "obtain: short of ore: the ore lacking");
    // An ingot is never planned out of a block of ingots.
    auto ingot = nextToObtain(mc("iron_ingot"), 1, {}, recipes);
    check(ingot.kind != ObtainStep::Kind::Stuck && ingot.kind != ObtainStep::Kind::Craft, "obtain: an ingot is smelted, not uncrafted from a block");

    auto unknown = nextToObtain(mc("elytra"), 1, {}, recipes);
    check(unknown.kind == ObtainStep::Kind::Stuck && !unknown.why.empty(), "obtain: no recipe and no source: stuck, with a reason");
}

void played() {
    World w;
    auto  end = w.play(mc("wooden_pickaxe"), 1);
    check(end.kind == ObtainStep::Kind::Have && w.inv[mc("wooden_pickaxe")] == 1, "obtain played: a wooden pickaxe from nothing");
    check(w.gathers + w.crafts <= 4, "obtain played: in a few steps");

    World iron;
    end = iron.play(mc("iron_pickaxe"), 1);
    check(end.kind == ObtainStep::Kind::Have && iron.inv[mc("iron_pickaxe")] == 1, "obtain played: an iron pickaxe from nothing");
    if (end.kind != ObtainStep::Kind::Have) {
        for (auto const& l : iron.log) std::puts(l.c_str());
        std::puts(end.why.c_str());
    }
    check(iron.smelts == 1 && iron.near.furnace && iron.near.table, "obtain played: one smelt, a furnace and a table on the way");
    check((int)iron.log.size() <= 20, "obtain played: in 20 steps at most");
    check(iron.inv[mc("stone_pickaxe")] == 1 && iron.inv[mc("wooden_pickaxe")] == 1, "obtain played: by way of a wooden and a stone pickaxe");

    // One dig for all the stone on the way (a furnace, a stone pickaxe, a sword), one walk to the
    // trees for all the wood, one for the ore.
    int stoneDigs = 0, firstStone = 0;
    for (auto const& l : iron.log)
        if (l.rfind("gather stone,cobblestone", 0) == 0) {
            if (stoneDigs++ == 0) firstStone = std::stoi(l.substr(l.rfind('x') + 1));
        }
    check(stoneDigs == 1 && firstStone == 13, "obtain played: the stone for furnace, pickaxe and sword in one dig of 13");
    check(iron.gathers == 3, "obtain played: three gathers for an iron pickaxe (wood, stone, ore)");
    check((int)iron.log.size() == 9, "obtain played: nine steps in all");
    check(iron.log.front() == "gather *_log x5", "obtain played: the wood for the furnace's fire taken with the first logs, and no more than the crafts and the fire take");
    // A table or a furnace beside the bot at the start is not beside it after the walk to the trees
    // (seen: a table at the spawn counted on, four logs gathered, one of them gone into a new table
    // twenty blocks off, and a second walk for the fire's logs).
    for (int t = 1; t < 4; ++t) {
        Nearby near{(t & 2) != 0, (t & 1) != 0};
        auto   first = nextToObtain(mc("iron_pickaxe"), 1, {}, RecipeLookup(recipesOf), near);
        check(first.kind == ObtainStep::Kind::Gather && first.item == "*_log" && first.count >= 5, "obtain: a station near the start does not make the first logs fewer");
    }
    check(stockFuel({{mc("oak_planks"), 8}, {mc("stick"), 8}}) == 0 && stockFuel({{mc("oak_log"), 2}, {mc("coal"), 1}}) == 11.0f,
          "obtain: planks and sticks are not what a smelt is planned on");
    // Adding up never asks for less than the step itself, and with a wooden pickaxe never adds
    // beyond what it is good for before a stone one is due.
    RecipeLookup lookup = recipesOf;
    auto         long1  = nextToObtain(mc("cobblestone"), 128, {{mc("wooden_pickaxe"), 1}}, lookup, {.table = true});
    check(long1.kind == ObtainStep::Kind::Gather && long1.count == 128, "obtain: a dig asked for as it is stays as it is");
    auto begun = nextToObtain(mc("iron_pickaxe"), 1, {{mc("wooden_pickaxe"), 1}, {mc("oak_log"), 4}}, lookup, {.table = true});
    check(begun.kind == ObtainStep::Kind::Gather && begun.item == "stone,cobblestone" && begun.count == 13 && begun.count < kWoodenDig,
          "obtain: toward an iron pickaxe with a wooden one in hand, the 13 stone at once");
    auto part = nextToObtain(mc("iron_pickaxe"), 1, {{mc("wooden_pickaxe"), 1}, {mc("oak_log"), 4}, {mc("cobblestone"), 13}}, lookup, {.table = true});
    check(part.kind == ObtainStep::Kind::Craft, "obtain: with that stone in hand, a craft and no more digging");

    // Gathers that come back short only cost more steps.
    World shorted;
    shorted.shortGather = true;
    end = shorted.play(mc("iron_pickaxe"), 1, 80);
    check(end.kind == ObtainStep::Kind::Have, "obtain played: gathers a block short each time still get there");

    // Something made from a smelted thing and a crafted thing.
    // What a craft says it is short of, from nothing: coal and a log, not charcoal and bamboo,
    // whichever way round the game lists them, as one recipe or as two.
    for (int shape = 0; shape < 2; ++shape) {
        RecipeLookup game = [shape](std::string const& item) -> std::vector<RecipeInfo> {
            if (item == mc("torch")) {
                if (shape == 0) return {{item, 0, 4, false, {{{mc("charcoal"), mc("coal")}, 1}, {{mc("stick")}, 1}}}};
                return {{item, 0, 4, false, {{{mc("charcoal")}, 1}, {{mc("stick")}, 1}}}, {item, 0, 4, false, {{{mc("coal")}, 1}, {{mc("stick")}, 1}}}};
            }
            return recipesOf(item);
        };
        auto plain = planCraft(mc("torch"), 1, {}, game, true);
        check(plain.missing.count(mc("bamboo")) && plain.missing.count(mc("charcoal")), "craft: in the game's order a torch is short of bamboo and charcoal");
        auto plan = planCraft(mc("torch"), 1, {}, sourcedFirst(game), true);
        std::string log;
        for (auto const& [name, n] : plan.missing)
            if (name.ends_with("_log") && n == 1) log = name;
        check(!plan.ok() && plan.missing.size() == 2 && plan.missing[mc("coal")] == 1 && !log.empty(),
              shape == 0 ? "craft: sourced first, a torch is short of coal and a log (one recipe)" : "craft: sourced first, a torch is short of coal and a log (two recipes)");
        check(plan.either.count(log) && plan.either[log].empty(), "craft: the log stands for any");
        if (shape == 0) check(plan.either[mc("coal")] == std::vector<std::string>{mc("charcoal")}, "craft: charcoal does as well as coal");
        auto lit = planCraft(mc("torch"), 4, {{mc("charcoal"), 1}, {mc("birch_log"), 1}}, sourcedFirst(game), true);
        check(lit.ok() && lit.after[mc("torch")] == 4, "craft: with charcoal and a birch log it is made of those");
    }

    World torch;
    end = torch.play(mc("torch"), 8);
    check(end.kind == ObtainStep::Kind::Have && torch.inv[mc("torch")] >= 8, "obtain played: torches (coal and sticks)");
}

} // namespace

void obsidian() {
    World w;
    auto  last = w.play(mc("obsidian"), 10, 80);
    check(last.kind == ObtainStep::Kind::Have, "obtain: obsidian from nothing");
    bool diamondFirst = false, bucketBeforeFill = false, filled = false;
    for (auto const& l : w.log) {
        if (l.rfind("craft minecraft:diamond_pickaxe", 0) == 0) diamondFirst = !filled;
        if (l.rfind("craft minecraft:bucket", 0) == 0) bucketBeforeFill = !filled;
        if (l.rfind("fill water", 0) == 0) filled = true;
    }
    check(diamondFirst && bucketBeforeFill && filled && w.fills == 1, "obtain: a diamond pickaxe and a bucket of water before the obsidian, one fill");
    auto step = nextToObtain(mc("obsidian"), 1, {{mc("diamond_pickaxe"), 1}, {mc("water_bucket"), 1}, {mc("stone_sword"), 1}, {mc("iron_helmet"), 1},
                                                 {mc("diamond_chestplate"), 1}, {mc("iron_leggings"), 1}, {mc("iron_boots"), 1}, {mc("shield"), 1}}, recipesOf);
    check(step.kind == ObtainStep::Kind::Gather && step.item == "obsidian", "obtain: with both in hand, obsidian is gathered");
    Nearby seen;
    seen.obsidian = true;
    step = nextToObtain(mc("obsidian"), 1, {{mc("diamond_pickaxe"), 1}, {mc("stone_sword"), 1}, {mc("iron_helmet"), 1}, {mc("diamond_chestplate"), 1},
                                            {mc("iron_leggings"), 1}, {mc("iron_boots"), 1}}, recipesOf, seen);
    check(step.kind == ObtainStep::Kind::Gather && step.item == "obsidian", "obtain: obsidian in sight is mined with no water bucket");
    auto fs = World{};
    fs.inv = {{mc("iron_ingot"), 1}, {mc("diamond_pickaxe"), 1}};
    check(fs.play(mc("flint_and_steel"), 1).kind == ObtainStep::Kind::Have, "obtain: flint out of gravel, then flint and steel");
}

void carvedPumpkin() {
    World w;
    auto  last = w.play(mc("carved_pumpkin"), 1, 80);
    check(last.kind == ObtainStep::Kind::Have, "obtain: a carved pumpkin from nothing");
    bool shearsFirst = false, pumpkin = false;
    for (auto const& l : w.log) {
        if (l.rfind("craft minecraft:shears", 0) == 0) shearsFirst = true;
        if (l.rfind("gather pumpkin", 0) == 0) pumpkin = true;
    }
    check(shearsFirst && pumpkin && w.carves == 1 && w.log.back() == "carve minecraft:pumpkin x1", "obtain: shears and a pumpkin, then one carve");
    auto step = nextToObtain(mc("carved_pumpkin"), 2, {{mc("shears"), 1}, {mc("pumpkin"), 1}}, recipesOf);
    check(step.kind == ObtainStep::Kind::Gather && step.item == "pumpkin" && step.count >= 1, "obtain: one pumpkin short for two, a pumpkin is gathered first");
    step = nextToObtain(mc("carved_pumpkin"), 1, {{mc("pumpkin"), 1}, {mc("iron_ingot"), 2}}, recipesOf);
    check(step.kind == ObtainStep::Kind::Craft && step.item == mc("shears"), "obtain: no shears, the shears are made");
}

void hunted() {
    // Drops of animals and monsters come from a hunt; one for a monster wants a sword first.
    auto step = nextToObtain(mc("arrow"), 4, {{mc("flint"), 1}, {mc("stick"), 1}, {mc("crafting_table"), 1}}, recipesOf);
    check(step.kind == ObtainStep::Kind::Hunt && step.item == "chicken" && step.toward == mc("feather") && step.count == 1,
          "obtain: a feather for arrows is hunted from a chicken");
    step = nextToObtain(mc("ender_pearl"), 2, {}, recipesOf);
    check(step.kind != ObtainStep::Kind::Hunt && step.toward != mc("ender_pearl"), "obtain: no sword, none is hunted from an enderman yet");
    step = nextToObtain(mc("ender_pearl"), 2, {{mc("iron_sword"), 1}, {mc("ender_pearl"), 1}}, recipesOf);
    check(step.kind != ObtainStep::Kind::Hunt, "obtain: armed but in no armor, iron armor before endermen");
    ItemCounts armored{{mc("iron_sword"), 1}, {mc("ender_pearl"), 1}, {mc("iron_helmet"), 1}, {mc("iron_chestplate"), 1}, {mc("iron_leggings"), 1}, {mc("iron_boots"), 1}};
    step = nextToObtain(mc("ender_pearl"), 2, armored, recipesOf);
    check(step.kind == ObtainStep::Kind::Hunt, "obtain: armored, no shield and no wood for one, endermen are hunted");
    armored[mc("oak_log")] = 2;
    armored[mc("iron_ingot")] = 1;
    step = nextToObtain(mc("ender_pearl"), 2, armored, recipesOf);
    check(step.kind != ObtainStep::Kind::Hunt, "obtain: armored with no shield but the wood for one, a shield before endermen");
    armored[mc("shield")] = 1;
    step = nextToObtain(mc("ender_pearl"), 2, armored, recipesOf);
    check(step.kind == ObtainStep::Kind::Hunt && step.item == "enderman" && step.count == 1, "obtain: armed and armored, the pearl short is hunted");
    World w;
    w.inv = {{mc("stone_sword"), 1}, {mc("stone_pickaxe"), 1}};
    check(w.play(mc("ender_eye"), 2, 80).kind == ObtainStep::Kind::Have, "obtain: eyes of ender from blaze rods and pearls");
    bool rods = false, pearls = false;
    for (auto const& l : w.log) {
        rods = rods || l.rfind("hunt blaze", 0) == 0;
        pearls = pearls || l.rfind("hunt enderman", 0) == 0;
    }
    check(rods && pearls, "obtain: the eyes hunt blazes and endermen");
    World b;
    check(b.play(mc("bow"), 1, 80).kind == ObtainStep::Kind::Have && b.hunts >= 1, "obtain: a bow from nothing hunts spiders for string");
    step = nextToObtain(mc("cooked_beef"), 3, {{mc("furnace"), 1}, {mc("coal"), 2}}, recipesOf);
    check(step.kind == ObtainStep::Kind::Hunt && step.item == "cow" && step.toward == mc("beef") && step.count == 3, "obtain: cooked beef hunts cows first");
}

void armor() {
    check(armorPiece("minecraft:iron_chestplate") && armorPiece("minecraft:iron_chestplate")->part == ArmorPart::Chest
              && armorPiece("minecraft:iron_chestplate")->points == 6 && armorPiece("diamond_boots")->points == 3,
          "armor: the slot and points of a piece");
    check(!armorPiece("minecraft:carved_pumpkin") && !armorPiece("minecraft:iron_sword"), "armor: a pumpkin and a sword are not armor");
    check(armorWorth("minecraft:iron_chestplate", false) > armorWorth("minecraft:golden_chestplate", false), "armor: iron over gold on the Overworld");
    check(armorWorth("minecraft:golden_helmet", true) > armorWorth("minecraft:diamond_helmet", true), "armor: gold over anything in the Nether (piglins)");
    check(armorWorth("minecraft:golden_boots", true) < armorWorth("minecraft:iron_boots", true), "armor: but only the helmet: iron boots kept, all iron against endermen");
    check(armorWorth("minecraft:iron_boots", true) == 2, "armor: the rest as before in the Nether");
    check(ironArmorMissing({}) == std::optional<std::string>(mc("iron_chestplate")), "armor: the chestplate first");
    ItemCounts ironed{{mc("iron_chestplate"), 1}, {mc("iron_leggings"), 1}, {mc("iron_helmet"), 1}, {mc("iron_boots"), 1}};
    check(!gearMissing(ironed), "gear: no wood in the pack, no shield asked for");
    ironed[mc("crimson_planks")] = 6;
    check(!gearMissing(ironed), "gear: wood but no iron ingot, no shield asked for");
    ironed[mc("iron_ingot")] = 1;
    check(gearMissing(ironed) == std::optional<std::string>(mc("shield")), "gear: a shield after the iron armor, with the wood and iron for it");
    ironed[mc("shield")] = 1;
    check(!gearMissing(ironed) && gearMissing({}) == std::optional<std::string>(mc("iron_chestplate")), "gear: armor first, nothing once both are had");
    check(!ironArmorMissing({{mc("diamond_chestplate"), 1}, {mc("iron_leggings"), 1}, {mc("turtle_helmet"), 1}, {mc("iron_boots"), 1}}),
          "armor: diamond or a turtle helmet does for iron");
    check(ironArmorMissing({{mc("golden_chestplate"), 1}, {mc("iron_leggings"), 1}, {mc("iron_helmet"), 1}, {mc("iron_boots"), 1}})
              == std::optional<std::string>(mc("iron_chestplate")),
          "armor: gold does not");
    auto step = nextToObtain(mc("diamond"), 3, {{mc("iron_pickaxe"), 1}, {mc("stone_sword"), 1}}, recipesOf);
    check(!(step.kind == ObtainStep::Kind::Gather && step.item == "diamond_ore,deepslate_diamond_ore"), "obtain: no diamond is dug in no armor");
    // Two ingots of the four boots take: the raw iron is smelted (nuggets from the two and the two
    // back from the nuggets made nothing, and the boots had no plan).
    ItemCounts inv{{mc("iron_ingot"), 2}, {mc("raw_iron"), 12}, {mc("iron_pickaxe"), 1}, {mc("stone_sword"), 1}, {mc("cobblestone"), 86},
                   {mc("oak_log"), 3}, {mc("iron_chestplate"), 1}, {mc("iron_leggings"), 1}, {mc("iron_helmet"), 1}};
    step = nextToObtain(mc("diamond_pickaxe"), 1, inv, recipesOf, {.table = true, .furnace = true});
    check(step.kind == ObtainStep::Kind::Smelt && step.item == mc("raw_iron"), "obtain: two ingots short for the boots, raw iron is smelted");
    check(planCraft(mc("iron_boots"), 1, inv, recipesOf, true).missing == ItemCounts{{mc("iron_ingot"), 2}}, "craft: no ingots from ingots");
    World w;
    check(w.play(mc("diamond_pickaxe"), 1, 120).kind == ObtainStep::Kind::Have, "obtain: a diamond pickaxe from nothing, iron armor on the way");
    for (auto const& want : kIronArmor) check(w.inv[std::string(want)] == 1, "obtain: each iron piece made once");
}

void obtainTests() {
    armor();
    hunted();
    carvedPumpkin();
    obsidian();
    sources();
    steps();
    played();
}
