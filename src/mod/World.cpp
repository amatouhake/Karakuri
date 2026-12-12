#include "mod/World.h"

#include "core/ToolChoice.h"

#include "mc/world/level/BaseMobSpawner.h"
#include "mc/world/level/block/actor/MobSpawnerBlockActor.h"
#include "mc/world/actor/AreaEffectCloud.h"
#include "mc/world/actor/player/Inventory.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/item/Item.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/level/block/BlockType.h"
#include "mc/world/level/material/Material.h"
#include "mc/world/phys/AABB.h"

#include <algorithm>
#include <map>
#include <array>
#include <cmath>
#include <string_view>
#include <unordered_map>

namespace karakuri {

namespace {

bool contains(std::string_view s, std::string_view part) { return s.find(part) != std::string_view::npos; }

bool endsWith(std::string_view s, std::string_view suffix) {
    return s.size() >= suffix.size() && s.substr(s.size() - suffix.size()) == suffix;
}

// How far round a creeper a path keeps: its fuse lights at about 3, and the reflex steps away at 4.
constexpr float kCreeperBerth = 4.0f;

// Blocks that hurt or trap: never entered, never stood on.
constexpr std::array kDanger{
    "minecraft:fire",          "minecraft:soul_fire",   "minecraft:magma",          "minecraft:cactus",
    "minecraft:sweet_berry_bush", "minecraft:powder_snow", "minecraft:wither_rose",   "minecraft:campfire",
    "minecraft:soul_campfire", "minecraft:web",         "minecraft:pointed_dripstone",
    // Not harmful, but a step in sends the bot to another dimension: only on purpose (enter_portal).
    "minecraft:portal",        "minecraft:end_portal",  "minecraft:end_gateway",
};

// Plain full blocks used for bridging and pillaring.
constexpr std::array kScaffold{
    "minecraft:dirt",       "minecraft:cobblestone", "minecraft:cobbled_deepslate", "minecraft:netherrack",
    "minecraft:stone",      "minecraft:andesite",    "minecraft:diorite",           "minecraft:granite",
    "minecraft:deepslate",  "minecraft:tuff",        "minecraft:blackstone",        "minecraft:end_stone",
};

bool isPlanks(ItemStack const& it) { return !it.isNull() && endsWith(it.getTypeName(), "_planks"); }

bool isPlainScaffold(ItemStack const& it) {
    if (it.isNull()) return false;
    auto const& name = it.getTypeName();
    for (auto const* s : kScaffold)
        if (name == s) return true;
    return false;
}

bool isScaffold(ItemStack const& it) { return isPlanks(it) || isPlainScaffold(it); }

} // namespace

bool spawnsOtherThan(BlockSource& region, BlockPos const& pos, std::string_view mob) {
    auto* actor = region.getBlockEntity(pos);
    if (!actor || actor->getType() != BlockActorType::MobSpawner) return false;
    auto* spawner = static_cast<MobSpawnerBlockActor*>(actor)->mSpawner.get();
    if (!spawner) return false;
    std::string const& id = *spawner->mActorDefId->mIdentifier;
    if (id.empty()) return false;
    return id.find(mob) == std::string::npos; // "blaze" and "minecraft:blaze" alike
}

path::CellKind classify(Block const& b) {
    using K = path::CellKind;
    if (b.isAir()) return K::Air;
    auto const& name = b.getTypeName();
    auto const& mat  = b.getMaterial();
    if (mat.mLiquid) return contains(name, "lava") ? K::Danger : K::Water;
    for (auto const* d : kDanger)
        if (name == d) return K::Danger;
    if (!mat.mBlocksMotion) return K::Passable;
    if (b.getBlockType().mSolid) return K::Solid;
    if (contains(name, "fence") || contains(name, "_wall") || contains(name, "pane") || contains(name, "iron_bars")
        || contains(name, "door"))
        return K::Obstacle;
    return K::Partial;
}

// How fast the item digs the block: 1 for the bare hand and for an item that is no tool for it.
// Block::getDestroySpeed(item) is not this: it gave the block's hardness for every item (seen: dirt
// 0.5 and grass 0.6 for a pickaxe, a sword, a log and an ingot alike), so the best slot was always
// the one already held, and a path broke stone with an iron ingot in hand, 151 ticks a block.
float toolSpeed(ItemStack const& it, Block const& b) {
    Item const* item = it.isNull() ? nullptr : it.mItem.get();
    return item ? item->getDestroySpeed(it, b) : 1.0f;
}

int bestToolSlot(Player const& p, Block const& b) {
    auto& inv  = p.getInventory();
    int   best = p.getSelectedItemSlot();
    float top  = toolSpeed(inv.getItem(best), b);
    for (int i = 0; i < 9; ++i) {
        float s = toolSpeed(inv.getItem(i), b);
        if (s > top) {
            top  = s;
            best = i;
        }
    }
    return best;
}

int thriftyToolSlot(Player const& p, Block const& b) {
    auto&                inv = p.getInventory();
    std::vector<DigTool> tools;
    bool                 any = !b.getBlockType().mRequiresCorrectToolForDrops;
    for (int i = 0; i < 9; ++i) {
        auto const& it   = inv.getItem(i);
        Item const* item = it.isNull() ? nullptr : it.mItem.get();
        if (!item || !it.isDamageableItem()) continue;
        int uses = item->getMaxDamage();
        tools.push_back({i, toolSpeed(it, b), any || item->canDestroySpecial(b), uses, uses - it.getDamageValue()});
    }
    // Block::getDestroySpeed is the block's hardness (see toolSpeed).
    int slot = thriftyTool(tools, b.getDestroySpeed(inv.getItem(p.getSelectedItemSlot())));
    return slot >= 0 ? slot : bestToolSlot(p, b);
}

float breakTicks(Player& p, Block const& b) {
    float progress = p.getDestroyProgress(b); // per tick, with the held item
    if (progress <= 0) return -1;
    auto& inv   = p.getInventory();
    auto const& bestItem = inv.getItem(bestToolSlot(p, b));
    float held  = toolSpeed(p.getSelectedItem(), b);
    float best  = toolSpeed(bestItem, b);
    float ratio = (held > 0 && best > held) ? held / best : 1.0f;
    // A block that wants its tool breaks at a third of the speed without one (1/100 a tick against
    // 1/30 for each point of speed): held by a sword or a bow, nether brick came out at 25 ticks, not
    // the 8 the pickaxe in the pack takes, and a douse in a dig-in's hole found no wall to dig for its
    // cauldron (20 at most) and burned to death beside it.
    auto harvests = [&](ItemStack const& it) { Item const* item = it.isNull() ? nullptr : it.mItem.get(); return item && item->canDestroySpecial(b); };
    if (best > held && b.getBlockType().mRequiresCorrectToolForDrops && !harvests(p.getSelectedItem()) && harvests(bestItem)) ratio *= 30.0f / 100.0f;
    return ratio / progress;
}

int bestWeaponSlot(Player const& p) {
    auto& inv  = p.getInventory();
    int   best = p.getSelectedItemSlot();
    int   top  = 1; // the bare hand
    for (int i = 0; i < 9; ++i) {
        auto const& it = inv.getItem(i);
        if (it.isNull()) continue;
        Item const* item = it.mItem.get();
        if (item && item->getAttackDamage() > top) {
            top  = item->getAttackDamage();
            best = i;
        }
    }
    return best;
}

bool hasWeapon(Player const& p) {
    auto& inv = p.getInventory();
    for (int i = 0; i < 9; ++i) {
        auto const& it = inv.getItem(i);
        if (!it.isNull() && it.mItem.get() && it.mItem.get()->getAttackDamage() > 1) return true;
    }
    return false;
}

int harvestSlot(Player const& p, Block const& b) {
    int fastest = bestToolSlot(p, b);
    if (!b.getBlockType().mRequiresCorrectToolForDrops) return fastest;
    auto& inv  = p.getInventory();
    auto  gets = [&](int slot) {
        auto const& it = inv.getItem(slot);
        Item const* item = it.isNull() ? nullptr : it.mItem.get();
        return item && item->canDestroySpecial(b);
    };
    if (gets(fastest)) return fastest;
    int   best = -1;
    float top  = -1;
    for (int i = 0; i < 9; ++i) {
        if (!gets(i)) continue;
        float s = toolSpeed(inv.getItem(i), b);
        if (s > top) {
            top  = s;
            best = i;
        }
    }
    return best;
}

std::string packedHarvestTool(Player const& p, Block const& b) {
    auto&       inv = p.getInventory();
    std::string best;
    float       top = -1;
    for (int i = 9; i < inv.getContainerSize(); ++i) {
        auto const& it   = inv.getItem(i);
        Item const* item = it.isNull() ? nullptr : it.mItem.get();
        if (!item || !item->canDestroySpecial(b)) continue;
        if (float s = toolSpeed(it, b); s > top) {
            top  = s;
            best = it.getTypeName();
        }
    }
    return best;
}

path::Pos standingCell(Player const& p, path::WorldView const& world) {
    auto      f = p.getFeetPos();
    path::Pos feet{(int)std::floor(f.x), (int)std::floor(f.y + 0.1f), (int)std::floor(f.z)};
    if (path::canStandOn(world.cell(feet.down()))) return feet;
    for (float dx : {0.0f, 0.3f, -0.3f})
        for (float dz : {0.0f, 0.3f, -0.3f}) {
            path::Pos c{(int)std::floor(f.x + dx), feet.y, (int)std::floor(f.z + dz)};
            if (path::canStandOn(world.cell(c.down()))) return c;
        }
    return feet;
}

int scaffoldSlot(Player const& p) {
    auto& inv = p.getInventory();
    if (isScaffold(p.getSelectedItem())) return p.getSelectedItemSlot();
    for (int i = 0; i < 9; ++i)
        if (isScaffold(inv.getItem(i))) return i;
    return -1;
}

bool dropsScaffold(Player const& p, Block const& b) {
    if (harvestSlot(p, b) < 0) return false;
    auto const& name = b.getTypeName();
    if (name == "minecraft:grass_block") return true;
    for (auto const* s : kScaffold)
        if (name == s) return true;
    return false;
}

int cheapScaffoldSlot(Player const& p) {
    auto& inv = p.getInventory();
    for (auto const* s : kScaffold)
        for (int i = 0; i < 9; ++i)
            if (!inv.getItem(i).isNull() && inv.getItem(i).getTypeName() == s) return i;
    return scaffoldSlot(p);
}

int scaffoldCount(Player const& p) {
    auto& inv = p.getInventory();
    int   n   = 0;
    for (int i = 0; i < 9; ++i)
        if (isScaffold(inv.getItem(i))) n += inv.getItem(i).mCount;
    return n;
}

std::vector<BlockHit> findBlocks(
    Player& p, BlockPattern const& pattern, int radius, int limit, int* searchedOut, size_t* found, std::function<bool(BlockPos const&)> const& skip
) {
    auto feet = p.getFeetPos();
    return findBlocksAround(p, BlockPos{(int)std::floor(feet.x), (int)std::floor(feet.y), (int)std::floor(feet.z)}, pattern, radius, limit, searchedOut, found, skip);
}

std::vector<BlockHit> findBlocksAround(
    Player& p, BlockPos c, BlockPattern const& pattern, int radius, int limit, int* searchedOut, size_t* found, std::function<bool(BlockPos const&)> const& skip
) {
    constexpr int kSeeThroughRadius = 16;
    radius       = std::clamp(radius, 1, 64);
    limit        = std::max(1, limit);
    int   height = std::min(radius, kSeeThroughRadius); // up and down
    auto& region = p.getDimensionBlockSource();
    std::vector<BlockHit>                  hits;
    std::unordered_map<Block const*, bool> matches; // few distinct block states: match each once
    auto is = [&](Block const& b) {
        auto [it, fresh] = matches.try_emplace(&b, false);
        if (fresh) it->second = pattern.matches(b.getTypeName());
        return it->second;
    };
    auto solid = [&](BlockPos const& q) {
        auto const& b = region.getBlock(q);
        return !b.isAir() && b.getMaterial().mSolid;
    };
    auto exposed = [&](BlockPos const& q) {
        for (BlockPos o : {BlockPos{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}})
            if (!solid({q.x + o.x, q.y + o.y, q.z + o.z})) return true;
        return false;
    };
    int  searched = 0;
    auto nearer   = [](BlockHit const& l, BlockHit const& r) { return l.distance < r.distance; };
    // Square rings outward, so a search that has its `limit` nearest can stop early.
    for (int r = 0; r <= radius; ++r) {
        if ((int)hits.size() >= limit) {
            std::nth_element(hits.begin(), hits.begin() + (limit - 1), hits.end(), nearer);
            if ((float)r > hits[limit - 1].distance) break; // every block on this ring and beyond is farther
        }
        searched = r;
        for (int x = -r; x <= r; ++x)
            for (int z = -r; z <= r; ++z) {
                if (std::max(std::abs(x), std::abs(z)) != r) continue;
                BlockPos col{c.x + x, c.y, c.z + z};
                if (!region.getChunkAt(col)) continue;
                for (int y = -height; y <= height; ++y) {
                    BlockPos q{c.x + x, c.y + y, c.z + z};
                    if (!is(region.getBlock(q))) continue;
                    float d = std::sqrt((float)(x * x + y * y + z * z));
                    if (d > radius) continue;
                    if (d > kSeeThroughRadius && !exposed(q)) continue;
                    if (skip && skip(q)) continue;
                    hits.push_back({q, d});
                }
            }
    }
    // Nearest first, and of blocks as near always the same one (core/BlockMatch.h).
    auto offset = [&](BlockHit const& h) { return BlockOffset{h.pos.x - c.x, h.pos.y - c.y, h.pos.z - c.z}; };
    std::sort(hits.begin(), hits.end(), [&](BlockHit const& l, BlockHit const& r) { return listedBefore(offset(l), offset(r)); });
    if (searchedOut) *searchedOut = searched;
    if (found) *found = hits.size();
    if ((int)hits.size() > limit) hits.resize(limit);
    return hits;
}

std::string scaffoldBelowHotbar(Player const& p, std::vector<std::string> const& reserved) {
    auto& inv   = p.getInventory();
    auto  usable = [&](ItemStack const& it) {
        return isPlainScaffold(it) && std::find(reserved.begin(), reserved.end(), std::string(it.getTypeName())) == reserved.end();
    };
    for (int i = 0; i < 9; ++i)
        if (usable(inv.getItem(i))) return {};
    std::map<std::string, int> below;
    for (int i = 9; i < inv.getContainerSize(); ++i)
        if (auto const& it = inv.getItem(i); usable(it)) below[std::string(it.getTypeName())] += it.mCount;
    std::string best;
    for (auto const& [name, n] : below)
        if (best.empty() || n > below[best]) best = name;
    return best;
}

PathScaffold pathScaffold(Player const& p, ScaffoldPolicy const& policy, std::vector<std::string> const& reserved) {
    auto& inv   = p.getInventory();
    int   plain = 0, planks = 0, kept = 0;
    auto  keeps = [&](ItemStack const& it) {
        return !it.isNull() && std::find(reserved.begin(), reserved.end(), std::string(it.getTypeName())) != reserved.end();
    };
    for (int i = 0; i < 9; ++i) {
        auto const& it = inv.getItem(i);
        if (keeps(it)) {
            if (isScaffold(it)) kept += it.mCount;
            continue;
        }
        if (isPlainScaffold(it)) plain += it.mCount;
        if (isPlanks(it)) planks += it.mCount;
    }
    PathScaffold out;
    out.count    = spendable(plain, planks, policy);
    out.heldBack = heldBack(plain, planks, policy) + kept;
    if (out.count <= 0) return out;
    for (auto const* s : kScaffold)
        for (int i = 0; i < 9 && out.slot < 0; ++i)
            if (!keeps(inv.getItem(i)) && !inv.getItem(i).isNull() && inv.getItem(i).getTypeName() == s) out.slot = i;
    for (int i = 0; i < 9 && out.slot < 0 && policy.planks; ++i)
        if (!keeps(inv.getItem(i)) && isPlanks(inv.getItem(i))) out.slot = i;
    return out;
}

BlockWorld::BlockWorld(BlockSource& region, Player& player) : mRegion(region), mPlayer(player), mFeet(player.getFeetPos()) {
    auto c = player.getPosition();
    AABB box{c - Vec3{48, 16, 48}, c + Vec3{48, 16, 48}};
    for (auto* a : region.getEntities(box, 0.0f)) {
        // A path does not lead past a creeper: one in a stronghold's hall turned the creeper reflex on
        // 13 times in 2 minutes, the job walking back toward it each time it lost sight of the bot.
        // Not one the bot is already beside: the way away from it starts there (the reflex runs it).
        if (a && a->getTypeName() == "minecraft:creeper" && a->isAlive()) {
            auto p = a->getPosition();
            if (std::hypot(mFeet.x - p.x, mFeet.z - p.z) > kCreeperBerth + 0.5f) mCreepers.push_back({p.x, p.y, p.z, kCreeperBerth});
            continue;
        }
        if (a && a->getTypeName() == "minecraft:area_effect_cloud") {
            auto p = a->getPosition();
            float r = static_cast<AreaEffectCloud*>(a)->getEffectiveRadius();
            // From inside one, the way out goes through it: none are marked then.
            if (std::hypot(mFeet.x - p.x, mFeet.z - p.z) <= r + 1.5f && std::abs(mFeet.y - p.y) < 3) {
                mClouds.clear();
                return;
            }
            mClouds.push_back({p.x, p.y, p.z, r});
        }
    }
}

path::Cell LavaView::cell(path::Pos p) const {
    BlockPos bp{p.x, p.y, p.z};
    if (!mRegion.getChunkAt(bp)) return {};
    auto const& b = mRegion.getBlock(bp);
    path::Cell  c;
    c.kind = classify(b);
    if (c.kind == path::CellKind::Danger && !(b.getMaterial().mLiquid && contains(b.getTypeName(), "lava")))
        c.kind = b.getMaterial().mBlocksMotion ? path::CellKind::Solid : path::CellKind::Passable;
    return c;
}

path::Cell BlockWorld::cell(path::Pos p) const {
    BlockPos bp{p.x, p.y, p.z};
    if (!mRegion.getChunkAt(bp)) return {};
    auto const& b = mRegion.getBlock(bp);
    path::Cell  c;
    c.kind  = classify(b);
    c.falls = b.getBlockType().mFalling && c.kind == path::CellKind::Solid;
    c.lava  = c.kind == path::CellKind::Danger && b.getMaterial().mLiquid;
    if (c.kind == path::CellKind::Solid || c.kind == path::CellKind::Partial || c.kind == path::CellKind::Obstacle)
        c.breakTicks = breakTicks(mPlayer, b);
    if ((c.kind == path::CellKind::Air || c.kind == path::CellKind::Passable) && !mCreepers.empty()) {
        float cx = p.x + 0.5f, cz = p.z + 0.5f;
        for (auto const& k : mCreepers)
            if (std::hypot(cx - k.x, cz - k.z) <= k.radius && p.y >= k.y - 2.0f && p.y <= k.y + 2.0f) {
                c.kind   = path::CellKind::Danger;
                c.marked = true;
                return c;
            }
    }
    // A cloud that hurts fills the cells it lies on, but not the bot's own: the way out starts there.
    if ((c.kind == path::CellKind::Air || c.kind == path::CellKind::Passable) && !mClouds.empty()) {
        float cx = p.x + 0.5f, cz = p.z + 0.5f;
        bool  own = std::abs(cx - mFeet.x) < 1.2f && std::abs(cz - mFeet.z) < 1.2f && std::abs(p.y - mFeet.y) < 2.0f;
        if (!own)
            for (auto const& k : mClouds)
                if (std::hypot(cx - k.x, cz - k.z) <= k.radius + 0.8f && p.y >= k.y - 1.5f && p.y <= k.y + 2.0f) {
                    c.kind   = path::CellKind::Danger;
                    c.marked = true;
                    break;
                }
    }
    return c;
}

bool interactive(std::string const& n) {
    for (auto const* k : {"bed", "chest", "crafting_table", "furnace", "door", "barrel", "lever", "button", "anvil", "smoker", "hopper", "trapdoor", "gate"})
        if (n.find(k) != std::string::npos) return true;
    return false;
}

} // namespace karakuri
