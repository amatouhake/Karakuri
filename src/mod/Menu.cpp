// `/kr menu`: the same jobs through forms, for a player who would rather pick than type
// (docs/DESIGN.md 6, manual control). A list of the bots, then what the chosen one is to do; the
// jobs that need a name ask for it in a second form. Coordinates stay with the commands: a form
// only offers what the player's own place and name can fill in.
//
// A form's answer comes back ticks or minutes later: the callbacks hold the bot's name and look
// everything else up again.

#include "core/Menu.h"
#include "mod/BotManager.h"
#include "mod/Game.h"
#include "mod/Jobs.h"
#include "mod/Mod.h"

#include "ll/api/form/CustomForm.h"
#include "ll/api/form/SimpleForm.h"

#include "mc/server/SimulatedPlayer.h"
#include "mc/world/actor/player/Player.h"

#include <cmath>

namespace karakuri {

namespace {

using ll::form::CustomForm;
using ll::form::CustomFormResult;
using ll::form::FormCancelReason;
using ll::form::SimpleForm;

void botMenu(Player& player, std::string const& bot);

// Starts a job and tells the player that it started; how it ends follows in chat when it does
// (BotManager::tellWhenDone).
void start(Player& player, std::string const& bot, std::unique_ptr<Job> job, std::string const& what) {
    uint64_t id  = 0;
    auto     err = BotManager::instance().assign(bot, std::move(job), &id);
    if (err.empty() && id != 0) BotManager::instance().tellWhenDone(id, player.getRealName());
    player.sendMessage(err.empty() ? fmt::format("{}: {}", bot, what) : fmt::format("{}: {}", bot, err));
}

std::string textOf(CustomFormResult const& r, std::string const& key) {
    if (!r) return {};
    auto it = r->find(key);
    if (it == r->end()) return {};
    if (auto* s = std::get_if<std::string>(&it->second)) return *s;
    return {};
}
double numberOf(CustomFormResult const& r, std::string const& key, double otherwise) {
    if (!r) return otherwise;
    auto it = r->find(key);
    if (it == r->end()) return otherwise;
    if (auto* d = std::get_if<double>(&it->second)) return *d;
    if (auto* u = std::get_if<uint64>(&it->second)) return (double)*u;
    return otherwise;
}

// A form that asks for a name and a count, and runs `then` with them.
void askNamed(
    Player& player, std::string const& bot, std::string const& title, std::string const& label, std::string const& hint,
    std::function<void(Player&, std::string const& name, int count)> then
) {
    CustomForm form(fmt::format("{}: {}", bot, title));
    form.appendInput("name", label, hint);
    form.appendSlider("count", "How many", 1, 64, 1, 1);
    form.sendTo(player, [bot, then = std::move(then)](Player& p, CustomFormResult const& r, FormCancelReason) {
        if (!r) return botMenu(p, bot);
        auto name = typedName(textOf(r, "name"));
        if (name.empty()) return p.sendMessage("nothing was typed");
        then(p, name, typedCount(numberOf(r, "count", 1)));
    });
}

// What the bot carries, to hand over: a dropdown of its items.
void askGive(Player& player, std::string const& bot) {
    auto* sp = BotManager::instance().player(bot);
    if (!sp) return player.sendMessage(fmt::format("{} is not there", bot));
    std::vector<std::string> items;
    for (auto const& [name, n] : inventoryCounts(*sp)) items.push_back(fmt::format("{} ({})", name, n));
    if (items.empty()) return player.sendMessage(fmt::format("{} carries nothing", bot));
    CustomForm form(fmt::format("{}: give me", bot));
    form.appendDropdown("item", "Item", items);
    form.appendSlider("count", "How many (as many as it has at most)", 1, 64, 1, 1);
    form.sendTo(player, [bot](Player& p, CustomFormResult const& r, FormCancelReason) {
        if (!r) return botMenu(p, bot);
        auto picked = textOf(r, "item"); // "minecraft:bread (4)"
        auto item   = picked.substr(0, picked.find(' '));
        if (item.empty()) return p.sendMessage("no item was picked");
        start(p, bot, makeGive(p.getRealName(), item, typedCount(numberOf(r, "count", 1))), "bringing you " + item);
    });
}

void botMenu(Player& player, std::string const& bot) {
    auto& bots = BotManager::instance();
    if (!bots.info(bot)) return player.sendMessage(fmt::format("{} is not there", bot));
    SimpleForm form(bot, bots.status(bot));
    form.appendButton("Come to me", [bot](Player& p) {
        auto at = p.getFeetPos();
        start(p, bot, makePathGoto({(int)std::floor(at.x), (int)std::floor(at.y), (int)std::floor(at.z)}, 2), "coming to you");
    });
    form.appendButton("Follow me", [bot](Player& p) { start(p, bot, makeFollow(p.getRealName()), "following you"); });
    form.appendButton("Stop", [bot](Player& p) {
        auto err = BotManager::instance().stop(bot);
        p.sendMessage(fmt::format("{}: {}", bot, err.empty() ? "stopped" : err));
    });
    form.appendButton("Give me an item...", [bot](Player& p) { askGive(p, bot); });
    form.appendButton("Get an item...", [bot](Player& p) {
        askNamed(p, bot, "get an item", "Item (crafted, mined or smelted from nothing)", "iron pickaxe", [bot](Player& q, std::string const& name, int count) {
            start(q, bot, makeObtain(name, count), fmt::format("getting {} {}", count, name));
        });
    });
    form.appendButton("Gather blocks...", [bot](Player& p) {
        askNamed(p, bot, "gather blocks", "Block, a list or a pattern", "*_log", [bot](Player& q, std::string const& name, int count) {
            start(q, bot, makeGather(name, count, 32), fmt::format("gathering {} {}", count, name));
        });
    });
    form.appendButton("Craft...", [bot](Player& p) {
        askNamed(p, bot, "craft", "Item (from what it carries)", "torch", [bot](Player& q, std::string const& name, int count) {
            start(q, bot, makeCraft(name, count, true), fmt::format("crafting {} {}", count, name));
        });
    });
    form.appendButton("Eat", [bot](Player& p) { start(p, bot, makeEat(), "eating"); });
    form.appendButton("Sleep", [bot](Player& p) { start(p, bot, makeSleep(), "going to sleep"); });
    form.appendButton("Take shelter", [bot](Player& p) { start(p, bot, makeShelter(), "taking shelter"); });
    form.appendButton("Back", [](Player& p) { openMenu(p); });
    form.sendTo(player);
}

} // namespace

void openMenu(Player& player) {
    auto& bots  = BotManager::instance();
    auto  names = bots.names();
    if (names.empty()) return player.sendMessage("no bots; /kr spawn <name> makes one");
    SimpleForm form("Karakuri", "Pick a bot.");
    for (auto const& name : names) {
        auto        info = bots.info(name);
        std::string line = name;
        if (info) line += "\n" + (info->job.empty() ? std::string("idle") : info->job).substr(0, 40);
        form.appendButton(line, [name](Player& p) { botMenu(p, name); });
    }
    form.sendTo(player);
}

} // namespace karakuri
