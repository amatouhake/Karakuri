// Nether portals (docs/DESIGN.md 8.3, task E): building and lighting a frame, and going through one.

#include "mod/Jobs.h"

#include "core/Portal.h"
#include "mod/BotManager.h"
#include "mod/Game.h"
#include "mod/Mod.h"
#include "mod/World.h"

#include "mc/server/SimulatedPlayer.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/block/Block.h"

#include <cmath>

namespace karakuri {

namespace {

constexpr char const* kCornerBlocks[] = {
    "minecraft:cobblestone", "minecraft:cobbled_deepslate", "minecraft:dirt", "minecraft:netherrack", "minecraft:stone", "minecraft:deepslate",
};

std::string cornerItem(Player const& p) {
    for (auto const* c : kCornerBlocks)
        if (hasItem(p, c)) return c;
    return {};
}

bool liquid(BlockSource& region, BlockPos const& p) {
    auto n = blockName(region, p);
    return n.find("water") != std::string::npos || n.find("lava") != std::string::npos;
}

// Builds a frame at the nearest dry place (core/Portal.h, portalSite; its plane across the x axis),
// clears what stands in it, puts ground under its bottom row where there is none, and lights it with flint and steel.
class BuildPortalJob final : public Job {
public:
    std::string describe() const override { return "build a portal"; }
    std::string doing() const override { return mStage; }
    void        pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mInner) mInner->pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        if (++mTicks > 20 * 600) return JobStep::fail("timed out at " + mStage);
        auto& region = sp.getDimensionBlockSource();
        if (!mOrigin) {
            BlockPos f{sp.getFeetPos()};
            auto site = portalSite(
                f.x, f.y, f.z, [&](int x, int y, int z) { return liquid(region, BlockPos{x, y, z}); },
                [&](int x, int y, int z) { return isSolid(region, BlockPos{x, y, z}); }
            );
            if (!site) return JobStep::fail("no place near the bot without water or lava for the portal (move the bot and call it again)");
            mOrigin = BlockPos{site->x, site->y, site->z};
            mFront  = site->front;
            logger().info("{} portal: frame from ({},{},{}), the bot at ({},{},{})", sp.getRealName(), site->x, site->y, site->z, f.x, f.y, f.z);
            int need = 0;
            for (auto const& c : portalFrame())
                if (c.obsidian && blockName(region, at(c.dx, c.dy)) != "minecraft:obsidian") ++need;
            if (inventoryCounts(sp)["minecraft:obsidian"] < need)
                return JobStep::fail(fmt::format("{} obsidian needed, {} in the inventory", need, inventoryCounts(sp)["minecraft:obsidian"]));
            if (!hasItem(sp, "minecraft:flint_and_steel")) return JobStep::fail("no flint and steel");
            if (cornerItem(sp).empty()) return JobStep::fail("no block for the corners (cobblestone, dirt, ...)");
        }
        if (mInner) {
            auto r = mInner->step(sp);
            if (!r.finished()) return JobStep::running();
            mInner.reset();
            // What the box clear left is broken cell by cell below.
            if (r.state == JobState::Failed && mStage != "clearing the frame's place") return JobStep::fail(fmt::format("{}: {}", mStage, r.reason));
        }
        // Clear the frame's cells and the inside: first as a box, top down, the way a hill is cleared
        // (cell by cell from the bottom, the walk up to the top cells put a pillar block in the
        // bottom one each time, 28 times over in a hillside); a frame begun before is left standing.
        if (!mBoxCleared) {
            mBoxCleared = true;
            bool begun = false, any = false;
            for (int dy = 0; dy <= 4; ++dy)
                for (int dx = 0; dx <= 3; ++dx) {
                    auto n = blockName(region, at(dx, dy));
                    begun  = begun || n == "minecraft:obsidian";
                    any    = any || !isAir(region, at(dx, dy));
                }
            if (any && !begun) {
                mStage = "clearing the frame's place";
                mInner = makeClearArea(at(0, 0), at(3, 4));
                return JobStep::running();
            }
        }
        // The cells in front of the inside, where the bot will stand to step in, and ground under
        // them (a frame dug into a hill had nowhere to go in from).
        for (int dy = 0; dy <= 2; ++dy)
            for (int dx = 1; dx <= 2; ++dx) {
                auto p = front(dx, dy);
                if (isAir(region, p) || liquid(region, p)) continue;
                mStage = fmt::format("clearing ({},{},{}) in front", p.x, p.y, p.z);
                if (++mBreaks > 40) return JobStep::fail("could not clear the portal's place (last " + mStage + ")");
                mInner = makeMine(p, false);
                return JobStep::running();
            }
        for (int dx = 1; dx <= 2; ++dx) {
            auto p = front(dx, -1);
            if (isSolid(region, p) || liquid(region, p) || mFrontGround > 4) continue;
            auto item = cornerItem(sp);
            if (item.empty()) break;
            ++mFrontGround;
            mStage = fmt::format("ground at ({},{},{}) in front", p.x, p.y, p.z);
            mInner = makePlace(p, item);
            return JobStep::running();
        }
        for (int dy = 0; dy <= 4; ++dy)
            for (int dx = 0; dx <= 3; ++dx) {
                auto p = at(dx, dy);
                if (isAir(region, p) || blockName(region, p) == "minecraft:obsidian" || blockName(region, p) == "minecraft:portal") continue;
                // A corner takes any block: the one put there is not cleared again (it was, 39 times
                // over, the corner put back after each).
                if ((dx == 0 || dx == 3) && (dy == 0 || dy == 4) && isSolid(region, p)) continue;
                if (liquid(region, p)) return JobStep::fail(fmt::format("liquid where the portal goes, at ({},{},{})", p.x, p.y, p.z));
                mStage = fmt::format("clearing ({},{},{}) of {}", p.x, p.y, p.z, blockName(region, p));
                logger().info("{} portal: {}", sp.getRealName(), mStage);
                if (++mBreaks > 40) return JobStep::fail("could not clear the portal's place (last " + mStage + ")");
                mInner = makeMine(p, false);
                return JobStep::running();
            }
        // Out of the frame's plane before its blocks go in: clearing it walked a bot into it, and
        // a block is not placed where the bot stands. The cells in front are cleared for it.
        if (inPlane(sp)) {
            // A path ends with the bot in the cell, not in its middle: its body still reached into
            // the frame's plane from the cell in front, three times over in a tunnel. Walked to the
            // middle the rest of the way.
            auto f = sp.getFeetPos();
            auto c = front(1, 0);
            if (BlockPos{(int)std::floor(f.x), (int)std::floor(f.y + 0.1f), (int)std::floor(f.z)} == c && mCentering < 40) {
                ++mCentering;
                sp.simulateMoveToLocation(Vec3{c.x + 0.5f, (float)c.y, c.z + 0.5f}, 0.5f, true);
                return JobStep::running();
            }
            if (++mStepOuts > 3) return JobStep::fail("could not step out of the portal's place");
            mStage     = "stepping out of the frame's place";
            mCentering = 0;
            mInner     = makePathGoto(c, 0);
            return JobStep::running();
        }
        if (mCentering > 0) {
            sp.simulateStopMoving();
            mCentering = 0;
        }
        // Ground under the bottom row.
        for (int dx = 0; dx <= 3; ++dx) {
            auto p = at(dx, -1);
            if (isSolid(region, p)) continue;
            if (liquid(region, p)) return JobStep::fail("liquid under the portal's place");
            auto item = cornerItem(sp);
            if (item.empty()) return JobStep::fail("out of blocks for the ground");
            mStage = fmt::format("ground at ({},{},{})", p.x, p.y, p.z);
            mInner = makePlace(p, item);
            return JobStep::running();
        }
        for (auto const& c : portalFrame()) {
            auto p = at(c.dx, c.dy);
            if (c.obsidian ? blockName(region, p) == "minecraft:obsidian" : isSolid(region, p)) continue;
            auto item = c.obsidian ? std::string("minecraft:obsidian") : cornerItem(sp);
            if (item.empty()) return JobStep::fail("out of blocks for the corners");
            mStage = fmt::format("frame at ({},{},{})", p.x, p.y, p.z);
            mInner = makePlace(p, item);
            return JobStep::running();
        }
        auto inside = at(1, 1);
        if (blockName(region, inside) == "minecraft:portal") {
            auto r = JobStep::done(fmt::format("portal lit at ({},{},{})", inside.x, inside.y, inside.z));
            r.facts.emplace_back("portal", fmt::format("{},{},{}", inside.x, inside.y, inside.z));
            return r;
        }
        if (mLit > 0 && ++mWait < 20) return JobStep::running();
        if (mLit++ >= 3) return JobStep::fail("the frame did not light");
        mStage   = "lighting";
        mWait    = 0;
        int slot = bringToHotbar(sp, "minecraft:flint_and_steel");
        if (slot < 0) return JobStep::fail("no flint and steel");
        auto base = at(1, 0);
        if (!withinReach(sp, Vec3{base.x + 0.5f, base.y + 1.0f, base.z + 0.5f})) {
            mInner = makeApproach(base, kReach - 1.0f);
            return JobStep::running();
        }
        sp.setSelectedSlot(slot);
        sp.simulateLookAt(Vec3{base.x + 0.5f, base.y + 1.0f, base.z + 0.5f}, sim::LookDuration::Instant);
        sp.simulateUseItemInSlotOnBlock(slot, base, ScriptModuleMinecraft::ScriptFacing::Up, {0.5f, 1.0f, 0.5f});
        return JobStep::running();
    }

private:
    BlockPos at(int dx, int dy) const { return {mOrigin->x + dx, mOrigin->y + dy, mOrigin->z}; }
    BlockPos front(int dx, int dy) const { return {mOrigin->x + dx, mOrigin->y + dy, mOrigin->z + mFront}; }
    // The bot's body in a cell of the frame's plane (it reaches 0.3 past its middle).
    bool inPlane(SimulatedPlayer& sp) const {
        auto f = sp.getFeetPos();
        if (f.y < mOrigin->y - 1 || f.y > mOrigin->y + 5) return false;
        for (float ox : {-0.3f, 0.3f})
            for (float oz : {-0.3f, 0.3f}) {
                int x = (int)std::floor(f.x + ox), z = (int)std::floor(f.z + oz);
                if (z == mOrigin->z && x >= mOrigin->x && x <= mOrigin->x + 3) return true;
            }
        return false;
    }

    std::optional<BlockPos> mOrigin;
    std::unique_ptr<Job>    mInner;
    std::string             mStage{"starting"};
    int                     mTicks{0}, mBreaks{0}, mLit{0}, mWait{0};
    bool                    mBoxCleared{false};
    int                     mFront{1}, mFrontGround{0}, mStepOuts{0}, mCentering{0};
};

// Walks to a cell beside the nearest portal block, steps in and stays until the bot is in the other
// dimension. A bot that has just come through stands in a portal that does not send it back: it
// steps out first. Paths never enter a portal (mod/World.cpp), so this is the only way in.
class EnterPortalJob final : public Job {
public:
    std::string describe() const override { return "enter a portal"; }
    void        pause(SimulatedPlayer& sp) override {
        Job::pause(sp);
        if (mWalk) mWalk->pause(sp);
    }

    JobStep step(SimulatedPlayer& sp) override {
        auto& region = sp.getDimensionBlockSource();
        int   dim    = (int)sp.getDimensionId();
        if (!mFrom) mFrom = dim;
        if (dim != *mFrom) {
            sp.simulateStopMoving();
            auto f = sp.getFeetPos();
            // All six agents' bots came out of the End at night with nothing said about it.
            bool night = dim == 0 && BotManager::instance().isNight();
            auto r     = JobStep::done(fmt::format(
                "through to the {} at ({:.0f},{:.0f},{:.0f}){}",
                dimName(dim),
                f.x,
                std::floor(f.y),
                f.z,
                night ? "; it is night here, monsters are out" : ""
            ));
            r.facts.emplace_back("dimension", dimName(dim));
            if (night) r.facts.emplace_back("night", "true");
            return r;
        }
        if (++mTicks > 20 * 90 + mCloudWait) return JobStep::fail("timed out");
        if (mWalk) {
            auto r = mWalk->step(sp);
            if (!r.finished()) return JobStep::running();
            mWalk.reset();
            if (r.state == JobState::Failed) return JobStep::fail("could not get beside the portal: " + r.reason);
            mBeside = true;
        }
        if (!mPortal) {
            // A Nether portal, or the End's exit portal (a floor of end_portal in a bedrock rim).
            if (mWaited % 20 != 0) { // looked for once a second while it forms
                ++mWaited;
                return JobStep::running();
            }
            auto hits = findBlocks(sp, BlockPattern("portal,end_portal"), 16, 32);
            // In the End the exit portal is in the middle of the island: walked to first from
            // wherever the dragon fight ended (seen: 20 blocks off, "no portal within 16"), and it
            // only forms after the dragon's death throes, about 10 s.
            if (hits.empty() && dim == 2) {
                auto f = sp.getFeetPos();
                if (!mToMiddle && std::hypot(f.x, f.z) > 8) {
                    mToMiddle = true;
                    float k   = 6 / std::hypot(f.x, f.z);
                    int   x = (int)std::floor(f.x * k), z = (int)std::floor(f.z * k);
                    mWalk     = makePathGoto(BlockPos{x, region.getAboveTopSolidBlock(x, z, false, false), z}, 2.0f);
                    mBeside   = false;
                    return JobStep::running();
                }
                if (++mWaited < 20 * 30) return JobStep::running();
            }
            if (hits.empty()) return JobStep::fail("no portal within 16 blocks");
            // Of the cells beside a portal block, one the bot can stand in, nearest to the bot first,
            // with neither it nor the portal block under the dragon's breath: a cloud left on the exit
            // portal's rim sent the bot running each time it stepped up, twice in a row.
            auto const&             seen = BotManager::instance().observation(sp);
            auto                    clear = [&](BlockPos const& c) { return cloudClearance(seen, c.x + 0.5f, c.z + 0.5f, c.x + 0.5f, c.z + 0.5f, (float)c.y) >= 0; };
            std::optional<BlockPos> best, bestPortal;
            float                   bestD = 1e9f;
            bool                    clouded = false;
            static constexpr int    d[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            for (auto const& h : hits)
                for (auto const& o : d)
                    // A block down too: a frame built on the ground has its inside a block over
                    // the ground beside it, and the step in jumps.
                    for (int dy = -1; dy <= 1; ++dy) {
                        BlockPos s{h.pos.x + o[0], h.pos.y + dy, h.pos.z + o[1]};
                        if (!isAir(region, s) || !isAir(region, {s.x, s.y + 1, s.z}) || !isSolid(region, {s.x, s.y - 1, s.z})) continue;
                        if (!clear(s) || !clear(h.pos)) {
                            clouded = true;
                            continue;
                        }
                        float dd = sp.getFeetPos().distanceTo(Vec3{s.x + 0.5f, (float)s.y, s.z + 0.5f});
                        if (dd < bestD) {
                            bestD      = dd;
                            best       = s;
                            bestPortal = h.pos;
                        }
                    }
            if (!best && clouded && mCloudWait < 20 * 60) {
                // Wait where it is (the flee keeps it out of the cloud) until the breath is gone.
                if (mCloudWait == 0) logger().info("{} enter a portal: the dragon's breath lies by the portal, waiting", sp.getRealName());
                mCloudWait += 20;
                mWaited = 1;
                return JobStep::running();
            }
            auto const& first = hits.front().pos;
            if (!best) return JobStep::fail(fmt::format("no room to stand beside the portal at ({},{},{})", first.x, first.y, first.z));
            mPortal = bestPortal;
            mWalk   = makePathGoto(*best, 0);
            return JobStep::running();
        }
        if (!mBeside) return JobStep::running();
        BlockPos feet{sp.getFeetPos()};
        Vec3     inside{mPortal->x + 0.5f, (float)mPortal->y, mPortal->z + 0.5f};
        // In it, not over it: an End portal block is 0.75 high, and a bot on the rim of a stronghold's
        // frame (0.81) with its middle over the portal's cell waited there 90 s and never went through.
        if (feet == *mPortal && sp.getFeetPos().y < mPortal->y + 0.78f) {
            sp.simulateStopMoving();
            return JobStep::running(); // the game takes a few seconds to send a player through
        }
        sp.simulateMoveToLocation(inside, 1.0f, true);
        if (sp.getFeetPos().y < mPortal->y - 0.01f || (++mPush % 10 == 0)) sp.simulateJump();
        return JobStep::running();
    }

private:
    static std::string dimName(int d) { return d == 1 ? "nether" : d == 2 ? "end" : "overworld"; }

    std::optional<int>      mFrom;
    std::optional<BlockPos> mPortal;
    std::unique_ptr<Job>    mWalk;
    bool                    mBeside{false}, mToMiddle{false};
    int                     mTicks{0}, mPush{0}, mWaited{0}, mCloudWait{0};
};

} // namespace

std::unique_ptr<Job> makeBuildPortal() { return std::make_unique<BuildPortalJob>(); }
std::unique_ptr<Job> makeEnterPortal() { return std::make_unique<EnterPortalJob>(); }

} // namespace karakuri
