#pragma once

// Pure job bookkeeping shared by every skill. No game types here, so it is unit tested.

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace karakuri {

enum class JobState { Running, Done, Failed };

struct JobStep {
    JobState    state{JobState::Running};
    std::string reason;
    // What the job did, as data (e.g. broke = minecraft:oak_log): results are scored and read by
    // agents from these, not from the wording of `reason`.
    std::vector<std::pair<std::string, std::string>> facts;

    static JobStep running() { return {}; }
    static JobStep done(std::string why = {}) { return {JobState::Done, std::move(why), {}}; }
    static JobStep fail(std::string why) { return {JobState::Failed, std::move(why), {}}; }

    JobStep with(std::string key, std::string value) && {
        facts.emplace_back(std::move(key), std::move(value));
        return std::move(*this);
    }

    [[nodiscard]] bool finished() const { return state != JobState::Running; }
};

inline char const* toString(JobState s) {
    switch (s) {
    case JobState::Running:
        return "running";
    case JobState::Done:
        return "done";
    case JobState::Failed:
        return "failed";
    }
    return "?";
}

// What a job is to the layers around it. Asked instead of comparing descriptions.
struct JobTraits {
    bool protective{false}; // takes the bot out of danger itself (dig in, shelter, sleep): a flee lets it run
    bool rawMotion{false};  // a debug probe that measures the body's own motion: no surfacing
    bool rawGaze{false};    // a debug probe that looks where it is told: no gaze guard
    // Its danger is the place itself (the dragon fight): a hole the flee dug is no safer to wait in,
    // so the job goes on from it rather than being stopped for the agent.
    bool outlastsDigIn{false};
    // Eats when it can spare the time (the dragon fight, between the dragon's passes): the reflexes
    // do not stop it to eat for health.
    bool eatsItself{false};
};

// A job the flee stopped because the bot dug in can be taken up again by the mod (the bot's
// standing order `resume`) once it is day: 30 s after daybreak, when what burns has burnt, and no
// sooner after the stop than 30 s the first time and twice as long each time after (1, 2, 4 and
// 8 min). Whatever sent it back into its hole by day is still outside half a minute later (seen:
// three tries gone in 100 s, each stopped within a second). Five times at most for one order, so
// a bot something waits for all day (a witch does not burn) stops walking out to it.
inline constexpr int kResumeWait  = 600;
inline constexpr int kResumeTries = 5;
inline bool resumeNow(bool night, long long sinceStop, long long sinceDay, int triesSoFar = 1) {
    long long wait = (long long)kResumeWait << (triesSoFar > 1 ? (triesSoFar > 5 ? 4 : triesSoFar - 1) : 0);
    return !night && sinceStop >= wait && sinceDay >= kResumeWait;
}

// Declares a job stuck when the distance to its goal has not shrunk by `minGain` within `window`
// ticks. The engine's navigation can stop short without reporting it, so every movement job
// watches its own progress.
class ProgressWatch {
public:
    ProgressWatch(int window = 60, double minGain = 0.5) : mWindow(window), mMinGain(minGain) {}

    void reset(double distance) {
        mBest  = distance;
        mTicks = 0;
    }

    // Returns true once the job should give up.
    bool update(double distance) {
        if (distance < mBest - mMinGain) {
            mBest  = distance;
            mTicks = 0;
            return false;
        }
        return ++mTicks >= mWindow;
    }

private:
    int    mWindow;
    double mMinGain;
    double mBest{1e18};
    int    mTicks{0};
};

// Shares a per-tick budget of work units (pathfinder nodes) between the bots that ask for some.
// One bot planning costs up to a third of a tick; without a shared limit every planning bot would
// take that much. Each asker gets an equal share of the tick's budget, by how many asked last tick.
class TickBudget {
public:
    explicit TickBudget(int perTick, int perAsker) : mPerTick(perTick), mPerAsker(perAsker) {}

    // Units granted to one asker in tick `tick` (at most `want`; at least 1 while any are left).
    int take(long long tick, int want) {
        if (tick != mTick) {
            mTick      = tick;
            mLastAsked = mAsked;
            mAsked     = 0;
            mLeft      = mPerTick;
        }
        ++mAsked;
        int share = std::min(mPerAsker, mPerTick / std::max(1, std::max(mLastAsked, mAsked)));
        int grant = std::max(0, std::min({want, std::max(1, share), mLeft}));
        mLeft -= grant;
        return grant;
    }

private:
    int       mPerTick, mPerAsker;
    long long mTick{-1};
    int       mAsked{0}, mLastAsked{0}, mLeft{0};
};

// Counts down an action cooldown in ticks (attacks and item use are limited by the engine).
class Cooldown {
public:
    explicit Cooldown(int ticks) : mTicks(ticks) {}
    [[nodiscard]] bool ready() const { return mLeft <= 0; }
    void               trigger() { mLeft = mTicks; }
    void               tick() {
        if (mLeft > 0) --mLeft;
    }

private:
    int mTicks;
    int mLeft{0};
};

} // namespace karakuri
