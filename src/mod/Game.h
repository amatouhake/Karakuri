#pragma once

// Thin helpers over game types. Everything here runs on the server thread.

#include "mc/deps/core/math/Vec3.h"
#include "mc/legacy/ActorUniqueID.h"
#include "mc/scripting/modules/minecraft/ScriptFacing.h"
#include "mc/world/level/BlockPos.h"

#include "core/Inventory.h"
#include "core/Pocket.h"

#include <string>

class Actor;
class BlockSource;
class Player;
class SimulatedPlayer;

namespace karakuri {

// Survival reach used by skills. Bedrock's own default for simulated block breaking is 5.5.
inline constexpr float kReach = 5.5f;

float hunger(Player const& p);
int   findFoodSlot(Player const& p); // -1 when there is none; prefers the selected slot
bool  isFood(Player const& p, int slot);

std::string blockName(BlockSource& region, BlockPos const& pos);
bool        isAir(BlockSource& region, BlockPos const& pos);
bool        isSolid(BlockSource& region, BlockPos const& pos);

// A monster that will attack the player: hostile ones always, neutral ones (endermen, zombie
// pigmen) only once angry or after that player. A calm enderman is no threat and must not be hit.
bool hostileTo(Actor const& monster, Player const& p);

// Nearest living monster hostile to the player within `radius`, or nullptr.
Actor* nearestMonster(Player& p, float radius, bool creepers = true);
// The nearest monster that can hurt the bot from where it is: within `melee` blocks, or within
// `ranged` blocks for monsters that shoot (skeletons, strays, pillagers, witches, blazes...).
Actor* nearestThreat(Player& p, float melee, float ranged, int* count = nullptr); // count: how many are in range

// The nearest monster after the bot that kills it from full health in three hits (an angry
// enderman: 7 a hit, one a second), within `radius`, or null.
Actor* nearestDeadly(Player& p, float radius);

// Horizontal distance to the nearest monster hostile to the bot within 16 blocks (8 up and down),
// creepers included: the room the flee reflex wants before it digs in. 1e9 when there is none.
float monsterGap(Player& p);

// The nearest live creeper within `radius` blocks that can see the bot, or null.
Actor* nearestCreeper(Player& p, float radius);
bool   creeperFusing(Actor const& creeper); // swelling up to explode
// The open space the bot stands in, when walls close it on every side (core/Pocket.h).
Pocket pocketOf(Player& p);
// Whether the bot is closed in with no monster in there with it (a finished shelter, a dug-in
// hole, also one widened from inside): monsters outside cannot reach it.
bool enclosed(Player& p);
// A hostile monster in the bot's own column (a hole it shares with the bot), or within `margin`
// blocks of it.
bool monsterInside(Player& p, float margin = 0.0f);

// The face of `block` that points toward `eye`.
ScriptModuleMinecraft::ScriptFacing faceToward(BlockPos const& block, Vec3 const& eye);

bool withinReach(Player const& p, Vec3 const& target, float reach = kReach);

std::string describe(SimulatedPlayer& sp);
std::string inventorySummary(Player const& p);
ItemCounts  inventoryCounts(Player const& p);

} // namespace karakuri
