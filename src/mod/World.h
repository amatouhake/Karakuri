#pragma once

// Game-side adapter for the pathfinder: classifies blocks into path::Cell, and picks tools and
// scaffold blocks from the hotbar. Server thread only; never keep one across ticks.

#include "core/BlockMatch.h"
#include "core/Pathfinder.h"
#include "core/Scaffold.h"

#include "mc/deps/core/math/Vec3.h"
#include "mc/world/level/BlockPos.h"

#include <functional>
#include <vector>

class Block;
class BlockSource;
class ItemStack;
class Player;

namespace karakuri {

class BlockWorld final : public path::WorldView {
public:
    BlockWorld(BlockSource& region, Player& player);
    path::Cell cell(path::Pos p) const override;

private:
    struct Cloud {
        float x, y, z, radius;
    };
    BlockSource&       mRegion;
    Player&            mPlayer;
    std::vector<Cloud> mClouds; // that hurt (the dragon's breath): their cells are never entered
    std::vector<Cloud> mCreepers; // ...and the cells round a creeper, kept out of its blast
    Vec3               mFeet;
};

// Cells by their block alone, without the entity scan BlockWorld makes (cheap enough to read each
// tick), with lava the only danger: fire (a blaze's fireballs light the floor all round a fight) and
// magma are walked through or on as what they are shaped like.
class LavaView final : public path::WorldView {
public:
    explicit LavaView(BlockSource& region) : mRegion(region) {}
    path::Cell cell(path::Pos p) const override;

private:
    BlockSource& mRegion;
};

// The cell the bot's feet are in, or the one beside it that holds it up when it stands at the edge
// of its own over a dug one (seen: x 1800.8, and nothing said of the way out).
path::Pos standingCell(Player const& p, path::WorldView const& world);

// Classification from the block alone (break time not filled in).
path::CellKind classify(Block const& b);

// The hotbar slot whose item breaks `b` fastest (the selected slot when nothing is better).
float toolSpeed(ItemStack const& it, Block const& b);
int bestToolSlot(Player const& p, Block const& b);
// The same, but a cheaper tool that is hardly slower (core/ToolChoice.h): for digging a long way.
int thriftyToolSlot(Player const& p, Block const& b);
// The item name of the best tool outside the hotbar that gets this block's drop, or empty.
std::string packedHarvestTool(Player const& p, Block const& b);
// Ticks to break `b` with the best hotbar tool; < 0 when it cannot be broken.
float breakTicks(Player& p, Block const& b);

// The hotbar slot with the highest attack damage (the selected slot when nothing beats the hand).
int bestWeaponSlot(Player const& p);
// Whether any hotbar item hits harder than the bare hand.
bool hasWeapon(Player const& p);
// The best hotbar slot that also gets the block's drops when the block needs a proper tool;
// -1 when the block needs one and no hotbar item qualifies.
int harvestSlot(Player const& p, Block const& b);

// The nearest blocks whose name matches `pattern` around the player, nearest first: `radius`
// sideways (at most 64) and at most 16 up and down. Within 16 blocks every match counts; farther out
// only blocks with a face open to the air, which the bot could see from somewhere (a tree, not an
// ore inside a hill). Stops once it has the `limit` nearest; `searched` gets how far it looked and
// `found` how many matches it saw up to there.
struct BlockHit {
    BlockPos pos;
    float    distance;
};
// `skip` leaves blocks out before they count toward `limit` (where the bot ran from a pack, say: a
// cave of them filled the nearest 96, and safe stone farther off was never found).
std::vector<BlockHit> findBlocks(
    Player& p, BlockPattern const& pattern, int radius, int limit, int* searched = nullptr, size_t* found = nullptr,
    std::function<bool(BlockPos const&)> const& skip = {}
);
// The same search around `center` instead of the player's feet (distances are from `center`).
std::vector<BlockHit> findBlocksAround(
    Player& p, BlockPos center, BlockPattern const& pattern, int radius, int limit, int* searched = nullptr, size_t* found = nullptr,
    std::function<bool(BlockPos const&)> const& skip = {}
);

// Whether the spawner at `pos` is set to a mob other than `mob` (a short name: "blaze"): a bastion's holds
// magma cubes. False when it cannot be read, so that a fortress's is not lost to that.
bool spawnsOtherThan(BlockSource& region, BlockPos const& pos, std::string_view mob);

// Whether clicking a block of this name uses it instead of placing a block against it (a player
// sneaks to place against one).
bool interactive(std::string const& name);

// Hotbar slot holding a plain building block for bridging and pillaring, or -1.
int  scaffoldSlot(Player const& p);
// Like scaffoldSlot, but the cheapest block first (dirt, then stone kinds, planks last).
int  cheapScaffoldSlot(Player const& p);
// Whether breaking `b` with the hotbar's tools drops a scaffold block (grass gives dirt, stone
// with a pickaxe gives cobblestone).
bool dropsScaffold(Player const& p, Block const& b);
int  scaffoldCount(Player const& p);

// What a path may place under the bot's policy (core/Scaffold.h): how many blocks, how many of the
// hotbar's scaffold blocks the policy holds back, and the slot to place from next (the cheapest
// kind first: dirt, then stone kinds, planks last and only when allowed; -1 when none may be placed).
struct PathScaffold {
    int count{0};
    int heldBack{0};
    int slot{-1};
};
// `reserved`: item names the bot's job keeps for itself; they are held back like the policy's.
PathScaffold pathScaffold(Player const& p, ScaffoldPolicy const& policy, std::vector<std::string> const& reserved = {});
// When the hotbar holds no plain block a path may place and the rest of the inventory does: the one
// of those there is most of, to bring up (empty when there is nothing to do).
std::string scaffoldBelowHotbar(Player const& p, std::vector<std::string> const& reserved);

} // namespace karakuri
