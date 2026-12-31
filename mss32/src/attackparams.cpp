#include "attackparams.h"
#include "attackview.h"
#include "unitview.h"
#include <sol/sol.hpp>
#include <spdlog/spdlog.h>
#include <midunit.h>
#include <game.h>
#include <gameutils.h>
#include <unordered_set>
#include <battlemsgdata.h>
#include <midgardobjectmap.h>
#include <itemview.h>
#include <modifierutils.h>
#include <unitmodifier.h>
#include <modifierview.h>

namespace bindings {

void AttackHitParamsView::bind(sol::state& lua)
{
    auto attackHitParams = lua.new_usertype<AttackHitParamsView>("AttackHitParams");

    attackHitParams["SetTarget"] = &AttackHitParamsView::setTarget;
    attackHitParams["SetDamage"] = &AttackHitParamsView::setDamage;
    attackHitParams["SetCritDamage"] = &AttackHitParamsView::setCritDamage;
    attackHitParams["SetDrain"] = &AttackHitParamsView::setDrain;
    attackHitParams["SetDrainHealPercent"] = &AttackHitParamsView::setDrainHealPercent;
    attackHitParams["SetHeal"] = &AttackHitParamsView::setHeal;
    attackHitParams["SetXp"] = &AttackHitParamsView::setXp;
    attackHitParams["SetAttackLevel"] = &AttackHitParamsView::setAttackLevel;
    attackHitParams["SetAttackCount"] = &AttackHitParamsView::setAttackCount;
    attackHitParams["SetFastRetreat"] = &AttackHitParamsView::setFastRetreat;
    attackHitParams["SetIsRevive"] = &AttackHitParamsView::setIsRevive;
    attackHitParams["SetMiss"] = &AttackHitParamsView::setMiss;
    attackHitParams["SetIsLong"] = &AttackHitParamsView::setIsLong;

    attackHitParams["attacker"] = sol::property(&AttackHitParamsView::getAttacker);
    attackHitParams["target"] = sol::property(&AttackHitParamsView::getTarget);
    attackHitParams["attack"] = sol::property(&AttackHitParamsView::getAttack);
    attackHitParams["attackType"] = sol::property(&AttackHitParamsView::getAttackClass);
    attackHitParams["damage"] = sol::readonly_property(&AttackHitParamsView::damage);
    attackHitParams["critDamage"] = sol::readonly_property(&AttackHitParamsView::critDamage);
    attackHitParams["drain"] = sol::readonly_property(&AttackHitParamsView::drain);
    attackHitParams["drainHealPercent"] = sol::readonly_property(&AttackHitParamsView::drainHealPercent);
    attackHitParams["heal"] = sol::readonly_property(&AttackHitParamsView::heal);
    attackHitParams["xp"] = sol::readonly_property(&AttackHitParamsView::xp);
    attackHitParams["attackLevel"] = sol::readonly_property(&AttackHitParamsView::attackLevel);
    attackHitParams["attackCount"] = sol::readonly_property(&AttackHitParamsView::attackCount);
    attackHitParams["fastRetreat"] = sol::readonly_property(&AttackHitParamsView::fastRetreat);
    attackHitParams["isRevive"] = sol::readonly_property(&AttackHitParamsView::isRevive);
    attackHitParams["isTemp"] = sol::readonly_property(&AttackHitParamsView::isTemp);
    attackHitParams["itemId"] = sol::readonly_property(&AttackHitParamsView::getItem);
    attackHitParams["miss"] = sol::readonly_property(&AttackHitParamsView::miss);
    attackHitParams["isLong"] = sol::readonly_property(&AttackHitParamsView::isLong);

    attackHitParams["modifiers"] = sol::property(&AttackHitParamsView::getModifiers);
    attackHitParams["AddModifier"] = &AttackHitParamsView::addModifier;
    attackHitParams["RemoveModifier"] = &AttackHitParamsView::removeModifier;
}


std::optional<UnitView> AttackHitParamsView::getAttacker() const
{
    const game::IMidgardObjectMap* objectMap = hooks::getObjectMap();
    const game::CMidUnit* midUnit = game::gameFunctions().findUnitById(objectMap, attacker);

    if (midUnit)
        return UnitView{midUnit};
    else
        return std::nullopt;
}

std::optional<IdView> AttackHitParamsView::getItemId() const
{
    if (itemId)
        return IdView{itemId};
    else
        return std::nullopt;
}

std::optional<UnitView> AttackHitParamsView::getTarget() const
{
    const game::IMidgardObjectMap* objectMap = hooks::getObjectMap();
    const game::CMidUnit* midUnit = game::gameFunctions().findUnitById(objectMap, target);

    if (midUnit)
        return UnitView{midUnit};
    else
        return std::nullopt;
}

std::optional<AttackView> AttackHitParamsView::getAttack() const
{
    if (attack)
        return AttackView{attack};
    else
        return std::nullopt;
}

std::string AttackHitParamsView::getAttackClass() const
{
    return attackClass;
}

std::optional<ItemView> AttackHitParamsView::getItem() const
{
    const game::IMidgardObjectMap* objectMap = hooks::getObjectMap();

    if (itemId)
        return ItemView{itemId, objectMap};
    else
        return std::nullopt;
}

void AttackHitParamsView::setTarget(sol::object value)
{
    using namespace game;

    if (value.is<IdView>())
    {
        auto& unit = value.as<IdView>();
        target = &unit.id;
        return;
    }
    int luaType = static_cast<int>(value.get_type());
    const char* typeName = lua_typename(value.lua_state(), luaType);
    spdlog::debug("attempt to call SetTarget (expected IdView, got {})", typeName);
    luaL_error(value.lua_state(), "attempt to call SetTarget (expected IdView, got %s)", typeName);
}

void AttackHitParamsView::setDamage(sol::object value)
{
    if (value.is<int>()) {
        damage = value.as<int>();
        return;
    }
    int luaType = static_cast<int>(value.get_type());
    const char* typeName = lua_typename(value.lua_state(), luaType);
    spdlog::debug("attempt to call SetDamage (expected int, got {})", typeName);
    luaL_error(value.lua_state(), "attempt to call SetDamage (expected int, got %s)", typeName);
}

void AttackHitParamsView::setCritDamage(sol::object value)
{
    if (value.is<int>()) {
        critDamage = value.as<int>();
        return;
    }
    int luaType = static_cast<int>(value.get_type());
    const char* typeName = lua_typename(value.lua_state(), luaType);
    spdlog::debug("attempt to call SetCritDamage (expected int, got {})", typeName);
    luaL_error(value.lua_state(), "attempt to call SetCritDamage (expected int, got %s)", typeName);
}

void AttackHitParamsView::setDrain(sol::object value)
{
    if (value.is<int>()) {
        drain = value.as<int>();
        return;
    }
    int luaType = static_cast<int>(value.get_type());
    const char* typeName = lua_typename(value.lua_state(), luaType);
    spdlog::debug("attempt to call SetDrain (expected int, got {})", typeName);
    luaL_error(value.lua_state(), "attempt to call SetDrain (expected int, got %s)", typeName);
}

void AttackHitParamsView::setDrainHealPercent(sol::object value)
{
    if (value.is<int>()) {
        drainHealPercent = value.as<int>();
        return;
    }
    int luaType = static_cast<int>(value.get_type());
    const char* typeName = lua_typename(value.lua_state(), luaType);
    spdlog::debug("attempt to call SetDrainHealPercent (expected int, got {})", typeName);
    luaL_error(value.lua_state(), "attempt to call SetDrainHealPercent (expected int, got %s)", typeName);
}

void AttackHitParamsView::setHeal(sol::object value)
{
    if (value.is<int>()) {
        heal = value.as<int>();
        return;
    }
    int luaType = static_cast<int>(value.get_type());
    const char* typeName = lua_typename(value.lua_state(), luaType);
    spdlog::debug("attempt to call SetHeal (expected int, got {})", typeName);
    luaL_error(value.lua_state(), "attempt to call SetHeal (expected int, got %s)", typeName);
}

void AttackHitParamsView::setXp(sol::object value)
{
    if (value.is<int>()) {
        xp = value.as<int>();
        return;
    }
    int luaType = static_cast<int>(value.get_type());
    const char* typeName = lua_typename(value.lua_state(), luaType);
    spdlog::debug("attempt to call SetXp (expected int, got {})", typeName);
    luaL_error(value.lua_state(), "attempt to call SetXp (expected int, got %s)", typeName);
}

void AttackHitParamsView::setAttackLevel(sol::object value)
{
    if (value.is<int>()) {
        attackLevel = value.as<int>();
        return;
    }
    int luaType = static_cast<int>(value.get_type());
    const char* typeName = lua_typename(value.lua_state(), luaType);
    spdlog::debug("attempt to call SetAttackLevel (expected int, got {})", typeName);
    luaL_error(value.lua_state(), "attempt to call SetAttackLevel (expected int, got %s)", typeName);
}

void AttackHitParamsView::setAttackCount(sol::object value)
{
    if (value.is<int>()) {
        attackCount = value.as<int>();
        return;
    }
    int luaType = static_cast<int>(value.get_type());
    const char* typeName = lua_typename(value.lua_state(), luaType);
    spdlog::debug("attempt to call SetAttackCount (expected int, got {})", typeName);
    luaL_error(value.lua_state(), "attempt to call SetAttackCount (expected int, got %s)",
               typeName);
}

void AttackHitParamsView::setFastRetreat(sol::object value)
{
    if (value.is<bool>()) {
        fastRetreat = value.as<bool>();
        return;
    }
    int luaType = static_cast<int>(value.get_type());
    const char* typeName = lua_typename(value.lua_state(), luaType);
    spdlog::debug("attempt to call SetFastRetreat (expected bool, got {})", typeName);
    luaL_error(value.lua_state(), "attempt to call SetFastRetreat (expected bool, got %s)", typeName);
}

void AttackHitParamsView::setIsRevive(sol::object value)
{
    if (value.is<bool>()) {
        isRevive = value.as<bool>();
        return;
    }
    int luaType = static_cast<int>(value.get_type());
    const char* typeName = lua_typename(value.lua_state(), luaType);
    spdlog::debug("attempt to call SetIsRevive (expected bool, got {})", typeName);
    luaL_error(value.lua_state(), "attempt to call SetIsRevive (expected bool, got %s)", typeName);
}

void AttackHitParamsView::setIsTemp(sol::object value)
{
    if (value.is<bool>()) {
        isTemp = value.as<bool>();
        return;
    }
    int luaType = static_cast<int>(value.get_type());
    const char* typeName = lua_typename(value.lua_state(), luaType);
    spdlog::debug("attempt to call SetIsTemp (expected bool, got {})", typeName);
    luaL_error(value.lua_state(), "attempt to call SetIsTemp (expected bool, got %s)", typeName);
}

void AttackHitParamsView::setMiss(sol::object value)
{
    if (value.is<bool>()) {
        miss = value.as<bool>();
        return;
    }
    int luaType = static_cast<int>(value.get_type());
    const char* typeName = lua_typename(value.lua_state(), luaType);
    spdlog::debug("attempt to call SetMiss (expected bool, got {})", typeName);
    luaL_error(value.lua_state(), "attempt to call SetMiss (expected bool, got %s)", typeName);
}

void AttackHitParamsView::setIsLong(sol::object value)
{
    if (value.is<bool>()) {
        isLong = value.as<bool>();
        return;
    }
    int luaType = static_cast<int>(value.get_type());
    const char* typeName = lua_typename(value.lua_state(), luaType);
    spdlog::debug("attempt to call SetIsLong (expected bool, got {})", typeName);
    luaL_error(value.lua_state(), "attempt to call SetIsLong (expected bool, got %s)", typeName);
}

std::vector<ModifierView> AttackHitParamsView::getModifiers() const
{
    std::vector<ModifierView> result;

    for (const auto& id : modifierIds) {
        auto modifier = hooks::getUnitModifier(&id);

        if (!modifier || !modifier->data || !modifier->data->modifier) {
            continue;
        }

        result.push_back(ModifierView(modifier->data->modifier));
    }

    return result;
}

void AttackHitParamsView::addModifier(const std::string& modifierId)
{
    IdView idView{modifierId};

    auto it = std::find_if(modifierIds.begin(), modifierIds.end(),
                           [&idView](const game::CMidgardID& id) { return id == idView.id; });

    if (it != modifierIds.end()) {
        return;
    }

    modifierIds.push_back(idView.id);
}

void AttackHitParamsView::removeModifier(const std::string& modifierId)
{
    IdView idView{modifierId};

    modifierIds.erase(std::remove_if(modifierIds.begin(), modifierIds.end(),
                                     [&idView](const game::CMidgardID& id) {
                                         return id == idView.id;
                                     }),
                      modifierIds.end());
}

} // namespace bindings
