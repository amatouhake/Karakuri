// Tests for core/Farm.h: what a cell of a field needs.

#include "core/Farm.h"

void check(bool ok, char const* what);

void farmTests() {
    using namespace karakuri;
    using G = FieldGround;
    using T = FieldTop;
    using W = FieldWork;

    check(cropOfBlock("minecraft:wheat") && cropOfBlock("minecraft:wheat")->seed == "minecraft:wheat_seeds", "farm: wheat grows from seeds");
    check(cropOfSeed("minecraft:carrot") && cropOfSeed("minecraft:carrot")->block == "minecraft:carrots", "farm: a carrot plants carrots");
    check(!cropOfBlock("minecraft:short_grass") && !cropOfSeed("minecraft:wheat"), "farm: grass is no crop, wheat no seed");

    check(fieldWork({G::Farmland, T::Crop, 7, 7}, false, false) == W::Harvest, "farm: a ripe crop is taken with empty hands");
    check(fieldWork({G::Farmland, T::Crop, 6, 7}, true, true) == W::None, "farm: a growing crop is left");
    check(fieldWork({G::Farmland, T::Empty}, false, true) == W::Plant, "farm: bare farmland gets a seed");
    check(fieldWork({G::Farmland, T::Empty}, true, false) == W::None, "farm: nothing to plant, nothing to do");
    check(fieldWork({G::Tillable, T::Empty}, true, true) == W::Till, "farm: dirt is opened for a seed");
    check(fieldWork({G::Tillable, T::Empty}, false, true) == W::None, "farm: no hoe, no new farmland");
    check(fieldWork({G::Tillable, T::Empty}, true, false) == W::None, "farm: no ground is opened without a seed to go in");
    check(fieldWork({G::Tillable, T::Weed}, true, true) == W::Weed, "farm: grass in the way comes off first");
    check(fieldWork({G::Tillable, T::Weed}, false, true) == W::None, "farm: but not where the bot could not go on");
    check(fieldWork({G::Farmland, T::Weed}, false, true) == W::Weed, "farm: a weed on farmland makes room for a seed");
    check(fieldWork({G::Tillable, T::Blocked}, true, true) == W::None, "farm: a block over the ground is left");
    check(fieldWork({G::Other, T::Empty}, true, true) == W::None, "farm: stone is no field");

    // A cell through a season: opened, planted, left to grow, taken, planted again.
    FieldCell c{G::Tillable, T::Weed};
    check(fieldWork(c, true, true) == W::Weed, "farm season: weed");
    c.top = T::Empty;
    check(fieldWork(c, true, true) == W::Till, "farm season: till");
    c.ground = G::Farmland;
    check(fieldWork(c, true, true) == W::Plant, "farm season: plant");
    c.top = T::Crop;
    check(fieldWork(c, true, true) == W::None, "farm season: wait");
    c.growth = 7;
    check(fieldWork(c, true, true) == W::Harvest, "farm season: harvest");
    c.top = T::Empty;
    check(fieldWork(c, true, true) == W::Plant, "farm season: and again");
}
