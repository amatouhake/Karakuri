// The way from where a portal comes out to a Nether fortress (docs/DESIGN.md 8.3, task F): through the rock at
// y 15, in a wide square spiral, until its bricks show; and on under its halls to the spawner its blazes come from.

#include "core/HuntGround.h"
#include "core/Prospect.h"
#include "core/ToolChoice.h"
#include "core/WayUp.h"
#include "mod/Game.h"
#include "mod/Jobs.h"
#include "mod/Mod.h"
#include "mod/World.h"

#include "mc/server/SimulatedPlayer.h"
#include "mc/world/actor/player/Inventory.h"
#include "mc/world/item/ItemStack.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>
#include <utility>
#include <vector>

namespace karakuri {

namespace {

// How far each bot's search got, by its name: a reflex stops one now and then, and a death sends the bot back to
// the portal. Kept until the server stops.
struct FortressSearch {
    std::optional<ColumnXZ> start;
    int                     leg{1};
    std::optional<ColumnXZ> seen;    // a brick, and then what it goes to under the fortress
    std::optional<BlockPos> spawner;
    std::vector<ColumnXZ>   looked;  // under the fortress, looking for its spawner
    std::vector<ColumnXZ>   bricks;  // all that were in sight from there, one to every 8 blocks
};
std::map<std::string, FortressSearch>& searches() {
    static std::map<std::string, FortressSearch> m;
    return m;
}

class FindFortressJob final : public Job {
public:
    std::string describe() const override { return "find a fortress"; }
    std::string doing() const override { return mDoing; }
    std::unique_ptr<Job> again() const override { return std::make_unique<FindFortressJob>(); }

    void pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mInner) mInner->pause(sp);
        if (mCraft) mCraft->pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        if (mCraft) {
            auto r = mCraft->step(sp);
            if (!r.finished()) return JobStep::running();
            mCraft.reset();
            // The table taken along again: it is wanted every few hundred blocks, and a pillar on it fails.
            BlockPos t{};
            auto     at = std::find_if(r.facts.begin(), r.facts.end(), [](auto const& f) { return f.first == "table"; });
            if (at != r.facts.end() && r.facts.end() != std::find_if(r.facts.begin(), r.facts.end(), [](auto const& f) { return f.first == "table_placed"; })
                && std::sscanf(at->second.c_str(), "%d,%d,%d", &t.x, &t.y, &t.z) == 3) {
                mCraft  = makeMine(t, true);
                mPickUp = true;
                return JobStep::running();
            }
            if (mPickUp) {
                mPickUp = false;
                mCraft  = makeCollect(4.0f, {}, {}, true);
                return JobStep::running();
            }
            if (r.state == JobState::Failed) {
                mNoCraft = true;
                logger().info("{} made no stone pickaxe: {}", sp.getRealName(), r.reason);
            }
        }
        if (mDown) return goDown(sp);
        if ((int)sp.getDimensionId() != 1) return JobStep::fail("fortresses are in the Nether: take the bot through a portal first");
        if (mInner) {
            auto r = mInner->step(sp);
            if (!r.finished()) return JobStep::running();
            mInner.reset();
            mFails = r.state == JobState::Failed ? mFails + 1 : 0;
            if (mFails) mWhy = r.reason;
        }
        auto&    s = searches()[sp.getRealName()];
        BlockPos feet{sp.getFeetPos()};
        ColumnXZ at{feet.x, feet.z};
        if (!s.start) s.start = at;

        if (!s.spawner) {
            auto& region  = sp.getDimensionBlockSource();
            auto  noBlaze = [&](BlockPos const& p) { return spawnsOtherThan(region, p, "blaze"); };
            if (auto found = sighted(sp, "mob_spawner", {0, 33, 50}, 1, noBlaze); !found.empty()) {
                s.spawner = found.front();
                s.seen    = ColumnXZ{s.spawner->x, s.spawner->z};
                logger().info("{} sees a fortress's spawner: ({},{},{}), on leg {}", sp.getRealName(), s.spawner->x, s.spawner->y, s.spawner->z, s.leg);
            }
        }
        if (s.spawner && apart(at, *s.seen) <= kNear)
            return JobStep::done(fmt::format("a fortress's spawner at ({},{},{})", s.spawner->x, s.spawner->y, s.spawner->z))
                .with("found", fmt::format("{},{},{}", s.spawner->x, s.spawner->y, s.spawner->z));
        if (!s.spawner && s.looked.empty()) {
            if (auto hits = findBlocks(sp, BlockPattern("nether_brick*"), kLook, 1); !hits.empty()) {
                auto b = hits.front().pos;
                if (!s.seen) logger().info("{} sees a fortress: ({},{},{}), on leg {}", sp.getRealName(), b.x, b.y, b.z, s.leg);
                s.seen = ColumnXZ{b.x, b.z};
            } else if (s.seen && apart(at, *s.seen) <= 8) {
                s.seen.reset(); // not there after all
            }
        }
        // At the bricks, and no spawner in sight: on under the fortress, to bricks not looked from yet. The blazes are
        // by the spawners (VALIDATION.md, "By place": five rods a death there, one in six deaths at the end a search came to).
        if (!s.spawner && s.seen && (apart(at, *s.seen) <= kNear || (!s.looked.empty() && mFails >= 3))) {
            if (mFails >= 3) s.looked.push_back(*s.seen); // no way there
            mFails = 0;
            s.looked.push_back(at);
            auto bricks = sighted(sp, "nether_brick*", {0, 33, 50}, 20000);
            for (auto const& b : bricks)
                if (std::none_of(s.bricks.begin(), s.bricks.end(), [&](ColumnXZ c) { return c.x >> 3 == b.x >> 3 && c.z >> 3 == b.z >> 3; })) s.bricks.push_back({b.x, b.z});
            // Those out of sight by now too: gone to the nearest, a side wing, it lost the halls it had seen the other way.
            std::sort(s.bricks.begin(), s.bricks.end(), [&](ColumnXZ l, ColumnXZ r) { return apart(at, l) < apart(at, r); });
            auto next = s.looked.size() < kLooks ? newGround(s.bricks, s.looked, kFollow) : std::nullopt;
            if (!next) {
                if (bricks.empty()) return JobStep::fail("the fortress's bricks are out of sight, and none of its spawners was seen");
                auto b = bricks.front();
                return JobStep::done(fmt::format("a fortress's bricks at ({},{},{}); none of its spawners in sight", b.x, b.y, b.z))
                    .with("found", fmt::format("{},{},{}", b.x, b.y, b.z));
            }
            s.seen = s.bricks[*next];
            logger().info("{} follows the fortress to ({},{}), no spawner in sight yet", sp.getRealName(), s.seen->x, s.seen->z);
        }

        if (mFails >= 3) {
            mFails = 0;
            // On to the next leg's end from here; the legs left out count only once the bot gets there.
            if (s.seen || ++mSkipped >= 3) return JobStep::fail(fmt::format("the way on failed three times running: {}", mWhy));
        }
        if (!s.seen && apart(at, spiralLeg(*s.start, s.leg + mSkipped, kLeg)) <= 8) {
            s.leg += mSkipped + 1;
            mSkipped = 0;
        }
        if (!s.seen && s.leg + mSkipped > kLegs) {
            auto from = *s.start;
            s         = {};
            return JobStep::fail(fmt::format("no fortress in sight on {} legs of {} blocks from ({},{}); asked again it looks around where the bot is", kLegs, kLeg, from.x, from.z));
        }
        if (feet.y > kOverLavaSea) {
            mDown.emplace(path::Pos{feet.x, kDepth, feet.z}, feet.y, kDownRadius);
            mDoing = "down into the rock";
            return JobStep::running();
        }
        // Room in the pack: full of rubble it had none for the table taken up again (seen: the third pickaxes' table
        // was left behind). Thrown the way it came, so that it is not walked over.
        if (packCrowded(sp) && sp.isOnGround()) {
            auto to = s.seen ? *s.seen : spiralLeg(*s.start, s.leg + mSkipped, kLeg);
            float dx = (float)(at.x - to.x), dz = (float)(at.z - to.z), d = std::max(1.0f, std::hypot(dx, dz));
            auto p = sp.getPosition();
            sp.simulateLookAt(Vec3{p.x + 4 * dx / d, p.y, p.z + 4 * dz / d}, sim::LookDuration::Instant);
            if (int n = dropRubble(sp, 4); n > 0) logger().info("{} threw {} stacks of rubble away", sp.getRealName(), n);
        }
        // A stone pickaxe goes through netherrack nearly as fast as a diamond one: made as the last wears out, from
        // what is in the pack, so that the good ones last (two blocks a step, some 15000 for all the legs).
        if (int slot = cheapPickaxe(sp); slot >= 0) {
            slotToHotbar(sp, slot);
        } else if (int n = mNoCraft ? 0 : stonePickaxes(carried(sp, "stick"), carried(sp, "cobblestone") + carried(sp, "blackstone"));
                   n > 0 && (carried(sp, "crafting_table") > 0 || !hasPickaxe(sp))) {
            logger().info("{} makes {} stone pickaxes to tunnel with", sp.getRealName(), n);
            mCraft = makeCraft("minecraft:stone_pickaxe", n);
            return JobStep::running();
        }
        if (!hasPickaxe(sp)) return JobStep::fail("no pickaxe left to tunnel with (a crafting table, sticks and cobblestone in the pack would make stone ones)");
        pickaxeAtHand(sp);
        int  leg = s.leg + mSkipped;
        auto to  = s.seen ? *s.seen : spiralLeg(*s.start, leg, kLeg);
        auto on  = std::abs(feet.y - kDepth) > 3 ? at : strideToward(at, to, kStride);
        mDoing   = s.seen ? fmt::format("to the {} at ({},{})", s.spawner ? "spawner" : "bricks", to.x, to.z) : fmt::format("leg {} of {}, to ({},{})", leg, kLegs, to.x, to.z);
        mInner   = makePathTunnel(BlockPos{on.x, kDepth, on.z}, 2.0f);
        return JobStep::running();
    }

private:
    // From over the lava sea down into the rock: a portal comes out over it as well as over land (straight
    // down from there no path was found in 20000 nodes). In a column of rock, as `come_up` goes up in one.
    JobStep goDown(SimulatedPlayer& sp) {
        BlockPos feet{sp.getFeetPos()};
        if (mInner) {
            auto r = mInner->step(sp);
            if (!r.finished()) return JobStep::running();
            mInner.reset();
            if (feet.y <= kOverLavaSea) {
                mDown.reset();
                mColumns.reset();
                return JobStep::running();
            }
            if (r.state == JobState::Failed) {
                mWhy = r.reason;
                logger().info("{} finds no way down at ({},{}): {}", sp.getRealName(), mColumns->at(mAt).x, mColumns->at(mAt).z, mWhy);
                ++mAt;
            }
        } else if (!mColumns) {
            BlockWorld w(sp.getDimensionBlockSource(), sp);
            if (!mDown->step(w, kColumnsPerTick)) return JobStep::running();
            mColumns = mDown->best(4, 6);
            mAt      = 0;
            if (mColumns->empty()) return JobStep::fail(fmt::format("no column of rock within {} blocks goes down past the lava sea", kDownRadius));
        }
        if (mAt >= mColumns->size()) return JobStep::fail(fmt::format("tried {} columns of rock down past the lava sea: {}", mColumns->size(), mWhy));
        auto const& c = mColumns->at(mAt);
        if (feet.x != c.x || feet.z != c.z) {
            mInner = makePathGoto(BlockPos{c.x, feet.y, c.z}, 0.4f);
        } else {
            logger().info("{} goes down into the rock at ({},{})", sp.getRealName(), c.x, c.z);
            pickaxeAtHand(sp);
            mInner = makePathGoto(BlockPos{c.x, kDepth, c.z}, 2.0f);
        }
        return JobStep::running();
    }

    // Blocks within 64 of the bot, nearest first: a block search sees 16 up and down, and a fortress's halls are 30
    // to 60 over the rock the bot goes through.
    static std::vector<BlockPos> sighted(SimulatedPlayer& sp, char const* pattern, std::vector<int> const& over, int limit,
                                         std::function<bool(BlockPos const&)> const& skip = {}) {
        auto                                    c = feetCell(sp);
        std::vector<std::pair<float, BlockPos>> found;
        for (int dy : over)
            for (auto const& h : findBlocksAround(sp, {c.x, c.y + dy, c.z}, BlockPattern(pattern), kLook, limit, nullptr, nullptr, skip)) {
                float dx = (float)(h.pos.x - c.x), dy2 = (float)(h.pos.y - c.y), dz = (float)(h.pos.z - c.z);
                if (float d = std::sqrt(dx * dx + dy2 * dy2 + dz * dz); d <= (float)kLook) found.emplace_back(d, h.pos);
            }
        std::sort(found.begin(), found.end(), [](auto const& l, auto const& r) { return l.first < r.first; });
        std::vector<BlockPos> out;
        for (auto const& f : found) out.push_back(f.second);
        return out;
    }

    static float apart(ColumnXZ a, ColumnXZ b) { return std::hypot((float)(a.x - b.x), (float)(a.z - b.z)); }
    static bool  hasPickaxe(SimulatedPlayer& sp) {
        for (auto const& [item, n] : carriedCounts(sp))
            if (n > 0 && item.ends_with("_pickaxe")) return true;
        return false;
    }

    static int carried(SimulatedPlayer& sp, std::string const& item) {
        int n = 0;
        for (auto const& [name, count] : carriedCounts(sp))
            if (name == "minecraft:" + item) n += count;
        return n;
    }
    // The cheapest pickaxe of at most `tiers` (wood, stone, gold, iron, diamond, netherite), by its slot.
    static int cheapPickaxe(SimulatedPlayer& sp, int tiers = 3) {
        static constexpr char const* kTiers[] = {"wooden", "stone", "golden", "iron", "diamond", "netherite"};
        auto& inv = sp.getInventory();
        for (int t = 0; t < tiers && t < 6; ++t)
            for (int i = 0; i < inv.getContainerSize(); ++i) {
                auto const& it = inv.getItem(i);
                if (!it.isNull() && it.getTypeName() == fmt::format("minecraft:{}_pickaxe", kTiers[t])) return i;
            }
        return -1;
    }
    // A path digs with what is in the hotbar: a diamond pickaxe in the pack was left there and the rock dug by hand.
    static void pickaxeAtHand(SimulatedPlayer& sp) {
        auto& inv = sp.getInventory();
        for (int i = 0; i < 9; ++i)
            if (auto const& it = inv.getItem(i); !it.isNull() && it.getTypeName().ends_with("_pickaxe")) return;
        if (int slot = cheapPickaxe(sp, 6); slot >= 0) slotToHotbar(sp, slot);
    }

    static constexpr int   kDepth = 15;  // rock with next to no air or lava in it (VALIDATION.md, "Rock by height")
    static constexpr int   kLook  = 64;
    static constexpr int   kLeg   = 256; // of the patterns scored on a map of fortresses, the one that found most
    static constexpr int   kLegs  = 10;
    static constexpr int   kStride = 48; // as far as a path is planned well
    static constexpr int   kDownRadius = 40, kColumnsPerTick = 100;
    static constexpr float kNear  = 24;  // `come_up` looks for its column within 40
    static constexpr int   kFollow = 28; // from where it looked to the next place, under a fortress
    static constexpr size_t kLooks = 16;

    int                  mFails{0}, mSkipped{0};
    std::optional<ColumnSearch>          mDown; // on the way down from over the lava sea
    std::optional<std::vector<UpColumn>> mColumns;
    size_t                               mAt{0};
    std::string          mWhy, mDoing;
    std::unique_ptr<Job> mInner;
    std::unique_ptr<Job> mCraft; // stone pickaxes
    bool                 mNoCraft{false}, mPickUp{false};
};

} // namespace

std::unique_ptr<Job> makeFindFortress() { return std::make_unique<FindFortressJob>(); }
void                 forgetFortressSearch(std::string const& bot) { searches().erase(bot); }

} // namespace karakuri
