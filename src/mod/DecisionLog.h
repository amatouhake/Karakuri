#pragma once

// The decision log (docs/DESIGN.md 5.4): one JSON object per line for every event a bot or the world
// produces, with a summary of the bot's state when it happened. Evaluation tools score runs from it
// instead of from the wording of the server log, and it is the material for later distillation.
// Server thread only.

#include "core/Events.h"
#include "core/Observation.h"

#include <nlohmann/json.hpp>

#include <filesystem>

class SimulatedPlayer;

namespace karakuri::decisions {

// Appends to `<dir>/decisions.jsonl` and writes a `session` line.
void open(std::filesystem::path const& dir);
void close();

// The event as agents see it over MCP (id, tick, bot, kind, detail, job_id, state,
// inventory_change, data).
nlohmann::json eventJson(Event const& e);

// A bot's state at one moment: what the event log attaches to each line.
nlohmann::json snapshot(SimulatedPlayer& sp, Observation const& seen);

// Writes `e` and, when given, the state it happened in.
void write(Event const& e, nlohmann::json const* state = nullptr);
// Writes a line that is not an event (a mark with every bot's state).
void writeRaw(nlohmann::json line);

} // namespace karakuri::decisions
