#define LL_MEMORY_OPERATORS
#include "ll/api/memory/MemoryOperators.h" // IWYU pragma: keep

#include "mod/Mod.h"

#include "mod/BotManager.h"
#include "mod/DecisionLog.h"
#include "mod/Mcp.h"

#include "ll/api/event/EventBus.h"
#include "ll/api/event/entity/ActorHurtEvent.h"
#include "ll/api/event/player/PlayerChatEvent.h"
#include "ll/api/event/player/PlayerDieEvent.h"
#include "ll/api/event/world/ServerLevelTickEvent.h"
#include "ll/api/mod/RegisterHelper.h"

#include "mc/server/ServerPlayer.h"
#include "mc/server/SimulatedPlayer.h"
#include "mc/world/actor/ActorDamageSource.h"
#include "mc/world/level/Level.h"
#include "mc/world/actor/player/Player.h"

#include <magic_enum.hpp>

#include <string>
#include <vector>

namespace karakuri {

namespace {
std::vector<ll::event::ListenerPtr> gListeners;
} // namespace

Mod& Mod::getInstance() {
    static Mod m;
    return m;
}

bool Mod::load() { return true; }

bool Mod::enable() {
    // LeviLamina drops a mod's command overloads when it is disabled, so register on every enable.
    registerCommands();
    auto& bus   = ll::event::EventBus::getInstance();
    auto& bots  = BotManager::instance();
    gListeners.push_back(bus.emplaceListener<ll::event::ServerLevelTickEvent>([&bots](auto& ev) {
        bots.tick(ev.level());
    }));
    gListeners.push_back(bus.emplaceListener<ll::event::ActorHurtEvent>([&bots](ll::event::ActorHurtEvent& ev) {
        auto& a = ev.self();
        if (a.isPlayer() && static_cast<Player&>(a).isSimulated()) {
            auto const& src   = ev.source();
            auto        name  = magic_enum::enum_name(static_cast<SharedTypes::Legacy::ActorDamageCause>(src.mCause));
            std::string cause = name.empty() ? std::to_string((int)static_cast<SharedTypes::Legacy::ActorDamageCause>(src.mCause))
                                             : std::string(name);
            // Name the attacker: an arrow's shooter, a zombie's own type.
            if (src.isEntitySource()) {
                auto  id       = src.getDamagingEntityUniqueID(); // for an arrow, its shooter
                auto* attacker = a.getLevel().fetchEntity(id, false);
                if (attacker) {
                    std::string type = attacker->getTypeName();
                    if (type.starts_with("minecraft:")) type = type.substr(10);
                    cause += " by " + type;
                }
            }
            bots.onHurt(static_cast<SimulatedPlayer&>(a), src.isEntitySource(), cause);
        }
    }));
    gListeners.push_back(bus.emplaceListener<ll::event::PlayerDieEvent>([&bots](ll::event::PlayerDieEvent& ev) {
        if (ev.self().isSimulated()) bots.onDeath(static_cast<SimulatedPlayer&>(ev.self()));
    }));
    gListeners.push_back(bus.emplaceListener<ll::event::PlayerChatEvent>([&bots](ll::event::PlayerChatEvent& ev) {
        bots.onChat(ev.self(), ev.message());
    }));
    auto config = mcp::loadConfig(getSelf().getConfigDir());
    if (config.decisionLog) decisions::open(getSelf().getDataDir());
    mcp::start(config);
    return true;
}

bool Mod::disable() {
    mcp::stop();
    auto& bus = ll::event::EventBus::getInstance();
    for (auto& l : gListeners) bus.removeListener(l);
    gListeners.clear();
    BotManager::instance().removeAll();
    decisions::close();
    return true;
}

} // namespace karakuri

LL_REGISTER_MOD(karakuri::Mod, karakuri::Mod::getInstance());
