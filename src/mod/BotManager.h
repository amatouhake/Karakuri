#pragma once

// Owns the bots: spawning, removal, the per-tick driver (observe -> L0 reflexes -> job step),
// death and respawn. Server thread only.

#include "core/Danger.h"
#include "core/Events.h"
#include "core/Observation.h"
#include "core/Reflex.h"
#include "core/Scaffold.h"
#include "mod/Jobs.h"

#include "mc/deps/core/math/Vec3.h"
#include "mc/legacy/ActorUniqueID.h"

#include <nlohmann/json_fwd.hpp>

#include <cstdint>
#include <deque>
#include "core/Deaths.h"

#include <map>
#include <optional>
#include <memory>
#include <string>
#include <vector>

class Level;
class Player;
class SimulatedPlayer;

namespace karakuri {

struct Bot {
    std::string          name;
    std::unique_ptr<Job> job;    // the task given by a command or agent
    uint64_t             jobId{0};
    // Jobs to run after `job`, in order (id, job). A failure or a stop drops them: what was
    // queued behind a step assumed that step worked.
    std::deque<std::pair<uint64_t, std::unique_ptr<Job>>> queue;
    ItemCounts           invAtJobStart; // to report what the job picked up or used
    ItemCounts           placed;        // blocks the job's paths placed as scaffold, by name
    int                  broke{0};      // blocks the job broke, its paths' included
    int                  pathBroke{0};  // of those, the ones a path broke to get somewhere
    int                  levelAtJobStart{0}; // the height of the bot's feet when the job started
    float                walked{0};     // how far the bot moved while the job had the body, in blocks
    std::optional<Vec3>  walkedFrom;    // where it was a tick ago, while the job had the body
    ScaffoldPolicy       scaffold;      // what paths may place: the agent's standing order
    // Items the job is getting for their own sake: its paths do not place them (seen: a furnace's
    // cobblestone pillared with on the way out of the dig, and a second and a third dig for it).
    std::vector<std::string> reserved;
    std::unique_ptr<Job> reflex; // a reflex that has taken the body from `job`
    ReflexArbiter        arbiter;
    Reflex               acting{Reflex::None}; // the reflex that has the body (none while a flee yields to the job)
    Reflex               heldBy{Reflex::None}; // the reflex `job` is waiting behind, as last reported
    bool                 yielded{false};       // the flee has left the body to a protective job
    bool                 reflexesEnabled{true};
    bool                 resume{false};        // standing order: take a job the flee stopped up again by day
    std::unique_ptr<Job> held;                 // that job, as a new one, waiting for the day
    int64_t              heldAt{0};
    int                  heldTries{0};         // times this order was taken up again
    std::string          lastResult{"-"};
    int64_t              lastHurtTick{-100000};
    int64_t              lastHurtEventTick{-100000};
    bool                 lowNoted{false}; // a job_note said the bot is down to 8 health or less
    int64_t              lastAvertLogTick{-100000};
    int64_t              respawnAt{-1};
    int64_t              movedHomeAt{-100000}; // tick the bot was last sent to its respawn point's dimension
    int64_t              reflexRetryAt{0};
    int64_t              noDouseUntil{0}; // after a douse that failed: the other reflexes have the body
    bool                 respawnPointSet{false};
    int                  traceEvery{0}; // debug: log position every N ticks
    bool                 surfacing{false}; // swimming up because the head is under water
    // Where the bot ran from a pack or died lately (core/Danger.h): its gathers look elsewhere.
    std::vector<DangerSpot> danger;
    std::vector<DeathSpot>  deaths; // where it died with things on it (core/Deaths.h)
    mutable Observation  seen;             // this tick's observation...
    mutable int64_t      seenTick{-1};     // ...and the tick it was made in
};

class BotManager {
public:
    static BotManager& instance();

    // Returns an error message, or an empty string on success.
    std::string spawn(std::string const& name, Vec3 pos, int dimension);
    std::string remove(std::string const& name);
    void        removeAll();

    // `jobId` receives the id that job_started / job_finished events carry. A job replaces the
    // current one and what is queued behind it; with `queued` it runs after them instead.
    std::string assign(std::string const& name, std::unique_ptr<Job> job, uint64_t* jobId = nullptr, bool queued = false);
    std::string stop(std::string const& name);
    std::string status(std::string const& name);
    std::string hold(std::string const& name, int slot);
    std::string setReflexes(std::string const& name, bool on);
    std::string setResume(std::string const& name, bool on);
    // What the bot's paths may place (core/Scaffold.h). Unset arguments keep their value.
    std::string    setScaffold(std::string const& name, std::optional<int> keep, std::optional<bool> planks);
    ScaffoldPolicy scaffoldPolicy(SimulatedPlayer& sp);
    // What the bot's job keeps from its paths until it ends, by item name; `reserve` adds one.
    void                     reserve(SimulatedPlayer& sp, std::string const& item);
    std::vector<std::string> reserved(SimulatedPlayer& sp);
    // A path placed a block for the bot's job: reported with the job's result.
    void           notePlaced(SimulatedPlayer& sp, std::string const& block);
    // The bot broke a block for its job, on the way somewhere (`path`) or as the work itself.
    void           noteBroke(SimulatedPlayer& sp, bool path);
    std::vector<std::string> names() const;
    std::string              setTrace(std::string const& name, int every);
    SimulatedPlayer*         player(std::string const& name);
    // What the bot perceives this tick, made once per tick and shared by everything that asks.
    Observation const&       observation(SimulatedPlayer& sp);
    // Whether `p` is near where the bot ran from a pack or died lately (core/Danger.h).
    bool                     nearDanger(SimulatedPlayer& sp, BlockPos const& p);
    // Where the bot died with the most on it (core/Deaths.h), and that place done with.
    std::optional<DeathSpot> deathToRecover(SimulatedPlayer& sp);
    void                     forgetDeath(SimulatedPlayer& sp, DeathSpot const& d);
    void                     pickedUpPart(SimulatedPlayer& sp, DeathSpot const& d, int got);

    void tick(Level& level);
    // `byEntity`: an attack (feeds the fight reflex); `cause`: a readable damage cause.
    void onHurt(SimulatedPlayer& sp, bool byEntity, std::string const& cause);
    void onDeath(SimulatedPlayer& sp);
    // Something was said in chat, by a player or by a bot: a `chat` event every reader gets.
    void onChat(Player& speaker, std::string const& message);
    // Says `message` in chat as the bot.
    std::string say(std::string const& name, std::string const& message);

    // Writes a `mark` line with every bot's state to the decision log: evaluation tools use marks
    // to delimit runs and trials and to read how a trial ended.
    void mark(std::string const& label);

    [[nodiscard]] int64_t now() const { return mTick; }
    EventLog&             events() { return mEvents; }
    // Has the player told in chat how this job ends (the menu: a form says nothing after it closes).
    void                  tellWhenDone(uint64_t jobId, std::string player) { mTell[jobId] = std::move(player); }
    // Pathfinder nodes a planning job may expand this tick (shared by all bots).
    int planNodes(int want) { return mPlanBudget.take(mTick, want); }
    [[nodiscard]] bool    isNight() const { return mNight; }

    struct Info {
        std::string      name;
        SimulatedPlayer* player{nullptr};
        std::string      job;
        std::string      jobStep; // Job::doing()
        uint64_t         jobId{0};
        std::string      reflex;
        std::string      pausedBy; // the reflex the job is waiting behind, or empty
        std::vector<std::pair<uint64_t, std::string>> queue; // jobs waiting behind it
        ScaffoldPolicy   scaffold;
        bool             reflexesEnabled{true};
        bool             resume{false};
        std::string      held; // the job waiting for the day, or empty
        std::string      lastResult;
    };
    std::optional<Info> info(std::string const& name);

private:
    Bot*             find(std::string const& name);
    SimulatedPlayer* resolve(Bot const& bot) const;
    Observation const& observe(Bot const& bot, SimulatedPlayer& sp) const;
    void             tickBot(Bot& bot, SimulatedPlayer& sp);
    void             avertEndermanGaze(Bot& bot, SimulatedPlayer& sp);
    void             finishJob(Bot& bot, std::unique_ptr<Job>& slot, JobStep const& r, char const* kind);
    void             releaseReflex(Bot& bot, SimulatedPlayer* sp);
    void             startJob(Bot& bot, SimulatedPlayer& sp, std::unique_ptr<Job> job, uint64_t id);
    void             dropQueue(Bot& bot, char const* why);
    void             addPlaced(Bot const& bot, std::string& reason, std::vector<std::pair<std::string, std::string>>& facts) const;
    void             reportHold(Bot& bot);
    void             publishNames();
    using Facts = std::vector<std::pair<std::string, std::string>>;
    void emit(Bot const& bot, std::string kind, std::string detail, uint64_t jobId = 0, std::string state = {}, ItemChange change = {}, Facts facts = {});
    void emitWorld(std::string kind, std::string detail, Facts facts = {});
    nlohmann::json stateJson(Bot const& bot, SimulatedPlayer& sp) const;

    std::map<std::string, Bot> mBots;
    int64_t                    mTick{0};
    uint64_t                   mNextJobId{1};
    bool                       mNight{false};
    int64_t                    mDayAt{-100000}; // the tick the day broke
    bool                       mDusk{false};
    EventLog                   mEvents;
    std::map<uint64_t, std::string> mTell; // job id -> the player who asked for it from the menu
    // Set while a damage or death listener runs. The game may be walking its own entity list then
    // (an explosion hurting everything around it), and a scan of ours would reuse that list: events
    // from there carry the tick's observation as it is.
    bool                       mInListener{false};
    std::string                mSpeaking; // the bot whose say() is running, for onChat
    // About 20 microseconds a node: 1200 nodes keep planning under half a tick, whatever the number of bots.
    TickBudget                 mPlanBudget{1200, 800};
};

} // namespace karakuri
