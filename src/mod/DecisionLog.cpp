#include "mod/DecisionLog.h"

#include "mod/Game.h"
#include "mod/Mod.h"

#include "mc/server/SimulatedPlayer.h"

#include <chrono>
#include <cmath>
#include <fstream>

namespace karakuri::decisions {

using json = nlohmann::json;

namespace {

std::ofstream gOut;

int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

double round1(double v) { return std::round(v * 10) / 10; }

} // namespace

void open(std::filesystem::path const& dir) {
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    auto file = dir / "decisions.jsonl";
    gOut.open(file, std::ios::app | std::ios::binary);
    if (!gOut) {
        logger().error("decision log could not be opened: {}", file.string());
        return;
    }
    logger().info("decision log: {}", file.string());
    writeRaw({{"kind", "session"}});
}

void close() {
    if (gOut.is_open()) gOut.close();
}

json eventJson(Event const& e) {
    json j{{"id", e.id}, {"tick", e.tick}, {"bot", e.bot}, {"kind", e.kind}, {"detail", e.detail}};
    if (e.jobId) j["job_id"] = e.jobId;
    if (!e.state.empty()) j["state"] = e.state;
    if (!e.inventoryChange.empty()) {
        json c = json::object();
        for (auto const& [name, d] : e.inventoryChange) c[name] = d;
        j["inventory_change"] = c;
    }
    if (!e.facts.empty()) {
        json d = json::object();
        for (auto const& [k, v] : e.facts) d[k] = v;
        j["data"] = d;
    }
    return j;
}

json snapshot(SimulatedPlayer& sp) {
    auto f = sp.getFeetPos();
    json s{
        {"pos", {round1(f.x), round1(f.y), round1(f.z)}},
        {"hp", sp.getHealth()},
        {"hunger", round1(hunger(sp))},
        {"alive", sp.isAlive()},
        {"on_ground", sp.isOnGround()},
        {"in_water", sp.isInWater()},
        {"enclosed", sp.isAlive() && enclosed(sp)},
    };
    json inv = json::object();
    for (auto const& [name, n] : inventoryCounts(sp)) inv[name] = n;
    s["inventory"] = inv;
    return s;
}

void write(Event const& e, json const* state) {
    if (!gOut.is_open()) return;
    json line = eventJson(e);
    if (state) line["snap"] = *state;
    writeRaw(std::move(line));
}

void writeRaw(json line) {
    if (!gOut.is_open()) return;
    line["ms"] = nowMs();
    gOut << line.dump() << '\n';
    gOut.flush(); // a few lines a second at most, and a crash must not lose the last ones
}

} // namespace karakuri::decisions
