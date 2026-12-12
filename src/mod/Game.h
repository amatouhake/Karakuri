#pragma once

// Thin helpers over game types. Everything here runs on the server thread.

#include "mc/deps/core/math/Vec3.h"
#include "mc/legacy/ActorUniqueID.h"
#include "mc/scripting/modules/minecraft/ScriptFacing.h"
#include "mc/world/level/BlockPos.h"

#include "core/Inventory.h"
#include "core/Observation.h"
#include "core/Pocket.h"

#include <string>
#include <optional>
#include <utility>

class Actor;
class BlockSource;
class Player;
class SimulatedPlayer;

namespace karakuri {

// Survival reach used by skills. Bedrock's own default for simulated block breaking is 5.5.
inline constexpr float kReach = 5.5f;

float hunger(Player const& p);
int   findFoodSlot(Player const& p); // -1 when there is none; prefers the selected slot
bool  hasFood(Player const& p);      // anywhere in the inventory
int   foodToHotbar(Player& p);       // findFoodSlot, after bringing food up from the inventory when the hotbar has none
bool  isFood(Player const& p, int slot);

std::string blockName(BlockSource& region, BlockPos const& pos);
bool        isAir(BlockSource& region, BlockPos const& pos);
bool        isSolid(BlockSource& region, BlockPos const& pos);
// Whether an arrow stops in this block: anything that collides, iron bars and panes included (the
// cages round two of the End's crystals).
bool        stopsArrow(BlockSource& region, BlockPos const& pos);

// A monster that will attack the player: hostile ones always, neutral ones (endermen, zombie
// pigmen) only once after that player. A calm enderman is no threat and must not be hit.
bool hostileTo(Actor const& monster, Player const& p);
// Endermen within `radius` that are angry (or after the player), and how many of them are after it.
std::pair<int, int> angryEndermen(Player& p, float radius);

// Nearest living monster hostile to the player within `radius`, or nullptr.
Actor* nearestMonster(Player& p, float radius, bool creepers = true, std::string_view only = {}); // of one type, if given
// The eyes are in water: the air supply runs down. One test for the observation, the surface
// reflex and the idle bot's swimming up.
bool eyesUnderWater(Player& p);
// Ticks of air left, as the game counts them (300 full; drowning damage at 0).
int airSupply(Player const& p);
// What the bot perceives this tick (core/Observation.h): its own state and every monster hostile
// to it within 64 blocks. `ticksSinceHurt` comes from the bot's bookkeeping.
Observation observe(SimulatedPlayer& sp, int ticksSinceHurt);

// The open space the bot stands in, when walls close it on every side (core/Pocket.h).
Pocket pocketOf(Player& p, std::vector<path::Pos> const& taken = {}); // ...with the blocks at `taken` out
// Whether the bot is closed in with no monster in there with it (a finished shelter, a dug-in
// hole, also one widened from inside): monsters outside cannot reach it.
bool enclosed(Player& p);

// What a player's held jump key does in a liquid: up by 0.04 blocks a tick each tick. A simulated
// player's jump only leaves the ground, and in lava deeper than it stands it sank, whatever it did
// (docs/VALIDATION.md, /kr debug rise*). One call a tick, in a liquid only.
void holdJumpInLiquid(SimulatedPlayer& sp);
// A hostile monster in the bot's own column (a hole it shares with the bot), or within `margin`
// blocks of it.
bool monsterInside(Player& p, float margin = 0.0f);

// The face of `block` that points toward `eye`.
ScriptModuleMinecraft::ScriptFacing faceToward(BlockPos const& block, Vec3 const& eye);

bool withinReach(Player const& p, Vec3 const& target, float reach = kReach);

std::string describe(SimulatedPlayer& sp);
std::string inventorySummary(Player const& p);
ItemCounts  inventoryCounts(Player const& p);
// Few slots free (core/Pack.h), and the stacks of rubble thrown away for it: how many.
bool packCrowded(Player const& p);
int  dropRubble(SimulatedPlayer& sp, int stone = 0);
// The inventory, the armor worn and the off hand: what obtain plans from (worn armor and a held
// shield are had).
ItemCounts  carriedCounts(Player const& p);
// Takes up to `count` worn pieces named `name` off into free inventory slots, for a give or a chest
// that names them (obtain puts armor on as it is made). Returns how many came off.
int takeOffWorn(Player& p, std::string const& name, int count);

// The hotbar slot holding the item `name` (minecraft:dirt), or -1.
int hotbarSlotOf(Player const& p, std::string const& name);
// Whether the inventory (hotbar or not) holds the item.
bool hasItem(Player const& p, std::string const& name);
// The cell the feet are in (a bot standing on a block has its feet a hair under the next whole number).
BlockPos feetCell(Player const& p);
// Whether a cell the body stands in, by its corners, holds fire or lava (the body is 0.6 wide).
bool touchesFire(Player& p);
// Like hotbarSlotOf, but first swaps the item into the hotbar when it sits in the main inventory.
int bringToHotbar(Player& p, std::string const& name);
// The same for one inventory slot (items of one name that differ, such as potions); -1 stays -1.
int slotToHotbar(Player& p, int from);
// Under a fire resistance effect: fire and lava do it no harm.
bool fireResistant(Actor const& a);
// The slot of a potion of fire resistance, a splash one first (sets `splash`); -1 when none.
int fireResistanceSlot(Player const& p, bool* splash);

// A carved pumpkin on the head: endermen do not turn on a player who looks at them wearing one.
bool wearsPumpkin(Actor const& a);
// Puts one from the inventory on, the helmet into its slot; returns the helmet's name ("" for none)
// or nullopt when there is no pumpkin to put on, one is on already, or no slot for the helmet.
std::optional<std::string> putOnPumpkin(Player& p);
// Back to the helmet `helmet` names if it is in the inventory, the pumpkin into its slot; with ""
// any helmet there (a fight started again under the pumpkin does not know which one it was).
void takeOffPumpkin(Player& p, std::string const& helmet);
// Puts on, for each slot, the best armor in the inventory that beats what is worn there (never over
// a carved pumpkin). Returns the names put on.
std::vector<std::string> wearBetterArmor(Player& p);
// A shield from the inventory into an empty off hand, as a player keeps one there. True if moved.
bool holdShield(Player& p);

} // namespace karakuri
