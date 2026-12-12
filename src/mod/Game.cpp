#include "mod/Game.h"

#include "core/Armor.h"
#include "core/Pack.h"

#include "core/Reflex.h"
#include "mod/World.h"

#include "mc/server/SimulatedPlayer.h"
#include "mc/world/actor/ActorCategory.h"
#include "mc/world/actor/AreaEffectCloud.h"
#include "mc/world/actor/ActorDataIDs.h"
#include "mc/world/actor/DataItem.h"
#include "mc/world/actor/SynchedActorData.h"
#include "mc/entity/components/SynchedActorDataComponent.h"
#include "mc/world/actor/ActorFlags.h"
#include "mc/world/actor/player/Inventory.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/attribute/AttributeInstance.h"
#include "mc/world/attribute/AttributeInstanceConstRef.h"
#include "mc/world/item/Item.h"
#include "mc/world/item/ItemStack.h"
#include "mc/deps/shared_types/legacy/actor/ArmorSlot.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/storage/GameRuleId.h"
#include "mc/world/level/storage/GameRules.h"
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

bool hasFood(Player const& p) {
    for (int i = 0; i < p.getInventory().getContainerSize(); ++i)
        if (isFood(p, i)) return true;
    return false;
}

int foodToHotbar(Player& p) {
    if (int s = findFoodSlot(p); s >= 0) return s;
    for (int i = 9; i < p.getInventory().getContainerSize(); ++i)
        if (isFood(p, i)) return slotToHotbar(p, i);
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

bool stopsArrow(BlockSource& region, BlockPos const& pos) {
    auto const& b = region.getBlock(pos);
    return !b.isAir() && b.getMaterial().mBlocksMotion;
}

bool hostileTo(Actor const& a, Player const& p) {
    // Not a monster by category but after the bot all the same: a hoglin (an animal to the game)
    // struck two bots dead at a fortress while the reflexes counted no threat and one sat eating.
    if (!a.hasCategory(ActorCategory::Monster)) return !a.isPlayer() && a.mTargetId == p.getOrCreateUniqueID();
    auto const& type = a.getTypeName();
    // A piglin leaves a player wearing gold alone until it or one near it is struck: counted as a
    // threat, the fight reflex struck one and the rest killed the bot (VALIDATION.md 2026-12-10).
    if (type != "minecraft:enderman" && type != "minecraft:zombie_pigman" && type != "minecraft:piglin") return true;
    // After this player, not merely angry: an angry one may be after something else, and hitting it
    // turns it on the bot.
    return a.mTargetId == p.getOrCreateUniqueID();
}

std::pair<int, int> angryEndermen(Player& p, float radius) {
    auto center = p.getPosition();
    AABB box{center - Vec3{radius, radius, radius}, center + Vec3{radius, radius, radius}};
    int  angry = 0, after = 0;
    for (auto* a : p.getDimensionBlockSource().getEntities(box, 0.0f)) {
        if (!a || !a->isAlive() || a->getTypeName() != "minecraft:enderman") continue;
        bool mine = a->mTargetId == p.getOrCreateUniqueID();
        if (a->isAngry() || mine) ++angry;
        if (mine) ++after;
    }
    return {angry, after};
}

Actor* nearestMonster(Player& p, float radius, bool creepers, std::string_view only) {
    auto   center = p.getPosition();
    AABB   box{center - Vec3{radius, radius, radius}, center + Vec3{radius, radius, radius}};
    Actor* best   = nullptr;
    float  bestD2 = radius * radius;
    for (auto* a : p.getDimensionBlockSource().getEntities(box, 0.0f)) {
        if (!a || a == &p || !a->isAlive() || !hostileTo(*a, p)) continue;
        if (!creepers && a->getTypeName() == "minecraft:creeper") continue;
        std::string_view type = a->getTypeName();
        if (!only.empty() && type != only) continue;
        if (profileOf(type.substr(type.starts_with("minecraft:") ? 10 : 0)).ownJob) continue;
        float d2 = a->getPosition().distanceToSqr(center);
        if (d2 <= bestD2) {
            bestD2 = d2;
            best   = a;
        }
    }
    return best;
}

bool eyesUnderWater(Player& p) {
    if (!p.isInWater()) return false;
    auto eye = p.getEyePos();
    return p.getDimensionBlockSource()
        .getBlock(BlockPos{(int)std::floor(eye.x), (int)std::floor(eye.y), (int)std::floor(eye.z)})
        .getMaterial()
        .mLiquid;
}

int airSupply(Player const& p) {
    // Read from the synched data items themselves: the SDK's getShort has no symbol in 26.60.
    auto const& items = *p.mEntityData->mData->mData->mItemsArray;
    auto        id    = (size_t)ActorDataIDs::AirSupply;
    if (id < items.size() && items[id] && items[id]->getId() == id)
        if (auto air = items[id]->getData<short>()) return *air;
    return 300;
}

Observation observe(SimulatedPlayer& sp, int ticksSinceHurt) {
    Observation o;
    o.health         = (float)sp.getHealth();
    o.hunger         = hunger(sp);
    {
        GameRuleId regen;
        regen.mValue = (int)GameRules::GameRulesIndex::DoNaturalRegeneration;
        o.heals      = sp.getLevel().getGameRules().getBool(regen, true);
    }
    o.hasFood        = hasFood(sp);
    o.armed          = hasWeapon(sp);
    o.armor          = sp.getArmorValue();
    o.bow            = hasItem(sp, "minecraft:bow") && hasItem(sp, "minecraft:arrow");
    o.enclosed       = sp.isAlive() && enclosed(sp);
    o.ticksSinceHurt = ticksSinceHurt;
    auto eye = sp.getPosition(); // a player's position is its eyes
    auto feet = sp.getFeetPos();
    o.eyeX = eye.x, o.eyeY = eye.y, o.eyeZ = eye.z;
    o.feetX = feet.x, o.feetY = feet.y, o.feetZ = feet.z;
    o.onFire       = sp.isOnFire();
    o.inWater      = sp.isInWater();
    o.submerged    = eyesUnderWater(sp);
    o.air          = airSupply(sp);
    o.fallDistance = sp.getFallDistance();

    Senses senses;
    AABB   box{eye - Vec3{senses.deadly, senses.deadly, senses.deadly}, eye + Vec3{senses.deadly, senses.deadly, senses.deadly}};
    for (auto* a : sp.getDimensionBlockSource().getEntities(box, 0.0f)) {
        if (!a || a == &sp) continue;
        if (a->getTypeName() == "minecraft:dragon_fireball") {
            auto p = a->getPosition();
            auto v = a->getPosDelta();
            o.fireballs.push_back({p.x, p.y, p.z, v.x, v.y, v.z});
            continue;
        }
        if (a->getTypeName() == "minecraft:small_fireball" || a->getTypeName() == "minecraft:fireball") {
            auto p = a->getPosition();
            auto v = a->getPosDelta();
            if (p.distanceTo(eye) <= 16 && a->getOwnerId() != sp.getOrCreateUniqueID()) o.shots.push_back({p.x, p.y, p.z, v.x, v.y, v.z});
            continue;
        }
        if (a->getTypeName() == "minecraft:area_effect_cloud") {
            auto p = a->getPosition();
            if (std::abs(p.x - feet.x) <= 16 && std::abs(p.y - feet.y) <= 8 && std::abs(p.z - feet.z) <= 16)
                o.clouds.push_back({p.x, p.y, p.z, static_cast<AreaEffectCloud*>(a)->getEffectiveRadius()});
            continue;
        }
        if (!a->isAlive() || !hostileTo(*a, sp)) continue;
        SeenMonster m;
        std::string const& type = a->getTypeName();
        m.type = type.starts_with("minecraft:") ? type.substr(10) : type;
        auto pos = a->getPosition(); // a monster's position is its feet
        m.x = pos.x, m.y = pos.y, m.z = pos.z;
        m.after = a->mTargetId == sp.getOrCreateUniqueID();
        bool creeper = profileOf(m.type).explodes;
        if (creeper) m.fusing = a->getStatusFlag(ActorFlags::Ignited);
        // A blaze shows it is about to shoot (seen: the flag on about 4 s before a volley, off at its first fireball).
        if (profileOf(m.type).shootsFire) m.charging = a->getStatusFlag(ActorFlags::Charged);
        // The ray is only worth casting where something reads it: within the flee's 16 blocks, and for
        // a creeper where the creeper reflex looks. Through blocks a creeper is no danger: none lit
        // its fuse at a walled-in bot, and a bot sealed in a pocket underground ran out to a creeper
        // on the surface 4 blocks above and died to zombies.
        bool near = std::abs(pos.x - eye.x) <= 16 && std::abs(pos.y - eye.y) <= 8 && std::abs(pos.z - eye.z) <= 16;
        if (near || (creeper && pos.distanceTo(feet) <= senses.creeper)) m.sees = a->canSee(sp.getEyePos(), ShapeType::Collision);
        o.monsters.push_back(std::move(m));
    }
    return o;
}

Pocket pocketOf(Player& p, std::vector<path::Pos> const& taken) {
    auto& region = p.getDimensionBlockSource();
    auto  f      = p.getFeetPos();
    // Standing, round up from a slab or soil top; still dropping into a hole, the feet are in the
    // block they are falling through.
    float up = p.isOnGround() ? 0.5f : 0.0f;
    return findPocket({(int)std::floor(f.x), (int)std::floor(f.y + up), (int)std::floor(f.z)}, [&](path::Pos q) {
        if (std::find(taken.begin(), taken.end(), q) != taken.end()) return PocketCell::Open;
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

void holdJumpInLiquid(SimulatedPlayer& sp) { sp.mBuiltInComponents->mStateVectorComponent->mPosDelta->y += 0.04f; }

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

int takeOffWorn(Player& p, std::string const& name, int count) {
    auto& inv = p.getInventory();
    int   off = 0;
    for (int slot = 0; slot < 4 && off < count; ++slot) {
        auto      s  = (SharedTypes::Legacy::ArmorSlot)slot;
        ItemStack it = p.getArmor(s);
        if (it.isNull() || it.getTypeName() != name) continue;
        int to = -1;
        for (int i = 0; i < inv.getContainerSize() && to < 0; ++i)
            if (inv.getItem(i).isNull()) to = i;
        if (to < 0) break;
        inv.setItem(to, it);
        p.setArmor(s, ItemStack::EMPTY_ITEM());
        off += it.mCount;
    }
    if (off > 0) p.sendInventory(false);
    return off;
}

ItemCounts carriedCounts(Player const& p) {
    auto out = inventoryCounts(p);
    for (int slot = 0; slot < 4; ++slot) {
        auto const& it = p.getArmor((SharedTypes::Legacy::ArmorSlot)slot);
        if (!it.isNull()) out[it.getTypeName()] += it.mCount;
    }
    if (auto const& off = p.getOffhandSlot(); !off.isNull()) out[off.getTypeName()] += off.mCount;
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

int hotbarSlotOf(Player const& p, std::string const& name) {
    auto& inv = p.getInventory();
    for (int i = 0; i < 9; ++i)
        if (!inv.getItem(i).isNull() && inv.getItem(i).getTypeName() == name) return i;
    return -1;
}

namespace {
std::vector<PackSlot> packOf(Player const& p) {
    std::vector<PackSlot> held;
    auto&                 inv = p.getInventory();
    for (int i = 0; i < inv.getContainerSize(); ++i)
        if (auto const& it = inv.getItem(i); !it.isNull()) held.push_back({i, it.getTypeName(), it.mCount});
    return held;
}
} // namespace

bool packCrowded(Player const& p) { return packCrowded(packOf(p).size()); }

int dropRubble(SimulatedPlayer& sp, int stone) {
    int   dropped = 0;
    auto& inv     = sp.getInventory();
    for (int slot : rubbleToDrop(packOf(sp), stone)) {
        ItemStack out = inv.getItem(slot);
        if (!sp.drop(out, false)) continue;
        inv.removeItem(slot, out.mCount);
        ++dropped;
    }
    if (dropped > 0) sp.sendInventory(false);
    return dropped;
}

bool hasItem(Player const& p, std::string const& name) {
    auto& inv = p.getInventory();
    for (int i = 0; i < inv.getContainerSize(); ++i)
        if (!inv.getItem(i).isNull() && inv.getItem(i).getTypeName() == name) return true;
    return false;
}

// Like hotbarSlotOf, but first swaps the item into the hotbar when it sits in the main inventory
// (a crafted furnace often lands there when the hotbar is full).
int bringToHotbar(Player& p, std::string const& name) {
    if (int s = hotbarSlotOf(p, name); s >= 0) return s;
    auto& inv  = p.getInventory();
    int   from = -1;
    for (int i = 9; i < inv.getContainerSize(); ++i)
        if (!inv.getItem(i).isNull() && inv.getItem(i).getTypeName() == name) from = i;
    return slotToHotbar(p, from);
}

int slotToHotbar(Player& p, int from) {
    if (from < 9) return from;
    auto& inv = p.getInventory();
    // An empty hotbar slot, else the selected one, else any other, but never a tool, a weapon, the
    // bow or food: eyes of ender brought up in the sword's place left a bot in a stronghold's halls
    // without a sword in the hotbar, where the fight reflex and `armed` look for one, and a potion
    // brought up in the food's place left a bot in a hole at 7 health with hunger 17 for 9 minutes
    // (eating looks in the hotbar only).
    auto kept = [&](int i) {
        auto const& it = inv.getItem(i);
        return !it.isNull() && ((it.mItem.get() && it.mItem.get()->getAttackDamage() > 1) || it.getTypeName() == "minecraft:bow" || isFood(p, i));
    };
    int to = -1;
    for (int i = 0; i < 9 && to < 0; ++i)
        if (inv.getItem(i).isNull()) to = i;
    if (to < 0 && !kept(p.getSelectedItemSlot())) to = p.getSelectedItemSlot();
    for (int i = 0; i < 9 && to < 0; ++i)
        if (!kept(i)) to = i;
    if (to < 0) to = p.getSelectedItemSlot();
    ItemStack a = inv.getItem(from), b = inv.getItem(to);
    inv.setItem(to, a);
    inv.setItem(from, b);
    p.sendInventory(false);
    return to;
}

// MobEffectIds: 12 is fire resistance. Potions carry it as their aux value, 12 (3 minutes, what a
// piglin barters) or 13 (8 minutes).
bool fireResistant(Actor const& a) { return a.getEffect(12u) != nullptr; }

int fireResistanceSlot(Player const& p, bool* splash) {
    auto& inv  = p.getInventory();
    int   best = -1;
    for (int i = 0; i < inv.getContainerSize(); ++i) {
        auto const& it = inv.getItem(i);
        if (it.isNull()) continue;
        auto n = it.getTypeName();
        if (n != "minecraft:potion" && n != "minecraft:splash_potion") continue;
        if (it.getAuxValue() != 12 && it.getAuxValue() != 13) continue;
        // A splash potion first: thrown at the feet it works at once, where a drink takes 32 ticks.
        bool s = n == "minecraft:splash_potion";
        if (best < 0 || (s && !*splash) || (s == *splash && i < 9 && best >= 9)) {
            best    = i;
            *splash = s;
        }
    }
    return best;
}

bool wearsPumpkin(Actor const& a) {
    auto const& head = a.getArmor(SharedTypes::Legacy::ArmorSlot::Head);
    return !head.isNull() && head.getTypeName() == "minecraft:carved_pumpkin";
}

std::optional<std::string> putOnPumpkin(Player& p) {
    if (wearsPumpkin(p)) return std::nullopt;
    auto& inv = p.getInventory();
    int   from = -1, empty = -1;
    for (int i = 0; i < inv.getContainerSize(); ++i) {
        auto const& it = inv.getItem(i);
        if (it.isNull()) empty = empty < 0 ? i : empty;
        else if (it.getTypeName() == "minecraft:carved_pumpkin") from = i;
    }
    if (from < 0) return std::nullopt;
    ItemStack helmet = p.getArmor(SharedTypes::Legacy::ArmorSlot::Head);
    ItemStack stack  = inv.getItem(from), one = stack;
    int       left   = stack.mCount - 1;
    int       put    = left == 0 ? from : empty;
    if (!helmet.isNull() && put < 0) return std::nullopt;
    one.set(1);
    if (left > 0) stack.set(left);
    std::string name = helmet.isNull() ? "" : std::string(helmet.getTypeName());
    if (left == 0) inv.setItem(from, helmet.isNull() ? ItemStack::EMPTY_ITEM() : helmet);
    else {
        inv.setItem(from, stack);
        if (!helmet.isNull()) inv.setItem(put, helmet);
    }
    p.setArmor(SharedTypes::Legacy::ArmorSlot::Head, one);
    p.sendInventory(false);
    return name;
}

void takeOffPumpkin(Player& p, std::string const& helmet) {
    if (!wearsPumpkin(p)) return;
    auto& inv = p.getInventory();
    for (int i = 0; i < inv.getContainerSize(); ++i) {
        if (inv.getItem(i).isNull()) continue;
        auto name = std::string(inv.getItem(i).getTypeName());
        if (helmet.empty() ? !name.ends_with("_helmet") : name != helmet) continue;
        ItemStack h = inv.getItem(i), pk = p.getArmor(SharedTypes::Legacy::ArmorSlot::Head);
        inv.setItem(i, pk);
        p.setArmor(SharedTypes::Legacy::ArmorSlot::Head, h);
        p.sendInventory(false);
        return;
    }
}

BlockPos feetCell(Player const& p) {
    auto f = p.getFeetPos();
    return {(int)std::floor(f.x), (int)std::floor(f.y + 0.1f), (int)std::floor(f.z)};
}

bool touchesFire(Player& p) {
    auto  f      = p.getFeetPos();
    auto& region = p.getDimensionBlockSource();
    for (float dx : {-0.3f, 0.3f})
        for (float dz : {-0.3f, 0.3f})
            for (float dy : {0.1f, 1.0f}) {
                auto n = blockName(region, BlockPos{(int)std::floor(f.x + dx), (int)std::floor(f.y + dy), (int)std::floor(f.z + dz)});
                if (n.find("fire") != std::string::npos || n.find("lava") != std::string::npos) return true;
            }
    return false;
}

bool holdShield(Player& p) {
    if (!p.getOffhandSlot().isNull()) return false;
    auto& inv = p.getInventory();
    for (int i = 0; i < inv.getContainerSize(); ++i) {
        auto const& it = inv.getItem(i);
        if (it.isNull() || it.getTypeName() != "minecraft:shield") continue;
        ItemStack shield = it;
        inv.setItem(i, ItemStack::EMPTY_ITEM());
        p.setOffhandSlot(shield);
        p.sendInventory(false);
        return true;
    }
    return false;
}

std::vector<std::string> wearBetterArmor(Player& p) {
    std::vector<std::string> put;
    auto&                    inv    = p.getInventory();
    bool                     nether = (int)p.getDimensionId() == 1;
    for (int part = 0; part < 4; ++part) {
        auto slot = (SharedTypes::Legacy::ArmorSlot)part;
        if (slot == SharedTypes::Legacy::ArmorSlot::Head && wearsPumpkin(p)) continue; // the dragon fight's
        ItemStack worn = p.getArmor(slot);
        int       have = -1;
        if (!worn.isNull()) {
            have = armorWorth(worn.getTypeName(), nether);
            if (have < 0) continue; // something else is worn there
        }
        int best = -1, bestPoints = have;
        for (int i = 0; i < inv.getContainerSize(); ++i) {
            auto const& it = inv.getItem(i);
            if (it.isNull()) continue;
            if (auto a = armorPiece(it.getTypeName()); a && (int)a->part == part && armorWorth(it.getTypeName(), nether) > bestPoints) {
                best       = i;
                bestPoints = armorWorth(it.getTypeName(), nether);
            }
        }
        if (best < 0) continue;
        ItemStack piece = inv.getItem(best);
        inv.setItem(best, worn.isNull() ? ItemStack::EMPTY_ITEM() : worn);
        p.setArmor(slot, piece);
        put.emplace_back(piece.getTypeName());
    }
    if (!put.empty()) p.sendInventory(false);
    return put;
}

} // namespace karakuri
