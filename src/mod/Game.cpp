#include "mod/Game.h"

#include "core/Reflex.h"

#include "mc/server/SimulatedPlayer.h"
#include "mc/world/actor/ActorCategory.h"
#include "mc/world/actor/ActorFlags.h"
#include "mc/world/actor/player/Inventory.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/attribute/AttributeInstance.h"
#include "mc/world/attribute/AttributeInstanceConstRef.h"
#include "mc/world/item/Item.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/ShapeType.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/level/material/Material.h"
#include "mc/world/phys/AABB.h"

#include <algorithm>
#include <cmath>

namespace karakuri {

float hunger(Player const& p) {
    auto ref = p.getAttribute(Player::HUNGER());
    return ref.mPtr ? ref.mPtr->mCurrentValue : -1.0f;
}

bool isFood(Player const& p, int slot) {
    auto const& it = p.getInventory().getItem(slot);
    if (it.isNull()) return false;
    Item const* item = it.mItem.get();
    return item && (item->isFood() || item->getFood() != nullptr);
}

int findFoodSlot(Player const& p) {
    int selected = p.getSelectedItemSlot();
    if (isFood(p, selected)) return selected;
    // Only the hotbar can be selected.
    for (int i = 0; i < 9; ++i) {
        if (isFood(p, i)) return i;
    }
    return -1;
}

std::string blockName(BlockSource& region, BlockPos const& pos) {
    return std::string(region.getBlock(pos).getTypeName());
}

bool isAir(BlockSource& region, BlockPos const& pos) { return region.getBlock(pos).isAir(); }

bool isSolid(BlockSource& region, BlockPos const& pos) {
    auto const& b = region.getBlock(pos);
    return !b.isAir() && b.getMaterial().mSolid;
}

bool hostileTo(Actor const& a, Player const& p) {
    if (!a.hasCategory(ActorCategory::Monster)) return false;
    auto const& type = a.getTypeName();
    if (type != "minecraft:enderman" && type != "minecraft:zombie_pigman") return true;
    return a.isAngry() || a.mTargetId == p.getOrCreateUniqueID();
}

Actor* nearestMonster(Player& p, float radius, bool creepers) {
    auto   center = p.getPosition();
    AABB   box{center - Vec3{radius, radius, radius}, center + Vec3{radius, radius, radius}};
    Actor* best   = nullptr;
    float  bestD2 = radius * radius;
    for (auto* a : p.getDimensionBlockSource().getEntities(box, 0.0f)) {
        if (!a || a == &p || !a->isAlive() || !hostileTo(*a, p)) continue;
        if (!creepers && a->getTypeName() == "minecraft:creeper") continue;
        float d2 = a->getPosition().distanceToSqr(center);
        if (d2 <= bestD2) {
            bestD2 = d2;
            best   = a;
        }
    }
    return best;
}

Actor* nearestThreat(Player& p, float melee, float ranged, int* count) {
    static constexpr char const* kRanged[] = {"skeleton", "stray", "bogged", "pillager", "witch", "blaze", "ghast", "evoker"};
    auto   center = p.getPosition();
    AABB   box{center - Vec3{ranged, ranged, ranged}, center + Vec3{ranged, ranged, ranged}};
    Actor* best   = nullptr;
    float  bestD2 = 1e30f;
    for (auto* a : p.getDimensionBlockSource().getEntities(box, 0.0f)) {
        if (!a || a == &p || !a->isAlive() || !hostileTo(*a, p)) continue;
        auto type = a->getTypeName();
        if (type == "minecraft:creeper") continue; // kept away from, never fought: see nearestCreeper
        float d2    = a->getPosition().distanceToSqr(center);
        float reach = melee;
        for (auto const* r : kRanged)
            if (type.find(r) != std::string::npos) reach = ranged;
        if (d2 > reach * reach) continue;
        if (count) ++*count;
        if (d2 < bestD2) {
            bestD2 = d2;
            best   = a;
        }
    }
    return best;
}

float monsterGap(Player& p) {
    auto  c = p.getPosition();
    AABB  box{c - Vec3{16, 8, 16}, c + Vec3{16, 8, 16}};
    float best = 1e9f;
    for (auto* a : p.getDimensionBlockSource().getEntities(box, 0.0f)) {
        if (!a || a == &p || !a->isAlive() || !hostileTo(*a, p)) continue;
        auto m = a->getPosition();
        best   = std::min(best, std::hypot(c.x - m.x, c.z - m.z));
    }
    return best;
}

Actor* nearestDeadly(Player& p, float radius) {
    auto   center = p.getPosition();
    AABB   box{center - Vec3{radius, radius, radius}, center + Vec3{radius, radius, radius}};
    Actor* best   = nullptr;
    float  bestD2 = radius * radius;
    for (auto* a : p.getDimensionBlockSource().getEntities(box, 0.0f)) {
        if (!a || !a->isAlive() || a->getTypeName() != "minecraft:enderman" || !hostileTo(*a, p)) continue;
        float d2 = a->getPosition().distanceToSqr(center);
        if (d2 <= bestD2) {
            bestD2 = d2;
            best   = a;
        }
    }
    return best;
}

Actor* nearestCreeper(Player& p, float radius) {
    auto   center = p.getFeetPos(); // a creeper's position is its feet; a player's is its eyes
    AABB   box{center - Vec3{radius, radius, radius}, center + Vec3{radius, radius, radius}};
    Actor* best   = nullptr;
    float  bestD2 = radius * radius;
    for (auto* a : p.getDimensionBlockSource().getEntities(box, 0.0f)) {
        if (!a || !a->isAlive() || a->getTypeName() != "minecraft:creeper") continue;
        // Through blocks it is no danger: none lit its fuse at a walled-in bot, and a bot sealed in a
        // pocket underground ran out to a creeper on the surface 4 blocks above and died to zombies.
        if (!a->canSee(p.getEyePos(), ShapeType::Collision)) continue;
        float d2 = a->getPosition().distanceToSqr(center);
        if (d2 <= bestD2) {
            bestD2 = d2;
            best   = a;
        }
    }
    return best;
}

bool creeperFusing(Actor const& creeper) { return creeper.getStatusFlag(ActorFlags::Ignited); }

Pocket pocketOf(Player& p) {
    auto& region = p.getDimensionBlockSource();
    auto  f      = p.getFeetPos();
    // Standing, round up from a slab or soil top; still dropping into a hole, the feet are in the
    // block they are falling through.
    float up = p.isOnGround() ? 0.5f : 0.0f;
    return findPocket({(int)std::floor(f.x), (int)std::floor(f.y + up), (int)std::floor(f.z)}, [&](path::Pos q) {
        BlockPos bp{q.x, q.y, q.z};
        if (!region.getChunkAt(bp)) return PocketCell::Leak;
        auto const& b = region.getBlock(bp);
        if (b.isAir()) return PocketCell::Open;
        auto const& mat = b.getMaterial();
        if (mat.mLiquid) return PocketCell::Leak;
        if (!mat.mBlocksMotion) return PocketCell::Open; // grass, torches: a monster walks through
        // What a wall has always been here: a block of a solid material (dirt, stone, planks). Fences,
        // doors, leaves and the like are not counted on to keep monsters and arrows out.
        return mat.mSolid ? PocketCell::Wall : PocketCell::Leak;
    });
}

bool enclosed(Player& p) {
    auto pocket = pocketOf(p);
    if (!pocket.sealed) return false;
    // Closed in with a monster is not safe: an agent's dig_in capped a pit a zombie stood in, and the
    // zombie killed the bot inside. Only a monster whose own cell is in the pocket counts: one pressed
    // against a shelter wall from outside let the flee walk the bot out into arrows (run 10).
    auto c = p.getFeetPos();
    AABB box{c - Vec3{8, 8, 8}, c + Vec3{8, 8, 8}};
    for (auto* a : p.getDimensionBlockSource().getEntities(box, 0.0f)) {
        if (!a || a == &p || !a->isAlive() || !hostileTo(*a, p)) continue;
        auto m = a->getFeetPos();
        if (pocket.holdsBody({(int)std::floor(m.x), (int)std::floor(m.y + 0.01f), (int)std::floor(m.z)})) return false;
    }
    return true;
}

bool monsterInside(Player& p, float margin) {
    auto f = p.getFeetPos();
    int  x = (int)std::floor(f.x), y = (int)std::floor(f.y), z = (int)std::floor(f.z);
    // The bot's own column (feet and head blocks, not the cap), widened by `margin`. With no margin,
    // a monster pressed against a shelter wall from outside must not count: one that did let the flee
    // walk the bot out of its shelter into arrows (run 10).
    float in = margin > 0 ? -margin : 0.05f;
    AABB  box{Vec3{x + in, (float)y, z + in}, Vec3{x + 1 - in, y + 1.9f, z + 1 - in}};
    for (auto* a : p.getDimensionBlockSource().getEntities(box, 0.0f))
        if (a && a != &p && a->isAlive() && hostileTo(*a, p)) return true;
    return false;
}

ScriptModuleMinecraft::ScriptFacing faceToward(BlockPos const& block, Vec3 const& eye) {
    using F  = ScriptModuleMinecraft::ScriptFacing;
    float dx = eye.x - (block.x + 0.5f), dy = eye.y - (block.y + 0.5f), dz = eye.z - (block.z + 0.5f);
    float ax = std::abs(dx), ay = std::abs(dy), az = std::abs(dz);
    if (ay >= ax && ay >= az) return dy > 0 ? F::Up : F::Down;
    if (ax >= az) return dx > 0 ? F::East : F::West;
    return dz > 0 ? F::South : F::North;
}

bool withinReach(Player const& p, Vec3 const& target, float reach) {
    auto eye = p.getEyePos();
    return karakuri::withinReach(eye.x, eye.y, eye.z, target.x, target.y, target.z, reach);
}

std::string inventorySummary(Player const& p) {
    std::string out;
    auto&       inv = p.getInventory();
    for (int i = 0; i < inv.getContainerSize(); ++i) {
        auto const& it = inv.getItem(i);
        if (it.isNull()) continue;
        out += fmt::format("{}:{}x{} ", i, it.getTypeName(), (int)it.mCount);
    }
    return out.empty() ? "(empty)" : out;
}

ItemCounts inventoryCounts(Player const& p) {
    ItemCounts out;
    auto&      inv = p.getInventory();
    for (int i = 0; i < inv.getContainerSize(); ++i) {
        auto const& it = inv.getItem(i);
        if (!it.isNull()) out[it.getTypeName()] += it.mCount;
    }
    return out;
}

std::string describe(SimulatedPlayer& sp) {
    auto pos = sp.getFeetPos();
    return fmt::format(
        "pos=({:.1f},{:.1f},{:.1f}) dim={} hp={} hunger={:.0f} alive={} slot={} held={}",
        pos.x,
        pos.y,
        pos.z,
        (int)sp.getDimensionId(),
        sp.getHealth(),
        hunger(sp),
        sp.isAlive(),
        sp.getSelectedItemSlot(),
        sp.getSelectedItem().isNull() ? "-" : sp.getSelectedItem().getTypeName()
    );
}

} // namespace karakuri
