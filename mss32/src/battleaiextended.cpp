/*
 * This file is part of the modding toolset for Disciples 2.
 * (https://github.com/Rapthos/Experimental-version/)
 * Copyright (C) 2027 Rapthos.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "battleaiextended.h"

#include "attack.h"
#include "attackclasscat.h"
#include "customattacks.h"
#include "dynamiccast.h"
#include "game.h"
#include "gameutils.h"
#include "globalvariables.h"
#include "immunecat.h"
#include "item.h"
#include "itemcategory.h"
#include "midgardobjectmap.h"
#include "midgardplan.h"
#include "miditem.h"
#include "midstack.h"
#include "midunit.h"
#include "midunitgroup.h"
#include "midvillage.h"
#include "settings.h"
#include "unitcat.h"
#include "unitutils.h"
#include "ussoldier.h"
#include "usunit.h"
#include "usunitimpl.h"
#include "utils.h"

#include <algorithm>
#include <cmath>
#include <spdlog/spdlog.h>

namespace hooks { 

// ============================================================================
// 1. CMidUnitGetOrigUnitImpl
// ============================================================================
static game::IUsUnit* getUnitOrigImpl(const game::CMidUnit* unit)
{
    using namespace game;
    if (!unit->transformed)
        return unit->unitImpl;

    GlobalData** globalData = GlobalDataApi::get().getGlobalData();
    if (!globalData || !*globalData || !(*globalData)->units)
        return unit->unitImpl;
    auto* unitsMap = (*globalData)->units->map;
    if (!unitsMap)
        return unit->unitImpl;
    return (IUsUnit*)GlobalDataApi::get().findById(unitsMap, &unit->origTypeId);
}

// ============================================================================
// 2. sub_5DF2F2 Ч isUnitCombatReady
// ============================================================================
static bool isUnitImplAttackInflictsDamage(const game::IUsUnit* unitImpl)
{
    using namespace game;

    const auto& fn = gameFunctions();
    const auto& classCats = AttackClassCategories::get();

    IUsSoldier* soldier = fn.castUnitImplToSoldier(unitImpl);
    if (!soldier)
        return false;
    IAttack* attack = soldier->vftable->getAttackById(soldier);
    if (!attack)
        return false;
    const LAttackClass* cls = attack->vftable->getAttackClass(attack);
    if (!cls)
        return false;
    return cls->id == classCats.damage->id || cls->id == classCats.drain->id
           || cls->id == classCats.drainOverflow->id || cls->id == classCats.poison->id
           || cls->id == classCats.blister->id || cls->id == classCats.frostbite->id;
}

static bool isUnitCombatReady(const game::IMidgardObjectMap* objectMap,
                              const game::CMidgardID* unitId)
{
    using namespace game;

    CMidUnit* unit = gameFunctions().findUnitById(objectMap, unitId);
    if (!unit || unit->currentHp <= 0)
        return false;
    return isUnitImplAttackInflictsDamage(unit->unitImpl);
}

// ============================================================================
// 3. sub_5DE01E Ч canAnyAttackReach
// ============================================================================
static bool canAnyAttackReach(const game::IMidgardObjectMap* objectMap,
                              const game::CMidUnitGroup* allyGroup,
                              const game::CMidUnitGroup* enemyGroup)
{
    using namespace game;

    const auto& groupApi = CMidUnitGroupApi::get();
    const auto& fn = gameFunctions();
    const auto& immuneCats = ImmuneCategories::get();

    const int enemyCount = groupApi.getUnitsCount(enemyGroup);
    if (enemyCount == 0)
        return true;
    const int allyCount = groupApi.getUnitsCount(allyGroup);
    if (allyCount == 0)
        return false;

    for (int allyIdx = 0; allyIdx < allyCount; ++allyIdx) {
        const CMidgardID allyId = *groupApi.getUnitId(allyGroup, allyIdx);
        if (!isUnitCombatReady(objectMap, &allyId))
            continue;
        CMidUnit* ally = fn.findUnitById(objectMap, &allyId);
        IUsSoldier* allySoldier = ally ? fn.castUnitImplToSoldier(ally->unitImpl) : nullptr;
        if (!allySoldier)
            continue;
        IAttack* attack = allySoldier->vftable->getAttackById(allySoldier);
        if (!attack)
            continue;
        const LAttackClass* attackClass = attack->vftable->getAttackClass(attack);
        const LAttackSource* attackSource = attack->vftable->getAttackSource(attack);

        for (int enemyIdx = 0; enemyIdx < enemyCount; ++enemyIdx) {
            const CMidgardID enemyId = *groupApi.getUnitId(enemyGroup, enemyIdx);
            CMidUnit* enemy = fn.findUnitById(objectMap, &enemyId);
            IUsSoldier* enemySoldier = enemy ? fn.castUnitImplToSoldier(enemy->unitImpl) : nullptr;
            if (!enemySoldier)
                continue;
            const LImmuneCat* immSrc = enemySoldier->vftable->getImmuneByAttackSource(enemySoldier,
                                                                                      attackSource);
            const LImmuneCat* immCls = enemySoldier->vftable->getImmuneByAttackClass(enemySoldier,
                                                                                     attackClass);
            if (immSrc->id != immuneCats.always->id && immCls->id != immuneCats.always->id)
                return true;
        }
    }
    return false;
}

// ============================================================================
// 4. sub_5DECF0 Ч computeStrengthRatio
// ============================================================================
static double computeStrengthRatio(game::IMidgardObjectMap* objectMap,
                                   game::CMidUnitGroup* enemyGroup,
                                   double enemyStrength,
                                   game::CMidUnitGroup* allyGroup,
                                   double allyStrength,
                                   double fortBonus)
{
    if (!canAnyAttackReach(objectMap, allyGroup, enemyGroup))
        return 0.0;

    double denom;
    if (enemyStrength >= allyStrength * 0.5)
        denom = enemyStrength + fortBonus;
    else
        denom = std::max(enemyStrength, fortBonus);

    const double result = allyStrength / denom * 0.5;
    return result >= 1.0 ? 1.0 : result;
}

// ============================================================================
// 5. sub_5DEB81
// ============================================================================
static bool isSoldierHaveSecondAttack(const game::IUsSoldier* soldier)
{
    return soldier->vftable->getSecondAttackById(soldier) != nullptr;
}
static int percentValueGet(const int* value)
{
    return *value;
}

static double getSoldierPowerCoefficient(const game::IUsSoldier* soldier)
{
    using namespace game;
    const auto& classCats = AttackClassCategories::get();
    IAttack* attack = soldier->vftable->getAttackById(soldier);
    if (!attack)
        return 100.0;
    const LAttackClass* cls = attack->vftable->getAttackClass(attack);
    if (!cls)
        return 100.0;
    const auto id = cls->id;
    const bool needs = id == classCats.paralyze->id || id == classCats.petrify->id
                       || id == classCats.damage->id || id == classCats.drain->id
                       || id == classCats.drainOverflow->id || id == classCats.fear->id
                       || id == classCats.lowerDamage->id || id == classCats.lowerInitiative->id
                       || id == classCats.poison->id || id == classCats.frostbite->id
                       || id == classCats.blister->id || id == classCats.bestowWards->id
                       || id == classCats.shatter->id || id == classCats.revive->id
                       || id == classCats.drainLevel->id || id == classCats.transformSelf->id
                       || id == classCats.transformOther->id;
    if (!needs)
        return 100.0;
    int power = 0;
    attack->vftable->getPower(attack, &power);
    return static_cast<double>(percentValueGet(&power));
}

static double getSoldierDamageDrainHealCoeff(const game::CMidUnit* unit,
                                             const game::IUsSoldier* soldier)
{
    using namespace game;
    const auto& classCats = AttackClassCategories::get();
    const auto& fn = gameFunctions();
    IAttack* attack = soldier->vftable->getAttackById(soldier);
    if (!attack)
        return 1.0;
    const LAttackClass* cls = attack->vftable->getAttackClass(attack);
    if (!cls)
        return 1.0;
    const auto id = cls->id;
    if (id == classCats.damage->id || id == classCats.drain->id
        || id == classCats.drainOverflow->id) {
        const CMidgardID unitImplId = unit->unitImpl->id;
        const int maxDamage = fn.computeDamageMax(nullptr, &unitImplId);
        const int qtyDamage = attack->vftable->getQtyDamage(attack);
        return static_cast<double>(std::max(maxDamage, qtyDamage));
    }
    if (id == classCats.heal->id)
        return static_cast<double>(attack->vftable->getQtyHeal(attack));
    return 1.0;
}

static double getSecondAttackRatio(const game::IUsSoldier* soldier)
{
    using namespace game;
    const auto& classCats = AttackClassCategories::get();
    IAttack* second = soldier->vftable->getSecondAttackById(soldier);
    if (!second)
        return 1.0;
    const LAttackClass* cls = second->vftable->getAttackClass(second);
    if (!cls)
        return 1.0;
    const auto id = cls->id;
    if (id == classCats.cure->id)
        return 1.10;
    if (id == classCats.poison->id || id == classCats.frostbite->id || id == classCats.blister->id)
        return 1.15;
    if (id == classCats.revive->id)
        return 3.00;
    return 1.0;
}

static bool isAttackInfinite(const game::IUsSoldier* soldier)
{
    using namespace game;
    const auto& classCats = AttackClassCategories::get();
    IAttack* attack = soldier->vftable->getAttackById(soldier);
    if (!attack)
        return false;
    const LAttackClass* cls = attack->vftable->getAttackClass(attack);
    if (!cls)
        return false;
    const auto id = cls->id;
    if (id == classCats.paralyze->id || id == classCats.petrify->id
        || id == classCats.boostDamage->id || id == classCats.lowerDamage->id
        || id == classCats.lowerInitiative->id || id == classCats.poison->id
        || id == classCats.frostbite->id || id == classCats.blister->id
        || id == classCats.transformOther->id) {
        return attack->vftable->getInfinite(attack);
    }
    return false;
}

// ============================================================================
// 6. ComputeUnitCoefficient
// ============================================================================
static double computeUnitCoefficient(const game::CMidUnit* unit,
                                     char ignoreCityProtection,
                                     const game::BattleMsgData* battleMsgData,
                                     int cityArmor,
                                     int aliveUnits,
                                     int a6)
{
    using namespace game;
    const auto& fn = gameFunctions();
    const auto& unitApi = CMidUnitApi::get();
    const auto& battleApi = BattleMsgDataApi::get();

    if (unit->currentHp <= 0 && !a6)
        return 0.0;

    IUsUnit* impl;
    if (battleMsgData && battleApi.getUnitStatus(battleMsgData, &unit->id, BattleStatus::Transform))
        impl = getUnitOrigImpl(unit);
    else
        impl = unit->unitImpl;

    IUsSoldier* soldier = fn.castUnitImplToSoldier(impl);
    if (!soldier)
        return 0.0;

    const bool attackInfinite = isAttackInfinite(soldier);
    const bool hasSecondAttack = isSoldierHaveSecondAttack(soldier);

    const int unitHp = a6 ? unitApi.getHpMax(unit) : unit->currentHp;
    const double unitHpDouble = static_cast<double>(unitHp);

    int armorLocal = 0;
    soldier->vftable->getArmor(soldier, &armorLocal);
    const int unitArmor = percentValueGet(&armorLocal);
    const int totalArmor = cityArmor + unitArmor;

    const double immuneCoeff = fn.getSoldierImmunityAiRating(soldier);
    const double powerCoeff = getSoldierPowerCoefficient(soldier);
    const double attackClassCoeff = fn.getAttackClassAiRating(soldier, ignoreCityProtection != 0);
    const double attackReachCoeff = fn.getAttackReachAiRating(soldier, aliveUnits);
    const double dmgDrainHealCoeff = getSoldierDamageDrainHealCoeff(unit, soldier);

    static constexpr double kUnitMaxArmor = 100.0;
    double armorDouble = static_cast<double>(totalArmor);
    if (armorDouble > kUnitMaxArmor)
        armorDouble = kUnitMaxArmor;

    double v17;
    if (armorDouble == 0.0)
        v17 = unitHpDouble / 60.0;
    else
        v17 = unitHpDouble / (60.0 - 60.0 * armorDouble * 0.01);

    double tmpResult = v17 / (unitHpDouble / 60.0)
                       * (powerCoeff * 0.01 * dmgDrainHealCoeff * attackReachCoeff
                          * attackClassCoeff * ((immuneCoeff * 0.01 + 1.0) * unitHpDouble))
                       * 0.01;

    if (attackInfinite)
        tmpResult *= 1.25;
    else if (hasSecondAttack)
        tmpResult *= getSecondAttackRatio(soldier);
    if (soldier->vftable->getAttackTwice(soldier))
        tmpResult *= 2.0;

    return tmpResult;
}

// ============================================================================
// 7. GetCityProtection
// ============================================================================
static int globalVariablesGetCityProtection(game::GlobalVariables* vars, int cityLevel)
{
    using namespace game;
    if (cityLevel < 1 || cityLevel > 5)
        return 0;
    return vars->data->cityProtection[cityLevel - 1];
}
static int globalVariablesGetCapitalProtection(game::GlobalVariables* vars)
{
    using namespace game;
    return vars->data->capitalProtection;
}

static int getCityProtection2(game::IMidgardObjectMap* objectMap,
                              const game::CMidgardID* stackOrCityId,
                              char ignoreCityProtection)
{
    using namespace game;
    const auto& idApi = CMidgardIDApi::get();
    const auto& rttiTypes = RttiApi::rtti();
    const auto dynamicCast = RttiApi::get().dynamicCast;
    const auto& globalApi = GlobalDataApi::get();

    CFortification* fortification = nullptr;
    const IdType type = idApi.getType(stackOrCityId);

    if (type == IdType::Stack) {
        IMidScenarioObject* obj = objectMap->vftable->findScenarioObjectById(objectMap,
                                                                             stackOrCityId);
        CMidStack* stack = (CMidStack*)dynamicCast(obj, 0, rttiTypes.IMidScenarioObjectType,
                                                   rttiTypes.CMidStackType, 0);
        if (!stack)
            return 0;
        if (stack->insideId.value != emptyId.value) {
            IMidScenarioObject* cityObj = objectMap->vftable
                                              ->findScenarioObjectById(objectMap, &stack->insideId);
            fortification = (CFortification*)dynamicCast(cityObj, 0,
                                                         rttiTypes.IMidScenarioObjectType,
                                                         rttiTypes.CFortificationType, 0);
        }
    } else if (type == IdType::Fortification) {
        IMidScenarioObject* cityObj = objectMap->vftable->findScenarioObjectById(objectMap,
                                                                                 stackOrCityId);
        fortification = (CFortification*)dynamicCast(cityObj, 0, rttiTypes.IMidScenarioObjectType,
                                                     rttiTypes.CFortificationType, 0);
    }

    if (!fortification || ignoreCityProtection)
        return 0;

    CMidVillage* village = (CMidVillage*)dynamicCast(fortification, 0, rttiTypes.CFortificationType,
                                                     rttiTypes.CMidVillageType, 0);

    GlobalData** globalData = globalApi.getGlobalData();
    if (!globalData || !*globalData || !(*globalData)->globalVariables)
        return 0;
    GlobalVariables* vars = (*globalData)->globalVariables;
    if (!vars)
        return 0;

    if (village)
        return globalVariablesGetCityProtection(vars, village->tierLevel);
    return globalVariablesGetCapitalProtection(vars);
}

// ============================================================================
// 8. sub_5DE192 Ч computeGroupStrength
// ============================================================================
static double computeGroupStrength(game::IMidgardObjectMap* objectMap,
                                   const game::CMidgardID* stackOrCityId,
                                   char ignoreCityProtection,
                                   game::CMidUnitGroup* group,
                                   int aliveUnits,
                                   game::BattleMsgData* battleMsgData,
                                   char a7,
                                   int a8)
{
    using namespace game;
    const auto& groupApi = CMidUnitGroupApi::get();
    const auto& fn = gameFunctions();

    int cityArmor = 0;
    if (!a7)
        cityArmor = getCityProtection2(objectMap, stackOrCityId, ignoreCityProtection != 0);

    double stackCoeff = 0.0;
    const int unitsCount = groupApi.getUnitsCount(group);
    for (int unitIndex = 0; unitIndex < unitsCount; ++unitIndex) {
        const CMidgardID unitId = *groupApi.getUnitId(group, unitIndex);
        CMidUnit* unit = fn.findUnitById(objectMap, &unitId);
        if (!unit || unit->currentHp <= 0)
            continue;
        stackCoeff += computeUnitCoefficient(unit, ignoreCityProtection, battleMsgData, cityArmor,
                                             aliveUnits, a8);
    }
    return stackCoeff;
}

// ============================================================================
// 9. sub_5F63D7 Ч getStackOrFortOwnerId
// ============================================================================
static game::CMidgardID* getStackOrFortOwnerId(game::IMidgardObjectMap* objectMap,
                                               const game::CMidgardID* groupId)
{
    using namespace game;
    const auto& fn = gameFunctions();
    CMidStack* stack = nullptr;
    CFortification* fort = nullptr;
    CMidRuin* ruin = nullptr;
    fn.getStackFortRuinForChange(objectMap, groupId, &stack, &fort, &ruin);
    if (stack)
        return &stack->subraceId;
    if (fort)
        return &fort->ownerId;
    return const_cast<CMidgardID*>(&emptyId);
}

// ============================================================================
// 10. sub_5DEE03 Ч computeFortificationReinforcements
// ============================================================================
static double computeFortificationReinforcements(game::IMidgardObjectMap* objectMap,
                                                 const game::CMidgardID* fortSubraceOrOwnerId,
                                                 const game::CMidgardID* targetGroupId,
                                                 char ignoreCityProtection,
                                                 const game::CMqPoint* centerPoint,
                                                 int aliveUnits,
                                                 char a7)
{
    using namespace game;
    const auto& fn = gameFunctions();
    const auto& planApi = CMidgardPlanApi::get();
    const auto& rttiTypes = RttiApi::rtti();
    const auto dynamicCast = RttiApi::get().dynamicCast;
    const auto& orderCats = OrderCategories::get();

    double maxStrength = 0.0;
    const CMidgardID* bestStackId = nullptr;
    double totalStrength = 0.0;

    CMidgardPlan* plan = fn.getMidgardPlan(objectMap);
    if (!plan)
        return 0.0;

    const int mapSize = plan->mapSize;
    const int minX = std::max(centerPoint->x - 10, 0);
    const int minY = std::max(centerPoint->y - 10, 0);
    const int maxX = std::min(centerPoint->x + 10, mapSize);
    const int maxY = std::min(centerPoint->y + 10, mapSize);

    IdType type = IdType::Stack;
    for (int y = minY; y != maxY; ++y) {
        for (int x = minX; x != maxX; ++x) {
            CMqPoint pos{x, y};
            const CMidgardID* stackId = planApi.getObjectId(plan, &pos, &type);
            if (!stackId)
                continue;
            IMidScenarioObject* obj = objectMap->vftable->findScenarioObjectById(objectMap,
                                                                                 stackId);
            CMidStack* stack = (CMidStack*)dynamicCast(obj, 0, rttiTypes.IMidScenarioObjectType,
                                                       rttiTypes.CMidStackType, 0);
            if (!stack)
                continue;
            if (fortSubraceOrOwnerId->value == stack->subraceId.value
                || stack->order.id == orderCats.stand->id)
                continue;
            const double strength = computeGroupStrength(objectMap, &stack->id,
                                                         ignoreCityProtection, &stack->group,
                                                         aliveUnits, nullptr, a7, 0);
            totalStrength += strength;
            if (maxStrength < strength) {
                maxStrength = strength;
                bestStackId = &stack->id;
            }
        }
    }
    if (bestStackId && targetGroupId && bestStackId->value == targetGroupId->value)
        return 0.0;
    return totalStrength;
}

// ============================================================================
// 11. sub_5DED63 Ч computeBothGroupsBattleStrengths
// ============================================================================
static double computeBothGroupsBattleStrengths(game::IMidgardObjectMap* objectMap,
                                               const game::CMidgardID* allyGroupId,
                                               game::CMidUnitGroup* allyGroup,
                                               const game::CMidgardID* enemyGroupId,
                                               game::CMidUnitGroup* enemyGroup,
                                               game::BattleMsgData* battleMsgData,
                                               const game::CMqPoint* centerPoint,
                                               char computeRuinBonus,
                                               char a9)
{
    using namespace game;
    const auto& groupApi = CMidUnitGroupApi::get();
    const int allyUnitCount = groupApi.getUnitsCount(allyGroup);
    const int enemyUnitCount = groupApi.getUnitsCount(enemyGroup);

    const double allyStrength = computeGroupStrength(objectMap, allyGroupId,
                                                     /*ignoreCity*/ 1, allyGroup, enemyUnitCount,
                                                     battleMsgData, 1, 0);
    const double enemyStrength = computeGroupStrength(objectMap, enemyGroupId,
                                                      /*ignoreCity*/ 0, enemyGroup, allyUnitCount,
                                                      battleMsgData, a9, 0);

    double ruinBonus = 0.0;
    if (computeRuinBonus) {
        const CMidgardID* fortOwnerOrSubraceId = getStackOrFortOwnerId(objectMap, allyGroupId);
        ruinBonus = computeFortificationReinforcements(objectMap, fortOwnerOrSubraceId,
                                                       enemyGroupId, 0, centerPoint, allyUnitCount,
                                                       a9);
    }
    return computeStrengthRatio(objectMap, enemyGroup, enemyStrength, allyGroup, allyStrength,
                                ruinBonus);
}

// ============================================================================
// 12. GetFortificationEntrancePoint + distance + sub_5DEF7E
// ============================================================================
game::CMqPoint getFortificationEntrancePoint(const game::CMqPoint* position,
                                             const game::CMqPoint* size)
{
    return game::CMqPoint{size->x + position->x - 1, position->y + size->y - 1};
}

game::CMqPoint getFortificationEntrancePointById(const game::CMidgardID* fortificationId,
                                                 const game::IMidgardObjectMap* objectMap)
{
    using namespace game;
    const auto& rttiTypes = RttiApi::rtti();
    const auto dynamicCast = RttiApi::get().dynamicCast;
    IMidScenarioObject* fortObj = objectMap->vftable->findScenarioObjectById(objectMap,
                                                                             fortificationId);
    CFortification* fortification = (CFortification*)dynamicCast(fortObj, 0,
                                                                 rttiTypes.IMidScenarioObjectType,
                                                                 rttiTypes.CFortificationType, 0);
    if (!fortification)
        return CMqPoint{0, 0};
    const CMqPoint* size = reinterpret_cast<const CMqPoint*>(&fortification->mapElement.sizeX);
    return getFortificationEntrancePoint(&fortification->mapElement.position, size);
}

double computeDistance(const game::CMqPoint* a, const game::CMqPoint* b)
{
    const int dx = a->x - b->x;
    const int dy = a->y - b->y;
    return std::sqrt(static_cast<double>(dx * dx + dy * dy));
}

static double sumAlliedStacksNearFort(game::IMidgardObjectMap* objectMap,
                                      const game::CMidgardID* fortSideId,
                                      const game::CMqPoint* fortEntrance,
                                      int aliveUnits,
                                      char a7)
{
    using namespace game;
    const auto& orderCats = OrderCategories::get();
    const auto& rttiTypes = RttiApi::rtti();
    const auto dynamicCast = RttiApi::get().dynamicCast;

    double total = 0.0;
    IteratorPtr iterator;
    IteratorPtr endIterator;
    objectMap->vftable->begin(objectMap, &iterator);
    objectMap->vftable->end(objectMap, &endIterator);
    IMidgardObjectMap::Iterator* it = iterator.data;
    IMidgardObjectMap::Iterator* end = endIterator.data;

    while (!it->vftable->end(it, end)) {
        const CMidgardID* stackId = it->vftable->getObjectId(it);
        IMidScenarioObject* obj = objectMap->vftable->findScenarioObjectById(objectMap, stackId);
        CMidStack* stack = (CMidStack*)dynamicCast(obj, 0, rttiTypes.IMidScenarioObjectType,
                                                   rttiTypes.CMidStackType, 0);
        if (stack && stack->subraceId.value == fortSideId->value
            && computeDistance(&stack->position, fortEntrance) < 8.0
            && stack->order.id != orderCats.stand->id
            && stack->orderTargetId.value == emptyId.value) {
            total += computeGroupStrength(objectMap, &stack->id,
                                          /*ignoreCity*/ 0, &stack->group, aliveUnits, nullptr, a7,
                                          0);
        }
        it->vftable->advance(it);
    }
    return total;
}

static double computeRuinAssaultCoefficient(game::IMidgardObjectMap* objectMap,
                                            game::CMidStack* stack,
                                            game::CFortification* fort,
                                            game::BattleMsgData* battleMsgData,
                                            char a5)
{
    using namespace game;
    const auto& groupApi = CMidUnitGroupApi::get();
    CMidUnitGroup* stackUnits = &stack->group;
    CMidUnitGroup* fortUnits = &fort->group;

    if (!canAnyAttackReach(objectMap, stackUnits, fortUnits))
        return 0.0;
    const int stackUnitsCount = groupApi.getUnitsCount(stackUnits);

    double defenderStrength = 0.0;
    int leaderUnitsCount = 0;

    const CMidgardID& fortLeaderId = *reinterpret_cast<const CMidgardID*>(
        reinterpret_cast<const char*>(fort) + 140);
    if (fortLeaderId.value != emptyId.value) {
        CMidStack* leaderStack = getStack(objectMap, &fortLeaderId);
        if (leaderStack) {
            defenderStrength = computeGroupStrength(objectMap, &leaderStack->id,
                                                    /*ignoreCity*/ 0, &leaderStack->group,
                                                    stackUnitsCount, battleMsgData, a5, 0);
            leaderUnitsCount = groupApi.getUnitsCount(&leaderStack->group);
        }
    }
    defenderStrength += computeGroupStrength(objectMap, &fort->id,
                                             /*ignoreCity*/ 0, fortUnits, stackUnitsCount,
                                             battleMsgData, a5, 0);
    if (leaderUnitsCount == 0)
        leaderUnitsCount = groupApi.getUnitsCount(fortUnits);

    const double attackerStrength = computeGroupStrength(objectMap, &stack->id,
                                                         /*ignoreCity*/ 1, stackUnits,
                                                         leaderUnitsCount, battleMsgData, 1, 0);

    const CMqPoint stackPos = stack->position;
    const CMqPoint fortEntrance = getFortificationEntrancePointById(&fort->id, objectMap);
    if (computeDistance(&stackPos, &fortEntrance) > 10.0) {
        const CMidgardID* fortSideId = getStackOrFortOwnerId(objectMap, &fort->id);
        defenderStrength += sumAlliedStacksNearFort(objectMap, fortSideId, &fortEntrance,
                                                    stackUnitsCount, 0);
    }

    const double ratio = attackerStrength / defenderStrength * 0.5;
    return ratio >= 1.0 ? 1.0 : ratio;
}

// ============================================================================
// 13. sub_5CFC1A Ч prepareDefenderGroups
// ============================================================================
static double prepareDefenderGroups(game::IMidgardObjectMap* objectMap,
                                    game::BattleMsgData* battleMsgData,
                                    game::CMidgardID* allyGroupId,
                                    game::CMidUnitGroup* allyGroup,
                                    game::CMidgardID* enemyGroupId,
                                    game::CMidUnitGroup* enemyGroup)
{
    using namespace game;
    const auto& idApi = CMidgardIDApi::get();
    const auto& rttiTypes = RttiApi::rtti();
    const auto dynamicCast = RttiApi::get().dynamicCast;

    const IdType allyType = idApi.getType(allyGroupId);
    const IdType enemyType = idApi.getType(enemyGroupId);

    if (allyType != IdType::Stack || enemyType != IdType::Ruin) {
        return computeBothGroupsBattleStrengths(objectMap, allyGroupId, allyGroup, enemyGroupId,
                                                enemyGroup, battleMsgData,
                                                /*centerPoint*/ nullptr,
                                                /*computeRuinBonus*/ 0, /*a9*/ 1);
    }

    IMidScenarioObject* enemyObj = objectMap->vftable->findScenarioObjectById(objectMap,
                                                                              enemyGroupId);
    CFortification* fort = (CFortification*)dynamicCast(enemyObj, 0,
                                                        rttiTypes.IMidScenarioObjectType,
                                                        rttiTypes.CFortificationType, 0);
    IMidScenarioObject* allyObj = objectMap->vftable->findScenarioObjectById(objectMap,
                                                                             allyGroupId);
    CMidStack* stack = (CMidStack*)dynamicCast(allyObj, 0, rttiTypes.IMidScenarioObjectType,
                                               rttiTypes.CMidStackType, 0);
    return computeRuinAssaultCoefficient(objectMap, stack, fort, battleMsgData, 1);
}

// ============================================================================
// 14. IsStackHaveMovement / IsGroupHasLessThanTwoUnitsAlive / CheckGroupBattleCondition
// ============================================================================
static bool isStackHaveMovement(game::IMidgardObjectMap* objectMap, game::CMidgardID* stackId)
{
    using namespace game;
    const auto& rttiTypes = RttiApi::rtti();
    const auto dynamicCast = RttiApi::get().dynamicCast;
    IMidScenarioObject* obj = objectMap->vftable->findScenarioObjectById(objectMap, stackId);
    CMidStack* stack = (CMidStack*)dynamicCast(obj, 0, rttiTypes.IMidScenarioObjectType,
                                               rttiTypes.CMidStackType, 0);
    return stack && stack->movement > 0;
}

static bool isGroupHasLessThanTwoUnitsAlive(game::IMidgardObjectMap* objectMap,
                                            game::BattleMsgData* battleMsgData,
                                            game::CMidUnitGroup* group,
                                            char checkNonBattlingUnits)
{
    using namespace game;
    const auto& groupApi = CMidUnitGroupApi::get();
    const auto& battleApi = BattleMsgDataApi::get();
    const auto& fn = gameFunctions();

    const int unitsTotal = groupApi.getUnitsCount(group);
    if (unitsTotal <= 0)
        return true;
    int aliveCount = 0;
    for (int index = 0; index < unitsTotal; ++index) {
        const CMidgardID unitId = *groupApi.getUnitId(group, index);
        if (!checkNonBattlingUnits
            && (battleApi.getUnitStatus(battleMsgData, &unitId, BattleStatus::Retreated)
                || battleApi.getUnitStatus(battleMsgData, &unitId, BattleStatus::Hidden)))
            continue;
        CMidUnit* unit = fn.findUnitById(objectMap, &unitId);
        if (!unit || unit->currentHp <= 0)
            continue;
        if (aliveCount > 0)
            return false;
        ++aliveCount;
    }
    return true;
}

static game::BattleAction checkGroupBattleCondition(game::IMidgardObjectMap* objectMap,
                                                    game::CMidgardID* unitId,
                                                    game::CMidUnitGroup* group,
                                                    game::BattleMsgData* battleMsgData,
                                                    game::BattleAction* groupBattleCondition)
{
    using namespace game;
    const auto& battleApi = BattleMsgDataApi::get();
    const auto& groupApi = CMidUnitGroupApi::get();
    const auto& fn = gameFunctions();

    const int unitPosition = groupApi.getUnitPosition(group, unitId);
    bool mustRetreat = (unitPosition % 2) == 1;
    if (!mustRetreat) {
        CMidUnit* unit = fn.findUnitById(objectMap, unitId);
        if (unit) {
            IUsUnit* origImpl = getUnitOrigImpl(unit);
            mustRetreat = fn.castUnitImplToStackLeader(origImpl) != nullptr;
        }
    }
    if (mustRetreat) {
        *groupBattleCondition = BattleAction::Retreat;
        return *groupBattleCondition;
    }

    for (int pos = 0; pos < 6; pos += 2) {
        const CMidgardID frontUnitId = *groupApi.getUnitIdByPosition(group, pos);
        if (frontUnitId != emptyId && frontUnitId != *unitId
            && battleApi.getUnitStatus(battleMsgData, &frontUnitId, BattleStatus::Defend)
            && !battleApi.getUnitStatus(battleMsgData, &frontUnitId, BattleStatus::Dead)) {
            *groupBattleCondition = BattleAction::Retreat;
            return *groupBattleCondition;
        }
    }

    const bool lessThanTwoAlive = isGroupHasLessThanTwoUnitsAlive(objectMap, battleMsgData, group,
                                                                  0);
    *groupBattleCondition = lessThanTwoAlive ? BattleAction::Retreat : BattleAction::Defend;
    return *groupBattleCondition;
}

// ============================================================================
// 15. sub_5D3B1C Ч aiChoosePreRetreatSetup
// ============================================================================
static char aiChoosePreRetreatSetup(game::BattleMsgData* battleMsgData,
                                    game::IMidgardObjectMap* objectMap,
                                    game::Set<game::BattleAction>* possibleActions,
                                    game::CMidgardID* unitId,
                                    game::CMidgardID* allyGroupId,
                                    game::CMidgardID* enemyGroupId,
                                    game::CMidUnitGroup* allyGroup,
                                    game::CMidUnitGroup* enemyGroup,
                                    int isAttacker,
                                    double damageEstimate,
                                    game::BattleAction* battleAction,
                                    game::CMidgardID* targetUnitId,
                                    game::CMidgardID* attackerUnitId)
{
    using namespace game;
    const auto& battleApi = BattleMsgDataApi::get();
    const auto& fn = gameFunctions();

    static constexpr double kCoverRetreatThreshold = 0.3;

    if (battleMsgData->currentRound < 1)
        return 0;
    const bool isAttackerBool = (isAttacker != 0);

    const RetreatStatus initialStatus = battleApi.getRetreatStatus(battleMsgData, isAttackerBool);

    if (initialStatus == RetreatStatus::NoRetreat) {
        if (!battleApi.isRetreatDecisionWasMade(battleMsgData) && !isAttackerBool) {
            if (damageEstimate < kCoverRetreatThreshold
                && !isStackHaveMovement(objectMap, enemyGroupId)
                && fn.canRetreat(objectMap, possibleActions, unitId, allyGroupId, battleMsgData, 0,
                                 0)) {
                battleApi.setRetreatStatus(battleMsgData, false, RetreatStatus::CoverAndRetreat);
            }
            battleApi.setRetreatDecisionWasMade(battleMsgData);
        }
        if (battleApi.getRetreatStatus(battleMsgData, isAttackerBool) == RetreatStatus::NoRetreat
            && fn.canRetreat(objectMap, possibleActions, unitId, allyGroupId, battleMsgData, 1, 1)
            && !fn.groupHasVulnerableTarget(objectMap, battleMsgData, allyGroup, enemyGroup)) {
            battleApi.setRetreatStatus(battleMsgData, isAttackerBool, RetreatStatus::FullRetreat);
        }
    }

    const RetreatStatus status = battleApi.getRetreatStatus(battleMsgData, isAttackerBool);

    if (status == RetreatStatus::FullRetreat) {
        *attackerUnitId = *unitId;
        *targetUnitId = *unitId;
        *battleAction = BattleAction::Retreat;
        return 1;
    }
    if (status == RetreatStatus::CoverAndRetreat) {
        *attackerUnitId = *unitId;
        *targetUnitId = *unitId;
        checkGroupBattleCondition(objectMap, unitId, allyGroup, battleMsgData, battleAction);
        return 1;
    }
    return 0;
}

// ============================================================================
// 16. sub_5CFE98 Ч findBestDamageTarget
// ============================================================================
static bool willDieFromDots(const game::BattleMsgData* battleMsgData,
                            const game::CMidgardID* unitId)
{
    using namespace game;
    const auto& battleApi = BattleMsgDataApi::get();

    const UnitInfo* info = battleApi.getUnitInfoById(battleMsgData, unitId);
    if (!info || info->unitHp == 0)
        return false; // мЄртвых не считаем Ч это работа native

    int dot = 0;
    if (battleApi.getUnitStatus(battleMsgData, unitId, BattleStatus::Poison))
        dot += info->poisonAppliedDamage;
    if (battleApi.getUnitStatus(battleMsgData, unitId, BattleStatus::Blister))
        dot += info->blisterAppliedDamage;
    if (battleApi.getUnitStatus(battleMsgData, unitId, BattleStatus::Frostbite))
        dot += info->frostbiteAppliedDamage;

    return dot > 0 && static_cast<int>(info->unitHp) <= dot;
}

static int findBestDamageTarget(const game::IMidgardObjectMap* objectMap,
                                const game::BattleMsgData* battleMsgData,
                                int estimatedDamage,
                                const game::CMidUnitGroup* defenderGroup,
                                const game::TargetSet* attackTargets,
                                const game::LAttackSource* attackSource)
{
    using namespace game;
    const auto& battleApi = BattleMsgDataApi::get();
    const auto& groupApi = CMidUnitGroupApi::get();
    const auto& fn = gameFunctions();
    const auto& immuneCats = ImmuneCategories::get();

    int bestPriority = 0;
    int bestTargetId = emptyId.value;

    for (auto it = attackTargets->begin(); it != attackTargets->end(); ++it) {
        const int position = *it;
        if (position < 0)
            continue;
        const CMidgardID targetId = *groupApi.getUnitIdByPosition(defenderGroup, position);

        if (battleApi.getUnitStatus(battleMsgData, &targetId, BattleStatus::Summon))
            continue;
        CMidUnit* target = fn.findUnitById(objectMap, &targetId);
        if (!target)
            continue;
        const int targetHp = target->currentHp;
        if (targetHp <= 0 || targetHp > estimatedDamage)
            continue;
        if (fn.computeUnitEffectiveHpForAi(objectMap, target, battleMsgData) > estimatedDamage)
            continue;

        IUsSoldier* soldier = fn.castUnitImplToSoldier(target->unitImpl);
        if (!soldier)
            continue;

        int priority = fn.computeTargetUnitAiPriority(objectMap, &targetId, battleMsgData,
                                                      estimatedDamage);

        const LImmuneCat* immuneBySource = soldier->vftable->getImmuneByAttackSource(soldier,
                                                                                     attackSource);
        if (immuneBySource->id == immuneCats.once->id
            && battleApi.isUnitAttackSourceWardRemoved(battleMsgData, &targetId, attackSource)) {
            priority = static_cast<int>(priority * 0.5f);
        }

        // DoT-doomed ? очень низкий приоритет (~1%).
        // max(1, Е) гарантирует, что цель ещЄ может быть выбрана, если это
        // единственный killable-кандидат (fallback native-пути всЄ равно еЄ подхватит).
        if (willDieFromDots(battleMsgData, &targetId)) {
            priority = std::max(1, priority / 100);
        }

        if (priority > bestPriority && immuneBySource->id != immuneCats.always->id) {
            bestPriority = priority;
            bestTargetId = targetId.value;
        }
    }
    return bestTargetId;
}

// ============================================================================
// 17. sub_5CF9E6 / sub_5D3A9D Ч use item / attack checks
// ============================================================================
static bool canUseItemAction(const game::CMidgardID* bestDamageTarget,
                             game::Set<game::BattleAction>* possibleActions,
                             const game::TargetSet* item1Targets,
                             const game::TargetSet* item2Targets)
{
    using namespace game;
    if (bestDamageTarget->value != emptyId.value)
        return false;
    const auto* actions = reinterpret_cast<const Set<int>*>(possibleActions);
    const int useItem = static_cast<int>(BattleAction::UseItem);
    bool has = false;
    for (auto it = actions->begin(); it != actions->end(); ++it) {
        if (*it == useItem) {
            has = true;
            break;
        }
    }
    if (!has)
        return false;
    return item1Targets->length != 0 || item2Targets->length != 0;
}

static bool hasAttackAction(game::Set<game::BattleAction>* possibleActions)
{
    using namespace game;
    const auto* actions = reinterpret_cast<const Set<int>*>(possibleActions);
    const int attack = static_cast<int>(BattleAction::Attack);
    for (auto it = actions->begin(); it != actions->end(); ++it) {
        if (*it == attack)
            return true;
    }
    return false;
}

// ============================================================================
// 18. sub_5D10F9 / sub_5D34FD / sub_5D3562 / sub_5D336A / sub_5D14DE / sub_5D125D / sub_5D1172 /
// sub_5D0FA2 Ч UseItem
// ============================================================================
static int itemPotency(game::CMidItem* item)
{
    using namespace game;
    if (!item)
        return 0;
    GlobalData** globalData = GlobalDataApi::get().getGlobalData();
    if (!globalData || !*globalData)
        return 0;
    const IItem* itemBase = (const IItem*)GlobalDataApi::get()
                                .findItemById((*globalData)->itemTypes, &item->globalItemId);
    if (!itemBase)
        return 0;
    const LItemCategory* cat = itemBase->vftable->getCategory(itemBase);
    if (!cat)
        return 0;
    const auto& cats = ItemCategories::get();
    if (cat->id == cats.talisman->id)
        return 4;
    if (cat->id == cats.orb->id)
        return 3;
    if (cat->id == cats.potionRevive->id)
        return 2;
    if (cat->id == cats.potionHeal->id)
        return 1;
    return 0;
}

static bool isWoundedEnoughForHeal(const game::IMidgardObjectMap* objectMap,
                                   const game::CMidgardID* unitId)
{
    using namespace game;
    const auto& fn = gameFunctions();
    const auto& unitApi = CMidUnitApi::get();
    CMidUnit* unit = fn.findUnitById(objectMap, unitId);
    if (!unit)
        return false;
    const int hpMax = unitApi.getHpMax(unit);
    if (hpMax <= 0)
        return false;
    return (static_cast<double>(unit->currentHp) / hpMax) <= 0.5;
}

static void fillItemAttackTargets(game::TargetSet* result,
                                  const game::IMidgardObjectMap* objectMap,
                                  const game::IAttack* attack,
                                  const game::CMidUnitGroup* targetGroup,
                                  const game::TargetSet* sourceTargets)
{
    using namespace game;
    const auto& intSetApi = IntSetApi::get();
    const auto& groupApi = CMidUnitGroupApi::get();
    const auto& classCats = AttackClassCategories::get();
    LAttackClass* attackClass = attack->vftable->getAttackClass(attack);

    auto push = [&intSetApi, result](int pos) {
        Pair<IntSetIterator, bool> tmp{};
        intSetApi.insert(reinterpret_cast<IntSet*>(result), &tmp, &pos);
    };

    if (attackClass->id == classCats.summon->id) {
        for (auto it = sourceTargets->begin(); it != sourceTargets->end(); ++it)
            if ((*it % 2) == 0)
                push(*it);
    } else if (attackClass->id == classCats.heal->id) {
        for (auto it = sourceTargets->begin(); it != sourceTargets->end(); ++it) {
            const CMidgardID tgt = *groupApi.getUnitIdByPosition(targetGroup, *it);
            if (isWoundedEnoughForHeal(objectMap, &tgt))
                push(*it);
        }
    } else if (result != sourceTargets) {
        intSetApi.clear(reinterpret_cast<IntSet*>(result));
        for (auto it = sourceTargets->begin(); it != sourceTargets->end(); ++it)
            push(*it);
    }
}

static void fillConsumableTargets(game::TargetSet* result,
                                  game::IMidgardObjectMap* objectMap,
                                  const game::CMidgardID* itemId,
                                  game::CMidUnitGroup* targetGroup,
                                  const game::TargetSet* sourceTargets)
{
    using namespace game;
    const auto& intSetApi = IntSetApi::get();
    const auto& groupApi = CMidUnitGroupApi::get();
    const auto& globalApi = GlobalDataApi::get();
    const auto& itemCats = ItemCategories::get();

    IMidScenarioObject* itemObj = objectMap->vftable->findScenarioObjectById(objectMap, itemId);
    const CMidItem* item = (const CMidItem*)itemObj;
    if (!item)
        return;
    GlobalData** globalData = globalApi.getGlobalData();
    if (!globalData || !*globalData)
        return;
    const IItem* itemBase = (const IItem*)globalApi.findItemById((*globalData)->itemTypes,
                                                                 &item->globalItemId);
    if (!itemBase)
        return;
    const LItemCategory* cat = itemBase->vftable->getCategory(itemBase);
    if (!cat)
        return;

    auto push = [&intSetApi, result](int pos) {
        Pair<IntSetIterator, bool> tmp{};
        intSetApi.insert(reinterpret_cast<IntSet*>(result), &tmp, &pos);
    };

    if (cat->id == itemCats.potionRevive->id) {
        for (auto it = sourceTargets->begin(); it != sourceTargets->end(); ++it)
            if ((*it % 2) == 1)
                push(*it);
    } else if (cat->id == itemCats.potionHeal->id) {
        for (auto it = sourceTargets->begin(); it != sourceTargets->end(); ++it) {
            const CMidgardID tgt = *groupApi.getUnitIdByPosition(targetGroup, *it);
            if (isWoundedEnoughForHeal(objectMap, &tgt))
                push(*it);
        }
    } else if (result != sourceTargets) {
        intSetApi.clear(reinterpret_cast<IntSet*>(result));
        for (auto it = sourceTargets->begin(); it != sourceTargets->end(); ++it)
            push(*it);
    }
}

static bool findReviveTarget(const game::IMidgardObjectMap* objectMap,
                             const game::CMidUnitGroup* targetGroup,
                             const game::TargetSet* targets,
                             game::CMidgardID* targetUnitId)
{
    using namespace game;
    const auto& groupApi = CMidUnitGroupApi::get();
    const auto& unitApi = CMidUnitApi::get();
    const auto& fn = gameFunctions();

    CMidUnit* bestDead = nullptr;
    int bestDeadXp = 0;
    CMidUnit* bestWounded = nullptr;
    double bestHpRatio = 1.0;

    for (auto it = targets->begin(); it != targets->end(); ++it) {
        const CMidgardID tid = *groupApi.getUnitIdByPosition(targetGroup, *it);
        CMidUnit* unit = fn.findUnitById(objectMap, &tid);
        if (!unit)
            continue;
        if (unit->currentHp > 0) {
            if (bestDead)
                continue;
            const int hpMax = unitApi.getHpMax(unit);
            if (hpMax <= 0)
                continue;
            const double ratio = static_cast<double>(unit->currentHp) / hpMax;
            if (ratio < bestHpRatio) {
                bestHpRatio = ratio;
                bestWounded = unit;
            }
        } else {
            IUsSoldier* s = fn.castUnitImplToSoldier(unit->unitImpl);
            if (!s)
                continue;
            const int xp = s->vftable->getXpKilled(s);
            if (xp > bestDeadXp) {
                bestDeadXp = xp;
                bestDead = unit;
            }
        }
    }
    CMidUnit* chosen = bestDead ? bestDead : bestWounded;
    if (!chosen)
        return false;
    *targetUnitId = chosen->id;
    return true;
}

static char chooseConsumableTarget(game::IMidgardObjectMap* objectMap,
                                   const game::CMidgardID* itemId,
                                   game::BattleMsgData* battleMsgData,
                                   game::CMidUnitGroup* targetGroup,
                                   game::TargetSet* filteredTargets,
                                   game::CMidgardID* targetUnitId)
{
    using namespace game;
    const auto& battleApi = BattleMsgDataApi::get();
    const auto& globalApi = GlobalDataApi::get();
    const auto& itemCats = ItemCategories::get();

    IMidScenarioObject* itemObj = objectMap->vftable->findScenarioObjectById(objectMap, itemId);
    const CMidItem* item = (const CMidItem*)itemObj;
    if (!item)
        return 0;
    GlobalData** globalData = globalApi.getGlobalData();
    if (!globalData || !*globalData)
        return 0;
    const IItem* itemBase = (const IItem*)globalApi.findItemById((*globalData)->itemTypes,
                                                                 &item->globalItemId);
    if (!itemBase)
        return 0;
    const LItemCategory* cat = itemBase->vftable->getCategory(itemBase);
    if (!cat)
        return 0;

    if (cat->id == itemCats.potionHeal->id)
        return (char)battleApi.findHealAttackTarget(objectMap, battleMsgData, targetGroup,
                                                    filteredTargets, targetUnitId);
    if (cat->id == itemCats.potionRevive->id)
        return (char)findReviveTarget(objectMap, targetGroup, filteredTargets, targetUnitId);
    return 0;
}

static char applyItemToBestTarget(game::IMidgardObjectMap* objectMap,
                                  game::CMidUnit* unit,
                                  const game::CMidgardID* itemId,
                                  const game::CMidgardID* targetGroupId,
                                  const game::TargetSet* targets,
                                  game::BattleMsgData* battleMsgData,
                                  game::CMidgardID* targetUnitId,
                                  game::CMidgardID* attackerUnitId)
{
    using namespace game;
    const auto& fn = gameFunctions();
    const auto& intSetApi = IntSetApi::get();
    const auto& battleApi = BattleMsgDataApi::get();
    if (targets->length == 0)
        return 0;

    *attackerUnitId = *itemId;
    CMidUnitGroup* group = fn.getStackFortRuinGroup(nullptr, objectMap, targetGroupId);
    IAttack* attack = fn.getAttackById(objectMap, itemId, 1, true);

    TargetSet filteredTargets;
    intSetApi.constructor(reinterpret_cast<IntSet*>(&filteredTargets));
    char result = 0;
    if (attack) {
        fillItemAttackTargets(&filteredTargets, objectMap, attack, group, targets);
        if (filteredTargets.length != 0)
            result = (char)battleApi.findAttackTarget(objectMap, itemId, attack, group,
                                                      &filteredTargets, battleMsgData,
                                                      targetUnitId);
    } else {
        fillConsumableTargets(&filteredTargets, objectMap, itemId, group, targets);
        if (filteredTargets.length != 0)
            result = chooseConsumableTarget(objectMap, itemId, battleMsgData, group,
                                            &filteredTargets, targetUnitId);
    }
    intSetApi.destructor(reinterpret_cast<IntSet*>(&filteredTargets));
    return result;
}

static char chooseUseItemTarget(game::IMidgardObjectMap* objectMap,
                                game::CMidUnit* unit,
                                game::CMidgardID* allyGroupId,
                                const game::CMidgardID* item1TargetGroupId,
                                const game::TargetSet* item1Targets,
                                const game::CMidgardID* item2TargetGroupId,
                                const game::TargetSet* item2Targets,
                                game::BattleMsgData* battleMsgData,
                                game::CMidgardID* targetUnitId,
                                game::CMidgardID* attackerUnitId)
{
    using namespace game;
    const auto& rttiTypes = RttiApi::rtti();
    const auto dynamicCast = RttiApi::get().dynamicCast;

    IMidScenarioObject* stackObj = objectMap->vftable->findScenarioObjectById(objectMap,
                                                                              allyGroupId);
    CMidStack* stack = (CMidStack*)dynamicCast(stackObj, 0, rttiTypes.IMidScenarioObjectType,
                                               rttiTypes.CMidStackType, 0);
    if (!stack)
        return 0;

    const CMidgardID item1Id = stack->leaderEquippedItems.bgn[EquippedItemIdx::Battle1];
    const CMidgardID item2Id = stack->leaderEquippedItems.bgn[EquippedItemIdx::Battle2];
    CMidItem* item1 = (CMidItem*)objectMap->vftable->findScenarioObjectById(objectMap, &item1Id);
    CMidItem* item2 = (CMidItem*)objectMap->vftable->findScenarioObjectById(objectMap, &item2Id);

    const int eff1 = itemPotency(item1);
    const int eff2 = itemPotency(item2);

    if (eff1 < eff2) {
        if (eff2 > 0
            && applyItemToBestTarget(objectMap, unit, &item2Id, item2TargetGroupId, item2Targets,
                                     battleMsgData, targetUnitId, attackerUnitId))
            return 1;
        if (eff1 <= 0)
            return 0;
        return applyItemToBestTarget(objectMap, unit, &item1Id, item1TargetGroupId, item1Targets,
                                     battleMsgData, targetUnitId, attackerUnitId);
    }
    if (eff1 > 0
        && applyItemToBestTarget(objectMap, unit, &item1Id, item1TargetGroupId, item1Targets,
                                 battleMsgData, targetUnitId, attackerUnitId))
        return 1;
    if (eff2 > 0
        && applyItemToBestTarget(objectMap, unit, &item2Id, item2TargetGroupId, item2Targets,
                                 battleMsgData, targetUnitId, attackerUnitId))
        return 1;
    return 0;
}

// ============================================================================
// 19. sub_5CFD84 / sub_5D02D5 / sub_5CFA6C / sub_5CFB6C
// ============================================================================
static bool checkAllTargetsImmune(const game::IMidgardObjectMap* objectMap,
                                  const game::LAttackClass* attackClass,
                                  const game::LAttackSource* attackSource,
                                  const game::CMidUnitGroup* allyGroup,
                                  const game::CMidUnitGroup* targetGroup,
                                  const game::TargetSet* targets)
{
    using namespace game;
    const auto& groupApi = CMidUnitGroupApi::get();
    const auto& fn = gameFunctions();
    const auto& immuneCats = ImmuneCategories::get();
    if (allyGroup == targetGroup)
        return false;

    for (auto it = targets->begin(); it != targets->end(); ++it) {
        const int position = *it;
        if (position < 0)
            continue;
        const CMidgardID tid = *groupApi.getUnitIdByPosition(targetGroup, position);
        CMidUnit* target = fn.findUnitById(objectMap, &tid);
        if (!target)
            continue;
        IUsSoldier* soldier = fn.castUnitImplToSoldier(target->unitImpl);
        if (!soldier)
            continue;
        const LImmuneCat* immSrc = soldier->vftable->getImmuneByAttackSource(soldier, attackSource);
        const LImmuneCat* immCls = soldier->vftable->getImmuneByAttackClass(soldier, attackClass);
        if (immSrc->id != immuneCats.always->id && immCls->id != immuneCats.always->id)
            return false;
    }
    return true;
}

static bool isParalyzePetrifyPointless(const game::IMidgardObjectMap* objectMap,
                                       const game::LAttackClass* attackClass,
                                       game::BattleMsgData* battleMsgData,
                                       const game::CMidUnitGroup* group)
{
    using namespace game;
    const auto& fn = gameFunctions();
    const auto& classCats = AttackClassCategories::get();
    if (attackClass->id != classCats.paralyze->id && attackClass->id != classCats.petrify->id)
        return false;

    auto* objMapMut = const_cast<IMidgardObjectMap*>(objectMap);
    CMidgardID attackerGroupId = battleMsgData->attackerGroupId;
    CMidUnitGroup* group2 = fn.getStackFortRuinGroup(nullptr, objMapMut, &attackerGroupId);
    if (group2 == group) {
        CMidgardID defenderGroupId = battleMsgData->defenderGroupId;
        group2 = fn.getStackFortRuinGroup(nullptr, objMapMut, &defenderGroupId);
    }
    if (fn.groupHasVulnerableTarget(objMapMut, battleMsgData, group2, group))
        return false;
    return true;
}

static bool isPrimaryDamageWithNonDebuffSecondary(const game::IUsSoldier* soldier)
{
    using namespace game;
    const auto& classCats = AttackClassCategories::get();
    IAttack* primary = soldier->vftable->getAttackById(soldier);
    if (!primary)
        return false;
    const LAttackClass* pc = primary->vftable->getAttackClass(primary);
    if (!pc)
        return false;
    if (pc->id != classCats.damage->id && pc->id != classCats.drain->id
        && pc->id != classCats.drainOverflow->id)
        return false;
    IAttack* second = soldier->vftable->getSecondAttackById(soldier);
    if (!second)
        return true;
    const LAttackClass* sc = second->vftable->getAttackClass(second);
    if (!sc)
        return true;
    return sc->id == classCats.lowerDamage->id || sc->id == classCats.lowerInitiative->id
           || sc->id == classCats.damage->id || sc->id == classCats.drain->id
           || sc->id == classCats.drainOverflow->id;
}

static bool isDoppelgangerOnOtherGroup(const game::IUsSoldier* soldier,
                                       const game::CMidgardID* allyGroupId,
                                       const int* attackTargetGroupValue,
                                       game::LAttackReach* attackReach)
{
    using namespace game;
    const auto& classCats = AttackClassCategories::get();
    const auto& globalApi = GlobalDataApi::get();

    IAttack* primary = soldier->vftable->getAttackById(soldier);
    if (!primary)
        return false;
    const LAttackClass* pc = primary->vftable->getAttackClass(primary);
    if (!pc || pc->id != classCats.doppelganger->id)
        return false;
    if (*attackTargetGroupValue == allyGroupId->value)
        return false;

    const CMidgardID* altAttackId = primary->vftable->getAltAttackId(primary);
    if (!altAttackId)
        return false;
    GlobalData** globalData = globalApi.getGlobalData();
    if (!globalData || !*globalData || !(*globalData)->attacks)
        return false;

    IAttack* altAttack = (IAttack*)globalApi.findById((*globalData)->attacks, altAttackId);
    if (!altAttack)
        return false;
    LAttackReach* altReach = altAttack->vftable->getAttackReach(altAttack);
    if (altReach && altReach != attackReach) {
        attackReach->table = altReach->table;
        attackReach->id = altReach->id;
    }
    return true;
}

// ============================================================================
// 20. TryGetDamageOrDrainSecondAttack / GetTransformSelfAltAttackOrSecondAttack
// ============================================================================
static game::IAttack* tryGetDamageOrDrainAttack(const game::IUsSoldier* soldier)
{
    using namespace game;
    const auto& classCats = AttackClassCategories::get();
    IAttack* primary = soldier->vftable->getAttackById(soldier);
    if (!primary)
        return nullptr;
    const LAttackClass* cls = primary->vftable->getAttackClass(primary);
    if (!cls)
        return nullptr;
    if (cls->id == classCats.damage->id || cls->id == classCats.drain->id
        || cls->id == classCats.drainOverflow->id)
        return soldier->vftable->getSecondAttackById(soldier);
    return primary;
}

static game::IAttack* getTransformSelfAltAttackOrSecondAttack(const game::IUsSoldier* soldier,
                                                              game::IAttack* attack)
{
    using namespace game;
    const auto& classCats = AttackClassCategories::get();
    const auto& globalApi = GlobalDataApi::get();
    IAttack* primary = soldier->vftable->getAttackById(soldier);
    if (!primary)
        return nullptr;
    const LAttackClass* pc = primary->vftable->getAttackClass(primary);
    if (!pc)
        return nullptr;
    if (pc->id == classCats.transformSelf->id) {
        const CMidgardID* altId = primary->vftable->getAltAttackId(primary);
        if (!altId)
            return nullptr;
        GlobalData** globalData = globalApi.getGlobalData();
        if (!globalData || !*globalData || !(*globalData)->attacks)
            return nullptr;
        return (IAttack*)globalApi.findById((*globalData)->attacks, altId);
    }
    if (primary == attack)
        return soldier->vftable->getSecondAttackById(soldier);
    return primary;
}

// ============================================================================
// 21. sub_5D36BF Ч chooseAltAttackTarget
// ============================================================================
static char chooseAltAttackTarget(const game::IMidgardObjectMap* objectMap,
                                  const game::CMidgardID* unitId,
                                  int estimatedDamage,
                                  game::IAttack* secondAttack,
                                  game::IAttack* altAttack,
                                  const game::CMidUnitGroup* targetGroup,
                                  const game::TargetSet* attackTargets,
                                  game::BattleMsgData* battleMsgData,
                                  game::CMidgardID* targetUnitId)
{
    using namespace game;
    const auto& battleApi = BattleMsgDataApi::get();
    const auto& fn = gameFunctions();
    const auto& classCats = AttackClassCategories::get();
    const auto& reachCats = AttackReachCategories::get();

    if (battleApi.findAttackTarget(objectMap, unitId, secondAttack, targetGroup, attackTargets,
                                   battleMsgData, targetUnitId))
        return 1;
    if (!altAttack)
        return 0;

    const LAttackClass* altClass = altAttack->vftable->getAttackClass(altAttack);
    if (!altClass)
        return 0;

    if (altClass->id != classCats.damage->id && altClass->id != classCats.drain->id
        && altClass->id != classCats.drainOverflow->id)
        return (char)battleApi.findAttackTarget(objectMap, unitId, altAttack, targetGroup,
                                                attackTargets, battleMsgData, targetUnitId);

    LAttackReach* altReach = altAttack->vftable->getAttackReach(altAttack);
    if (altReach->id != reachCats.all->id)
        return (char)battleApi.findDamageAttackTargetWithNonAllReach(objectMap, altAttack,
                                                                     estimatedDamage, targetGroup,
                                                                     attackTargets, battleMsgData,
                                                                     targetUnitId);

    auto* objMapMut = const_cast<IMidgardObjectMap*>(objectMap);
    CMidgardID attackerGroupId = battleApi.isUnitAttacker(battleMsgData, unitId)
                                     ? battleMsgData->attackerGroupId
                                     : battleMsgData->defenderGroupId;
    CMidUnitGroup* attackerGroup = fn.getStackFortRuinGroup(nullptr, objMapMut, &attackerGroupId);
    const LAttackSource* altSource = altAttack->vftable->getAttackSource(altAttack);
    if (checkAllTargetsImmune(objMapMut, altClass, altSource, attackerGroup, targetGroup,
                              attackTargets))
        return 0;
    return (char)battleApi.findAttackTargetWithAllReach(targetUnitId, targetGroup, attackTargets);
}

// ============================================================================
// 22. sub_5CF388 Ч aiChooseBattleActionHooked
// ============================================================================
static bool isDoppelgangerTargetValid(game::IMidgardObjectMap* objectMap,
                                      const game::BattleMsgData* battleMsgData,
                                      const game::CMidgardID* attackUnitId,
                                      const game::CMidgardID* targetUnitId,
                                      const game::IAttack* doppelgangerAttack)
{
    using namespace game;
    const auto& battleApi = BattleMsgDataApi::get();
    const auto& fn = gameFunctions();
    const auto& classCats = AttackClassCategories::get();
    const auto& immuneCats = ImmuneCategories::get();

    if (battleApi.getUnitStatus(battleMsgData, targetUnitId, BattleStatus::Dead))
        return false;
    if (battleApi.getUnitStatus(battleMsgData, targetUnitId, BattleStatus::TransformDoppelganger))
        return false;

    CMidUnit* attackUnit = fn.findUnitById(objectMap, attackUnitId);
    CMidUnit* targetUnit = fn.findUnitById(objectMap, targetUnitId);
    if (!attackUnit || !targetUnit)
        return false;

    const IUsUnit* targetImpl = targetUnit->unitImpl;
    const LUnitCategory* cat = targetImpl->vftable->getCategory(targetImpl);
    if (cat->id == UnitId::Illusion || cat->id == UnitId::Guardian)
        return false;

    IUsSoldier* targetSoldier = fn.castUnitImplToSoldier(targetImpl);
    IUsSoldier* attackSoldier = fn.castUnitImplToSoldier(attackUnit->unitImpl);
    if (!targetSoldier || !attackSoldier)
        return false;

    if (targetSoldier->vftable->getSizeSmall(targetSoldier)
        != attackSoldier->vftable->getSizeSmall(attackSoldier))
        return false;

    IAttack* tgtPrimary = targetSoldier->vftable->getAttackById(targetSoldier);
    if (tgtPrimary && tgtPrimary->vftable->getAttackClass(tgtPrimary)
        && tgtPrimary->vftable->getAttackClass(tgtPrimary)->id == classCats.doppelganger->id)
        return false;

    const bool sameSide = (battleApi.isUnitAttacker(battleMsgData, attackUnitId)
                           == battleApi.isUnitAttacker(battleMsgData, targetUnitId));
    const bool respectImmunity = sameSide ? gameSettings().doppelgangerRespectsAllyImmunity
                                          : gameSettings().doppelgangerRespectsEnemyImmunity;
    if (respectImmunity) {
        const LAttackSource* src = doppelgangerAttack->vftable->getAttackSource(doppelgangerAttack);
        const LAttackClass* cls = doppelgangerAttack->vftable->getAttackClass(doppelgangerAttack);
        const LImmuneCat* immSrc = targetSoldier->vftable->getImmuneByAttackSource(targetSoldier,
                                                                                   src);
        const LImmuneCat* immCls = targetSoldier->vftable->getImmuneByAttackClass(targetSoldier,
                                                                                  cls);
        if (immSrc->id == immuneCats.always->id || immCls->id == immuneCats.always->id)
            return false;
    }
    return true;
}

static bool trySecondaryDoppelgangerTarget(game::IMidgardObjectMap* objectMap,
                                           game::BattleMsgData* battleMsgData,
                                           const game::CMidgardID* unitId,
                                           game::IAttack* doppelgangerAttack,
                                           const game::CMidUnitGroup* targetGroup,
                                           const game::TargetSet* attackTargets,
                                           game::CMidgardID* targetUnitId)
{
    using namespace game;
    const auto& battleApi = BattleMsgDataApi::get();
    const auto& groupApi = CMidUnitGroupApi::get();
    const auto& fn = gameFunctions();
    const auto& intSetApi = IntSetApi::get();

    auto* objMapMut = const_cast<IMidgardObjectMap*>(objectMap);

    CMidgardID attackerGroupId = battleApi.isUnitAttacker(battleMsgData, unitId)
                                     ? battleMsgData->attackerGroupId
                                     : battleMsgData->defenderGroupId;
    CMidgardID defenderGroupId = battleApi.isUnitAttacker(battleMsgData, unitId)
                                     ? battleMsgData->defenderGroupId
                                     : battleMsgData->attackerGroupId;
    CMidUnitGroup* attackerGroup = fn.getStackFortRuinGroup(nullptr, objMapMut, &attackerGroupId);
    CMidUnitGroup* defenderGroup = fn.getStackFortRuinGroup(nullptr, objMapMut, &defenderGroupId);
    CMidUnitGroup* oppGroup = (targetGroup == attackerGroup) ? defenderGroup : attackerGroup;

    TargetSet filtered;
    intSetApi.constructor(reinterpret_cast<IntSet*>(&filtered));

    for (auto it = attackTargets->begin(); it != attackTargets->end(); ++it) {
        const int pos = *it;
        CMidgardID targetId;
        if (pos >= 0) {
            if (!targetGroup)
                continue;
            targetId = *groupApi.getUnitIdByPosition(targetGroup, pos);
        } else {
            if (!oppGroup)
                continue;
            targetId = *groupApi.getUnitIdByPosition(oppGroup, -1 - pos);
        }
        if (targetId == emptyId || targetId == *unitId)
            continue;
        if (!isDoppelgangerTargetValid(objMapMut, battleMsgData, unitId, &targetId,
                                       doppelgangerAttack))
            continue;

        Pair<IntSetIterator, bool> tmp{};
        intSetApi.insert(reinterpret_cast<IntSet*>(&filtered), &tmp, &pos);
    }

    bool found = false;
    if (filtered.length > 0) {
        found = battleApi.findAttackTarget(objectMap, unitId, doppelgangerAttack, targetGroup,
                                           &filtered, battleMsgData, targetUnitId)
                != 0;
    }
    intSetApi.destructor(reinterpret_cast<IntSet*>(&filtered));
    return found;
}

static int getRawDamageOutput(const game::IUsSoldier* soldier,
                              const game::BattleMsgData* battleMsgData,
                              const game::CMidgardID* unitId)
{
    using namespace game;
    const auto& classCats = AttackClassCategories::get();

    IAttack* primary = soldier->vftable->getAttackById(soldier);
    if (!primary)
        return 0;

    IAttack* secondary = soldier->vftable->getSecondAttackById(soldier);
    if (secondary && secondary->vftable->getAttackClass(secondary)
        && secondary->vftable->getAttackClass(secondary)->id == classCats.doppelganger->id)
        return 0;

    const LAttackClass* cls = primary->vftable->getAttackClass(primary);
    if (!cls)
        return 0;

    if (cls->id != classCats.damage->id && cls->id != classCats.drain->id
        && cls->id != classCats.drainOverflow->id)
        return 0;

    const int qtyDamage = primary->vftable->getQtyDamage(primary);
    if (qtyDamage <= 0)
        return 0;

    int attackCount = 0;
    const BattleTurn* turns = battleMsgData->turnsOrder.patched;
    int n = static_cast<int>(TurnsOrderCountPatched);
    if (!turns) {
        turns = battleMsgData->turnsOrder.original;
        n = 13;
    }
    for (int i = 0; i < n; ++i) {
        if (turns[i].unitId == *unitId) {
            attackCount = static_cast<int>(turns[i].attackCount);
            break;
        }
    }
    if (attackCount <= 0)
        return 0;

    return qtyDamage * attackCount;
}

static bool isStrongestDamageDealer(const game::IMidgardObjectMap* objectMap,
                                    const game::BattleMsgData* battleMsgData,
                                    const game::CMidUnitGroup* allyGroup,
                                    const game::CMidgardID* unitId)
{
    using namespace game;
    const auto& groupApi = CMidUnitGroupApi::get();
    const auto& battleApi = BattleMsgDataApi::get();
    const auto& fn = gameFunctions();

    CMidUnit* myUnit = fn.findUnitById(objectMap, unitId);
    if (!myUnit)
        return false;
    IUsSoldier* mySoldier = fn.castUnitImplToSoldier(myUnit->unitImpl);
    if (!mySoldier)
        return false;

    const int myDamage = getRawDamageOutput(mySoldier, battleMsgData, unitId);
    if (myDamage <= 0)
        return false;

    const int allyCount = groupApi.getUnitsCount(allyGroup);
    for (int i = 0; i < allyCount; ++i) {
        const CMidgardID allyId = *groupApi.getUnitId(allyGroup, i);
        if (allyId == *unitId)
            continue;
        if (battleApi.getUnitStatus(battleMsgData, &allyId, BattleStatus::Dead))
            continue;
        if (battleApi.getUnitStatus(battleMsgData, &allyId, BattleStatus::Retreated))
            continue;
        if (battleApi.getUnitStatus(battleMsgData, &allyId, BattleStatus::Hidden))
            continue;

        CMidUnit* allyUnit = fn.findUnitById(objectMap, &allyId);
        if (!allyUnit)
            continue;
        IUsSoldier* allySoldier = fn.castUnitImplToSoldier(allyUnit->unitImpl);
        if (!allySoldier)
            continue;

        const int allyDamage = getRawDamageOutput(allySoldier, battleMsgData, &allyId);
        if (allyDamage > myDamage)
            return false;
        if (allyDamage == myDamage && allyId.value < unitId->value)
            return false;
    }
    return true;
}

static bool hasWaitAction(game::Set<game::BattleAction>* possibleActions)
{
    using namespace game;
    const auto* actions = reinterpret_cast<const Set<int>*>(possibleActions);
    const int wait = static_cast<int>(BattleAction::Wait);
    for (auto it = actions->begin(); it != actions->end(); ++it) {
        if (*it == wait)
            return true;
    }
    return false;
}

static bool hasBoostStatus(const game::BattleMsgData* battleMsgData, const game::CMidgardID* unitId)
{
    using namespace game;
    const auto& battleApi = BattleMsgDataApi::get();

    return battleApi.getUnitStatus(battleMsgData, unitId, BattleStatus::BoostDamageLvl1)
           || battleApi.getUnitStatus(battleMsgData, unitId, BattleStatus::BoostDamageLvl2)
           || battleApi.getUnitStatus(battleMsgData, unitId, BattleStatus::BoostDamageLvl3)
           || battleApi.getUnitStatus(battleMsgData, unitId, BattleStatus::BoostDamageLvl4)
           || battleApi.getUnitStatus(battleMsgData, unitId, BattleStatus::BoostDamageLong);
}

static game::CMidgardID findBoostAllyAfterUs(const game::IMidgardObjectMap* objectMap,
                                             const game::BattleMsgData* battleMsgData,
                                             const game::CMidUnitGroup* allyGroup,
                                             const game::CMidgardID* unitId)
{
    using namespace game;
    const auto& battleApi = BattleMsgDataApi::get();
    const auto& groupApi = CMidUnitGroupApi::get();
    const auto& classCats = AttackClassCategories::get();
    const auto& fn = gameFunctions();

    const BattleTurn* turns = battleMsgData->turnsOrder.patched;
    int count = static_cast<int>(TurnsOrderCountPatched);
    if (!turns) {
        turns = battleMsgData->turnsOrder.original;
        count = 13;
    }

    int myPos = -1;
    for (int i = 0; i < count; ++i) {
        if (turns[i].unitId == *unitId) {
            myPos = i;
            break;
        }
    }
    if (myPos < 0)
        return emptyId;

    const int allyCount = groupApi.getUnitsCount(allyGroup);
    for (int i = 0; i < allyCount; ++i) {
        const CMidgardID allyId = *groupApi.getUnitId(allyGroup, i);
        if (allyId == *unitId)
            continue;

        if (battleApi.getUnitStatus(battleMsgData, &allyId, BattleStatus::Dead))
            continue;
        if (battleApi.getUnitStatus(battleMsgData, &allyId, BattleStatus::Retreated))
            continue;
        if (battleApi.getUnitStatus(battleMsgData, &allyId, BattleStatus::Hidden))
            continue;
        int allyPos = -1;
        for (int t = 0; t < count; ++t) {
            if (turns[t].unitId == allyId) {
                allyPos = t;
                break;
            }
        }
        if (allyPos < 0 || allyPos <= myPos)
            continue;

        if (turns[allyPos].attackCount <= 0)
            continue;

        CMidUnit* allyUnit = fn.findUnitById(objectMap, &allyId);
        if (!allyUnit)
            continue;
        IUsSoldier* allySoldier = fn.castUnitImplToSoldier(allyUnit->unitImpl);
        if (!allySoldier)
            continue;

        auto isBoostAttack = [&classCats](IAttack* attack) -> bool {
            if (!attack)
                return false;
            const LAttackClass* cls = attack->vftable->getAttackClass(attack);
            return cls && cls->id == classCats.boostDamage->id;
        };

        IAttack* allyPrimary = allySoldier->vftable->getAttackById(allySoldier);
        IAttack* allySecondary = allySoldier->vftable->getSecondAttackById(allySoldier);

        if (isBoostAttack(allyPrimary) || isBoostAttack(allySecondary))
            return allyId;
    }
    return emptyId;
}

static game::IAttack* getEffectiveDamageAttack(const game::IUsSoldier* soldier)
{
    using namespace game;
    const auto& classCats = AttackClassCategories::get();
    const auto& globalApi = GlobalDataApi::get();

    IAttack* primary = soldier->vftable->getAttackById(soldier);
    if (!primary)
        return nullptr;

    const LAttackClass* pc = primary->vftable->getAttackClass(primary);
    if (pc && pc->id == classCats.transformSelf->id) {
        const CMidgardID* altId = primary->vftable->getAltAttackId(primary);
        if (altId) {
            GlobalData** gd = globalApi.getGlobalData();
            if (gd && *gd && (*gd)->attacks) {
                IAttack* alt = (IAttack*)globalApi.findById((*gd)->attacks, altId);
                if (alt)
                    return alt;
            }
        }
        if (IAttack* secondary = soldier->vftable->getSecondAttackById(soldier))
            return secondary;
        return primary;
    }
    return primary;
}

static bool isCustomReachMelee(const game::LAttackReach* reach)
{
    using namespace game;
    if (!reach)
        return false;
    const auto& reachCats = AttackReachCategories::get();
    if (reach->id == reachCats.adjacent->id)
        return true;
    if (reach->id == reachCats.any->id || reach->id == reachCats.all->id)
        return false;

    for (const auto& custom : getCustomAttacks().reaches) {
        if (reach->id == custom.reach.id)
            return custom.melee;
    }
    return false;
}

static double getReachMultiplier(const game::LAttackReach* reach)
{
    using namespace game;
    if (!reach)
        return 1.0;
    const auto& reachCats = AttackReachCategories::get();
    if (reach->id == reachCats.all->id)
        return 2.5;
    if (reach->id == reachCats.any->id)
        return 2.0;
    if (reach->id == reachCats.adjacent->id)
        return 1.0;

    for (const auto& custom : getCustomAttacks().reaches) {
        if (reach->id == custom.reach.id) {
            if (custom.melee)
                return 1.0;
            if (custom.maxTargets <= 1)
                return 1.5;
            if (custom.maxTargets == 2)
                return 2.0;
            return 2.5;
        }
    }
    return 1.0;
}

static double computeTransformFormValue(game::IUsSoldier* soldier)
{
    using namespace game;
    const auto& classCats = AttackClassCategories::get();

    IAttack* atk = getEffectiveDamageAttack(soldier);
    if (!atk)
        return 0.0;

    const LAttackClass* cls = atk->vftable->getAttackClass(atk);
    const LAttackReach* reach = atk->vftable->getAttackReach(atk);
    if (!cls || !reach)
        return 0.0;

    int baseDamage = 1;
    if (cls->id == classCats.damage->id || cls->id == classCats.drain->id
        || cls->id == classCats.drainOverflow->id) {
        baseDamage = atk->vftable->getQtyDamage(atk);
    } else if (cls->id == classCats.heal->id) {
        baseDamage = atk->vftable->getQtyHeal(atk) * 2;
    }

    double controlBonus = 1.0;
    if (cls->id == classCats.paralyze->id || cls->id == classCats.petrify->id
        || cls->id == classCats.fear->id || cls->id == classCats.transformOther->id) {
        controlBonus = 2.0;
    }

    const double reachMult = getReachMultiplier(reach);
    const bool twice = soldier->vftable->getAttackTwice(soldier);

    return baseDamage * (twice ? 2.0 : 1.0) * reachMult * controlBonus;
}

static int countReachableTargets(game::IUsSoldier* soldier,
                                 int myPos,
                                 const game::CMidUnitGroup* enemyGroup,
                                 const game::BattleMsgData* battleMsgData)
{
    using namespace game;
    const auto& groupApi = CMidUnitGroupApi::get();
    const auto& battleApi = BattleMsgDataApi::get();
    const auto& fn = gameFunctions();

    if (!enemyGroup)
        return 0;

    IAttack* atk = getEffectiveDamageAttack(soldier);
    if (!atk)
        return 0;
    const LAttackReach* reach = atk->vftable->getAttackReach(atk);
    if (!reach)
        return 0;

    const bool isAdjacentOnly = isCustomReachMelee(reach);

    const int enemyCount = groupApi.getUnitsCount(enemyGroup);
    int reachable = 0;

    for (int i = 0; i < enemyCount; ++i) {
        const CMidgardID eid = *groupApi.getUnitId(enemyGroup, i);
        if (battleApi.getUnitStatus(battleMsgData, &eid, BattleStatus::Dead))
            continue;
        if (battleApi.getUnitStatus(battleMsgData, &eid, BattleStatus::Retreated))
            continue;
        if (battleApi.getUnitStatus(battleMsgData, &eid, BattleStatus::Hidden))
            continue;

        if (!isAdjacentOnly) {
            ++reachable;
        } else {
            if (myPos < 0)
                continue;
            const int epos = groupApi.getUnitPosition(enemyGroup, &eid);
            if (epos < 0)
                continue;
            if (fn.getUnitPositionDistance(myPos, epos, false) <= 1)
                ++reachable;
        }
    }
    return reachable;
}

static bool tryTransformSelf(game::IMidgardObjectMap* objectMap,
                             game::BattleMsgData* battleMsgData,
                             const game::CMidUnit* unit,
                             game::IUsSoldier* soldier,
                             int userPos,
                             const game::CMidUnitGroup* enemyGroup)
{
    using namespace game;
    const auto& classCats = AttackClassCategories::get();
    const auto& fn = gameFunctions();

    IAttack* primary = soldier->vftable->getAttackById(soldier);
    IAttack* secondary = soldier->vftable->getSecondAttackById(soldier);
    if (!primary)
        return false;

    IAttack* transformSelfAttack = nullptr;
    if (primary->vftable->getAttackClass(primary)
        && primary->vftable->getAttackClass(primary)->id == classCats.transformSelf->id)
        transformSelfAttack = primary;
    else if (secondary && secondary->vftable->getAttackClass(secondary)
             && secondary->vftable->getAttackClass(secondary)->id == classCats.transformSelf->id)
        transformSelfAttack = secondary;

    if (!transformSelfAttack)
        return false;

    CMidgardID newImplId;
    fn.getSummonUnitImplIdByAttack(&newImplId, &transformSelfAttack->id, userPos,
                                   hooks::isUnitSmall(unit));
    if (newImplId == emptyId)
        return false;

    auto newUnitImpl = hooks::getUnitImpl(&newImplId);
    if (!newUnitImpl)
        return false;
    IUsSoldier* newSoldier = fn.castUnitImplToSoldier(newUnitImpl);
    if (!newSoldier)
        return false;

    int curReachable = 0;
    int newReachable = 0;
    if (enemyGroup) {
        curReachable = countReachableTargets(soldier, userPos, enemyGroup, battleMsgData);
        newReachable = countReachableTargets(newSoldier, userPos, enemyGroup, battleMsgData);

        if (curReachable == 0 && newReachable > 0) {
            return true;
        }
        if (curReachable > 0 && newReachable == 0) {
            return false;
        }
    }

    const double curValue = computeTransformFormValue(soldier);
    const double newValue = computeTransformFormValue(newSoldier);

    const double curAdjusted = curValue * (curReachable > 0 ? curReachable : 1);
    const double newAdjusted = newValue * (newReachable > 0 ? newReachable : 1);

    const double threshold = gameSettings().freeTransformSelfAttack ? 1.02 : 1.30;
    const bool worth = newAdjusted > curAdjusted * threshold;

    return worth;
}

static int getLowHpThreshold(const game::CMidUnit* unit)
{
    using namespace game;
    const int maxHp = CMidUnitApi::get().getHpMax(unit);
    if (maxHp <= 0)
        return 0;
    if (maxHp >= 500)
        return std::max(100, maxHp / 5);
    return maxHp / 5;
}

static bool isLowHp(const game::CMidUnit* unit)
{
    return unit && unit->currentHp < getLowHpThreshold(unit);
}

static bool isInDangerFromEnemies(const game::IMidgardObjectMap* objectMap,
                                  const game::BattleMsgData* battleMsgData,
                                  const game::CMidgardID* unitId,
                                  const game::CMidUnitGroup* enemyGroup)
{
    using namespace game;
    const auto& battleApi = BattleMsgDataApi::get();
    const auto& groupApi = CMidUnitGroupApi::get();
    const auto& classCats = AttackClassCategories::get();
    const auto& fn = gameFunctions();

    CMidUnit* unit = fn.findUnitById(objectMap, unitId);
    if (!unit || !isLowHp(unit))
        return false;

    const int curHp = unit->currentHp;
    const BattleTurn* turns = battleMsgData->turnsOrder.patched;
    int n = static_cast<int>(TurnsOrderCountPatched);
    if (!turns) {
        turns = battleMsgData->turnsOrder.original;
        n = 13;
    }

    int myPos = -1;
    for (int i = 0; i < n; ++i) {
        if (turns[i].unitId == *unitId) {
            myPos = i;
            break;
        }
    }
    if (myPos < 0)
        return false;

    if (!enemyGroup)
        return false;
    const int enemyCount = groupApi.getUnitsCount(enemyGroup);
    for (int i = 0; i < enemyCount; ++i) {
        const CMidgardID eid = *groupApi.getUnitId(enemyGroup, i);
        if (battleApi.getUnitStatus(battleMsgData, &eid, BattleStatus::Dead))
            continue;
        if (battleApi.getUnitStatus(battleMsgData, &eid, BattleStatus::Retreated))
            continue;
        if (battleApi.getUnitStatus(battleMsgData, &eid, BattleStatus::Hidden))
            continue;

        int enemyPos = -1;
        for (int t = 0; t < n; ++t) {
            if (turns[t].unitId == eid) {
                enemyPos = t;
                break;
            }
        }
        if (enemyPos < 0 || enemyPos <= myPos)
            continue;
        if (turns[enemyPos].attackCount <= 0)
            continue;

        CMidUnit* enemyUnit = fn.findUnitById(objectMap, &eid);
        if (!enemyUnit)
            continue;
        IUsSoldier* enemySoldier = fn.castUnitImplToSoldier(enemyUnit->unitImpl);
        if (!enemySoldier)
            continue;

        IAttack* enemyAtk = enemySoldier->vftable->getAttackById(enemySoldier);
        if (!enemyAtk)
            continue;
        const LAttackClass* cls = enemyAtk->vftable->getAttackClass(enemyAtk);
        if (!cls)
            continue;

        if (cls->id != classCats.damage->id && cls->id != classCats.drain->id
            && cls->id != classCats.drainOverflow->id)
            continue;

        const int qty = enemyAtk->vftable->getQtyDamage(enemyAtk);
        if (qty <= 0)
            continue;

        const int total = qty * static_cast<int>(turns[enemyPos].attackCount);
        if (total >= curHp) {
            return true;
        }
    }
    return false;
}

static bool findSmartBoostTarget(const game::IMidgardObjectMap* objectMap,
                                 const game::BattleMsgData* battleMsgData,
                                 const game::CMidUnitGroup* allyGroup,
                                 const game::CMidgardID* bufferUnitId,
                                 const game::TargetSet* sourceTargets,
                                 game::CMidgardID* targetUnitId)
{
    using namespace game;
    const auto& battleApi = BattleMsgDataApi::get();
    const auto& groupApi = CMidUnitGroupApi::get();
    const auto& intSetApi = IntSetApi::get();
    const auto& fn = gameFunctions();

    if (!sourceTargets || sourceTargets->length == 0 || !allyGroup)
        return false;

    TargetSet filtered;
    intSetApi.constructor(reinterpret_cast<IntSet*>(&filtered));

    for (auto it = sourceTargets->begin(); it != sourceTargets->end(); ++it) {
        const int pos = *it;
        if (pos < 0)
            continue;

        const CMidgardID targetId = *groupApi.getUnitIdByPosition(allyGroup, pos);
        if (targetId == emptyId || targetId == *bufferUnitId)
            continue;

        CMidUnit* unit = fn.findUnitById(objectMap, &targetId);
        if (!unit || unit->currentHp <= 0)
            continue;

        if (isLowHp(unit)) {
            continue;
        }

        Pair<IntSetIterator, bool> tmp{};
        intSetApi.insert(reinterpret_cast<IntSet*>(&filtered), &tmp, &pos);
    }

    bool found = false;
    if (filtered.length > 0) {
        found = battleApi.findBoostAttackTarget(objectMap, battleMsgData, allyGroup, &filtered,
                                                targetUnitId)
                != 0;
    }
    intSetApi.destructor(reinterpret_cast<IntSet*>(&filtered));
    return found;
}

char aiChooseBattleActionReversed(const game::IMidgardObjectMap* objectMap,
                                  game::BattleMsgData* battleMsgData,
                                  const game::CMidgardID* unitId,
                                  const game::Set<game::BattleAction>* possibleActions,
                                  const game::PossibleTargets* possibleTargets,
                                  game::BattleAction* battleAction,
                                  game::CMidgardID* targetUnitId,
                                  game::CMidgardID* attackerUnitId)
{
    using namespace game;
    const auto& battleApi = BattleMsgDataApi::get();
    const auto& fn = gameFunctions();
    const auto& classCats = AttackClassCategories::get();

    auto* objMap = const_cast<IMidgardObjectMap*>(objectMap);
    auto* actions = const_cast<Set<BattleAction>*>(possibleActions);
    auto* uid = const_cast<CMidgardID*>(unitId);

    CMidUnit* unit = fn.findUnitById(objMap, uid);
    if (!unit)
        return 0;
    IUsSoldier* soldier = fn.castUnitImplToSoldier(unit->unitImpl);
    if (!soldier)
        return 0;

    const bool isAttacker = battleApi.isUnitAttacker(battleMsgData, uid);

    CMidgardID allyGroupId = isAttacker ? battleMsgData->attackerGroupId
                                        : battleMsgData->defenderGroupId;
    CMidgardID enemyGroupId = isAttacker ? battleMsgData->defenderGroupId
                                         : battleMsgData->attackerGroupId;

    const int attackGroupVal = possibleTargets->attackTargetGroupId->value;
    const TargetSet* attackTargets = possibleTargets->attackTargets;
    const TargetSet* item1Targets = possibleTargets->item1Targets;
    const TargetSet* item2Targets = possibleTargets->item2Targets;

    CMidUnitGroup* allyGroup = fn.getStackFortRuinGroup(nullptr, objMap, &allyGroupId);
    CMidUnitGroup* enemyGroup = fn.getStackFortRuinGroup(nullptr, objMap, &enemyGroupId);

    CMidUnitGroup* defenderGroup = (attackGroupVal == enemyGroupId.value) ? enemyGroup : allyGroup;

    const double damageEstimate = prepareDefenderGroups(objMap, battleMsgData, &allyGroupId,
                                                        allyGroup, &enemyGroupId, enemyGroup);

    char result = 0;

    const bool isStackLeader = fn.castUnitImplToStackLeader(getUnitOrigImpl(unit)) != nullptr;

    CMidgardID bestDamageTarget;
    bestDamageTarget.value = emptyId.value;
    int estimatedDamage = 0;
    const bool hasAttackTargets = (attackTargets->length != 0);

    if (hasAttackTargets) {
        const CMidgardID unitImplId = unit->unitImpl->id;
        estimatedDamage = fn.computeAttackDamageCheckAltAttack(soldier, &unitImplId, battleMsgData,
                                                               uid);
        if (estimatedDamage > 0) {
            IAttack* primaryAttack = soldier->vftable->getAttackById(soldier);
            LAttackSource* source = primaryAttack->vftable->getAttackSource(primaryAttack);
            const int found = findBestDamageTarget(objMap, battleMsgData, estimatedDamage,
                                                   defenderGroup, attackTargets, source);
            if (found != emptyId.value)
                bestDamageTarget.value = found;
        }
    }

    // --- UseItem ---
    if (isStackLeader && damageEstimate <= 0.7
        && canUseItemAction(&bestDamageTarget, actions, item1Targets, item2Targets)
        && chooseUseItemTarget(objMap, unit, &allyGroupId, possibleTargets->item1TargetGroupId,
                               item1Targets, possibleTargets->item2TargetGroupId, item2Targets,
                               battleMsgData, targetUnitId, attackerUnitId)) {
        *battleAction = BattleAction::UseItem;
        return 1;
    }

    // --- Attack ---
    if (hasAttackTargets && hasAttackAction(actions)) {
        *battleAction = BattleAction::Attack;
        *attackerUnitId = *uid;

        IAttack* primaryAttack = soldier->vftable->getAttackById(soldier);
        LAttackReach* primaryReach = primaryAttack->vftable->getAttackReach(primaryAttack);
        LAttackClass* primaryClass = primaryAttack->vftable->getAttackClass(primaryAttack);
        LAttackSource* primarySource = primaryAttack->vftable->getAttackSource(primaryAttack);
        const int primaryClassId = primaryClass ? static_cast<int>(primaryClass->id) : -1;

        LAttackReach localReach = *primaryReach;
        localReach.vftable = AttackReachCategories::vftable();

        bool pickTarget = true;

        if (localReach.id == AttackReachCategories::get().all->id) {
            if (!checkAllTargetsImmune(objMap, primaryClass, primarySource, allyGroup,
                                       defenderGroup, attackTargets)
                && !isParalyzePetrifyPointless(objMap, primaryClass, battleMsgData,
                                               defenderGroup)) {
                return (char)battleApi.findAttackTargetWithAllReach(targetUnitId, defenderGroup,
                                                                    attackTargets);
            }
            pickTarget = false;
        }

        if (pickTarget) {
            IAttack* secondAttackForCheck = soldier->vftable->getSecondAttackById(soldier);
            const bool hasSecondaryDoppelganger = secondAttackForCheck
                                                  && secondAttackForCheck->vftable->getAttackClass(
                                                      secondAttackForCheck)
                                                  && secondAttackForCheck->vftable
                                                             ->getAttackClass(secondAttackForCheck)
                                                             ->id
                                                         == classCats.doppelganger->id;

            if (hasSecondaryDoppelganger) {
                if (trySecondaryDoppelgangerTarget(objMap, battleMsgData, uid, secondAttackForCheck,
                                                   defenderGroup, attackTargets, targetUnitId))
                    return 1;
            }

            {
                int userPos = -1;
                if (allyGroup) {
                    userPos = fn.getUnitPositionInGroup(objMap, &allyGroupId, uid);
                }
                if (tryTransformSelf(objMap, battleMsgData, unit, soldier, userPos, enemyGroup)) {
                    *attackerUnitId = *uid;
                    *targetUnitId = *uid;
                    return 1;
                }
            }

            if (bestDamageTarget != emptyId) {
                *targetUnitId = bestDamageTarget;
                return 1;
            }

            if (!hasSecondaryDoppelganger && hasWaitAction(actions)
                && isStrongestDamageDealer(objMap, battleMsgData, allyGroup, uid)
                && !hasBoostStatus(battleMsgData, uid)
                && !isInDangerFromEnemies(objMap, battleMsgData, uid, enemyGroup)) {
                const CMidgardID boostAlly = findBoostAllyAfterUs(objMap, battleMsgData, allyGroup,
                                                                  uid);
                if (boostAlly != emptyId) {
                    *attackerUnitId = *uid;
                    *targetUnitId = *uid;
                    *battleAction = BattleAction::Wait;
                    return 1;
                }
            }

            if (primaryClassId == static_cast<int>(classCats.boostDamage->id)) {
                if (findSmartBoostTarget(objMap, battleMsgData, defenderGroup, uid, attackTargets,
                                         targetUnitId)) {
                    return 1;
                }

                *targetUnitId = *uid;
                *attackerUnitId = *uid;
                *battleAction = BattleAction::Defend;
                return 1;
            }

            if (hasSecondaryDoppelganger) {
                result = (char)battleApi.findDamageAttackTargetWithNonAllReach(objMap,
                                                                               primaryAttack,
                                                                               estimatedDamage,
                                                                               defenderGroup,
                                                                               attackTargets,
                                                                               battleMsgData,
                                                                               targetUnitId);
            } else if (isPrimaryDamageWithNonDebuffSecondary(soldier)
                       || isDoppelgangerOnOtherGroup(soldier, &allyGroupId, &attackGroupVal,
                                                     &localReach)) {
                result = (char)battleApi.findDamageAttackTargetWithNonAllReach(objMap,
                                                                               primaryAttack,
                                                                               estimatedDamage,
                                                                               defenderGroup,
                                                                               attackTargets,
                                                                               battleMsgData,
                                                                               targetUnitId);
            } else {
                IAttack* secondAttack = tryGetDamageOrDrainAttack(soldier);
                IAttack* altAttack = getTransformSelfAltAttackOrSecondAttack(soldier, secondAttack);
                result = chooseAltAttackTarget(objMap, uid, estimatedDamage, secondAttack,
                                               altAttack, defenderGroup, attackTargets,
                                               battleMsgData, targetUnitId);
            }

            if (result)
                return result;
        }
    }

    // --- Defend (fallback) ---
    *targetUnitId = *uid;
    *attackerUnitId = *uid;
    *battleAction = BattleAction::Defend;
    return 1;
}

} // namespace hoosk
