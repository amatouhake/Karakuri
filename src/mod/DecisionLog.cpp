#include "mod/DecisionLog.h"

#include "mod/Game.h"
#include "mod/Mod.h"

#include "mc/server/SimulatedPlayer.h"

#include <algorithm>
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

json snapshot(SimulatedPlayer& sp, Observation const& seen) {
    auto f = sp.getFeetPos();
    auto b = bodyState(seen);
    json s{
        {"pos", {round1(f.x), round1(f.y), round1(f.z)}},
        {"hp", sp.getHealth()},
        {"hunger", round1(seen.hunger)},
        {"alive", sp.isAlive()},
        {"on_ground", sp.isOnGround()},
        {"in_water", seen.inWater},
        {"enclosed", seen.enclosed},
        {"armed", seen.armed},
        {"threats", b.threats},
    };
    if (seen.submerged) s["submerged"] = true;
    if (seen.air < 300) s["air"] = seen.air; // ticks of air left of 300
    if (seen.onFire) s["on_fire"] = true;
    if (seen.fallDistance > 0.5f) s["fall"] = round1(seen.fallDistance);
    if (b.creeper < 1e8f) s["creeper"] = round1(b.creeper);
    if (b.deadly) s["deadly"] = true;
    // The monsters within 24 blocks, nearest first (at most 8): what the bot was up against.
    struct Near {
        float              d;
        SeenMonster const* m;
    };
    std::vector<Near> near;
    for (auto const& m : seen.monsters) {
        float d = std::sqrt((m.x - seen.feetX) * (m.x - seen.feetX) + (m.y - seen.feetY) * (m.y - seen.feetY) + (m.z - seen.feetZ) * (m.z - seen.feetZ));
        if (d <= 24) near.push_back({d, &m});
    }
    std::sort(near.begin(), near.end(), [](Near const& l, Near const& r) { return l.d < r.d; });
    if (near.size() > 8) near.resize(8);
    json monsters = json::array();
    for (auto const& n : near) {
        json m{{"type", n.m->type}, {"d", round1(n.d)}};
        if (n.m->after) m["after"] = true; // the bot is its target
        if (n.m->sees) m["sees"] = true;
        monsters.push_back(std::move(m));
    }
    if (!monsters.empty()) s["monsters"] = monsters;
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
