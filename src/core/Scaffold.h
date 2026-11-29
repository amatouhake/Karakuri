#pragma once

// What a bot may place while walking a path (bridging a gap, pillaring up). Pure.
//
// A path places blocks from the hotbar without asking, and agents kept losing what they had put
// there for something else: planks crafted for a recipe, the dirt a dig-in needs for its cap (night
// runs 14 to 16; in the task A run a walk back to the crafting table pillared up six blocks). The
// policy is the bot's standing order about that, set once and kept across jobs:
//   - planks are crafting material and not placed unless the agent says so;
//   - `keep` blocks are held back for the agent's own use.
// A flee does not follow it: getting away comes first.

#include <algorithm>

namespace karakuri {

struct ScaffoldPolicy {
    int  keep{0};       // scaffold blocks in the hotbar that paths leave alone
    bool planks{false}; // whether planks count as scaffold
};

// How many blocks a path may place, with `plain` plain blocks (dirt, cobblestone and the like) and
// `planks` planks in the hotbar.
inline int spendable(int plain, int planks, ScaffoldPolicy const& p) {
    return std::max(0, plain + (p.planks ? planks : 0) - p.keep);
}

// How many of the hotbar's scaffold blocks the policy holds back from a path.
inline int heldBack(int plain, int planks, ScaffoldPolicy const& p) { return plain + planks - spendable(plain, planks, p); }

} // namespace karakuri
