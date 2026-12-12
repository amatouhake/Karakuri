// Crafting, smelting and chests (docs/DESIGN.md 8.1). The rules are the player's: recipes and
// material use, a crafting table or furnace within reach, only containers within reach. The means
// are direct: items move between inventories server-side instead of through GUI slot clicks.

#include "mod/Jobs.h"

#include "core/Crafting.h"
#include "core/Niche.h"
#include "core/Obtain.h"
#include "core/Prospect.h"
#include "core/WayUp.h"
#include "mod/BotManager.h"
#include "mod/Game.h"
#include "mod/Mod.h"
#include "mod/World.h"

#include "ll/api/service/Bedrock.h"

#include "mc/deps/core/string/HashedString.h"
#include "mc/server/SimulatedPlayer.h"
#include "mc/world/Container.h"
#include "mc/world/actor/player/Inventory.h"
#include "mc/world/item/Item.h"
#include "mc/world/item/ItemInstance.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/item/crafting/Recipe.h"
#include "mc/world/item/crafting/RecipeIngredient.h"
#include "mc/world/item/crafting/Recipes.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/level/block/actor/BlockActor.h"
#include "mc/world/level/block/actor/BlockActorType.h"
#include "mc/world/level/block/actor/ChestBlockActor.h"
#include "mc/world/level/block/actor/FurnaceBlockActor.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>
#include <set>

namespace karakuri {

namespace {

constexpr int kStationSearch = 16; // how far to look for a crafting table, furnace or chest

std::string fullName(std::string name) {
    if (name.find(':') == std::string::npos) name = "minecraft:" + name;
    return name;
}

std::string shortName(std::string const& name) { return name.rfind("minecraft:", 0) == 0 ? name.substr(10) : name; }

Vec3 center(BlockPos const& p) { return {p.x + 0.5f, p.y + 0.5f, p.z + 0.5f}; }

// BlockActor declares no getContainer(); the container block actors we use expose it themselves.
Container* containerAt(BlockSource& region, BlockPos const& pos) {
    auto* be = region.getBlockEntity(pos);
    if (!be) return nullptr;
    switch (be->getType()) {
    case BlockActorType::Furnace:
        return static_cast<FurnaceBlockActor*>(be);
    case BlockActorType::Chest:
    case BlockActorType::BarrelBlock:
        return static_cast<ChestBlockActor*>(be)->getContainer();
    default:
        return nullptr;
    }
}

// ---- Inventory moves ---------------------------------------------------------------------------

int countIn(Container const& c, std::string const& name, int slots) {
    int n = 0;
    for (int i = 0; i < slots; ++i) {
        auto const& it = c.getItem(i);
        if (!it.isNull() && (name.empty() || it.getTypeName() == name)) n += it.mCount;
    }
    return n;
}

// Moves up to `count` items named `name` (any item when empty) from `from` to `to`, merging into
// matching stacks first. Returns how many moved.
int moveItems(Container& from, int fromSlots, Container& to, int toSlots, std::string const& name, int count) {
    int moved = 0;
    for (int i = 0; i < fromSlots && moved < count; ++i) {
        ItemStack src = from.getItem(i);
        if (src.isNull() || (!name.empty() && src.getTypeName() != name)) continue;
        int want = std::min<int>(src.mCount, count - moved);
        int max  = std::min<int>(src.getMaxStackSize(), to.getMaxStackSize());
        int left = want;
        for (int pass = 0; pass < 2 && left > 0; ++pass) { // pass 0: merge, pass 1: empty slots
            for (int j = 0; j < toSlots && left > 0; ++j) {
                ItemStack dst = to.getItem(j);
                if (pass == 0 && (dst.isNull() || !dst.sameItem(src, {}) || dst.mCount >= max)) continue;
                if (pass == 1 && !dst.isNull()) continue;
                int put = std::min(left, pass == 0 ? max - dst.mCount : max);
                if (pass == 0) {
                    dst.set(dst.mCount + put);
                    to.setItem(j, dst);
                } else {
                    ItemStack fresh = src;
                    fresh.set(put);
                    to.setItem(j, fresh);
                }
                to.setContainerChanged(j);
                left -= put;
            }
        }
        int done = want - left;
        if (done > 0) {
            from.removeItem(i, done);
            from.setContainerChanged(i);
            moved += done;
        }
        if (left > 0) break; // destination full
    }
    return moved;
}

void removeFromInventory(Player& p, ItemCounts const& take) {
    auto& inv = p.getInventory();
    for (auto const& [name, total] : take) {
        int need = total;
        for (int i = 0; i < inv.getContainerSize() && need > 0; ++i) {
            auto const& it = inv.getItem(i);
            if (it.isNull() || it.getTypeName() != name) continue;
            int n = std::min<int>(need, it.mCount);
            inv.removeItem(i, n);
            need -= n;
        }
    }
}

void giveToInventory(Player& p, std::string const& name, int aux, int count) {
    while (count > 0) {
        ItemStack st;
        st.reinit(name, 1, aux);
        int n = std::min<int>(count, st.getMaxStackSize());
        st.set(n);
        if (!p.add(st)) p.drop(st, false); // full: drop at the feet like a real player would
        count -= n;
    }
}

// ---- Stations ------------------------------------------------------------------------------------

std::optional<BlockPos> nearestBlock(Player& p, std::set<std::string> const& names, int radius) {
    auto&                   region = p.getDimensionBlockSource();
    auto                    f      = p.getFeetPos();
    BlockPos                c{(int)std::floor(f.x), (int)std::floor(f.y), (int)std::floor(f.z)};
    std::optional<BlockPos> best;
    int                     bestD = 1 << 30;
    for (int x = -radius; x <= radius; ++x)
        for (int y = -radius; y <= radius; ++y)
            for (int z = -radius; z <= radius; ++z) {
                BlockPos q{c.x + x, c.y + y, c.z + z};
                int      d = x * x + y * y + z * z;
                if (d >= bestD || !region.getChunkAt(q)) continue;
                if (names.count(region.getBlock(q).getTypeName())) {
                    best  = q;
                    bestD = d;
                }
            }
    return best;
}

// A free spot next to the bot to put a station on (core/Niche.h says which).
std::optional<BlockPos> spotNextTo(Player& p) {
    auto       f = p.getFeetPos();
    BlockWorld world(p.getDimensionBlockSource(), p);
    auto       q = spotBeside(world, f.x, f.y, f.z);
    if (!q || !withinReach(p, center(BlockPos{q->x, q->y, q->z}))) return std::nullopt;
    return BlockPos{q->x, q->y, q->z};
}

// Gets the bot within reach of a station block: finds one nearby, walks to it, or places one from
// the hotbar. Shared by crafting (crafting table) and smelting (furnace).
class StationAccess {
public:
    StationAccess(std::set<std::string> blocks, std::string item) : mBlocks(std::move(blocks)), mItem(std::move(item)) {}

    // Returns the station when within reach; otherwise a step to return (running or failed).
    std::variant<BlockPos, JobStep> step(SimulatedPlayer& sp) {
        if (mInner) {
            auto r = mInner->step(sp);
            if (!r.finished()) return JobStep::running();
            mInner.reset();
            if (r.state == JobState::Failed) return JobStep::fail(fmt::format("could not reach a {}: {}", shortName(mItem), r.reason));
        }
        auto pos = nearestBlock(sp, mBlocks, kStationSearch);
        if (pos && withinReach(sp, center(*pos))) {
            mUsed = *pos;
            return *pos;
        }
        if (pos) {
            if (mApproached++ > 2) return JobStep::fail(fmt::format("{} out of reach", shortName(mItem)));
            mInner = makeApproach(*pos, kReach - 1.0f);
            return JobStep::running();
        }
        if (mPlaced > 0) return JobStep::fail(fmt::format("placing a {} failed", shortName(mItem)));
        int slot = bringToHotbar(sp, mItem);
        if (slot < 0)
            return JobStep::fail(fmt::format(
                "needs a {} within {} blocks, or one in the inventory to place",
                shortName(mItem),
                kStationSearch
            ));
        auto spot = spotNextTo(sp);
        if (!spot) {
            // Closed in (the hole of a dig-in, a shaft): break a block of the wall for it, once.
            auto       f = sp.getFeetPos();
            BlockWorld world(sp.getDimensionBlockSource(), sp);
            auto       niche = mDug ? std::nullopt : nicheBeside(world, {(int)std::floor(f.x), (int)std::floor(f.y + 0.5f), (int)std::floor(f.z)});
            if (!niche) return JobStep::fail(fmt::format("no free spot to place a {}", shortName(mItem)));
            mDug   = true;
            mInner = makeMine({niche->x, niche->y, niche->z}, false);
            return JobStep::running();
        }
        ++mPlaced;
        sp.setSelectedSlot(slot);
        mInner = makePlace(*spot);
        return JobStep::running();
    }

    void pause(SimulatedPlayer& sp) {
        if (mInner) mInner->pause(sp);
    }

    // The station the job used, and whether it placed it: the result says so, or the next job walks
    // back to a table the agent cannot find.
    void report(JobStep& r, char const* key) const {
        if (!mUsed) return;
        auto at = fmt::format("{},{},{}", mUsed->x, mUsed->y, mUsed->z);
        r.reason += fmt::format("; {} {} at ({})", mPlaced > 0 ? "placed the" : "used the", shortName(mItem), at);
        r.facts.emplace_back(key, at);
        if (mPlaced > 0) r.facts.emplace_back(std::string(key) + "_placed", "true");
        if (mDug) {
            r.reason += " in a gap it broke into the wall";
            r.facts.emplace_back(std::string(key) + "_dug", "true");
        }
    }

private:
    std::optional<BlockPos> mUsed;
    std::set<std::string> mBlocks;
    std::string           mItem;
    std::unique_ptr<Job>  mInner;
    int                   mApproached{0};
    int                   mPlaced{0};
    bool                  mDug{false}; // broke a block beside the bot to make room for the station
};

// ---- Recipes ---------------------------------------------------------------------------------------

std::vector<std::string> acceptedNames(RecipeIngredient const& ing) {
    std::vector<std::string> names;
    ing.forEachItemUntil([&](Item const& item, short) {
        auto const& n = item.mFullName->getString();
        if (std::find(names.begin(), names.end(), n) == names.end()) names.push_back(n);
        return false;
    });
    return names;
}

std::vector<RecipeInfo> recipesFor(std::string const& result) {
    std::vector<RecipeInfo> out;
    auto                     level = ll::service::getLevel();
    if (!level) return out;
    level->getRecipes().forEachRecipeFor(HashedString("crafting_table"), [&](Recipe const& r) {
        if (r.isMultiRecipe()) return;
        auto const& results = r.getResultItems();
        if (results.empty() || results[0].isNull() || results[0].getTypeName() != result) return;
        RecipeInfo c;
        c.result    = result;
        c.resultAux = results[0].getAuxValue();
        c.perCraft  = std::max<int>(1, results[0].mCount);
        int slots   = 0;
        for (auto const& ing : *r.mMyIngredients) {
            if (ing.isNull()) continue;
            ++slots;
            auto names = acceptedNames(ing);
            if (names.empty()) return; // an ingredient we cannot read: skip the recipe
            int  count = std::max<int>(1, ing.mStackSize);
            auto same  = std::find_if(c.reqs.begin(), c.reqs.end(), [&](Requirement const& q) { return q.accepts == names; });
            if (same != c.reqs.end()) same->count += count;
            else c.reqs.push_back({names, count});
        }
        c.needsTable = r.isShapeless() ? slots > 4 : (r.mWidth > 2 || r.mHeight > 2);
        out.push_back(std::move(c));
    });
    // Recipes that fit the 2x2 inventory grid first.
    std::stable_sort(out.begin(), out.end(), [](auto const& a, auto const& b) { return !a.needsTable && b.needsTable; });
    return out;
}

std::string describeNeeds(RecipeInfo const& r) {
    std::string s;
    for (auto const& q : r.reqs) {
        if (!s.empty()) s += ", ";
        s += std::to_string(q.count) + " ";
        if (q.accepts.size() == 1) {
            s += shortName(q.accepts[0]);
            continue;
        }
        // "any planks" when every alternative shares a suffix such as _planks or _log.
        auto        first  = shortName(q.accepts[0]);
        auto        cut    = first.rfind('_');
        std::string suffix = cut == std::string::npos ? "" : first.substr(cut);
        bool        shared = !suffix.empty();
        for (auto const& a : q.accepts) shared = shared && a.ends_with(suffix);
        s += shared ? "any " + suffix.substr(1) : first + " (or similar)";
    }
    return s;
}

// ---- Jobs --------------------------------------------------------------------------------------------

// "3 iron_ingot, 1 oak_log"
// What a plan is short of, with what else would do: "1 coal (or charcoal), 1 oak_log (one way of several)".
std::string listMissing(CraftPlan const& plan) {
    std::string s;
    for (auto const& [name, n] : plan.missing) {
        s += (s.empty() ? "" : ", ") + std::to_string(n) + " " + shortName(name);
        auto it = plan.either.find(name);
        if (it == plan.either.end()) continue;
        if (it->second.empty() || it->second.size() > 3) {
            s += " (one way of several)";
            continue;
        }
        std::string others;
        for (auto const& o : it->second) others += (others.empty() ? "" : ", ") + shortName(o);
        s += " (or " + others + ")";
    }
    return s;
}

// Crafts by a plan (core/Crafting.h): the item's own recipe, or with `ingredients` the crafts that
// lead up to it as well (logs to planks to sticks, and a crafting table when one is needed and none
// is around). Each step takes its ingredients from the inventory as the recipe says.
class CraftJob final : public Job {
public:
    CraftJob(std::string item, int count, bool ingredients)
    : mItem(fullName(std::move(item))),
      mCount(std::max(1, count)),
      mDeep(ingredients) {}

    std::string describe() const override { return fmt::format("craft {} {}", mCount, shortName(mItem)); }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        mTable.pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        if (++mTicks > 20 * 60) return JobStep::fail("timed out");
        if (!mPlanned) {
            if (auto failed = plan(sp)) return *failed;
            mPlanned = true;
        }
        if (mIdx >= mSteps.size()) return finish();
        auto const& st = mSteps[mIdx];
        if (st.recipe.needsTable) {
            auto r = mTable.step(sp);
            if (auto* s = std::get_if<JobStep>(&r)) return *s;
        }
        auto take = allocate(st.recipe.reqs, inventoryCounts(sp), st.crafts);
        if (!take) return JobStep::fail(fmt::format("the inventory changed while crafting: short for {}", shortName(st.recipe.result)));
        removeFromInventory(sp, *take);
        giveToInventory(sp, st.recipe.result, st.recipe.resultAux, st.crafts * st.recipe.perCraft);
        sp.sendInventory(false);
        mMade[st.recipe.result] += st.crafts * st.recipe.perCraft;
        ++mIdx;
        return JobStep::running(); // one craft a tick
    }

private:
    // Fills mSteps, or returns why nothing can be crafted.
    std::optional<JobStep> plan(SimulatedPlayer& sp) {
        // One pass over the game's recipes per item, however often the planner asks.
        std::map<std::string, std::vector<RecipeInfo>> cache;
        // What can be gathered first (core/Obtain.h, sourcedFirst): in the game's order a torch from
        // nothing was "short of 2 bamboo, 1 charcoal".
        RecipeLookup lookup = sourcedFirst([&cache](std::string const& item) {
            auto it = cache.find(item);
            if (it == cache.end()) it = cache.emplace(item, recipesFor(item)).first;
            return it->second;
        });
        auto own = lookup(mItem);
        if (own.empty()) return JobStep::fail(fmt::format("no crafting recipe makes {}", shortName(mItem)));

        auto      inv  = inventoryCounts(sp);
        auto      t0   = std::chrono::steady_clock::now();
        CraftPlan full = planCraft(mItem, mCount, inv, lookup, mDeep);
        CraftPlan best = full;
        // Short of ingredients for all of them: make as many as there is material for. If not even
        // one can be made, no count in between can either.
        if (!best.ok() && mCount > 1 && planCraft(mItem, 1, inv, lookup, mDeep).ok())
            for (int n = mCount - 1; n >= 1 && !best.ok(); --n) best = planCraft(mItem, n, inv, lookup, mDeep);
        logger().info(
            "{} craft plan for {} {}: {} steps{} ({:.1f} ms)",
            sp.getRealName(), mCount, shortName(mItem), best.steps.size(), best.ok() ? "" : ", short of ingredients",
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count()
        );
        if (!best.ok()) {
            if (mDeep) return JobStep::fail(fmt::format("cannot make {}: short of {}", shortName(mItem), listMissing(full)));
            std::string hint;
            if (auto deep = planCraft(mItem, mCount, inv, lookup, true); deep.ok()) hint = "; ingredients=true would craft them from the inventory first";
            else if (!deep.missing.empty()) hint = "; even with ingredients=true it is short of " + listMissing(deep);
            return JobStep::fail(fmt::format("missing ingredients; {} needs {}{}", shortName(mItem), describeNeeds(own.front()), hint));
        }
        // A 3x3 recipe with no crafting table around: make one first, if the materials allow.
        std::string const table = "minecraft:crafting_table";
        if (mDeep && best.needsTable() && !inv.count(table) && !nearestBlock(sp, {table}, kStationSearch)) {
            auto first = planCraft(table, 1, inv, lookup, true);
            auto then  = first.ok() ? planCraft(mItem, mCount, first.after, lookup, true) : CraftPlan{};
            for (int n = mCount - 1; n >= 1 && first.ok() && !then.ok(); --n) then = planCraft(mItem, n, first.after, lookup, true);
            if (!first.ok() || !then.ok())
                return JobStep::fail(fmt::format(
                    "{} needs a crafting table, and there is too little to craft one as well (a table takes 4 planks)",
                    shortName(mItem)
                ));
            mSteps = std::move(first.steps);
            mSteps.insert(mSteps.end(), then.steps.begin(), then.steps.end());
            return std::nullopt;
        }
        mSteps = std::move(best.steps);
        return std::nullopt;
    }

    JobStep finish() {
        int made = mMade[mItem];
        std::string also;
        for (auto const& [name, n] : mMade)
            if (name != mItem) also += (also.empty() ? "" : ", ") + std::to_string(n) + " " + shortName(name);
        std::string msg = made >= mCount ? fmt::format("crafted {}", made)
                                         : fmt::format("crafted {} of {} (ran out of ingredients)", made, mCount);
        if (!also.empty()) msg += "; made on the way: " + also;
        auto r = JobStep::done(msg).with("crafted", mItem).with("count", std::to_string(made));
        mTable.report(r, "table");
        return r;
    }

    std::string            mItem;
    int                    mCount;
    bool                   mDeep;
    bool                   mPlanned{false};
    std::vector<CraftStep> mSteps;
    size_t                 mIdx{0};
    ItemCounts             mMade;
    StationAccess          mTable{{"minecraft:crafting_table"}, "minecraft:crafting_table"};
};

// Fuel value in items smelted per fuel item.
float fuelValue(std::string const& n) {
    if (n == "minecraft:coal" || n == "minecraft:charcoal") return 8;
    if (n == "minecraft:coal_block") return 80;
    if (n == "minecraft:blaze_rod") return 12;
    if (n.size() > 7 && (n.ends_with("_planks") || n.ends_with("_log") || n.ends_with("_wood") || n.ends_with("_stem")))
        return 1.5f;
    if (n == "minecraft:stick") return 0.5f;
    return 0;
}

class SmeltJob final : public Job {
public:
    SmeltJob(std::string item, int count) : mItem(fullName(std::move(item))), mCount(std::max(1, count)) {}

    std::string describe() const override { return fmt::format("smelt {} {}", mCount, shortName(mItem)); }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        mFurnace.pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        if (++mTicks > 20 * (30 + 12 * mCount)) return finish(sp, "timed out");
        if (!mLoaded) {
            if (countIn(sp.getInventory(), mItem, sp.getInventory().getContainerSize()) <= 0 && !mPos)
                return JobStep::fail(fmt::format("no {} in the inventory", shortName(mItem)));
            auto r = mFurnace.step(sp);
            if (auto* s = std::get_if<JobStep>(&r)) return *s;
            mPos = std::get<BlockPos>(r);
            return load(sp);
        }
        if (mTicks % 10 != 0) return JobStep::running();
        auto* c = container(sp);
        if (!c) return JobStep::fail("the furnace is gone");
        auto const& in  = c->getItem(0);
        auto const& out = c->getItem(2);
        int         got = out.isNull() ? 0 : out.mCount;
        if (got >= mLoadedCount || (in.isNull() && got > 0 && mTicks - mLastChange > 20 * 12)) return finish(sp, "");
        if (got != mLastOut) {
            mLastOut    = got;
            mLastChange = mTicks;
        }
        // The fire is out with items still to go: the fuel loaded was all the bot had of one kind
        // (a furnace takes one kind at a time). Put the next kind in (seen: 3 raw iron loaded with
        // the last plank, one ingot out, sticks left in the inventory).
        if (!in.isNull() && c->getItem(1).isNull() && blockName(sp.getDimensionBlockSource(), *mPos) != "minecraft:lit_furnace"
            && mTicks - mLastFuel > 40) {
            mLastFuel = mTicks;
            if (!withinReach(sp, center(*mPos)) || !addFuel(sp, *c, (float)in.mCount)) return finish(sp, "out of fuel");
            sp.sendInventory(false);
            mLastChange = mTicks;
        }
        if (mTicks - mLastChange > 20 * 20) return finish(sp, "the furnace stopped (out of fuel?)");
        return JobStep::running();
    }

private:
    Container* container(SimulatedPlayer& sp) {
        if (!mPos) return nullptr;
        return containerAt(sp.getDimensionBlockSource(), *mPos);
    }

    JobStep load(SimulatedPlayer& sp) {
        auto* c = container(sp);
        if (!c) return JobStep::fail("could not open the furnace");
        if (!withinReach(sp, center(*mPos))) return JobStep::fail("furnace out of reach");
        auto const& in = c->getItem(0);
        if (!in.isNull() && in.getTypeName() != mItem) return JobStep::fail(fmt::format("the furnace is busy with {}", shortName(in.getTypeName())));
        // What a smelt before left in the output is taken out first, as a player would (seen: a flee
        // cut a smelt short, and the obtain sent again failed twice on the ingots it had made).
        if (auto const& left = c->getItem(2); !left.isNull()) {
            moveItems(*c, 3, sp.getInventory(), sp.getInventory().getContainerSize(), left.getTypeName(), 64);
            sp.sendInventory(false);
        }
        auto const& out = c->getItem(2);
        if (!out.isNull()) return JobStep::fail(fmt::format("the furnace output holds {} and the inventory is full", shortName(out.getTypeName())));

        auto& inv     = sp.getInventory();
        int   invSize = inv.getContainerSize();
        mLoadedCount  = moveItemsToSlot(inv, invSize, *c, 0, mItem, mCount);
        if (mLoadedCount <= 0) return JobStep::fail(fmt::format("no {} in the inventory", shortName(mItem)));

        // Fuel: enough for what was loaded, counting fuel already in the furnace.
        auto const& fuel     = c->getItem(1);
        float       have     = fuel.isNull() ? 0 : fuelValue(fuel.getTypeName()) * fuel.mCount;
        float       needMore = mLoadedCount - have;
        if (needMore > 0 && !addFuel(sp, *c, needMore) && have <= 0) {
            moveItemsToSlot(*c, 1, inv, -1, mItem, mLoadedCount); // give the input back
            sp.sendInventory(false);
            return JobStep::fail("no fuel in the inventory (coal, charcoal, logs, planks or sticks)");
        }
        sp.sendInventory(false);
        mLoaded     = true;
        mLastChange = mTicks;
        logger().info("{} loaded the furnace at ({},{},{}) with {} {}", sp.getRealName(), mPos->x, mPos->y, mPos->z, mLoadedCount, shortName(mItem));
        return JobStep::running();
    }

    // Moves fuel for `smelts` items from the inventory into the furnace's fuel slot: the best kind
    // the bot has that stacks with what is in the slot, as many as it has of it. False when it has
    // none.
    bool addFuel(SimulatedPlayer& sp, Container& c, float smelts) {
        auto&       inv     = sp.getInventory();
        int         invSize = inv.getContainerSize();
        auto const& fuel    = c.getItem(1);
        std::string best;
        for (int i = 0; i < invSize; ++i) {
            auto const& it = inv.getItem(i);
            if (it.isNull() || it.getTypeName() == mItem) continue;
            if (!fuel.isNull() && it.getTypeName() != fuel.getTypeName()) continue; // must stack with what is there
            if (fuelValue(it.getTypeName()) > fuelValue(best)) best = it.getTypeName();
        }
        if (best.empty()) return false;
        return moveItemsToSlot(inv, invSize, c, 1, best, (int)std::ceil(smelts / fuelValue(best))) > 0;
    }

    // Moves into one specific slot (to >= 0), or back into any inventory slot (to < 0, from slot 0).
    static int moveItemsToSlot(Container& from, int fromSlots, Container& to, int toSlot, std::string const& name, int count) {
        if (toSlot < 0) return moveItems(from, fromSlots, to, to.getContainerSize(), name, count);
        int        moved = 0;
        ItemStack  dst   = to.getItem(toSlot);
        for (int i = 0; i < fromSlots && moved < count; ++i) {
            ItemStack src = from.getItem(i);
            if (src.isNull() || src.getTypeName() != name) continue;
            int max  = src.getMaxStackSize();
            int room = dst.isNull() ? max : (dst.sameItem(src, {}) ? max - dst.mCount : 0);
            int put  = std::min({room, (int)src.mCount, count - moved});
            if (put <= 0) break;
            if (dst.isNull()) {
                dst = src;
                dst.set(put);
            } else {
                dst.set(dst.mCount + put);
            }
            from.removeItem(i, put);
            moved += put;
        }
        if (moved > 0) {
            to.setItem(toSlot, dst);
            to.setContainerChanged(toSlot);
        }
        return moved;
    }

    JobStep finish(SimulatedPlayer& sp, std::string const& problem) {
        auto* c = container(sp);
        int   taken = 0;
        if (c && withinReach(sp, center(*mPos))) {
            auto const& out = c->getItem(2);
            std::string name = out.isNull() ? "" : out.getTypeName();
            if (!name.empty()) taken = moveItems(*c, 3, sp.getInventory(), sp.getInventory().getContainerSize(), name, 64);
            // What did not get smelted comes back too: left in the furnace it was lost to whoever
            // counted the inventory (seen: 2 raw iron left in, and more ore mined for them).
            if (!problem.empty()) moveItems(*c, 1, sp.getInventory(), sp.getInventory().getContainerSize(), mItem, 64);
            // Only slot 2 should be taken; moveItems scanned slots 0-2 for that name, which is fine
            // unless input and output are the same item (they never are for vanilla recipes).
            sp.sendInventory(false);
        }
        auto r = taken == 0         ? JobStep::fail(problem.empty() ? "nothing came out" : problem)
               : !problem.empty() ? JobStep::done(fmt::format("took {} ({})", taken, problem))
                                  : JobStep::done(fmt::format("took {}", taken));
        mFurnace.report(r, "furnace");
        return r;
    }

    std::string             mItem;
    int                     mCount;
    StationAccess           mFurnace{{"minecraft:furnace", "minecraft:lit_furnace"}, "minecraft:furnace"};
    std::optional<BlockPos> mPos;
    bool                    mLoaded{false};
    int                     mLoadedCount{0};
    int                     mLastOut{0};
    int                     mLastChange{0};
    int                     mLastFuel{0};
};

class ChestJob final : public Job {
public:
    ChestJob(bool put, std::string item, int count, std::optional<BlockPos> pos)
    : mPut(put),
      mItem(item.empty() ? "" : fullName(std::move(item))),
      mCount(count <= 0 ? 1 << 20 : count),
      mPos(pos) {}

    std::string describe() const override {
        return fmt::format("{} {} {}", mPut ? "put" : "take", mCount >= (1 << 20) ? std::string("all") : std::to_string(mCount), mItem.empty() ? "items" : shortName(mItem));
    }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mWalk) mWalk->pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        if (++mTicks > 20 * 60) return JobStep::fail("timed out");
        if (mWalk) {
            auto r = mWalk->step(sp);
            if (!r.finished()) return JobStep::running();
            mWalk.reset();
            if (r.state == JobState::Failed) return JobStep::fail("could not reach the chest: " + r.reason);
        }
        if (!mPos) mPos = nearestBlock(sp, {"minecraft:chest", "minecraft:trapped_chest", "minecraft:barrel"}, kStationSearch);
        if (!mPos) return JobStep::fail(fmt::format("no chest within {} blocks", kStationSearch));
        if (!withinReach(sp, center(*mPos))) {
            if (mApproached++ > 2) return JobStep::fail("chest out of reach");
            mWalk = makeApproach(*mPos, kReach - 1.0f);
            return JobStep::running();
        }
        auto* c = containerAt(sp.getDimensionBlockSource(), *mPos);
        if (!c) return JobStep::fail("not a container");
        auto& inv   = sp.getInventory();
        // A piece named and worn (obtain puts armor on as it is made) comes off for the chest; "all" takes
        // one off only with none in the pack.
        if (mPut && !mItem.empty()) {
            int inPack = countIn(inv, mItem, inv.getContainerSize());
            int short_ = mCount >= (1 << 20) ? (inPack == 0 ? 1 : 0) : mCount - inPack;
            if (short_ > 0) takeOffWorn(sp, mItem, short_);
        }
        int   moved = mPut ? moveItems(inv, inv.getContainerSize(), *c, c->getContainerSize(), mItem, mCount)
                           : moveItems(*c, c->getContainerSize(), inv, inv.getContainerSize(), mItem, mCount);
        sp.sendInventory(false);
        if (moved == 0) {
            return JobStep::fail(mPut ? (countIn(inv, mItem, inv.getContainerSize()) == 0 ? "nothing to put" : "the chest is full")
                                      : (countIn(*c, mItem, c->getContainerSize()) == 0 ? "the chest has none" : "the inventory is full"));
        }
        // What the chest holds now, read back from it: a delivery is judged by this, not by what
        // the bot meant to move.
        auto result = JobStep::done(fmt::format("{} {} at ({},{},{})", mPut ? "put" : "took", moved, mPos->x, mPos->y, mPos->z))
                          .with("chest", fmt::format("{},{},{}", mPos->x, mPos->y, mPos->z))
                          .with("moved", std::to_string(moved));
        ItemCounts holds;
        for (int i = 0; i < c->getContainerSize(); ++i) {
            auto const& it = c->getItem(i);
            if (!it.isNull() && (mItem.empty() || it.getTypeName() == mItem)) holds[it.getTypeName()] += it.mCount;
        }
        if (!mItem.empty() && !holds.count(mItem)) holds[mItem] = 0;
        for (auto const& [name, n] : holds) result.facts.emplace_back("holds:" + name, std::to_string(n));
        return result;
    }

private:
    bool                    mPut;
    std::string             mItem;
    int                     mCount;
    std::optional<BlockPos> mPos;
    std::unique_ptr<Job>    mWalk;
    int                     mApproached{0};
};

// Puts an item away where a death does not lose it: in a chest within reach, or one from the inventory set into
// the wall of the hole the bot is closed in (it digs in first where it is not). What a hunt is for is lost with
// the bot otherwise: of six whole ways to blaze rods two died with five in the pack.
class StashJob final : public Job {
public:
    explicit StashJob(std::string item) : mItem(fullName(std::move(item))) {}

    std::string describe() const override { return fmt::format("stash {}", shortName(mItem)); }
    std::unique_ptr<Job> again() const override { return std::make_unique<StashJob>(mItem); }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mInner) mInner->pause(sp);
        mInner.reset(); // looked at again from where the bot is then
        mPutting = false;
    }

    JobStep step(SimulatedPlayer& sp) override {
        if (++mTicks > 20 * 90) return JobStep::fail("timed out");
        if (mInner) {
            auto r = mInner->step(sp);
            if (!r.finished()) return JobStep::running();
            mInner.reset();
            if (mPutting) {
                if (mPlaced) r.facts.emplace_back("chest_placed", "true");
                return r;
            }
            if (r.state == JobState::Failed && ++mFailed > 3) return JobStep::fail(r.reason);
        }
        if (inventoryCounts(sp)[mItem] == 0) return JobStep::fail(fmt::format("no {} to put away", shortName(mItem)));
        auto& region = sp.getDimensionBlockSource();
        auto  feet   = feetCell(sp);
        // One within reach: its lid needs the cell over it open.
        if (auto chest = nearestBlock(sp, {"minecraft:chest"}, 4); chest && withinReach(sp, center(*chest))) {
            BlockPos over{chest->x, chest->y + 1, chest->z};
            if (isSolid(region, over)) {
                if (!pocketOf(sp, {{over.x, over.y, over.z}}).sealed) return JobStep::fail("the chest has a block over it");
                mInner = makeMine(over, false);
                return JobStep::running();
            }
            mPutting = true;
            mInner   = makeChest(true, mItem, 0, *chest);
            return JobStep::running();
        }
        if (!hasItem(sp, "minecraft:chest")) return JobStep::fail("no chest within reach or in the inventory");
        if (!enclosed(sp)) {
            if (mDigIns++ > 2) return JobStep::fail("could not close itself in");
            mInner = makeDigIn();
            return JobStep::running();
        }
        BlockWorld world(region, sp);
        path::Pos  at{feet.x, feet.y, feet.z};
        auto       niche = chestNiche(world, at, [&](std::vector<path::Pos> const& taken) { return pocketOf(sp, taken).sealed; });
        if (!niche) return JobStep::fail("no side of the hole a chest can go in");
        for (auto q : {niche->up(), *niche})
            if (isSolid(region, {q.x, q.y, q.z})) {
                mInner = makeMine({q.x, q.y, q.z}, false);
                return JobStep::running();
            }
        mPlaced = true;
        mInner  = makePlace({niche->x, niche->y, niche->z}, "minecraft:chest");
        return JobStep::running();
    }

private:
    std::string          mItem;
    std::unique_ptr<Job> mInner;
    bool                 mPutting{false}, mPlaced{false};
    int                  mDigIns{0}, mFailed{0};
};

// "Have `count` of `item`", from whatever the bot has (docs/DESIGN.md 5.2, L3): asks
// core/Obtain.h for the next skill, runs it, and asks again with the inventory as it is then.
// Shears on a pumpkin: the game carves only a placed one. Each is put down beside the bot, carved
// on the side that faces it, broken and picked up; the result is read from the world each time
// (the block, then the inventory), not from the clicks.
class CarveJob final : public Job {
public:
    explicit CarveJob(int count) : mCount(std::max(1, count)) {}

    std::string describe() const override { return fmt::format("carve {} pumpkin", mCount); }
    std::unique_ptr<Job> again() const override { return std::make_unique<CarveJob>(mCount); }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mInner) mInner->pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        std::string const carved = "minecraft:carved_pumpkin", pumpkin = "minecraft:pumpkin";
        int               have   = inventoryCounts(sp)[carved];
        if (!mStart) mStart = have;
        if (mInner) {
            auto r = mInner->step(sp);
            if (!r.finished()) return JobStep::running();
            mInner.reset();
            if (r.state == JobState::Failed && !mCollecting) return JobStep::fail(fmt::format("carved {} of {}: {}", have - *mStart, mCount, r.reason));
            mCollecting = false;
        }
        if (have - *mStart >= mCount) return JobStep::done(fmt::format("carved {} pumpkin", mCount));

        auto& region = sp.getDimensionBlockSource();
        if (mSpot) {
            auto const& name = region.getBlock(*mSpot).getTypeName();
            if (name == pumpkin) {
                // Item use has a cooldown: a click right after another does nothing.
                if (++mClicks > 40) return JobStep::fail("the shears on the pumpkin changed nothing");
                int slot = bringToHotbar(sp, "minecraft:shears");
                if (slot < 0) return JobStep::fail("no shears in the inventory");
                sp.setSelectedSlot(slot);
                auto f  = sp.getFeetPos();
                auto dx = f.x - (mSpot->x + 0.5f), dz = f.z - (mSpot->z + 0.5f);
                using F = ScriptModuleMinecraft::ScriptFacing;
                F    face;
                Vec3 hit;
                if (std::abs(dx) >= std::abs(dz)) {
                    face = dx > 0 ? F::East : F::West;
                    hit  = {dx > 0 ? 1.0f : 0.0f, 0.5f, 0.5f};
                } else {
                    face = dz > 0 ? F::South : F::North;
                    hit  = {0.5f, 0.5f, dz > 0 ? 1.0f : 0.0f};
                }
                sp.simulateLookAt(center(*mSpot), sim::LookDuration::Instant);
                sp.simulateUseItemInSlotOnBlock(slot, *mSpot, face, hit);
                return JobStep::running();
            }
            if (name == carved) {
                mClicks = 0;
                mInner  = makeMine(*mSpot, false);
                return JobStep::running();
            }
            // Broken (or gone): its drop is picked up, then the next one.
            mInner      = makeCollect(4.0f, {}, {*mSpot});
            mCollecting = true;
            mSpot.reset();
            return JobStep::running();
        }
        int slot = bringToHotbar(sp, pumpkin);
        if (slot < 0) return JobStep::fail(fmt::format("carved {} of {}: no pumpkin left to carve", have - *mStart, mCount));
        if (!hasItem(sp, "minecraft:shears")) return JobStep::fail("no shears in the inventory");
        // A pumpkin placed for each one wanted, and a few more: one whose drop was not found again.
        if (++mPlaced > mCount + 2) return JobStep::fail(fmt::format("carved {} of {} after placing {} pumpkins", have - *mStart, mCount, mPlaced - 1));
        auto spot = spotNextTo(sp);
        if (!spot) return JobStep::fail("no free spot beside the bot to put the pumpkin on");
        sp.setSelectedSlot(slot);
        mSpot  = *spot;
        mInner = makePlace(*spot);
        return JobStep::running();
    }

private:
    int                     mCount;
    std::optional<int>      mStart;
    std::optional<BlockPos> mSpot;
    std::unique_ptr<Job>    mInner;
    bool                    mCollecting{false};
    int                     mClicks{0};
    int                     mPlaced{0};
};

// Gather, craft and smelt do the work; this only strings them together.
// The game's recipes with what has a source first (core/Obtain.h), worked out once for the server's
// run and not once a job: the recipes do not change while it runs, and the first answer of every
// obtain took 24 to 42 ms of a tick on it. Server thread only.
RecipeLookup rankedRecipes() {
    static std::map<std::string, std::vector<RecipeInfo>> raw, ranked;
    static RecipeLookup const rank = sourcedFirst([](std::string const& item) {
        auto it = raw.find(item);
        if (it == raw.end()) it = raw.emplace(item, recipesFor(item)).first;
        return it->second;
    });
    return [](std::string const& item) {
        auto it = ranked.find(item);
        if (it == ranked.end()) it = ranked.emplace(item, rank(item)).first;
        return it->second;
    };
}

class ObtainJob final : public Job {
public:
    ObtainJob(std::string item, int count) : mItem(fullName(std::move(item))), mCount(std::max(1, count)) {}

    std::string describe() const override { return fmt::format("obtain {} {}", mCount, shortName(mItem)); }
    std::unique_ptr<Job> again() const override { return std::make_unique<ObtainJob>(mItem, mCount); }
    std::string          doing() const override { return mInner ? fmt::format("{}: {}", mSteps.size(), mLast) : std::string(); }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mInner) mInner->pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        if (!mLevel) mLevel = (int)std::floor(sp.getFeetPos().y + 0.1f);
        if (mInner) {
            auto r = mInner->step(sp);
            if (!r.finished()) return JobStep::running();
            mInner.reset();
            if (mLeaving) return finish(sp, mEndWhy); // however the walk out went: the answer stands
            // Where the stations are is the caller's to know too: the next craft looks for them.
            for (auto const& [key, value] : r.facts)
                if (key.starts_with("table") || key.starts_with("furnace")) mStations[key] = value;
            // A fortress seen is walked to: its blazes are by its spawners, inside it, and a hunt
            // looks 48 blocks around the bot.
            // So is a warped forest: endermen crowd there (12 pearls in 10 to 19 minutes, against about one
            // in 15 minutes on the Overworld's plains).
            if (r.state == JobState::Done && mLast.starts_with("prospect warped_nylium"))
                for (auto const& [key, value] : r.facts)
                    if (int x, y, z; key == "found" && std::sscanf(value.c_str(), "%d,%d,%d", &x, &y, &z) == 3) {
                        mLast  = "walk to the warped forest";
                        mInner = makePathGoto(BlockPos{x, y + 1, z}, 3.0f);
                        mSteps.push_back(mLast);
                        logger().info("{} obtain {}: {} at ({},{},{})", sp.getRealName(), shortName(mItem), mLast, x, y, z);
                        return JobStep::running();
                    }
            // Not from under the lava sea: the hunt's turn comes up to it first.
            if (r.state == JobState::Done && mLast == "find a fortress")
                for (auto const& [key, value] : r.facts)
                    if (int x, y, z; key == "found" && std::sscanf(value.c_str(), "%d,%d,%d", &x, &y, &z) == 3) {
                        mFortress = BlockPos{x, y, z};
                        if (underLavaSea(sp)) break;
                        mLast  = "walk to the fortress";
                        mInner = makePathGoto(BlockPos{x, y + 1, z}, 3.0f);
                        mSteps.push_back(mLast);
                        logger().info("{} obtain {}: {} at ({},{},{})", sp.getRealName(), shortName(mItem), mLast, x, y, z);
                        return JobStep::running();
                    }
            if (r.state == JobState::Failed) {
                logger().info("{} obtain {}: {} failed: {}", sp.getRealName(), shortName(mItem), mLast, r.reason);
                // The same step failing twice running will fail a third time: say what it was.
                if (mLast == mFailed) return end(sp, fmt::format("{} failed twice: {}", mLast, r.reason));
                mFailed = mLast;
                mWhy    = r.reason;
                if (mLast.starts_with("gather") && mLast.find("obsidian") != std::string::npos) mObsidianFailed = true;
                // An ore in sight that the gather would not break (beside water under the ground)
                // is looked for elsewhere (seen: the only iron in reach beside water, and the order failed).
                if (!mGathering.empty() && prospectDepth(mGathering) && ++mAwayTries[mGathering] <= 2) mAway.insert(mGathering);
            } else {
                // Obsidian found past what the gather left: mined as it is again, with no water.
                if (mLast == "prospect minecraft:obsidian elsewhere") mObsidianFailed = false;
                mFailed.clear();
                // A look that found what the next step then does not take would find it again
                // forever (seen: 60 looks for lava in two minutes).
                mFound = mLast.starts_with("prospect") && mLast == mFoundLast ? mFound + 1 : 1;
                mFoundLast = mLast;
                if (mFound >= 3) return end(sp, fmt::format("{} found it three times running and the next step did not take it", mLast));
            }
        }
        if (!mKnown) mKnown = rankedRecipes();
        Nearby near;
        near.table   = nearestBlock(sp, {"minecraft:crafting_table"}, kStationSearch).has_value();
        near.furnace = nearestBlock(sp, {"minecraft:furnace", "minecraft:lit_furnace"}, kStationSearch).has_value();
        // Not after its gather failed (beside water or lava): then it is cast anew, and that takes the water. For
        // the rest of the order, not only the next step: a bucket filled in between made the same gather fail
        // again and again.
        near.obsidian = !mObsidianFailed && !findBlocks(sp, BlockPattern("obsidian"), 48, 1).empty();
        auto t0      = std::chrono::steady_clock::now();
        // Made on the way (iron armor before the deep ores): worn before the next step.
        for (auto const& name : wearBetterArmor(sp)) logger().info("{} obtain {}: put on {}", sp.getRealName(), shortName(mItem), shortName(name));
        auto next    = nextToObtainKnown(mItem, mCount, carriedCounts(sp), mKnown, near);
        // Looks ahead through every step to the goal when the next one is a gather: on the server
        // thread, so said when it is more than a fifth of a tick.
        if (auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); ms > 10.0)
            logger().warn("{} obtain {}: choosing the next step took {:.1f} ms", sp.getRealName(), shortName(mItem), ms);
        mGathering.clear();
        switch (next.kind) {
        case ObtainStep::Kind::Have:
            return end(sp, "");
        case ObtainStep::Kind::Stuck:
            return end(sp, next.why);
        case ObtainStep::Kind::Craft:
            mLast  = fmt::format("craft {} {}", next.count, shortName(next.item));
            mInner = makeCraft(next.item, next.count, true);
            break;
        case ObtainStep::Kind::Fill:
            // No water for casting the obsidian a gather left: other obsidian is looked for first, past that.
            if (next.toward == "minecraft:obsidian" && mFailed.starts_with("fill") && mAway.erase("minecraft:obsidian") > 0) {
                mLast  = "prospect minecraft:obsidian elsewhere";
                mInner = makeProspect("minecraft:obsidian", kProspectLegs, true);
                break;
            }
            mLast  = fmt::format("fill {}", shortName(next.toward));
            mInner = makeFill(next.item);
            break;
        case ObtainStep::Kind::Gather:
            // No obsidian in sight: made out of lava with the bucket's water, and the lava looked
            // for where it lies (task E).
            // Obsidian in sight that the gather left (beside water or lava, seen: 11 of it under an
            // aquifer) is cast anew too: what the bucket makes has air over it.
            if (next.toward == "minecraft:obsidian" &&
                (findBlocks(sp, BlockPattern("obsidian"), 48, 1).empty() || (mFailed.starts_with("gather") && castableLavaInSight(sp)))) {
                if (castableLavaInSight(sp)) {
                    mAway.erase(next.item); // the cast obsidian is gathered here, not looked for elsewhere
                    mLast  = "cast obsidian";
                    mInner = makeCast();
                } else {
                    mLast  = "prospect obsidian,lava";
                    mInner = makeProspect("obsidian,lava", kProspectLegs);
                }
                break;
            }
            // An ore that is not in sight is looked for first, at the height it is common at
            // (task D: no diamond is within reach of the surface).
            if (prospectDepth(next.item) && (mAway.erase(next.item) > 0 || findBlocks(sp, BlockPattern(next.item), 48, 1).empty())) {
                bool away = mLast == mFailed;
                mLast     = fmt::format("prospect {}{}", next.item, away ? " elsewhere" : "");
                mInner    = makeProspect(next.item, kProspectLegs, away);
                break;
            }
            // What grows on the surface is not under it: from deep down, back up to the height the
            // job started at first (seen: the diamonds dug at y -47, one log short for the sticks,
            // and "no more logs" twice down there).
            if (!prospectDepth(next.item) && mLevel && mLast.rfind("climb up", 0) != 0) {
                BlockPos feet{sp.getFeetPos()};
                if (feet.y < *mLevel - 8 && findBlocks(sp, BlockPattern(next.item), 48, 1).empty()) {
                    mLast  = fmt::format("climb up for {}", next.item);
                    mInner = makePathClimb(BlockPos{feet.x, *mLevel, feet.z}, 1.5f);
                    break;
                }
            }
            // Nothing of it around (seen: no tree left within 48 blocks of the spawn): looked for along
            // a spiral on the ground, once per item.
            if (!prospectDepth(next.item) && !mProspected.contains(next.item) && findBlocks(sp, BlockPattern(next.item), 48, 1).empty()) {
                mProspected.insert(next.item);
                mLast  = fmt::format("prospect {}", next.item);
                mInner = makeProspect(next.item, kProspectLegs);
                break;
            }
            mLast      = fmt::format("gather {} {}", next.count, next.item);
            mInner     = makeGather(next.item, next.count, 48, next.toward, true);
            mGathering = next.item;
            // What is gathered here is for the crafts ahead: the paths of this job, the walk out
            // of the dig among them, place something else or nothing.
            BotManager::instance().reserve(sp, next.toward);
            BotManager::instance().reserve(sp, mItem);
            break;
        case ObtainStep::Kind::Smelt:
            mLast  = fmt::format("smelt {} {}", next.count, shortName(next.item));
            mInner = makeSmelt(next.item, next.count);
            break;
        case ObtainStep::Kind::Carve:
            mLast  = fmt::format("carve {} {}", next.count, shortName(next.item));
            mInner = std::make_unique<CarveJob>(next.count);
            break;
        case ObtainStep::Kind::Hunt:
            // Blazes live in Nether fortresses: the fortress is looked for first, by its bricks.
            if (shortName(next.item) == "blaze") {
                if ((int)sp.getDimensionId() != 1) return end(sp, "blazes are only in a Nether fortress: take the bot through a portal first");
                // No fortress found: not a blind hunt across the Nether (one walked off a ledge
                // after a magma cube 8 s into it), but the answer, for the caller to move the bot.
                if (mFailed == "find a fortress") return end(sp, fmt::format("no Nether fortress found ({}); move the bot and ask again", mWhy));
                // In a tunnel under the sea, with its pillars in sight or under the spawner the search found (higher
                // than bricks are seen from down there): no blaze is down there.
                auto bricks = findBlocks(sp, BlockPattern("nether_brick*"), 48, 1);
                if (underLavaSea(sp) && mComeUps < 2 && (!bricks.empty() || mFortress)) {
                    ++mComeUps;
                    auto at = bricks.empty() ? *mFortress : bricks.front().pos;
                    mLast   = "come up to the fortress";
                    mInner  = makeComeUp(BlockPos{at.x, kFortressHeight, at.z});
                    break;
                }
                if (bricks.empty()) {
                    mLast  = "find a fortress";
                    mInner = makeFindFortress();
                    break;
                }
            }
            // Endermen in the Nether: in its warped forests, looked for first by their nylium. Not again
            // after a look that found none: then the hunt looks where the bot is.
            if (shortName(next.item) == "enderman" && (int)sp.getDimensionId() == 1 && !mFailed.starts_with("prospect warped_nylium") &&
                !mProspected.contains("warped_nylium") && findBlocks(sp, BlockPattern("warped_nylium"), 24, 1).empty()) {
                mProspected.insert("warped_nylium");
                mLast  = "prospect warped_nylium (a warped forest)";
                mInner = makeProspect("warped_nylium", kProspectLegs);
                break;
            }
            mLast  = fmt::format("hunt {} for {} {}", next.item, next.count, shortName(next.toward));
            mInner = makeHunt(next.item, next.toward, next.count);
            break;
        }
        if ((int)mSteps.size() >= kMaxSteps) return end(sp, fmt::format("not there after {} steps", kMaxSteps));
        mSteps.push_back(mLast);
        logger().info("{} obtain {}: {} (for {})", sp.getRealName(), shortName(mItem), mLast, shortName(next.toward));
        return JobStep::running();
    }

private:
    static bool underLavaSea(SimulatedPlayer& sp) { return (int)sp.getDimensionId() == 1 && sp.getFeetPos().y < kOverLavaSea; }

    static constexpr int kFortressHeight = 60; // its halls lie at about 48 to 75
    int                  mComeUps{0};
    std::optional<BlockPos> mFortress; // the spawner a fortress search found
    static constexpr int kMaxSteps     = 60;
    static constexpr int kProspectLegs = 8;

    std::set<std::string> mProspected; // surface blocks already looked for (logs)
    std::set<std::string> mAway;       // ores whose gather failed: looked for past the ones in sight
    std::string           mGathering;  // the pattern of the gather running, if the step is one
    std::map<std::string, int> mAwayTries;

    // The last thing an obtain does, as a gather does: back to the height it started at when the
    // bot cannot walk there. Its gathers do not climb back themselves: the stone was dug, climbed
    // out of and gone down into again for the ore beside it (9 s of an iron pickaxe's 118), and
    // a gather's own climb ends where that gather started, which is the hole the one before it
    // left (seen: an iron pickaxe made three blocks down beside the furnace in the ore's hole,
    // and no way up on foot).
    JobStep end(SimulatedPlayer& sp, std::string why) {
        BlockWorld world(sp.getDimensionBlockSource(), sp);
        auto       feet = standingCell(sp, world);
        if (!mLevel || feet.y >= *mLevel || wayOut(world, feet, *mLevel) != WayOut::None) return finish(sp, std::move(why));
        mLeaving = true;
        mEndWhy  = std::move(why);
        mLast    = "climb out";
        mInner   = makePathClimb(BlockPos{feet.x, *mLevel, feet.z}, 1.5f);
        return JobStep::running();
    }

    JobStep finish(SimulatedPlayer& sp, std::string why) {
        if (mInner) mInner->cancel(sp);
        mInner.reset();
        int  have = carriedCounts(sp)[mItem]; // armor it was asked for may be on already
        auto msg  = fmt::format("has {} {} after {} step{}", have, shortName(mItem), mSteps.size(), mSteps.size() == 1 ? "" : "s");
        if (!mSteps.empty()) {
            std::string list;
            for (auto const& s : mSteps) list += (list.empty() ? "" : "; ") + s;
            msg += " (" + list + ")";
        }
        if (!why.empty()) msg += ": " + why;
        for (char const* key : {"table", "furnace"})
            if (auto it = mStations.find(key); it != mStations.end())
                msg += fmt::format("; {} at ({}){}", key, it->second, mStations.count(std::string(key) + "_dug") ? ", in a gap it broke into the wall" : "");
        auto r = have >= mCount ? JobStep::done(msg) : JobStep::fail(msg);
        r.facts.emplace_back("item", mItem);
        r.facts.emplace_back("count", std::to_string(have));
        r.facts.emplace_back("steps", std::to_string(mSteps.size()));
        if (mLeaving) r.facts.emplace_back("climbed_out", "true");
        for (auto const& [key, value] : mStations) r.facts.emplace_back(key, value);
        return r;
    }

    std::string                                    mItem;
    int                                            mCount;
    std::vector<std::string>                       mSteps;  // what was run, in order
    std::string                                    mLast;   // the step running, or the last one run
    std::string                                    mFailed; // the last step, when it failed
    bool                                           mObsidianFailed{false}; // a gather of obsidian failed in this order
    std::string                                    mFoundLast; // the last step that ended done
    int                                            mFound{0};  // how many times running it did
    std::string                                    mWhy;
    std::optional<int>                             mLevel;          // the height of the feet when the job started
    bool                                           mLeaving{false}; // the walk back to that height is running
    std::string                                    mEndWhy;
    RecipeLookup                                   mKnown;  // the recipes, what has a source first (core/Obtain.h)
    std::map<std::string, std::string>             mStations; // the table and furnace facts of the steps
    std::unique_ptr<Job>                           mInner;
};

} // namespace

std::unique_ptr<Job> makeObtain(std::string item, int count) { return std::make_unique<ObtainJob>(std::move(item), count); }
std::unique_ptr<Job> makeCraft(std::string item, int count, bool ingredients) {
    return std::make_unique<CraftJob>(std::move(item), count, ingredients);
}
std::unique_ptr<Job> makeSmelt(std::string item, int count) { return std::make_unique<SmeltJob>(std::move(item), count); }
std::unique_ptr<Job> makeStash(std::string item) { return std::make_unique<StashJob>(std::move(item)); }
std::unique_ptr<Job> makeChest(bool put, std::string item, int count, std::optional<BlockPos> pos) {
    return std::make_unique<ChestJob>(put, std::move(item), count, pos);
}

} // namespace karakuri
