/*
 * This file is part of the modding toolset for Disciples 2.
 * (https://github.com/VladimirMakeev/D2ModdingToolset)
 * Copyright (C) 2021 Stanislav Egorov.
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

#include "battlemsgdatahooks.h"

#include "attackutils.h"
#include "batattack.h"
#include "batlogichooks.h"
#include "battleaiextended.h"
#include "battleloginterf.h"
#include "bindings/battlemsgdataviewmutable.h"
#include "bindings/groupview.h"
#include "customaibattle.h"
#include "customattacks.h"
#include "fortification.h"
#include "gameutils.h"
#include "midplayer.h"
#include "midruin.h"
#include "midstack.h"
#include "modifierutils.h"
#include "originalfunctions.h"
#include "resultsender.h"
#include "scenarioinfo.h"
#include "scripts.h"
#include "settings.h"
#include "unitimplview.h"

#include <spdlog/spdlog.h>

static std::atomic<game::BattleMsgData*> g_serverBattleMsgData{nullptr};

namespace hooks {

class ModifiedUnitsPatchedFactory
{
public:
    ModifiedUnitsPatchedFactory()
        : count(0)
    { }

    ~ModifiedUnitsPatchedFactory()
    {
        if (count != 0) {
            spdlog::error("{:d} instances of ModifiedUnitsPatched remained on finalization", count.load());
        }
    }

    game::ModifiedUnitInfo* create()
    {
        count++;
        return new game::ModifiedUnitInfo[game::ModifiedUnitCountPatched];
    }

    void destroy(game::ModifiedUnitInfo* value)
    {
        count--;
        delete[] value;
    }

private:
    std::atomic<int> count;
} modifiedUnitsPatchedFactory;

class TurnsOrderPatchedFactory
{
public:
    TurnsOrderPatchedFactory()
        : count(0)
    { }

    ~TurnsOrderPatchedFactory()
    {
        if (count != 0) {
            spdlog::error("{:d} instances of TurnsOrderPatched remained on finalization",
                          count.load());
        }
    }

    game::BattleTurn* create()
    {
        count++;
        return new game::BattleTurn[game::TurnsOrderCountPatched];
    }

    void destroy(game::BattleTurn* value)
    {
        if (!value)
            return;
        count--;
        delete[] value;
    }

private:
    std::atomic<int> count;
} turnsOrderPatchedFactory;

void resetUnitInfo(game::UnitInfo* unitInfo)
{
    using namespace game;

    auto modifiedUnits = unitInfo->modifiedUnits;
    memset(unitInfo, 0, sizeof(UnitInfo));

    unitInfo->unitId1 = invalidId;

    unitInfo->modifiedUnits = modifiedUnits;
    resetModifiedUnitsInfo(unitInfo);

    for (auto& modifierId : unitInfo->modifierIds) {
        modifierId = invalidId;
    }
}

//game::BattleMsgData* __fastcall battleMsgDataCtorHooked(game::BattleMsgData* thisptr, int /*%edx*/)
//{
//    using namespace game;
//
//    // 1. Реконструкция конструктора BattleMsgData
//    thisptr->attackerGroupId = invalidId;
//    thisptr->defenderGroupId = invalidId;
//    thisptr->currentRound = 0;
//    thisptr->attackerGroupCoefficient = 0.0;
//    thisptr->defenderGroupCoefficient = 0.0;
//
//    thisptr->battleStateFlags.value = 0;
//
//    thisptr->battleStateFlags2.value = 0;
//    thisptr->battleStateFlags2.parts.shouldUpdateUnitEffects = true;
//
//    std::memset(thisptr->unitsInfo, 0, sizeof(thisptr->unitsInfo));
//    std::memset(thisptr->turnsOrder, 0, sizeof(thisptr->turnsOrder));
//
//    for (auto& turn : thisptr->turnsOrder)
//        turn.unitId = invalidId;
//
//    for (auto& info : thisptr->unitsInfo)
//        info.unitId1 = invalidId;
//
//    for (int k = 0; k < 6; ++k) {
//        thisptr->attackerStackUnitIds[k] = invalidId;
//        thisptr->defenderStackUnitIds[k] = invalidId;
//    }
//
//    for (int l = 0; l < 2; ++l)
//        thisptr->ids3[l] = invalidId;
//
//    for (int m = 0; m < 4; ++m)
//        thisptr->usedItemIds[m] = invalidId;
//
//    // ВАЖНО: modifiedUnits уже расширена до 48 элементов — патчим её отдельно.
//    // В цикле ниже заполняем original[8] и модификаторы.
//
//    for (auto& info : thisptr->unitsInfo) {
//        // Сначала обнуляем расширенную структуру
//        memset(&info.modifiedUnits, 0, sizeof(ModifiedUnitsPatched));
//
//        // Затем инициализируем оригинальные 8 записей invalidId
//        for (int ii = 0; ii < 8; ++ii) {
//            info.modifiedUnits.original[ii].unitId = invalidId;
//            info.modifiedUnits.original[ii].modifierId = invalidId;
//            info.modifierIds[ii] = invalidId;
//        }
//    }
//
//    thisptr->battleStateFlags2.value &= 0x03;
//    thisptr->duel &= 0xFE;
//
//    // 2. Фикс: выделение расширенного буфера modifiedUnits
//    for (auto& unitInfo : thisptr->unitsInfo) {
//        unitInfo.modifiedUnits.patched = modifiedUnitsPatchedFactory.create();
//        resetModifiedUnitsInfo(&unitInfo);
//    }
//
//    return thisptr;
//}

game::BattleMsgData* __fastcall battleMsgDataCtorHooked(game::BattleMsgData* thisptr, int /*%edx*/)
{
    using namespace game;

    thisptr->attackerGroupId = invalidId;
    thisptr->defenderGroupId = invalidId;
    thisptr->currentRound = 0;
    thisptr->attackerGroupCoefficient = 0.0;
    thisptr->defenderGroupCoefficient = 0.0;

    thisptr->battleStateFlags.value = 0;

    thisptr->battleStateFlags2.value = 0;
    thisptr->battleStateFlags2.parts.shouldUpdateUnitEffects = true;

    std::memset(thisptr->unitsInfo, 0, sizeof(thisptr->unitsInfo));
    std::memset(&thisptr->turnsOrder, 0, sizeof(thisptr->turnsOrder));

    thisptr->turnsOrder.patched = turnsOrderPatchedFactory.create();
    for (size_t i = 0; i < TurnsOrderCountPatched; ++i) {
        BattleTurn& turn = thisptr->turnsOrder.patched[i];
        turn.unitId = invalidId;
        turn.attackCount = 0;
        turn.padding[0] = turn.padding[1] = turn.padding[2] = 0;
    }

    for (auto& info : thisptr->unitsInfo)
        info.unitId1 = invalidId;

    for (int k = 0; k < 6; ++k) {
        thisptr->attackerStackUnitIds[k] = invalidId;
        thisptr->defenderStackUnitIds[k] = invalidId;
    }

    for (int l = 0; l < 2; ++l)
        thisptr->ids3[l] = invalidId;

    for (int m = 0; m < 4; ++m)
        thisptr->usedItemIds[m] = invalidId;

    for (auto& info : thisptr->unitsInfo) {
        memset(&info.modifiedUnits, 0, sizeof(ModifiedUnitsPatched));
        for (int ii = 0; ii < 8; ++ii) {
            info.modifiedUnits.original[ii].unitId = invalidId;
            info.modifiedUnits.original[ii].modifierId = invalidId;
            info.modifierIds[ii] = invalidId;
        }
    }

    thisptr->battleStateFlags2.value &= 0x03;
    thisptr->duel &= 0xFE;

    for (auto& unitInfo : thisptr->unitsInfo) {
        unitInfo.modifiedUnits.patched = modifiedUnitsPatchedFactory.create();
        resetModifiedUnitsInfo(&unitInfo);
    }

    return thisptr;
}

//game::BattleMsgData* __fastcall battleMsgDataCopyCtorHooked(game::BattleMsgData* thisptr,
//                                                            int /*%edx*/,
//                                                            const game::BattleMsgData* src)
//{
//    using namespace game;
//
//    getOriginalFunctions().battleMsgDataCtor(thisptr);
//
//    for (auto& unitInfo : thisptr->unitsInfo) {
//        memset(&unitInfo.modifiedUnits, 0, sizeof(ModifiedUnitsPatched));
//    }
//
//    return battleMsgDataCopyHooked(thisptr, 0, src);
//}
game::BattleMsgData* __fastcall battleMsgDataCopyCtorHooked(game::BattleMsgData* thisptr,
                                                            int /*%edx*/,
                                                            const game::BattleMsgData* src)
{
    using namespace game;

    if (thisptr == src) {
        battleMsgDataCtorHooked(thisptr, 0);
        return thisptr;
    }

    battleMsgDataCtorHooked(thisptr, 0);

    return battleMsgDataCopyHooked(thisptr, 0, src);
}

//game::BattleMsgData* __fastcall battleMsgDataCopyAssignHooked(game::BattleMsgData* thisptr,
//                                                              int /*%edx*/,
//                                                              const game::BattleMsgData* src)
//{
//    using namespace game;
//
//    if (thisptr == src)
//        return thisptr;
//
//    const size_t count = std::size(thisptr->unitsInfo);
//    std::vector<ModifiedUnitInfo*> prev(count);
//    for (size_t i = 0; i < count; i++) {
//        prev[i] = thisptr->unitsInfo[i].modifiedUnits.patched;
//    }
//
//    *thisptr = *src;
//
//    for (size_t i = 0; i < count; i++) {
//        memcpy(prev[i], src->unitsInfo[i].modifiedUnits.patched,
//               sizeof(ModifiedUnitInfo) * ModifiedUnitCountPatched);
//        thisptr->unitsInfo[i].modifiedUnits.patched = prev[i];
//    }
//
//    return thisptr;
//}
game::BattleMsgData* __fastcall battleMsgDataCopyAssignHooked(game::BattleMsgData* thisptr,
                                                              int /*%edx*/,
                                                              const game::BattleMsgData* src)
{
    using namespace game;

    if (thisptr == src)
        return thisptr;

    BattleTurn* const newTurns = turnsOrderPatchedFactory.create();
    const BattleTurn* const srcTurns = src->turnsOrder.patched;

    const size_t count = std::size(thisptr->unitsInfo);

    *thisptr = *src;
    thisptr->turnsOrder.patched = newTurns;

    if (srcTurns) {
        memcpy(newTurns, srcTurns, sizeof(BattleTurn) * TurnsOrderCountPatched);
    } else {
        memcpy(newTurns, src->turnsOrder.original, sizeof(BattleTurn) * 13);
        for (size_t i = 13; i < TurnsOrderCountPatched; ++i)
            newTurns[i].unitId = invalidId;
    }

    for (size_t i = 0; i < count; i++) {
        auto modifiedUnits = modifiedUnitsPatchedFactory.create();
        memcpy(modifiedUnits, src->unitsInfo[i].modifiedUnits.patched,
               sizeof(ModifiedUnitInfo) * ModifiedUnitCountPatched);
        thisptr->unitsInfo[i].modifiedUnits.patched = modifiedUnits;
    }

    return thisptr;
}

//game::BattleMsgData* __fastcall battleMsgDataCopyHooked(game::BattleMsgData* thisptr,
//                                                        int /*%edx*/,
//                                                        const game::BattleMsgData* src)
//{
//    using namespace game;
//
//    *thisptr = *src;
//
//    const size_t count = std::size(thisptr->unitsInfo);
//    for (size_t i = 0; i < count; i++) {
//        auto modifiedUnits = modifiedUnitsPatchedFactory.create();
//        memcpy(modifiedUnits, src->unitsInfo[i].modifiedUnits.patched,
//               sizeof(ModifiedUnitInfo) * ModifiedUnitCountPatched);
//        thisptr->unitsInfo[i].modifiedUnits.patched = modifiedUnits;
//    }
//
//    return thisptr;
//}
game::BattleMsgData* __fastcall battleMsgDataCopyHooked(game::BattleMsgData* thisptr,
                                                        int /*%edx*/,
                                                        const game::BattleMsgData* src)
{
    using namespace game;

    BattleTurn* const newTurns = turnsOrderPatchedFactory.create();

    const BattleTurn* const srcTurns = src->turnsOrder.patched;

    *thisptr = *src;
    thisptr->turnsOrder.patched = newTurns;

    if (srcTurns) {
        memcpy(newTurns, srcTurns, sizeof(BattleTurn) * TurnsOrderCountPatched);
    } else {
        memcpy(newTurns, src->turnsOrder.original, sizeof(BattleTurn) * 13);
        for (size_t i = 13; i < TurnsOrderCountPatched; ++i)
            newTurns[i].unitId = invalidId;
    }

    const size_t count = std::size(thisptr->unitsInfo);
    for (size_t i = 0; i < count; i++) {
        auto modifiedUnits = modifiedUnitsPatchedFactory.create();
        memcpy(modifiedUnits, src->unitsInfo[i].modifiedUnits.patched,
               sizeof(ModifiedUnitInfo) * ModifiedUnitCountPatched);
        thisptr->unitsInfo[i].modifiedUnits.patched = modifiedUnits;
    }

    return thisptr;
}
//void __fastcall battleMsgDataDtorHooked(game::BattleMsgData* thisptr, int /*%edx*/)
//{
//    using namespace game;
//
//    for (auto& unitInfo : thisptr->unitsInfo) {
//        modifiedUnitsPatchedFactory.destroy(unitInfo.modifiedUnits.patched);
//        unitInfo.modifiedUnits.patched = nullptr;
//    }
//}
void __fastcall battleMsgDataDtorHooked(game::BattleMsgData* thisptr, int /*%edx*/)
{
    using namespace game;

    turnsOrderPatchedFactory.destroy(thisptr->turnsOrder.patched);
    thisptr->turnsOrder.patched = nullptr;

    for (auto& unitInfo : thisptr->unitsInfo) {
        modifiedUnitsPatchedFactory.destroy(unitInfo.modifiedUnits.patched);
        unitInfo.modifiedUnits.patched = nullptr;
    }
}

void __fastcall removeUnitInfoHooked(game::BattleMsgData* thisptr,
                                     int /*%edx*/,
                                     const game::CMidgardID* unitId)
{
    using namespace game;

    const auto& battle = BattleMsgDataApi::get();

    size_t index;
    ModifiedUnitsPatched modifiedUnits{};
    const size_t count = std::size(thisptr->unitsInfo);
    for (index = 0; index < count; ++index) {
        if (thisptr->unitsInfo[index].unitId1 == *unitId) {
            modifiedUnits = thisptr->unitsInfo[index].modifiedUnits;
            break;
        }
    }

    for (size_t i = index; i + 1 < count; ++i) {
        memcpy(&thisptr->unitsInfo[i], &thisptr->unitsInfo[i + 1], sizeof(UnitInfo));
    }

    if (index < count) {
        auto lastInfo = &thisptr->unitsInfo[count - 1];
        lastInfo->modifiedUnits = modifiedUnits;
        resetUnitInfo(lastInfo);
    }

    while (battle.decreaseUnitAttacks(thisptr, unitId))
        ;
}

void updateDefendBattleAction(const game::UnitInfo* unitInfo,
                              game::Set<game::BattleAction>* actions)
{
    using namespace game;

    const auto& intSetApi = IntSetApi::get();

    if (unitInfo->unitFlags.parts.attackedOnceOfTwice && actions->length)
        return;

    BattleAction defend = BattleAction::Defend;
    Pair<IntSetIterator, bool> tmp{};
    intSetApi.insert((IntSet*)actions, &tmp, (int*)&defend);
}

void updateWaitBattleAction(const game::BattleMsgData* battleMsgData,
                            const game::UnitInfo* unitInfo,
                            game::Set<game::BattleAction>* actions)
{
    using namespace game;

    const auto& intSetApi = IntSetApi::get();

    if (battleMsgData->currentRound < 1)
        return;

    if (unitInfo->unitFlags.parts.waited || unitInfo->unitFlags.parts.attackedOnceOfTwice)
        return;

    BattleAction wait = BattleAction::Wait;
    Pair<IntSetIterator, bool> tmp{};
    intSetApi.insert((IntSet*)actions, &tmp, (int*)&wait);
}

void updateUseItemBattleAction(const game::IMidgardObjectMap* objectMap,
                               const game::BattleMsgData* battleMsgData,
                               const game::UnitInfo* unitInfo,
                               game::Set<game::BattleAction>* actions,
                               game::GroupIdTargetsPair* item1Targets,
                               game::GroupIdTargetsPair* item2Targets)
{
    using namespace game;

    const auto& idApi = CMidgardIDApi::get();
    const auto& battleApi = BattleMsgDataApi::get();
    const auto& intSetApi = IntSetApi::get();

    if (battleMsgData->currentRound < 1)
        return;

    auto groupId = unitInfo->unitFlags.parts.attacker ? &battleMsgData->attackerGroupId
                                                      : &battleMsgData->defenderGroupId;
    if (idApi.getType(groupId) != IdType::Stack)
        return;

    if (!isStackLeaderAndAllowedToUseBattleItems(objectMap, &unitInfo->unitId1, battleMsgData))
        return;

    auto stack = getStack(objectMap, groupId);

    GroupIdTargetsPair* itemTargets[] = {item1Targets, item2Targets};
    EquippedItemIdx itemIndices[] = {EquippedItemIdx::Battle1, EquippedItemIdx::Battle2};
    for (int i = 0; i < 2; ++i) {
        auto itemId = stack->leaderEquippedItems.bgn[itemIndices[i]];
        if (itemId == emptyId)
            continue;

        auto& inventory = stack->inventory;
        if (inventory.vftable->getItemIndex(&inventory, &itemId) == -1)
            continue;

        bool used = false;
        for (const auto& usedItemId : battleMsgData->usedItemIds) {
            if (usedItemId == itemId) {
                used = true;
                break;
            }
        }
        if (used)
            continue;

        battleApi.getItemAttackTargets(objectMap, battleMsgData, &unitInfo->unitId1, &itemId,
                                       itemTargets[i]);
    }

    for (const auto targets : itemTargets) {
        if (targets->second.length > 0) {
            BattleAction useItem = BattleAction::UseItem;
            Pair<IntSetIterator, bool> tmp{};
            intSetApi.insert((IntSet*)actions, &tmp, (int*)&useItem);
            break;
        }
    }
}

void updateRetreatBattleAction(const game::IMidgardObjectMap* objectMap,
                               const game::BattleMsgData* battleMsgData,
                               const game::UnitInfo* unitInfo,
                               game::Set<game::BattleAction>* actions)
{
    using namespace game;

    const auto& idApi = CMidgardIDApi::get();
    const auto& battleApi = BattleMsgDataApi::get();
    const auto& intSetApi = IntSetApi::get();

    if (battleMsgData->currentRound < 1)
        return;

    if (unitInfo->unitFlags.parts.attackedOnceOfTwice)
        return;

    auto groupId = unitInfo->unitFlags.parts.attacker ? &battleMsgData->attackerGroupId
                                                      : &battleMsgData->defenderGroupId;
    if (idApi.getType(groupId) != IdType::Stack)
        return;

    if (!unitInfo->unitFlags.parts.attacker) {
        auto stack = getStack(objectMap, groupId);
        if (stack && stack->insideId != emptyId)
            return;
    }

    BattleAction retreat = BattleAction::Retreat;
    Pair<IntSetIterator, bool> tmp{};
    intSetApi.insert((IntSet*)actions, &tmp, (int*)&retreat);
}

void updateAttackBattleAction(const game::IMidgardObjectMap* objectMap,
                              const game::BattleMsgData* battleMsgData,
                              const game::UnitInfo* unitInfo,
                              game::Set<game::BattleAction>* actions,
                              game::GroupIdTargetsPair* attackTargets)
{
    using namespace game;

    const auto& fn = gameFunctions();
    const auto& intSetApi = IntSetApi::get();

    const auto attack = fn.getAttackById(objectMap, &unitInfo->unitId1, 1, false);
    const auto attackClass = attack->vftable->getAttackClass(attack);
    const auto batAttack = fn.createBatAttack(objectMap, battleMsgData, &unitInfo->unitId1,
                                              &unitInfo->unitId1, 1, attackClass, false);
    batAttack->vftable->getTargetGroupId(batAttack, &attackTargets->first, battleMsgData);
    batAttack->vftable->fillTargetsList(batAttack, objectMap, battleMsgData,
                                        &attackTargets->second);
    batAttack->vftable->destructor(batAttack, true);

    if (attackTargets->second.length > 0) {
        BattleAction attack = BattleAction::Attack;
        Pair<IntSetIterator, bool> tmp{};
        intSetApi.insert((IntSet*)actions, &tmp, (int*)&attack);
    }
}

void __stdcall updateBattleActionsHooked(const game::IMidgardObjectMap* objectMap,
                                         const game::BattleMsgData* battleMsgData,
                                         const game::CMidgardID* unitId,
                                         game::Set<game::BattleAction>* actions,
                                         game::GroupIdTargetsPair* attackTargets,
                                         game::GroupIdTargetsPair* item1Targets,
                                         game::GroupIdTargetsPair* item2Targets)
{
    using namespace game;

    const auto& battleApi = BattleMsgDataApi::get();
    const auto& intSetApi = IntSetApi::get();

    intSetApi.clear((IntSet*)actions);

    auto unitInfo = battleApi.getUnitInfoById(battleMsgData, unitId);

    updateWaitBattleAction(battleMsgData, unitInfo, actions);
    updateUseItemBattleAction(objectMap, battleMsgData, unitInfo, actions, item1Targets,
                              item2Targets);
    updateRetreatBattleAction(objectMap, battleMsgData, unitInfo, actions);
    updateAttackBattleAction(objectMap, battleMsgData, unitInfo, actions, attackTargets);
    updateDefendBattleAction(unitInfo, actions);
}

static const char* getAttackerDefenderName(game::IMidgardObjectMap* objectMap,
                                           game::CMidgardID* groupId)
{
    using namespace game;

    const auto& fn = gameFunctions();
    const auto& rttiTypes = RttiApi::rtti();
    const auto dynamicCast = RttiApi::get().dynamicCast;

    auto obj = objectMap->vftable->findScenarioObjectById(objectMap, groupId);

    switch (CMidgardIDApi::get().getType(groupId)) {
    case IdType::Stack: {
        auto stack = (CMidStack*)dynamicCast(obj, 0, rttiTypes.IMidScenarioObjectType,
                                             rttiTypes.CMidStackType, 0);
        if (!stack)
            return "неизвестно";
        CMidUnit* leaderUnit = fn.findUnitById(objectMap, &stack->leaderId);
        return leaderUnit ? leaderUnit->name.string : "неизвестно";
    }
    case IdType::Fortification: {
        auto fortification = static_cast<CFortification*>(obj);
        return fortification ? fortification->name.string : "неизвестно";
    }
    case IdType::Ruin: {
        auto ruin = static_cast<CMidRuin*>(obj);
        return ruin ? ruin->title.string : "неизвестно";
    }
    default:
        return "неизвестно";
    }
}

void __fastcall beforeBattleRoundHooked(game::BattleMsgData* thisptr, int /*%edx*/)
{
    using namespace game;

    const auto& battleApi = BattleMsgDataApi::get();
    const auto& unitInfoApi = UnitInfoListApi::get();
    IMidgardObjectMap* objectMap = const_cast<IMidgardObjectMap*>(hooks::getObjectMap());

    const CMidgardID* attackerPlayer = &thisptr->attackerPlayerId;
    const CMidgardID* defenderPlayer = &thisptr->defenderPlayerId;

    if (thisptr->battleStateFlags2.parts.doppelgangerRoundWasHandled){
        clearBattleLog(*attackerPlayer);
        clearBattleLog(*defenderPlayer);
        const char* attackerName = getAttackerDefenderName(objectMap, &thisptr->attackerGroupId);
        const char* defenderName = getAttackerDefenderName(objectMap, &thisptr->defenderGroupId);

        hooks::addBattleLogLine(*attackerPlayer,
                                fmt::format("\\c000;000;255;{}\\c000;000;000; нападает на \\c255;000;000;{}\\c000;000;000;", attackerName, defenderName));
        hooks::addBattleLogLine(*defenderPlayer,
                                fmt::format("\\c000;000;255;{}\\c000;000;000; нападает на \\c255;000;000;{}\\c000;000;000;", attackerName, defenderName));

        hooks::addBattleLogLine(*attackerPlayer,fmt::format("\\c000;128;000;Раунд доппельгангеров\\c000;000;000;", thisptr->currentRound));
        hooks::addBattleLogLine(*defenderPlayer, fmt::format("\\c000;128;000;Раунд доппельгангеров\\c000;000;000;", thisptr->currentRound));
    }
    else {
        thisptr->currentRound++;
        hooks::addBattleLogLine(*attackerPlayer, fmt::format("\\c000;128;000;Раунд {}\\c000;000;000;", thisptr->currentRound));
        hooks::addBattleLogLine(*defenderPlayer, fmt::format("\\c000;128;000;Раунд {}\\c000;000;000;", thisptr->currentRound));
    }
        //thisptr->currentRound++;

    UnitInfoList unitList;
    unitInfoApi.constructor(&unitList);
    battleApi.getUnitInfos(thisptr, &unitList, true);

    for (const auto& unitInfo : unitList) {
        UnitInfo* info = battleApi.getUnitInfoById(thisptr, &unitInfo.unitId1);
        if (info) {
            bool isDead = battleApi.getUnitStatus(thisptr, &info->unitId1, BattleStatus::Dead);
            bool isRetreated = battleApi.getUnitStatus(thisptr, &info->unitId1, BattleStatus::Retreated);
            if (isDead || isRetreated)
            {
                auto modifiedIds = getModifiedUnitIds(info);
                if (!modifiedIds.empty())
                {
                    for (auto& targetId : modifiedIds)
                    {
                        removeModifiers(thisptr, objectMap, info, &targetId);
                    }
                    resetModifiedUnitsInfo(info);
                }
            }
            info->unitFlags.parts.waited = false;
            info->unitFlags.parts.attackedOnceOfTwice = false;
        }
    }
    unitInfoApi.destructor(&unitList);

    auto& ftSelf = getCustomAttacks().freeTransformSelf;
    ftSelf.unitId = emptyId;
    ftSelf.turnCount = 0;
    ftSelf.used = false;

    std::optional<sol::environment> env;
    static auto onBeforeRound = getScriptFunction(scriptsFolder() / "hooks/hooks.lua",
                                                  "OnBeforeBattleRound", env, false, true);
    if (onBeforeRound && objectMap) {
        try {
            (*onBeforeRound)(bindings::BattleMsgDataView{thisptr, objectMap});
        } catch (const std::exception& e) {
            showErrorMessageBox(fmt::format("Lua Error (OnBeforeBattleRound): {}", e.what()));
        }
    }
}

void __stdcall aiChooseBattleActionHooked(const game::IMidgardObjectMap* objectMap,
                                          game::BattleMsgData* battleMsgData,
                                          const game::CMidgardID* unitId,
                                          const game::Set<game::BattleAction>* possibleActions,
                                          const game::PossibleTargets* possibleTargets,
                                          game::BattleAction* battleAction,
                                          game::CMidgardID* targetUnitId,
                                          game::CMidgardID* attackerUnitId)
{
    using namespace game;

    const auto& chooseBattleAction{getOriginalFunctions().aiChooseBattleAction};
    
    // EXPERIMENTAL FUNCTION, USE IT ON OWN RISK!!!!
    //const auto& chooseBattleAction{aiChooseBattleActionReversed};

    chooseBattleAction(objectMap, battleMsgData, unitId, possibleActions, possibleTargets,
                       battleAction, targetUnitId, attackerUnitId);
    return;

    const auto& customBattleLogic{getCustomAiBattleLogic()};
    if (!customBattleLogic.customBattleLogicEnabled) {
        // Custom battle action logic disabled, use original
        chooseBattleAction(objectMap, battleMsgData, unitId, possibleActions, possibleTargets,
                           battleAction, targetUnitId, attackerUnitId);
        return;
    }

    CMidgardID allyGroupId{};
    gameFunctions().getAllyOrEnemyGroupId(&allyGroupId, battleMsgData, unitId, true);

    const CMidPlayer* allyPlayer{getGroupOwner(objectMap, &allyGroupId)};
    if (!allyPlayer) {
        const auto message{fmt::format("Could not find player that owns unit {:s} in group {:s}",
                                       idToString(unitId), idToString(&allyGroupId))};

        if (gameSettings().battle.debugAi) {
            showErrorMessageBox(message);
        } else {
            spdlog::error(message);
        }

        chooseBattleAction(objectMap, battleMsgData, unitId, possibleActions, possibleTargets,
                           battleAction, targetUnitId, attackerUnitId);
        return;
    }

    const auto& battleLogicMap{customBattleLogic.attitudeBattleLogic};
    const auto it{battleLogicMap.find(allyPlayer->attitude.id)};
    if (it == battleLogicMap.cend()) {
        const auto message{fmt::format("Could not find battle action script by attitude {:d}",
                                       static_cast<int>(allyPlayer->attitude.id))};

        if (gameSettings().battle.debugAi) {
            showErrorMessageBox(message);
        } else {
            spdlog::error(message);
        }

        chooseBattleAction(objectMap, battleMsgData, unitId, possibleActions, possibleTargets,
                           battleAction, targetUnitId, attackerUnitId);
        return;
    }

    const auto& actionScript{it->second};

    std::optional<sol::environment> env;
    const auto path{scriptsFolder() / actionScript};
    auto chooseAction = getScriptFunction(path, "chooseAction", env, true, true);
    if (!chooseAction) {
        const auto message{
            fmt::format("Could not find 'chooseAction' function. Script '{:s}'", path.string())};

        if (gameSettings().battle.debugAi) {
            showErrorMessageBox(message);
        } else {
            spdlog::error(message);
        }

        chooseBattleAction(objectMap, battleMsgData, unitId, possibleActions, possibleTargets,
                           battleAction, targetUnitId, attackerUnitId);
        return;
    }

    try {
        const bindings::BattleMsgDataViewMutable battleView{battleMsgData, objectMap};

        const CMidUnit* unit = static_cast<const CMidUnit*>(
            objectMap->vftable->findScenarioObjectById(objectMap, unitId));
        if (!unit) {
            const auto message = fmt::format("Could not find unit {:s} in objectMap",
                                             idToString(unitId));
            if (gameSettings().battle.debugAi) {
                showErrorMessageBox(message);
            } else {
                spdlog::error(message);
            }
            chooseBattleAction(objectMap, battleMsgData, unitId, possibleActions, possibleTargets,
                               battleAction, targetUnitId, attackerUnitId);
            return;
        }
        const bindings::UnitView activeUnitView{unit};

        std::vector<BattleAction> actions;
        actions.reserve(possibleActions->length);
        for (auto& v : *possibleActions) {
            actions.push_back(v);
        }

        const CMidgardID* attTargGroupId{possibleTargets->attackTargetGroupId};
        std::optional<bindings::GroupView> attackTargetGroupView;
        if (const auto* group = getGroup(objectMap, attTargGroupId)) {
            attackTargetGroupView = bindings::GroupView{group, objectMap, attTargGroupId};
        }

        std::vector<int> attackTargets;
        attackTargets.reserve(possibleTargets->attackTargets->length);
        for (auto& v : *possibleTargets->attackTargets) {
            attackTargets.push_back(v);
        }

        const CMidgardID* item1TargGroupId{possibleTargets->item1TargetGroupId};
        std::optional<bindings::GroupView> item1TargetGroupView;
        if (const auto* group = getGroup(objectMap, item1TargGroupId)) {
            item1TargetGroupView = bindings::GroupView{group, objectMap, item1TargGroupId};
        }

        std::vector<int> item1Targets;
        item1Targets.reserve(possibleTargets->item1Targets->length);
        for (auto& v : *possibleTargets->item1Targets) {
            item1Targets.push_back(v);
        }

        const CMidgardID* item2TargGroupId{possibleTargets->item2TargetGroupId};
        std::optional<bindings::GroupView> item2TargetGroupView;
        if (const auto* group = getGroup(objectMap, item2TargGroupId)) {
            item2TargetGroupView = bindings::GroupView{group, objectMap, item2TargGroupId};
        }

        std::vector<int> item2Targets;
        item2Targets.reserve(possibleTargets->item2Targets->length);
        for (auto& v : *possibleTargets->item2Targets) {
            item2Targets.push_back(v);
        }

        int chosenAction = 0;
        bindings::IdView chosenTargetId{(CMidgardID*)nullptr};
        bindings::IdView chosenAttackerId{(CMidgardID*)nullptr};
        sol::tie(chosenAction, chosenTargetId,
                 chosenAttackerId) = (*chooseAction)(battleView, activeUnitView, actions,
                                                     attackTargetGroupView, attackTargets,
                                                     item1TargetGroupView, item1Targets,
                                                     item2TargetGroupView, item2Targets);

        *targetUnitId = chosenTargetId.id;
        *attackerUnitId = chosenAttackerId.id;
        *battleAction = static_cast<BattleAction>(chosenAction);
    } catch (const std::exception& e) {
        const auto message{
            fmt::format("Failed to run '{:s}' script. Reason: {:s}", path.string(), e.what())};

        if (gameSettings().battle.debugAi) {
            showErrorMessageBox(message);
        } else {
            spdlog::error(message);
        }

        *targetUnitId = *unitId;
        *attackerUnitId = *unitId;
        *battleAction = gameSettings().battle.fallbackAction;
    }
}

void __fastcall setUnitFlag5Hooked(game::BattleMsgData* battleMsgData,
                                   int /*%edx*/,
                                   game::CMidgardID* unitId,
                                   bool enabled)
{
    using namespace game;

    UnitInfo* info = BattleMsgDataApi::get().getUnitInfoById(battleMsgData, unitId);
    if (!info)
        return;

    if (gameSettings().allActionsAfterAttack) {
        info->unitFlags.parts.attackedOnceOfTwice = false;
        return;
    }

    info->unitFlags.parts.attackedOnceOfTwice = enabled;
}

game::UpdateDisableResult* __stdcall updateParalyzePetrifyEffectsHooked(
    game::UpdateDisableResult* value,
    game::BattleMsgData* battleMsgData,
    game::UnitInfo* unitInfo,
    game::CMidgardID* unitId)
{
    using namespace game;

    static const auto& battleApi = BattleMsgDataApi::get();

    CMidgardID id = unitInfo->unitId1;

    bool isBroken = false;
    bool isLong = battleApi.getUnitStatus(battleMsgData, &id, BattleStatus::DisableLong);

    if (!battleApi.getUnitStatus(battleMsgData, &id, BattleStatus::Paralyze)
        && !battleApi.getUnitStatus(battleMsgData, &id, BattleStatus::Petrify)) {
        value->isBroken = isBroken;
        value->isLong = isLong;
        return value;
    }

    if (battleApi.getUnitStatus(battleMsgData, &id, BattleStatus::Dead)) {
        value->isBroken = true;
        value->isLong = isLong;
        return value;
    }

    bool isUnit1 = unitInfo->unitId1 == *unitId;
    bool isUnit2 = unitInfo->unitId2 == *unitId;

    if (isUnit1 || isUnit2) {
        if (isLong) {
            if (isUnit2) {
                isBroken = false;
            } else {
                if (gameSettings().extendedBattle.longEffectsUsesPower
                    != baseGameSettings().extendedBattle.longEffectsUsesPower) {
                    UnitInfo* info = battleApi.getUnitInfoById(battleMsgData, unitId);
                    int remainingDuration = unitInfo->disableAppliedRound;
                    remainingDuration -= 1;

                    if (remainingDuration <= 0) {
                        isBroken = true;
                        info->disableAppliedRound = 0;
                    } else {
                        isBroken = false;
                        info->disableAppliedRound = remainingDuration;
                    }
                } else {
                    int curRound = battleMsgData->currentRound;
                    int disableRound = unitInfo->disableAppliedRound;
                    isBroken = battleApi.checkLongEffectDuration(curRound - disableRound);
                }
            }
        } else {
            isBroken = true;
        }
    }

    value->isBroken = isBroken;
    value->isLong = isLong;
    return value;
}

bool __stdcall shouldDisablePoisonHooked(game::BattleMsgData* battleMsgData, game::CMidgardID* unitId)
{
    using namespace game;

    const auto& battleApi = BattleMsgDataApi::get();
    const auto& gSettings = gameSettings();
    const auto& bSettings = baseGameSettings();

    if (!battleApi.getUnitStatus(battleMsgData, unitId, BattleStatus::Poison))
        return false;
    if (!battleApi.getUnitStatus(battleMsgData, unitId, BattleStatus::PoisonLong))
        return true;

    UnitInfo* unitInfo = battleApi.getUnitInfoById(battleMsgData, unitId);

    int curRound = battleMsgData->currentRound;
    int disableRound = unitInfo->poisonAppliedRound;

    bool isDisabled = battleApi.checkLongEffectDuration(curRound - disableRound);

    if (gSettings.extendedBattle.longEffectsUsesPower != bSettings.extendedBattle.longEffectsUsesPower)
    {
        isDisabled = disableRound - 1 <= 0;
        if (isDisabled)
            unitInfo->poisonAppliedRound = 0;
        else
            unitInfo->poisonAppliedRound -= 1;
    }

    return isDisabled;
}

bool __stdcall shouldDisableFrostbiteHooked(game::BattleMsgData* battleMsgData, game::CMidgardID* unitId)
{
    using namespace game;

    auto& battleApi = BattleMsgDataApi::get();
    const auto& gSettings = gameSettings();
    const auto& bSettings = baseGameSettings();

    if (!battleApi.getUnitStatus(battleMsgData, unitId, BattleStatus::Frostbite))
        return false;
    if (!battleApi.getUnitStatus(battleMsgData, unitId, BattleStatus::FrostbiteLong))
        return true;

    UnitInfo* unitInfo = battleApi.getUnitInfoById(battleMsgData, unitId);

    int curRound = battleMsgData->currentRound;
    int disableRound = unitInfo->frostbiteAppliedRound;

    bool isDisabled = battleApi.checkLongEffectDuration(curRound - disableRound);

    if (gSettings.extendedBattle.longEffectsUsesPower
        != bSettings.extendedBattle.longEffectsUsesPower) {
        isDisabled = disableRound - 1 <= 0;
        if (isDisabled)
            unitInfo->frostbiteAppliedRound = 0;
        else
            unitInfo->frostbiteAppliedRound -= 1;
    }

    return isDisabled;
}

bool __stdcall shouldDisableBlisterHooked(game::BattleMsgData* battleMsgData,
                                          game::CMidgardID* unitId)
{
    using namespace game;

    auto& battleApi = BattleMsgDataApi::get();
    const auto& gSettings = gameSettings();
    const auto& bSettings = baseGameSettings();

    if (!battleApi.getUnitStatus(battleMsgData, unitId, BattleStatus::Blister))
        return false;
    if (!battleApi.getUnitStatus(battleMsgData, unitId, BattleStatus::BlisterLong))
        return true;

    UnitInfo* unitInfo = battleApi.getUnitInfoById(battleMsgData, unitId);

    int curRound = battleMsgData->currentRound;
    int disableRound = unitInfo->blisterAppliedRound;

    bool isDisabled = battleApi.checkLongEffectDuration(curRound - disableRound);

    if (gSettings.extendedBattle.longEffectsUsesPower
        != bSettings.extendedBattle.longEffectsUsesPower) {
        isDisabled = disableRound - 1 <= 0;
        if (isDisabled)
            unitInfo->blisterAppliedRound = 0;
        else
            unitInfo->blisterAppliedRound -= 1;
    }

    return isDisabled;
}

bool __stdcall shouldDisableTransformOtherHooked(game::BattleMsgData* battleMsgData,
                                                game::CMidgardID* unitId)
{
    using namespace game;

    auto& battleApi = BattleMsgDataApi::get();
    const auto& gSettings = gameSettings();
    const auto& bSettings = baseGameSettings();

    if (!battleApi.getUnitStatus(battleMsgData, unitId, BattleStatus::TransformLong))
        return false;

    UnitInfo* unitInfo = battleApi.getUnitInfoById(battleMsgData, unitId);

    int curRound = battleMsgData->currentRound;
    int disableRound = unitInfo->transformAppliedRound;

    bool isDisabled = battleApi.checkLongEffectDuration(curRound - disableRound);

    if (gSettings.extendedBattle.longEffectsUsesPower
        != bSettings.extendedBattle.longEffectsUsesPower) {
        isDisabled = disableRound - 1 <= 0;
        if (isDisabled)
            unitInfo->transformAppliedRound = 0;
        else
            unitInfo->transformAppliedRound -= 1;
    }

    return isDisabled;
}

void computeUnitsInitiativeAndAttacksInBattle(game::IMidgardObjectMap* objectMap,
                                              game::BattleMsgData* battleMsgData,
                                              std::vector<game::TempBattleTurn>& entries)
{
    using namespace game;

    const auto& msgDataApi = BattleMsgDataApi::get();
    const auto& idListApi = IdListApi::get();

    GlobalData** globalData = GlobalDataApi::get().getGlobalData();
    if (!globalData || !*globalData || !(*globalData)->globalVariables)
        return;

    GlobalVariablesData* vars = (*globalData)->globalVariables->data;
    if (!vars)
        return;

    const auto& difficulties = DifficultyLevelCategories::get();
    const auto difficultyId = hooks::getScenarioInfo(objectMap)->gameDifficulty.id;

    const auto& initiativeBonus = gameSettings().initiativeBonus;
    unsigned int batInitValue = static_cast<unsigned int>(vars->additionalBattleIni);

    if (difficultyId == difficulties.easy->id) {
        batInitValue = initiativeBonus.easy;
    } else if (difficultyId == difficulties.average->id) {
        batInitValue = initiativeBonus.average;
    } else if (difficultyId == difficulties.hard->id) {
        batInitValue = initiativeBonus.hard;
    } else if (difficultyId == difficulties.veryHard->id) {
        batInitValue = initiativeBonus.veryHard;
    }

    int lowerIniValue = vars->battleLowerIni;

    BattleMsgDataApi::get().beforeBattleRound(battleMsgData);
    battleMsgData->battleStateFlags2.parts.shouldUpdateUnitEffects = true;

    UnitInfoList list;
    idListApi.constructor(reinterpret_cast<IdList*>(&list));
    msgDataApi.getUnitInfos(battleMsgData, &list, true);

    for (UnitInfoListIterator it = list.begin(); it != list.end(); ++it) {
        const CMidgardID unitId = it->unitId1;

        UnitInfo* original = msgDataApi.getUnitInfoById(battleMsgData, &unitId);
        if (!original)
            continue;

        if (original->unitFlags.parts.retreatingAfterWait) {
            original->unitFlags.parts.retreatingAfterWait = false;
            continue;
        }

        if (msgDataApi.getUnitStatus(battleMsgData, &unitId, BattleStatus::Hidden))
            continue;
        if (msgDataApi.getUnitStatus(battleMsgData, &unitId, BattleStatus::Dead))
            continue;
        if (msgDataApi.getUnitStatus(battleMsgData, &unitId, BattleStatus::Retreated))
            continue;
        if (msgDataApi.getUnitStatus(battleMsgData, &unitId, BattleStatus::Unsummoned))
            continue;

        IAttack* attack = gameFunctions().getAttackById(objectMap, &unitId, 1, true);
        if (!attack)
            continue;

        int attackIni = attack->vftable->getInitiative(attack);
        int initiative = gameFunctions().generateRandomNumber(batInitValue) + attackIni;

        if (msgDataApi.getUnitStatus(battleMsgData, &unitId, BattleStatus::LowerInitiative)) {
            initiative -= initiative * lowerIniValue / 100;

            if (!msgDataApi.getUnitStatus(battleMsgData, &unitId,
                                          BattleStatus::LowerInitiativeLong))
                msgDataApi.setUnitStatus(battleMsgData, &unitId, BattleStatus::LowerInitiative,
                                         false);
        }

        // int attacksCount = (unitAttacksTwice(objectMap, &unitId) ? 1 : 0) + 1;
        CMidUnit* unit = gameFunctions().findUnitById(objectMap, &unitId);
        IUsSoldier* soldier = gameFunctions().castUnitImplToSoldier(unit->unitImpl);
        int attacksCount = hooks::getAttackCount(soldier);

        entries.push_back({unitId, initiative, attacksCount});
    }

    idListApi.destructor(reinterpret_cast<IdList*>(&list));
}

bool __stdcall addAdditionalTurnsToHealersHooked(game::IMidgardObjectMap* objectMap,
                                                 game::BattleMsgData* battleMsgData)
{
    using namespace game;

    const auto& msgDataApi = BattleMsgDataApi::get();
    const auto& idListApi = IdListApi::get();
    const auto& intSetApi = IntSetApi::get();

    IdList unitIdList;
    idListApi.constructor(&unitIdList);

    /*for (int i = 0; i < 13; ++i) {
        const CMidgardID* id = &battleMsgData->turnsOrder[i].unitId;
        if (*id != invalidId)
            idListApi.pushBack(&unitIdList, id);
    }*/
    BattleTurn* turns = battleMsgData->turnsOrder.patched;
    int count = static_cast<int>(TurnsOrderCountPatched); // 26
    if (!turns) {
        turns = battleMsgData->turnsOrder.original;
        count = 13;
    }

    for (int i = 0; i < count; ++i) {
        const CMidgardID* id = &turns[i].unitId;
        if (*id != invalidId)
            idListApi.pushBack(&unitIdList, id);
    }

    for (IdListIterator it = unitIdList.begin(); it != unitIdList.end(); ++it) {
        const CMidgardID unitId = *it;
        while (msgDataApi.decreaseUnitAttacks(battleMsgData, const_cast<CMidgardID*>(&unitId)))
            ;
    }

    idListApi.destructor(&unitIdList);

    battleMsgData->battleStateFlags2.parts.shouldUpdateUnitEffects = true;

    std::vector<TempBattleTurn> entries;
    computeUnitsInitiativeAndAttacksInBattle(objectMap, battleMsgData, entries);

    std::stable_sort(entries.begin(), entries.end(),
                     [](const TempBattleTurn& a, const TempBattleTurn& b) {
                         return a.initiative > b.initiative;
                     });

    bool healingCanBeApplied = false;

    for (const auto& entry : entries) {
        int healAttackNumber = gameFunctions().getUnitHealAttackNumber(objectMap, &entry.unitId);
        if (healAttackNumber <= 0)
            continue;

        (void)gameFunctions().getAttackById(objectMap, &entry.unitId, healAttackNumber, true);

        IBatAttack* attack = gameFunctions().createBatAttackWrapper(
            objectMap, 0, battleMsgData, const_cast<CMidgardID*>(&entry.unitId),
            const_cast<CMidgardID*>(&entry.unitId), healAttackNumber, 0);
        if (!attack)
            continue;

        TargetSet targetsList;
        intSetApi.constructor(&targetsList);

        attack->vftable->fillTargetsList(attack, objectMap, battleMsgData, &targetsList);

        bool healHasTargets = (targetsList.length > 0);

        intSetApi.destructor(&targetsList);
        attack->vftable->destructor(attack, true);

        if (healHasTargets) {
            CMidUnit* unit = gameFunctions().findUnitById(objectMap, &entry.unitId);
            IUsSoldier* soldier = gameFunctions().castUnitImplToSoldier(unit->unitImpl);
            int attacks = hooks::getAttackCount(soldier);
            msgDataApi.addBattleTurn(battleMsgData, const_cast<CMidgardID*>(&entry.unitId),
                                     static_cast<char>(attacks));
            healingCanBeApplied = true;
        }
    }

    return healingCanBeApplied;
}

bool CheckAndProcessUnitDeath(game::IMidgardObjectMap* objectMap, game::BattleMsgData* battleMsgData, game::CMidgardID* unitId)
{
    using namespace game;

    static const auto& battleApi = BattleMsgDataApi::get();

    CMidUnit* unit;
    bool result = false;

    unit = gameFunctions().findUnitById(objectMap, unitId);

    int hp = unit->currentHp;

    if (hp <= 0)
    {
        battleApi.setUnitStatus(battleMsgData, unitId, BattleStatus::Dead, 1);
        battleApi.setUnitStatus(battleMsgData, unitId, BattleStatus::XpCounted, 1);

        battleApi.setUnitStatus(battleMsgData, unitId, BattleStatus::BoostDamageLvl1, 0);
        battleApi.setUnitStatus(battleMsgData, unitId, BattleStatus::BoostDamageLvl2, 0);
        battleApi.setUnitStatus(battleMsgData, unitId, BattleStatus::BoostDamageLvl3, 0);
        battleApi.setUnitStatus(battleMsgData, unitId, BattleStatus::BoostDamageLvl4, 0);
        battleApi.setUnitStatus(battleMsgData, unitId, BattleStatus::BoostDamageLong, 0);

        battleApi.setUnitStatus(battleMsgData, unitId, BattleStatus::LowerDamageLvl1, 0);
        battleApi.setUnitStatus(battleMsgData, unitId, BattleStatus::LowerDamageLvl2, 0);
        battleApi.setUnitStatus(battleMsgData, unitId, BattleStatus::LowerDamageLong, 0);

        battleApi.setUnitStatus(battleMsgData, unitId, BattleStatus::LowerInitiative, 0);
        battleApi.setUnitStatus(battleMsgData, unitId, BattleStatus::LowerInitiativeLong, 0);

        battleApi.setUnitStatus(battleMsgData, unitId, BattleStatus::Poison, 0);
        battleApi.setUnitStatus(battleMsgData, unitId, BattleStatus::PoisonLong, 0);
        battleApi.setUnitStatus(battleMsgData, unitId, BattleStatus::Frostbite, 0);
        battleApi.setUnitStatus(battleMsgData, unitId, BattleStatus::FrostbiteLong, 0);
        battleApi.setUnitStatus(battleMsgData, unitId, BattleStatus::Blister, 0);
        battleApi.setUnitStatus(battleMsgData, unitId, BattleStatus::BlisterLong, 0);

        battleApi.setUnitStatus(battleMsgData, unitId, BattleStatus::Retreat, 0);
        battleApi.setUnitStatus(battleMsgData, unitId, BattleStatus::Defend, 0);

        while (BattleMsgDataApi::get().decreaseUnitAttacks(battleMsgData, unitId));

        result = true;
    }

    return result;
}

// Save battleMsgData for future
int __fastcall startBattleHooked(game::IMidMsgSender* thisptr,
                                 int /*%edx*/,
                                 bool duelMode,
                                 const game::CMidgardID* attackerGroupId,
                                 const game::CMidgardID* defenderGroupId)
{
    using namespace game;

    int result = getOriginalFunctions().startBattle(thisptr, duelMode, attackerGroupId,
                                                    defenderGroupId);

    clearServerBattleMsgData();

    return result;
}

game::BattleMsgData* __fastcall initWithDataHooked(game::BattleMsgData* battleMsgData,
                                                   int /*%edx*/,
                                                   const game::IMidgardObjectMap* objectMap,
                                                   const game::CMidgardID* stackAttackerId,
                                                   const game::CMidgardID* stackDefenderId)
{
    using namespace game;

    BattleMsgData* result = getOriginalFunctions().initWithData(battleMsgData, objectMap, stackAttackerId, stackDefenderId);

    setServerBattleMsgData(result);

    return result;
}

//void __fastcall battleMsgDataCopyTurnsOrderIdsToListHooked(game::BattleMsgData* thisptr,
//                                                     game::IdList* unitIdList)
//{
//    using namespace game;
//
//    IdListApi::get().clear(unitIdList);
//
//    const BattleTurn* turns = thisptr->turnsOrder;
//    int count = static_cast<int>(TurnsOrderCountPatched);
//    if (!turns) {
//        turns = thisptr->turnsOrder;
//        count = 13;
//    }
//
//    for (int i = 0; i < count; ++i) {
//        if (turns[i].unitId.value != invalidId.value) {
//            IdListApi::get().pushBack(unitIdList, &turns[i].unitId);
//        }
//    }
//}

void __fastcall copyTurnsOrderIdsToListHooked(game::BattleMsgData* thisptr,
                                              int /*%edx*/,
                                                        game::IdList* unitIdList)
{
    using namespace game;

    const auto& listApi = IdListApi::get();
    const auto& idApi = CMidgardIDApi::get();

    listApi.clear(unitIdList);

    const BattleTurn* turns = thisptr->turnsOrder.patched;
    int count = static_cast<int>(TurnsOrderCountPatched); // 26
    if (!turns) {
        turns = thisptr->turnsOrder.original;
        count = 13;
    }

    for (int i = 0; i < count; ++i) {
        if (turns[i].unitId.value != invalidId.value) {
            CMidgardID id;
            CMidgardID* unitId = idApi.validateId(&id, turns[i].unitId);
            listApi.pushBack(unitIdList, unitId);
        }
    }
}

signed int __fastcall giveAttackHooked(game::BattleMsgData* thisptr,
                                       int /*%edx*/,
                                    game::CMidgardID* unitId,
                                    char attacksCount,
                                    int lastIndex)
{
    using namespace game;

    BattleTurn* turns = thisptr->turnsOrder.patched;
    int count = static_cast<int>(TurnsOrderCountPatched); // 26
    if (!turns) {
        turns = thisptr->turnsOrder.original;
        count = 13;
    }

    for (int i = count - 1; i > lastIndex; --i)
        turns[i] = turns[i - 1];

    turns[lastIndex].unitId = *unitId;
    turns[lastIndex].attackCount = attacksCount;

    return lastIndex;
}

void __fastcall clearTurnsOrderHooked(game::BattleMsgData* thisptr, int /*%edx*/)
{
    using namespace game;

    BattleTurn* turns = thisptr->turnsOrder.patched;
    int count = static_cast<int>(TurnsOrderCountPatched); // 26
    if (!turns) {
        turns = thisptr->turnsOrder.original;
        count = 13;
    }

    for (int i = 0; i < count; ++i) {
        turns[i].unitId = invalidId;
        turns[i].attackCount = 0;
    }
}

void removeDeadUnitsAttacks(game::IMidgardObjectMap* objectMap,
                            game::IdList* unitIdList,
                            game::BattleMsgData* battleMsgData)
{
    using namespace game;
    const auto& listApi = IdListApi::get();
    const auto& battleApi = BattleMsgDataApi::get();
    const auto& fn = gameFunctions();

    for (IdListIterator it = unitIdList->begin(); it != unitIdList->end();) {
        const CMidgardID unitId = *it;
        CMidUnit* unit = fn.findUnitById(objectMap, &unitId);

        if (!unit || unit->currentHp <= 0) {
            while (battleApi.decreaseUnitAttacks(battleMsgData, &unitId))
                ;
            IdListIterator next = it;
            ++next;
            listApi.erase(unitIdList, it);
            it = next;
        } else {
            ++it;
        }
    }
}

bool unitsHaveBattleTurns(game::IMidgardObjectMap* objectMap, game::BattleMsgData* battleMsgData)
{
    using namespace game;
    const auto& listApi = IdListApi::get();
    const auto& battleApi = BattleMsgDataApi::get();

    IdList unitIdList;
    listApi.constructor(&unitIdList);
    battleApi.copyTurnsOrderIdsToList(battleMsgData, &unitIdList);
    removeDeadUnitsAttacks(objectMap, &unitIdList, battleMsgData);

    const bool notEmpty = unitIdList.length != 0;
    listApi.destructor(&unitIdList);
    return notEmpty;
}

void clearDotStatuses(game::BattleMsgData* battleMsgData)
{
    using namespace game;
    const auto& battleApi = BattleMsgDataApi::get();
    const auto& listApi = UnitInfoListApi::get();

    UnitInfoList list;
    listApi.constructor(&list);
    battleApi.getUnitInfos(battleMsgData, &list, /*filterHidden*/ false);

    for (auto& info : list) {
        const CMidgardID unitId = info.unitId1;

        if (battleApi.getUnitStatus(battleMsgData, &unitId, BattleStatus::Poison)) {
            battleApi.setUnitStatus(battleMsgData, &unitId, BattleStatus::Poison, false);
            battleApi.setUnitStatus(battleMsgData, &unitId, BattleStatus::PoisonLong, false);
        }
        if (battleApi.getUnitStatus(battleMsgData, &unitId, BattleStatus::Frostbite)) {
            battleApi.setUnitStatus(battleMsgData, &unitId, BattleStatus::Frostbite, false);
            battleApi.setUnitStatus(battleMsgData, &unitId, BattleStatus::FrostbiteLong, false);
        }
        if (battleApi.getUnitStatus(battleMsgData, &unitId, BattleStatus::Blister)) {
            battleApi.setUnitStatus(battleMsgData, &unitId, BattleStatus::Blister, false);
            battleApi.setUnitStatus(battleMsgData, &unitId, BattleStatus::BlisterLong, false);
        }

        UnitInfo* ui = battleApi.getUnitInfoById(battleMsgData, &unitId);
        if (ui) {
            ui->poisonAppliedRound = 0;
            ui->frostbiteAppliedRound = 0;
            ui->blisterAppliedRound = 0;
        }
    }

    listApi.destructor(&list);
}

bool isBattleRoundEqualToBatRound(game::IMidgardObjectMap* objectMap,
                                  game::BattleMsgData* battleMsgData)
{
    using namespace game;
    const auto& listApi = IdListApi::get();
    const auto& battleApi = BattleMsgDataApi::get();
    const auto& fn = gameFunctions();

    IdList unitIdList;
    listApi.constructor(&unitIdList);
    battleApi.copyTurnsOrderIdsToList(battleMsgData, &unitIdList);

    bool result = false;

    if (unitIdList.length == 0) {
        const bool fastBattle = battleMsgData->battleStateFlags.parts.fastBattle;

        const bool anyHuman = fn.isGroupOwnerPlayerHuman(objectMap, &battleMsgData->attackerGroupId)
                              || fn.isGroupOwnerPlayerHuman(objectMap,
                                                            &battleMsgData->defenderGroupId);

        if (fastBattle || !anyHuman) {
            GlobalData** globalData = GlobalDataApi::get().getGlobalData();
            if (globalData && *globalData && (*globalData)->globalVariables) {
                GlobalVariablesData* vars = (*globalData)->globalVariables->data;
                if (vars)
                    result = battleMsgData->currentRound == vars->batRound;
            }
        }
    }

    listApi.destructor(&unitIdList);
    return result;
}

int __stdcall postProcessBattleAfterTurnHooked(game::IMidgardObjectMap* objectMap,
                                               game::BattleMsgData* battleMsgData)
{
    using namespace game;

    const auto& battleApi = BattleMsgDataApi::get();
    const auto& batApi = CBatLogicApi::get();
    const auto& listApi = UnitInfoListApi::get();

    int continueBattle = 0;

    if (unitsHaveBattleTurns(objectMap, battleMsgData)) {
        if (!countUnitsThatCanFight(battleMsgData, true)
            || (continueBattle = countUnitsThatCanFight(battleMsgData, false)) == 0) {
            if (battleMsgData->battleStateFlags.parts.afterBattle) {
                continueBattle = unitsHaveBattleTurns(objectMap, battleMsgData);
                if (continueBattle)
                    return continueBattle;
                battleMsgData->battleStateFlags.parts.afterBattle = false;
            } else if (battleApi.addAdditionalTurnsToHealers(objectMap, battleMsgData)) {
                clearDotStatuses(battleMsgData);
                battleMsgData->battleStateFlags.parts.afterBattle = true;
                return unitsHaveBattleTurns(objectMap, battleMsgData);
            }
            batApi.updateUnitsBattleXp(objectMap, battleMsgData);
        }
    } else {
        battleMsgData->battleStateFlags.parts.afterBattle = false;
        batApi.updateUnitsBattleXp(objectMap, battleMsgData);

        const bool equalToBatRound = isBattleRoundEqualToBatRound(objectMap, battleMsgData);
        battleApi.randomizeUnitTurnSequence(objectMap, battleMsgData);

        continueBattle = unitsHaveBattleTurns(objectMap, battleMsgData);

        if (continueBattle && equalToBatRound) {
            UnitInfoList list;
            listApi.constructor(&list);
            battleApi.getUnitInfos(battleMsgData, &list, true);

            for (auto& unitInfo : list) {
                if (!unitInfo.unitFlags.parts.attacker)
                    continue;

                const CMidgardID unitId = unitInfo.unitId1;

                if (!battleApi.getUnitStatus(battleMsgData, &unitId, BattleStatus::Dead)
                    && !battleApi.getUnitStatus(battleMsgData, &unitId, BattleStatus::Retreated)
                    && !battleApi.getUnitStatus(battleMsgData, &unitId, BattleStatus::Hidden)) {
                    battleApi.setUnitStatus(battleMsgData, &unitId, BattleStatus::Retreat, true);
                    battleApi.setUnitStatus(battleMsgData, &unitId, BattleStatus::Paralyze, false);
                    battleApi.setUnitStatus(battleMsgData, &unitId, BattleStatus::Petrify, false);
                    battleApi.setUnitStatus(battleMsgData, &unitId, BattleStatus::DisableLong,
                                            false);
                }
            }

            listApi.destructor(&list);
        }
    }

    return continueBattle;
}

// ??? ApplyCBatAttackPoisonEffect ????????????????????????????????????????
void applyCBatAttackPoisonEffect(game::IMidgardObjectMap* objectMap,
                                                 game::CMidgardID* unitId,
                                                 game::BattleMsgData* battleMsgData,
                                                 game::CResultSender* resultSender)
{
    using namespace game;
    const auto& battleApi = BattleMsgDataApi::get();
    const auto& idListApi = IdListApi::get();
    const auto& fn = gameFunctions();

    const bool isAttacker = battleApi.isUnitAttacker(battleMsgData, unitId);

    BattleAttackInfo* innerInfo = new BattleAttackInfo{};
    allocAndInitBattleAttackInfo(*innerInfo, unitId, isAttacker,
                                 /*effect*/ 6, /*attackNumber*/ 1, &emptyId);
    idListApi.constructor(reinterpret_cast<IdList*>(&innerInfo->unitsInfo));

    BattleAttackInfo* batAttackStatePtr = innerInfo;

    LAttackClass* attackClass = nullptr;
    if (IAttack* attack = fn.getAttackById(objectMap, unitId, 1, true))
        attackClass = attack->vftable->getAttackClass(attack);

    // CreateBattleAttackEffect(0, unitId) ? CBatAttackPoisonEffect
    IBatAttack* poisonAttack = createBattleAttackEffect(0, unitId);
    poisonAttack->vftable->onHit(poisonAttack, objectMap, battleMsgData, unitId,
                                 &batAttackStatePtr);

    resultSender->vftable->sendBattleResultMsg(resultSender, objectMap, battleMsgData,
                                               reinterpret_cast<const BattleAttackInfo*>(
                                                   &batAttackStatePtr),
                                               attackClass);

    poisonAttack->vftable->destructor(poisonAttack, true);

    idListApi.destructor(reinterpret_cast<IdList*>(&innerInfo->unitsInfo));
    delete innerInfo;
}

// ??? ApplyCBatAttackFrostbiteEffect ?????????????????????????????????????
void applyCBatAttackFrostbiteEffect(game::IMidgardObjectMap* objectMap,
                                                    game::CMidgardID* unitId,
                                                    game::BattleMsgData* battleMsgData,
                                                    game::CResultSender* resultSender)
{
    using namespace game;
    const auto& battleApi = BattleMsgDataApi::get();
    const auto& idListApi = IdListApi::get();
    const auto& fn = gameFunctions();

    const bool isAttacker = battleApi.isUnitAttacker(battleMsgData, unitId);

    BattleAttackInfo* innerInfo = new BattleAttackInfo{};
    allocAndInitBattleAttackInfo(*innerInfo, unitId, isAttacker,
                                 /*effect*/ 7, /*attackNumber*/ 1, &emptyId);
    idListApi.constructor(reinterpret_cast<IdList*>(&innerInfo->unitsInfo));

    BattleAttackInfo* batAttackStatePtr = innerInfo;

    LAttackClass* attackClass = nullptr;
    if (IAttack* attack = fn.getAttackById(objectMap, unitId, 1, true))
        attackClass = attack->vftable->getAttackClass(attack);

    // CreateBattleAttackEffect(1, unitId) ? CBatAttackFrostbiteEffect
    IBatAttack* frostbiteAttack = createBattleAttackEffect(1, unitId);
    frostbiteAttack->vftable->onHit(frostbiteAttack, objectMap, battleMsgData, unitId,
                                    &batAttackStatePtr);

    resultSender->vftable->sendBattleResultMsg(resultSender, objectMap, battleMsgData,
                                               reinterpret_cast<const BattleAttackInfo*>(
                                                   &batAttackStatePtr),
                                               attackClass);

    frostbiteAttack->vftable->destructor(frostbiteAttack, true);

    idListApi.destructor(reinterpret_cast<IdList*>(&innerInfo->unitsInfo));
    delete innerInfo;
}

// ??? ApplyCBatAttackBlisterEffect ???????????????????????????????????????
void applyCBatAttackBlisterEffect(game::IMidgardObjectMap* objectMap,
                                  game::CMidgardID* unitId,
                                  game::BattleMsgData* battleMsgData,
                                  game::CResultSender* resultSender)
{
    using namespace game;
    const auto& battleApi = BattleMsgDataApi::get();
    const auto& idListApi = IdListApi::get();
    const auto& fn = gameFunctions();

    const bool isAttacker = battleApi.isUnitAttacker(battleMsgData, unitId);

    BattleAttackInfo* innerInfo = new BattleAttackInfo{};
    allocAndInitBattleAttackInfo(*innerInfo, unitId, isAttacker,
                                 /*effect*/ 8, /*attackNumber*/ 1, &emptyId);
    idListApi.constructor(reinterpret_cast<IdList*>(&innerInfo->unitsInfo));

    BattleAttackInfo* batAttackStatePtr = innerInfo;

    LAttackClass* attackClass = nullptr;
    if (IAttack* attack = fn.getAttackById(objectMap, unitId, 1, true))
        attackClass = attack->vftable->getAttackClass(attack);

    // CreateBattleAttackEffect(2, unitId) ? CBatAttackBlisterEffect
    IBatAttack* blisterAttack = createBattleAttackEffect(2, unitId);
    blisterAttack->vftable->onHit(blisterAttack, objectMap, battleMsgData, unitId,
                                  &batAttackStatePtr);

    resultSender->vftable->sendBattleResultMsg(resultSender, objectMap, battleMsgData,
                                               reinterpret_cast<const BattleAttackInfo*>(
                                                   &batAttackStatePtr),
                                               attackClass);

    blisterAttack->vftable->destructor(blisterAttack, true);

    idListApi.destructor(reinterpret_cast<IdList*>(&innerInfo->unitsInfo));
    delete innerInfo;
}

////////////////////////
game::BattleMsgData* getServerBattleMsgData()
{
    return g_serverBattleMsgData.load(std::memory_order_acquire);
}
void setServerBattleMsgData(game::BattleMsgData* m)
{
    g_serverBattleMsgData.store(m, std::memory_order_release);
}
void clearServerBattleMsgData()
{
    g_serverBattleMsgData.store(nullptr, std::memory_order_release);
}

} // namespace hooks
