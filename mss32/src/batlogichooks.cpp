/*
 * This file is part of the modding toolset for Disciples 2.
 * (https://github.com/VladimirMakeev/D2ModdingToolset)
 * Copyright (C) 2025 Alexey Voskresensky.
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

#include "batlogichooks.h"
#include "batlogic.h"
#include "battlemsgdata.h"
#include "battlemsgdatahooks.h"
#include "game.h"
#include "midunit.h"
#include "originalfunctions.h"
#include "unitinfolist.h"
#include "battlemsgdataviewmutable.h"
#include "gameutils.h"
#include "groupview.h"
#include "scripts.h"
#include "resultsender.h"
#include "untransformeffecthooks.h"
#include <spdlog/spdlog.h>

// For Reverse BatLogic
#include <immunecat.h>
#include <usunit.h>
#include <mempool.h>
#include <batattack.h>
#include <idlist.h>
#include <itemcategory.h>
#include "attacktypepairvector.h"
#include <miditem.h>
#include <itemutils.h>
#include <unitgenerator.h>
#include <idlistutils.h>
#include <hooks.h>
#include <battleloginterf.h>
#include <unitutils.h>
#include <midplayer.h>
#include <modifierutils.h>

namespace game {
    enum ATTACK_TYPE : int
{
    ATTACK_TYPE_NORMAL      = 0,   // Attack
    ATTACK_TYPE_SKIP        = 1,
    ATTACK_TYPE_RETREAT     = 2,
    ATTACK_TYPE_WAIT        = 3,
    ATTACK_TYPE_DEFEND      = 4,
    ATTACK_TYPE_AUTO_BATTLE = 5,
    ATTACK_TYPE_USE_ITEM    = 6,
    ATTACK_TYPE_RESOLVE     = 7,
};
    
    enum ATTACK_MODE : int
    {
        ATTACK_MODE_NORMAL = 0,
        ATTACK_MODE_SKIP = 1,
        ATTACK_MODE_RETREAT = 2,
        ATTACK_MODE_WAIT = 9,
        ATTACK_MODE_DEFEND = 10,
        ATTACK_MODE_AUTO_BATTLE = 11,
        ATTACK_MODE_USE_ITEM = 12,
        ATTACK_MODE_RESOLVE = 17,
        ATTACK_MODE_NONE = 18,
    };
    }

namespace hooks {

game::CBatLogic* __fastcall batLogicCtorHooked(game::CBatLogic* thisptr,
                                               int /*%edx*/,
                                               game::IMidgardObjectMap* objectMap,
                                               game::BattleMsgData* battleMsgData)
{
    thisptr->battleMsgData = battleMsgData;
    thisptr->objectMap = objectMap;
    thisptr->vftable = game::CBatLogicApi::vftable();

    return thisptr;
}

game::CBatLogic* __fastcall batLogicDtorHooked(game::CBatLogic* thisptr)
{
    thisptr->vftable = game::CBatLogicApi::vftable();
    thisptr->battleMsgData = nullptr;
    thisptr->objectMap = nullptr;

    return thisptr;
}

////////////////////////////////////
// Helpers
////////////////////////////////////

//0x62384b
game::CMidgardID* getFirstTurnUnitId(const game::BattleMsgData* thisptr, game::CMidgardID* value)
{
    using namespace game;

    const auto& idApi = CMidgardIDApi::get();

    /*for (int i = 0; i < 13; ++i) {
        if (thisptr->turnsOrder[i].unitId != invalidId) {
            idApi.validateId(value, thisptr->turnsOrder[i].unitId);
            return value;
        }
    }
    *value = emptyId;
    return value;*/

    /*for (int i = 0; i < 13; ++i) {
        const BattleTurn& turn = thisptr->turnsOrder[i];
        if (turn.unitId != invalidId && turn.attackCount > 0) {
            *value = turn.unitId;
            return value;
        }
    }
    *value = emptyId;
    return value;*/
    const BattleTurn* turns = thisptr->turnsOrder.patched;
    int count = static_cast<int>(TurnsOrderCountPatched); // 26
    if (!turns) {
        turns = thisptr->turnsOrder.original;
        count = 13;
    }

    for (int i = 0; i < count; ++i) {
        const BattleTurn& turn = turns[i];
        if (turn.unitId != invalidId && turn.attackCount > 0) {
            *value = turn.unitId;
            return value;
        }
    }
    *value = emptyId;
    return value;
}

game::CMidgardID* __fastcall getFirstValidTurnUnitIdHooked(game::CBatLogic* thisptr,
                                                           int /*%edx*/,
                                                           game::CMidgardID* value)
{
    using namespace game;

    const auto& battleMsgDataApi = BattleMsgDataApi::get();

    CMidgardID unitId;
    getFirstTurnUnitId(thisptr->battleMsgData, &unitId);

    if (unitId == emptyId) {
        battleMsgDataApi.randomizeUnitTurnSequence(thisptr->objectMap, thisptr->battleMsgData);

        CMidgardID id2;
        getFirstTurnUnitId(thisptr->battleMsgData, &id2);
        unitId = id2;
    }

    *value = unitId;
    return value;
}

game::ATTACK_MODE getAttackModeByType(game::ATTACK_TYPE attackType)
{
    using namespace game;

    switch (attackType) {
    case ATTACK_TYPE_NORMAL:
        return ATTACK_MODE_NORMAL;
    case ATTACK_TYPE_DEFEND:
        return ATTACK_MODE_DEFEND;
    case ATTACK_TYPE_SKIP:
        return ATTACK_MODE_SKIP;
    case ATTACK_TYPE_RETREAT:
        return ATTACK_MODE_RETREAT;
    case ATTACK_TYPE_WAIT:
        return ATTACK_MODE_WAIT;
    case ATTACK_TYPE_AUTO_BATTLE:
        return ATTACK_MODE_AUTO_BATTLE;
    case ATTACK_TYPE_RESOLVE:
        return ATTACK_MODE_RESOLVE;
    case ATTACK_TYPE_USE_ITEM:
        return ATTACK_MODE_USE_ITEM;
    }
    return ATTACK_MODE_NONE;
}

//void incAttacksInTurn(game::BattleMsgData* thisptr, const game::CMidgardID* unitId)
//{
//    for (int i = 0; i < 13; ++i) {
//        if (thisptr->turnsOrder[i].unitId == *unitId) {
//            ++thisptr->turnsOrder[i].attackCount;
//            return;
//        }
//    }
//}
void incAttacksInTurn(game::BattleMsgData* thisptr, const game::CMidgardID* unitId)
{
    using namespace game;

    if (!unitId)
        return;

    BattleTurn* turns = thisptr->turnsOrder.patched;
    int count = static_cast<int>(TurnsOrderCountPatched); // 26
    if (!turns) {
        turns = thisptr->turnsOrder.original;
        count = 13;
    }

    for (int i = 0; i < count; ++i) {
        if (turns[i].unitId == *unitId) {
            ++turns[i].attackCount;
            return;
        }
    }
}

bool isUnharmfulAttack(game::IMidgardObjectMap* objectMap,
                       const game::CMidgardID* unitId,
                       game::IAttack* attackImpl)
{
    (void)objectMap;
    (void)unitId;

    if (!attackImpl)
        return true;

    const auto& categories = game::AttackClassCategories::get();
    game::LAttackClass* attackClass = attackImpl->vftable->getAttackClass(attackImpl);

    return attackClass->id == categories.heal->id || attackClass->id == categories.boostDamage->id
           || attackClass->id == categories.revive->id || attackClass->id == categories.cure->id
           || attackClass->id == categories.giveAttack->id
           || attackClass->id == categories.doppelganger->id
           || attackClass->id == categories.transformSelf->id
           || attackClass->id == categories.summon->id
           || attackClass->id == categories.bestowWards->id;
}

game::IBatAttack* createBatAttack(game::IMidgardObjectMap* objectMap,
                                  game::ATTACK_TYPE attackType,
                                  game::BattleMsgData* battleMsgData,
                                  game::CMidgardID* unitId,
                                  game::CMidgardID* targetId,
                                  int attackIndex,
                                  bool a7)
{
    return game::gameFunctions().createBatAttackWrapper(objectMap, static_cast<int>(attackType),
                                                        battleMsgData, unitId, targetId,
                                                        attackIndex, static_cast<char>(a7));
}

bool firstAttackShouldAlwaysHit(game::IAttack* attackImpl,
                                const game::IdList* attackTargets,
                                const game::BattleMsgData* battleMsgData)
{
    using namespace game;

    if (!attackImpl)
        return false;

    const auto& reachCategories = AttackReachCategories::get();
    const auto& classCategories = AttackClassCategories::get();

    LAttackReach* attackReach = attackImpl->vftable->getAttackReach(attackImpl);
    if (attackReach->id != reachCategories.all->id)
        return false;

    LAttackClass* attackClass = attackImpl->vftable->getAttackClass(attackImpl);
    bool isParalyzeOrPetrify = attackClass->id == classCategories.paralyze->id
                               || attackClass->id == classCategories.petrify->id;

    if (isParalyzeOrPetrify && battleMsgData->currentRound > 40)
        return false;

    return attackTargets->length > 3;
}

int getMaxTargetCountAllowedToBeHit(game::IAttack* attackImpl, const game::IdList* attackTargets)
{
    using namespace game;

    int targetCount = static_cast<int>(attackTargets->length);

    if (!attackImpl)
        return targetCount;

    const auto& classCategories = AttackClassCategories::get();
    const auto& reachCategories = AttackReachCategories::get();

    LAttackClass* attackClass = attackImpl->vftable->getAttackClass(attackImpl);
    if (attackClass->id != classCategories.transformOther->id)
        return targetCount;

    LAttackReach* attackReach = attackImpl->vftable->getAttackReach(attackImpl);
    if (attackReach->id != reachCategories.all->id)
        return targetCount;

    if (targetCount & 1)
        ++targetCount;

    return targetCount / 2;
}

void allocAndInitBattleAttackInfo(game::BattleAttackInfo& info,
                                  const game::CMidgardID* unitId,
                                  bool attacker,
                                  int attackEffect,
                                  int attackNumber,
                                  const game::CMidgardID* itemId)
{
    info.unitId = *unitId;
    info.attacker = attacker;
    info.effect = static_cast<game::AttackEffect>(attackEffect);
    info.attackNumber = attackNumber;
    info.id = *itemId;
}

game::LAttackClass* getItemAttackClassByUnitId(game::IMidgardObjectMap* objectMap,
                                               const game::CMidgardID* unitId)
{
    using namespace game;

    const auto& classCategories = AttackClassCategories::get();
    const auto& itemCategories = ItemCategories::get();

    if (CMidgardIDApi::get().getType(unitId) != IdType::Item)
        return classCategories.damage;

    const IItem* globalItem = hooks::getGlobalItemById(objectMap, unitId);
    if (!globalItem)
        return classCategories.heal;

    const LItemCategory* category = globalItem->vftable->getCategory(globalItem);
    if (!category)
        return classCategories.heal;

    if (category->id == itemCategories.potionBoost->id)
        return classCategories.boostDamage;
    if (category->id == itemCategories.potionHeal->id)
        return classCategories.heal;
    if (category->id == itemCategories.potionRevive->id)
        return classCategories.revive;

    return classCategories.heal;
}

int RemoveDeadUnitsFromList(game::IMidgardObjectMap* objectMap, game::IdList* aliveUnits)
{
    using namespace game;

    const auto& listApi = IdListApi::get();

    for (IdListIterator it = aliveUnits->begin(); it != aliveUnits->end();) {
        CMidgardID unitId = *it;
        CMidUnit* unit = gameFunctions().findUnitById(objectMap, &unitId);

        if (unit && unit->currentHp > 0) {
            ++it;
        } else {
            IdListIterator next = it;
            ++next;
            listApi.erase(aliveUnits, it);
            it = next;
        }
    }

    return 0;
}

bool unitAttacksTwice(game::IMidgardObjectMap* objectMap, const game::CMidgardID* unitId)
{
    using namespace game;
    CMidUnit* unit = gameFunctions().findUnitById(objectMap, unitId);
    if (!unit || !unit->unitImpl)
        return false;
    IUsSoldier* soldier = gameFunctions().castUnitImplToSoldier(unit->unitImpl);
    if (!soldier)
        return false;
    return soldier->vftable->getAttackTwice(soldier);
}

// 0x6279d9  sub_6279D9 ?
void postProcessUnitAfterTurn(game::IMidgardObjectMap* objectMap,
                              game::BattleMsgData* battleMsgData,
                              const game::CMidgardID* unitId)
{
    using namespace game;

    const auto& listApi = IdListApi::get();

    BattleMsgDataApi::get().decreaseUnitAttacks(battleMsgData, unitId);

    IdList unitIdList;
    listApi.constructor(&unitIdList);

    /*for (int i = 0; i < 13; ++i) {
        const CMidgardID* id = &battleMsgData->turnsOrder[i].unitId;
        if (*id != invalidId && *id != emptyId)
            listApi.pushBack(&unitIdList, id);
    }*/
    BattleTurn* turns = battleMsgData->turnsOrder.patched;
    int count = static_cast<int>(TurnsOrderCountPatched); // 26
    if (!turns) {
        turns = battleMsgData->turnsOrder.original;
        count = 13;
    }

    for (int i = 0; i < count; ++i) {
        const CMidgardID* id = &turns[i].unitId;
        if (*id != invalidId && *id != emptyId)
            listApi.pushBack(&unitIdList, id);
    }

    for (IdListIterator it = unitIdList.begin(); it != unitIdList.end(); ++it) {
        CMidgardID targetId = *it;
        CMidUnit* unit = gameFunctions().findUnitById(objectMap, &targetId);

        if (!unit || unit->currentHp <= 0) {
            while (BattleMsgDataApi::get().decreaseUnitAttacks(battleMsgData, &targetId))
                ;
        }
    }

    listApi.destructor(&unitIdList);
}

int countUnitsThatCanFight(game::BattleMsgData* battleMsgData, bool isAttacker)
{
    using namespace game;

    const auto& msgDataApi = BattleMsgDataApi::get();
    const auto& idListApi = IdListApi::get();

    UnitInfoList list;
    idListApi.constructor(reinterpret_cast<IdList*>(&list));
    msgDataApi.getUnitInfos(battleMsgData, &list, true);

    int count = 0;

    for (UnitInfoListIterator it = list.begin(); it != list.end(); ++it) {
        const UnitInfo& info = *it;

        if (msgDataApi.getUnitStatus(battleMsgData, &info.unitId1, BattleStatus::Dead))
            continue;
        if (msgDataApi.getUnitStatus(battleMsgData, &info.unitId1, BattleStatus::Retreated))
            continue;
        if (msgDataApi.getUnitStatus(battleMsgData, &info.unitId1, BattleStatus::Hidden))
            continue;
        if (info.unitFlags.parts.attacker != isAttacker)
            continue;

        ++count;
    }

    idListApi.destructor(reinterpret_cast<IdList*>(&list));
    return count;
}

game::CMidgardID* getNextAttackUnitId(game::CMidgardID* value,
                                      const game::BattleMsgData* battleMsgData)
{
    using namespace game;

    //for (int i = 0; i < 13; ++i) {
    //    const BattleTurn& turn = battleMsgData->turnsOrder[i];
    //    if (turn.unitId != invalidId) { // ? ������ ����� getAttackSequence
    //        *value = turn.unitId;
    //        return value;
    //    }
    //}

    //*value = emptyId;
    //return value;

    /*for (int i = 0; i < 13; ++i) {
        const BattleTurn& turn = battleMsgData->turnsOrder[i];
        if (turn.unitId != invalidId && turn.attackCount > 0) {
            *value = turn.unitId;
            return value;
        }
    }
    *value = emptyId;
    return value;*/
    const BattleTurn* turns = battleMsgData->turnsOrder.patched;
    int count = static_cast<int>(TurnsOrderCountPatched); // 26
    if (!turns) {
        turns = battleMsgData->turnsOrder.original;
        count = 13;
    }

    for (int i = 0; i < count; ++i) {
        const BattleTurn& turn = turns[i];
        if (turn.unitId != invalidId && turn.attackCount > 0) {
            *value = turn.unitId;
            return value;
        }
    }
    *value = emptyId;
    return value;
}

game::CMidgardID endTurnAndSelectNext(game::IMidgardObjectMap* objectMap,
                                      game::BattleMsgData* battleMsgData,
                                      game::CResultSender* resultSender,
                                      const game::CMidgardID* currentUnitId)
{
    using namespace game;

    auto& msgDataApi = BattleMsgDataApi::get();

    auto checkBattleEnd = [&]() {
        bool afterBattle = msgDataApi.isAfterBattle(battleMsgData);
        bool attackerCanFight = countUnitsThatCanFight(battleMsgData, true);
        bool defenderCanFight = countUnitsThatCanFight(battleMsgData, false);
        if (afterBattle || !attackerCanFight || !defenderCanFight) {
            CBatLogicApi::get().clearUnitStateParalyzePetrifyRandom(objectMap, battleMsgData,
                                                                    resultSender, &emptyId);
        }
    };

    auto isUnitDead = [&](const CMidgardID& unitId) -> bool {
        CMidUnit* unit = gameFunctions().findUnitById(objectMap, &unitId);
        return !unit || unit->currentHp <= 0
               || msgDataApi.getUnitStatus(battleMsgData, &unitId, BattleStatus::Dead)
               || msgDataApi.getUnitStatus(battleMsgData, &unitId, BattleStatus::Retreated)
               || msgDataApi.getUnitStatus(battleMsgData, &unitId, BattleStatus::Unsummoned);
    };

    checkBattleEnd();

    CMidgardID prevUnitId = *currentUnitId;

    for (;;) {
        CMidgardID nextAttackUnitId;
        getNextAttackUnitId(&nextAttackUnitId, battleMsgData);


        if (nextAttackUnitId == emptyId) {
            checkBattleEnd();
            return emptyId;
        }

        msgDataApi.afterBattleTurn(battleMsgData, &prevUnitId, &nextAttackUnitId);
        msgDataApi.beforeBattleTurn(battleMsgData, objectMap, &nextAttackUnitId);

        bool dead = isUnitDead(nextAttackUnitId);

        if (!dead)
            return nextAttackUnitId;

        prevUnitId = nextAttackUnitId;
    }
}
//0x627396  UpdateUnitBattleTurn(akella) xref: BattleTurn, UpdateUnitsBattleEffects
bool clearUnitStateParalyzePetrifyRandom(game::IMidgardObjectMap* objectMap,
                                         game::BattleMsgData* battleMsgData,
                                         game::CResultSender* resultSender,
                                         const game::CMidgardID* unitId)
{
    using namespace game;

    const auto& listApi = IdListApi::get();
    auto& msgDataApi = BattleMsgDataApi::get();

    bool skipCurrentTurn = false;

    for (int i = 0; i < 22; ++i) {
        UnitInfo& info = battleMsgData->unitsInfo[i];
        if (info.unitId1 == emptyId)
            continue;

        const CMidgardID currUnitId = info.unitId1;

        bool paralyzed = msgDataApi.getUnitStatus(battleMsgData, &currUnitId,
                                                  BattleStatus::Paralyze);
        bool petrified = msgDataApi.getUnitStatus(battleMsgData, &currUnitId,
                                                  BattleStatus::Petrify);

        UpdateDisableResult updateDisableResult{false, false};

        if (*unitId == emptyId) {
            if (paralyzed || petrified)
                updateDisableResult = {true, false};
        } else {
            msgDataApi.updateParalyzePetrifyEffects(&updateDisableResult, battleMsgData, &info,
                                                    const_cast<CMidgardID*>(unitId));
        }

        if (!updateDisableResult.isBroken)
            continue;

        int effect = 5 - (paralyzed ? 1 : 0);

        bool isAttacker = msgDataApi.isUnitAttacker(battleMsgData, &currUnitId);

        BattleAttackInfo* innerInfo = new BattleAttackInfo{};
        allocAndInitBattleAttackInfo(*innerInfo, &currUnitId, isAttacker, effect, 1, &emptyId);
        listApi.constructor(reinterpret_cast<IdList*>(&innerInfo->unitsInfo));

        BattleAttackInfo* batAttackStatePtr = innerInfo;

        LAttackClass* attackClass = nullptr;
        IAttack* attack = gameFunctions().getAttackById(objectMap, &currUnitId, 1, true);
        if (attack)
            attackClass = attack->vftable->getAttackClass(attack);

        msgDataApi.setDisableAppliedRound(battleMsgData, &currUnitId, 0);
        msgDataApi.setUnitStatus(battleMsgData, &currUnitId, BattleStatus::DisableLong, false);
        msgDataApi.setUnitStatus(battleMsgData, &currUnitId, BattleStatus::Paralyze, false);
        msgDataApi.setUnitStatus(battleMsgData, &currUnitId, BattleStatus::Petrify, false);

        if (*unitId == currUnitId) {
            skipCurrentTurn = true;
            if (updateDisableResult.isLong)
                incAttacksInTurn(battleMsgData, const_cast<CMidgardID*>(unitId));
        }

        resultSender->vftable->sendBattleResultMsg(resultSender, objectMap, battleMsgData,
                                                   reinterpret_cast<const BattleAttackInfo*>(
                                                       &batAttackStatePtr),
                                                   attackClass);

        listApi.destructor(reinterpret_cast<IdList*>(&innerInfo->unitsInfo));
        delete innerInfo;
    }

    return skipCurrentTurn;
}
bool __stdcall updateUnitBattleTurnHooked(game::IMidgardObjectMap* objectMap,
                                          game::BattleMsgData* battleMsgData,
                                          game::CResultSender* resultSender,
                                          game::CMidgardID* unitId)
{
    using namespace game;

    const auto& battleApi = BattleMsgDataApi::get();
    const auto& idApi     = CMidgardIDApi::get();
    const auto& listApi   = UnitInfoListApi::get();
    const auto& idListApi = IdListApi::get();
    const auto& fn        = gameFunctions();

    bool skipCurrentTurn = false;

    UnitInfoList list;
    listApi.constructor(&list);
    battleApi.getUnitInfos(battleMsgData, &list, true);

    for (UnitInfoListIterator it = list.begin(); it != list.end(); ++it) {
        UnitInfo& unitInfo = *it;

        CMidgardID currUnitId;
        idApi.validateId(&currUnitId, unitInfo.unitId1);

        const bool paralyzed = battleApi.getUnitStatus(battleMsgData, &currUnitId, BattleStatus::Paralyze);
        const bool petrified = battleApi.getUnitStatus(battleMsgData, &currUnitId, BattleStatus::Petrify);

        UpdateDisableResult updateDisableResult{false, false};

        if (*unitId == emptyId) {
            if (paralyzed || petrified)
                updateDisableResult = {true, false};
        } else {
            battleApi.updateParalyzePetrifyEffects(&updateDisableResult, battleMsgData,
                                                   &unitInfo, unitId);
        }

        if (!updateDisableResult.isBroken)
            continue;

        const bool attacker = battleApi.isUnitAttacker(battleMsgData, &currUnitId);

        BattleAttackInfo* innerInfo = new BattleAttackInfo{};
        allocAndInitBattleAttackInfo(*innerInfo, &currUnitId, attacker,
                                     /*effect*/ 5 - (paralyzed ? 1 : 0),
                                     /*attackNumber*/ 1, &emptyId);
        idListApi.constructor(reinterpret_cast<IdList*>(&innerInfo->unitsInfo));

        BattleAttackInfo* batAttackStatePtr = innerInfo;

        LAttackClass* attackClass = nullptr;
        IAttack* attack = fn.getAttackById(objectMap, &currUnitId, 1, true);
        if (attack)
            attackClass = attack->vftable->getAttackClass(attack);

        battleApi.setDisableAppliedRound(battleMsgData, &currUnitId, 0);
        battleApi.setUnitStatus(battleMsgData, &currUnitId, BattleStatus::DisableLong, false);
        battleApi.setUnitStatus(battleMsgData, &currUnitId, BattleStatus::Paralyze,    false);
        battleApi.setUnitStatus(battleMsgData, &currUnitId, BattleStatus::Petrify,     false);

        if (*unitId == currUnitId) {
            skipCurrentTurn = true;
            if (updateDisableResult.isLong)
                incAttacksInTurn(battleMsgData, unitId);
        }

        resultSender->vftable->sendBattleResultMsg(
            resultSender, objectMap, battleMsgData,
            reinterpret_cast<const BattleAttackInfo*>(&batAttackStatePtr), attackClass);

        idListApi.destructor(reinterpret_cast<IdList*>(&innerInfo->unitsInfo));
        delete innerInfo;
    }

    listApi.destructor(&list);
    return skipCurrentTurn;
}

bool isFirstTurn = true;

void __fastcall battleTurnHooked(game::CBatLogic* thisptr,
                                 int /*%edx*/,
                                 game::CResultSender* resultSender,
                                 int attackType,
                                 game::CMidgardID* targetUnitId,
                                 game::CMidgardID* unitId)
{
    using namespace game;

    const CBatLogicApi::Api& batLogicApi = CBatLogicApi::get();
    batLogicApi.updateUnitsBattleXp(thisptr->objectMap, thisptr->battleMsgData);

    const auto& idListApi = IdListApi::get();
    const auto& idVectorApi = IdVectorApi::get();
    const auto& battleApi = BattleMsgDataApi::get();

    CBatLogic* batLogic = thisptr;
    BattleMsgData* battleMsgData = batLogic->battleMsgData;
    IMidgardObjectMap* objectMap = batLogic->objectMap;

    CMidgardID* attackerPlayer = &battleMsgData->attackerPlayerId;
    CMidgardID* defenderPlayer = &battleMsgData->defenderPlayerId;

    const char* BLUE = "\\c000;000;255;";
    const char* RED = "\\c255;000;000;";
    const char* BLACK = "\\c000;000;000;";

    auto colorUnit = [&](const CMidgardID* id, CMidUnit* unit) -> std::string {
        const char* name = unit ? getUnitName(unit) : nullptr;
        if (!name)
            return fmt::format("{}(����������){}", BLACK, BLACK);

        const char* color = BLACK;
        if (id)
            color = battleApi.isUnitAttacker(battleMsgData, id) ? BLUE : RED;

        return fmt::format("{}{}{}", color, name, BLACK);
    };

    IdVector attackerIds{};
    attackerIds.bgn = nullptr;
    attackerIds.end = nullptr;
    attackerIds.allocatedMemEnd = nullptr;
    attackerIds.allocator = nullptr;
    idVectorApi.reserve(&attackerIds, 6u);

    IdList targetUnits;
    idListApi.constructor(&targetUnits);

    CMidgardID value;
    //getFirstValidTurnUnitIdHooked(batLogic, &value);
    batLogicApi.getFirstValidTurnUnitId(batLogic, &value);

    ATTACK_MODE attackMode = getAttackModeByType(static_cast<ATTACK_TYPE>(attackType));

    if (attackMode == ATTACK_MODE_NONE) {
        idListApi.destructor(&targetUnits);
        idVectorApi.destructor(&attackerIds);
        return;
    }

    if (attackMode == ATTACK_MODE_RESOLVE) {
        battleMsgData->battleStateFlags.parts.fastBattle = true;
        battleMsgData->battleStateFlags.parts.autoBattle = true;
    } else {
        battleMsgData->battleStateFlags.parts.autoBattle = (attackMode == ATTACK_MODE_AUTO_BATTLE);
    }

    if (battleMsgData->battleStateFlags.parts.autoBattle)
        incAttacksInTurn(battleMsgData, &value);

    bool isFirstAttackUnharmful = false;
    bool attackShouldAlwaysHitFirstTarget = false;
    int maxTargetsToHit = 6;

    CMidgardID id_1 = gameFunctions().findUnitById(objectMap, &value)->unitImpl->id;

    for (int attackIndex = 1;; ++attackIndex) {
        int attackCount = gameFunctions().getAttackImplMagic(objectMap, unitId, attackType);
        if (attackIndex > attackCount)
            break;

        if (id_1 != gameFunctions().findUnitById(objectMap, &value)->unitImpl->id)
            break;

        IAttack* attackImpl = gameFunctions().getAttackById(objectMap, unitId, attackIndex, true);

        if (attackIndex == 1)
            isFirstAttackUnharmful = isUnharmfulAttack(objectMap, unitId, attackImpl);

        bool isUnharmful = isUnharmfulAttack(objectMap, unitId, attackImpl);
        if (isUnharmful != isFirstAttackUnharmful)
            break;

        IBatAttack* batAttack = gameFunctions().createBatAttackWrapper(objectMap, attackType,
                                                                       battleMsgData, &value,
                                                                       unitId, attackIndex, 0);

        if (attackIndex == 1) {
            const LAttackReach* attackReach = AttackReachCategories::get().any;
            if (attackImpl)
                attackReach = attackImpl->vftable->getAttackReach(attackImpl);

            BattleMsgDataApi::get().getTargetsToAttack(&targetUnits, objectMap, attackImpl,
                                                       batAttack, attackReach, battleMsgData,
                                                       static_cast<BattleAction>(attackType),
                                                       targetUnitId);

            attackShouldAlwaysHitFirstTarget = firstAttackShouldAlwaysHit(attackImpl, &targetUnits,
                                                                          battleMsgData);
            maxTargetsToHit = getMaxTargetCountAllowedToBeHit(attackImpl, &targetUnits);
        }

        CMidgardID itemId = (CMidgardIDApi::get().getType(unitId) == IdType::Item) ? *unitId
                                                                                   : emptyId;

        const UnitInfo* unitInfo = BattleMsgDataApi::get().getUnitInfoById(battleMsgData, &value);
        bool isAttacker = unitInfo ? unitInfo->unitFlags.parts.attacker : false;

        BattleAttackInfo* innerInfo = new BattleAttackInfo{};
        allocAndInitBattleAttackInfo(*innerInfo, &value, isAttacker, attackMode, attackIndex,
                                     &itemId);
        idListApi.constructor(reinterpret_cast<IdList*>(&innerInfo->unitsInfo));

        BattleAttackInfo* batAttackStatePtr = innerInfo;

        LAttackClass attackClass{};

        bool classFromBatAttack = batAttack->vftable->getAttackClass(batAttack, targetUnitId,
                                                                     battleMsgData, &attackClass);

        if (!classFromBatAttack) {
            LAttackClass* classFromId = getItemAttackClassByUnitId(objectMap, unitId);
            attackClass = *classFromId;
        }

        idVectorApi.destructor(&attackerIds);
        attackerIds.bgn = nullptr;
        attackerIds.end = nullptr;
        attackerIds.allocatedMemEnd = nullptr;
        attackerIds.allocator = nullptr;
        idVectorApi.reserve(&attackerIds, 6u);

        for (IdListIterator it = targetUnits.begin(); it != targetUnits.end(); ++it) {
            CMidgardID targetId = *it;

            bool addToAttackers = true;
            bool attackMissed = false;
            bool isTargetImmune = false;
            CMidUnit* targetUnit = nullptr;

            CMidUnit* unitAttacker = gameFunctions().findUnitById(objectMap, &value);

            if (BattleMsgDataApi::get().canPerformAttackOnUnitWithStatusCheck(objectMap,
                                                                              battleMsgData,
                                                                              batAttack,
                                                                              &targetId)) {
                // method7 (offset 28)
                if (batAttack->vftable->method7(batAttack, objectMap, battleMsgData, &targetId)) {
                    UnitInfo* info = BattleMsgDataApi::get().getUnitInfoById(battleMsgData,
                                                                             &targetId);
                    if (info)
                        info->unitId2 = value;
                }

                // canMiss (offset 24)
                if (batAttack->vftable->canMiss(batAttack, battleMsgData, &targetId)) {
                    int totalAttackPower;
                    gameFunctions().getAttackPower(&totalAttackPower, attackImpl, objectMap, &value,
                                                   battleMsgData);

                    if (gameFunctions().getAttackImplMagic(objectMap, unitId, attackIndex) == 2) {
                        int targetsCount = static_cast<int>(targetUnits.length);
                        totalAttackPower = totalAttackPower / targetsCount;
                    }

                    attackMissed = gameFunctions().attackShouldMiss(&totalAttackPower);
                }

                // isImmune (offset 32)
                isTargetImmune = batAttack->vftable->isImmune(batAttack, objectMap, battleMsgData,
                                                              &targetId);

                if (CMidgardIDApi::get().getType(&targetId) == IdType::Unit)
                    targetUnit = gameFunctions().findUnitById(objectMap, &targetId);

                if (attackShouldAlwaysHitFirstTarget && !isTargetImmune && targetUnit
                    && targetUnit->currentHp > 0) {
                    attackMissed = false;
                    attackShouldAlwaysHitFirstTarget = false;
                }

                if (attackIndex == 1) {
                    if (!maxTargetsToHit)
                        attackMissed = true;
                    if (!attackMissed && !isTargetImmune)
                        --maxTargetsToHit;
                }

                //const CMidPlayer* attackerPlayer = getPlayerByUnitId(objectMap, &value);
                //const CMidPlayer* targetPlayer = getPlayerByUnitId(objectMap, &targetId);

                if (isTargetImmune) {
                    if (targetUnit) {
                        const auto& immuneCategories = ImmuneCategories::get();

                        IUsUnit* impl = targetUnit->unitImpl;
                        IUsSoldier* soldier = gameFunctions().castUnitImplToSoldier(impl);

                        LAttackSource* source = attackImpl->vftable->getAttackSource(attackImpl);
                        LAttackClass* cls = attackImpl->vftable->getAttackClass(attackImpl);

                        const LImmuneCat* immuneBySource = soldier->vftable
                                                               ->getImmuneByAttackSource(soldier,
                                                                                         source);
                        const LImmuneCat*
                            immuneByClass = soldier->vftable->getImmuneByAttackClass(soldier, cls);

                        bool alwaysImmuneSource = immuneBySource->id == immuneCategories.always->id;
                        bool alwaysImmuneClass = immuneByClass->id == immuneCategories.always->id;

                        CMidgardID targetImplId = targetUnit->unitImpl->id;

                        BattleAttackUnitInfo immuneInfo{};
                        immuneInfo.unitId = targetId;
                        immuneInfo.unitImplId = targetImplId;
                        immuneInfo.attackMissed = attackMissed;
                        immuneInfo.defend = true;
                        immuneInfo.targetImmune = (alwaysImmuneSource || alwaysImmuneClass);
                        immuneInfo.damage = 0;
                        immuneInfo.criticalDamage = 0;

                        BattleAttackInfoApi::get().addUnitInfo(&innerInfo->unitsInfo, &immuneInfo);

                        if (immuneBySource->id == immuneCategories.once->id)
                            BattleMsgDataApi::get().removeUnitAttackSourceWard(battleMsgData,
                                                                               &targetId, source);
                        if (immuneByClass->id == immuneCategories.once->id)
                            BattleMsgDataApi::get().removeUnitAttackClassWard(battleMsgData,
                                                                              &targetId, cls);

                        auto immune = (alwaysImmuneSource || alwaysImmuneClass) ? "���������" : "�������������";

                        std::string msg = fmt::format("\"{}\" ������� \"{}\". ���������: {}",
                                                      colorUnit(&value, unitAttacker),
                                                      colorUnit(&targetId, targetUnit), immune);
                        hooks::addBattleLogLine(*attackerPlayer, msg);
                        hooks::addBattleLogLine(*defenderPlayer, msg);
                }

                else if (attackMissed) {
                        if (targetUnit) {
                            CMidgardID targetImplId = targetUnit->unitImpl->id;

                            batAttack->vftable->onMiss(batAttack, objectMap, battleMsgData,
                                                       &targetId, &batAttackStatePtr);

                            BattleAttackUnitInfo missInfo{};
                            missInfo.unitId = targetId;
                            missInfo.unitImplId = targetImplId;
                            missInfo.attackMissed = true;
                            missInfo.defend = false;
                            missInfo.targetImmune = false;
                            missInfo.damage = 0;
                            missInfo.criticalDamage = 0;

                            BattleAttackInfoApi::get().addUnitInfo(&innerInfo->unitsInfo,
                                                                   &missInfo);

                            std::string msg = fmt::format("\"{}\" ������������� �� \"{}\"",
                                                          colorUnit(&value, unitAttacker),
                                                          colorUnit(&targetId, targetUnit));
                            hooks::addBattleLogLine(*attackerPlayer, msg);
                            hooks::addBattleLogLine(*defenderPlayer, msg);
                        }
                    }
                }

                else {
                    bool wasTransformed = false;
                    bool wasAlive = false;
                    if (targetUnit) {
                        wasTransformed = targetUnit->transformed;
                        wasAlive = targetUnit->currentHp > 0;
                    }

                    batAttack->vftable->onHit(batAttack, objectMap, battleMsgData, &targetId,
                                              &batAttackStatePtr);

                    addToAttackers = false;

                    /*if (targetUnit && targetUnit->currentHp <= 0 && wasAlive && wasTransformed) {
                        CBatLogicApi::get().applyCBatAttackUntransformEffect(objectMap, &targetId,
                                                                             battleMsgData,
                                                                             resultSender, false);
                        addBattleLogLine(fmt::format("\"{}\" �������", getUnitName(targetUnit)));
                    }*/
                    if (targetUnit && targetUnit->currentHp <= 0 && wasAlive) {
                        if (wasTransformed)
                        CBatLogicApi::get().applyCBatAttackUntransformEffect(objectMap, &targetId,
                                                                             battleMsgData,
                                                                             resultSender, false);
                        std::string msg = fmt::format("\"{}\" �������",
                                                      colorUnit(&targetId, targetUnit));
                        hooks::addBattleLogLine(*attackerPlayer, msg);
                        hooks::addBattleLogLine(*defenderPlayer, msg);
                    }
                }
            }

            if (addToAttackers)
                idVectorApi.pushBack(&attackerIds, &targetId);

            if (IsMageUnitId(objectMap, &value)) {
                int penalty = BattleMsgDataApi::get().getAttackPowerReduction(battleMsgData,
                                                                              &value);
                BattleMsgDataApi::get().setAttackPowerReduction(battleMsgData, &value,
                                                                penalty + 10);
            }
        }

        resultSender->vftable->sendBattleResultMsg(resultSender, objectMap, battleMsgData,
                                                   reinterpret_cast<const BattleAttackInfo*>(
                                                       &batAttackStatePtr),
                                                   &attackClass);

        int attackersCount = static_cast<int>(attackerIds.end - attackerIds.bgn);
        for (int i = 0; i < attackersCount; ++i) {
            CMidgardID* attackerId = &attackerIds.bgn[i];
            removeIdFromList(targetUnits, attackerId);
        }

        bool checkDeadUnits = true;
        if (attackIndex + 1 <= gameFunctions().getAttackImplMagic(objectMap, unitId, attackType)) {
            IAttack* nextAttack = gameFunctions().getAttackById(objectMap, unitId, attackIndex + 1,
                                                                true);
            if (nextAttack) {
                LAttackClass* nextClass = nextAttack->vftable->getAttackClass(nextAttack);
                if (nextClass->id == AttackClassCategories::get().revive->id)
                    checkDeadUnits = false;
            }
        }
        if (checkDeadUnits)
            RemoveDeadUnitsFromList(objectMap, &targetUnits);

        idListApi.destructor(reinterpret_cast<IdList*>(&innerInfo->unitsInfo));
        delete innerInfo;
        batAttack->vftable->destructor(batAttack, true);
    }

    CBatLogicApi::get().updateUnitsBattleXp(objectMap, battleMsgData);

    int attacksInCurrentSlot = 0;

    BattleTurn* turns = battleMsgData->turnsOrder.patched;
    int count = static_cast<int>(TurnsOrderCountPatched); // 26
    if (!turns) {
        turns = battleMsgData->turnsOrder.original;
        count = 13;
    }

    for (int i = 0; i < count; ++i) {
        if (turns[i].unitId == value) {
            attacksInCurrentSlot = turns[i].attackCount;
            break;
        }
    }

    postProcessUnitAfterTurn(objectMap, battleMsgData, &value);

    BattleMsgDataApi::get().setUnitFlag5(battleMsgData, &value, attacksInCurrentSlot > 1);


    if (attackMode == ATTACK_MODE_DEFEND) {
        /*if (unitAttacksTwice(objectMap, &value)) {
            BattleMsgDataApi::get().decreaseUnitAttacks(battleMsgData, &value);
            BattleMsgDataApi::get().setUnitFlag5(battleMsgData, &value, false);
        }*/

        //for (int i = 1; i < attacksThisTurn; ++i) {
        for (int i = 1; i < attacksInCurrentSlot; ++i) {
            if (!BattleMsgDataApi::get().decreaseUnitAttacks(battleMsgData, &value))
                break;
        }
        BattleMsgDataApi::get().setUnitFlag5(battleMsgData, &value, false);

        //Log - defend
        CMidUnit* unit = gameFunctions().findUnitById(objectMap, &value);
        std::string msg = fmt::format("\"{}\" ����������", colorUnit(&value, unit));
        hooks::addBattleLogLine(*attackerPlayer, msg);
        hooks::addBattleLogLine(*defenderPlayer, msg);
    } else if (attackMode == ATTACK_MODE_RETREAT) {
        while (BattleMsgDataApi::get().decreaseUnitAttacks(battleMsgData, &value))
            ;
        //Log - try to retreat
        CMidUnit* unit = gameFunctions().findUnitById(objectMap, &value);
        std::string msg = fmt::format("\"{}\" ���������� �������", colorUnit(&value, unit));
        hooks::addBattleLogLine(*attackerPlayer, msg);
        hooks::addBattleLogLine(*defenderPlayer, msg);
    } else if (attackMode == ATTACK_MODE_WAIT) {
        char attackCount = 0;
        while (BattleMsgDataApi::get().decreaseUnitAttacks(battleMsgData, &value))
            ++attackCount;
        BattleMsgDataApi::get().addBattleTurn(battleMsgData, &value, attackCount);
        BattleMsgDataApi::get().setUnitFlag5(battleMsgData, &value, false);

        //Log - wait
        CMidUnit* unit = gameFunctions().findUnitById(objectMap, &value);
        std::string msg = fmt::format("\"{}\" ����", colorUnit(&value, unit));
        hooks::addBattleLogLine(*attackerPlayer, msg);
        hooks::addBattleLogLine(*defenderPlayer, msg);
    }

    CBatLogicApi::get().postProcessBattleAfterTurn(objectMap, battleMsgData);

    endTurnAndSelectNext(objectMap, battleMsgData, resultSender, &value);

    idListApi.destructor(&targetUnits);
    idVectorApi.destructor(&attackerIds);

    return;
}

void __fastcall updateGroupsIfBattleIsOverHooked(game::CBatLogic* thisptr,
                                                 int /*%edx*/,
                                                 game::CResultSender* resultSender)
{
    using namespace game;
    auto& batLogicApi = CBatLogicApi::get();
    const auto& unitInfoApi = UnitInfoListApi::get();

    showUntransformEffects(thisptr->objectMap, thisptr->battleMsgData, resultSender);

    if (!batLogicApi.isBattleOver(thisptr)) {
        return;
    }

    const BattleMsgDataApi::Api& battleApi = BattleMsgDataApi::get();
    const Functions& fn = game::gameFunctions();
    const UnitInfoListApi::Api& listApi = UnitInfoListApi::get();
    const CMidgardIDApi::Api& idApi = CMidgardIDApi::get();
    BattleMsgData* msgData = thisptr->battleMsgData;
    IMidgardObjectMap* objMap = thisptr->objectMap;

    CMidgardID* attackerPlayer = &thisptr->battleMsgData->attackerPlayerId;
    CMidgardID* defenderPlayer = &thisptr->battleMsgData->defenderPlayerId;

    batLogicApi.checkAndDestroyEquippedBattleItems(objMap, msgData);

    UnitInfoList unitInfos{};
    listApi.constructor(&unitInfos);
    battleApi.getUnitInfos(msgData, &unitInfos, false);
    listApi.sortBy(&unitInfos, listApi.compareByUnsummonOrder);

    CMidgardID tempId;

    for (const UnitInfo& unitInfo : unitInfos) {
        idApi.validateId(&tempId, unitInfo.unitId1);

        if (CMidUnit* unit = fn.findUnitById(objMap, &tempId)) {
            if (battleApi.getUnitStatus(msgData, &tempId, BattleStatus::Summon)) {
                batLogicApi.applyCBatAttackUnsummonEffect(objMap, &tempId, msgData, resultSender);
            }
            else if (unit->transformed) {
                bool retreated = battleApi.getUnitStatus(msgData, &tempId, BattleStatus::Retreated);
                batLogicApi.applyCBatAttackUntransformEffect(objMap, &tempId, msgData, resultSender,
                                                             !retreated);
            }
        }
    }

    UnitInfoList unitList;
    unitInfoApi.constructor(&unitList);
    battleApi.getUnitInfos(thisptr->battleMsgData, &unitList, true);

    for (const auto& unitInfo : unitList) {
        UnitInfo* info = battleApi.getUnitInfoById(thisptr->battleMsgData, &unitInfo.unitId1);
        if (info) {
            auto modifiedIds = getModifiedUnitIds(info);
            if (!modifiedIds.empty()) {
                for (auto& targetId : modifiedIds) {
                    removeModifiers(thisptr->battleMsgData, thisptr->objectMap, info,
                                    &targetId);
                }
                resetModifiedUnitsInfo(info);
            }
        }
    }
    unitInfoApi.destructor(&unitList);

    CMidgardID winnerGroupId;
    batLogicApi.getBattleWinnerGroupId(thisptr, &winnerGroupId);

    static const std::filesystem::path scriptPath = scriptsFolder() / "hooks/hooks.lua";
    std::optional<sol::environment> env;

    if (std::optional OnBattleEnd = getScriptFunction(scriptPath, "OnBattleEnd", env, false, true)) {
        try {
            const IMidgardObjectMap* globalObjMap = hooks::getObjectMap();
            if (const CMidUnitGroup* winnerGroup = hooks::getGroup(globalObjMap, &winnerGroupId)) {
                const bindings::GroupView win{winnerGroup, globalObjMap, &winnerGroupId};
                const bindings::BattleMsgDataView battleView{thisptr->battleMsgData, globalObjMap};
                (*OnBattleEnd)(win, battleView);
            }
        } catch (const std::exception& e) {
            showErrorMessageBox(fmt::format("Lua Error (OnBattleEnd): {:s}", e.what()));
        }
    }

    batLogicApi.applyCBatAttackGroupUpgrade(objMap, &winnerGroupId, msgData, resultSender);
    batLogicApi.applyCBatAttackGroupBattleCount(objMap, &winnerGroupId, msgData, resultSender);
    batLogicApi.restoreLeaderPositionsAfterDuel(objMap, msgData);

    listApi.destructor(&unitInfos);

    isFirstTurn = true;

    addBattleLogLine(*attackerPlayer, fmt::format("����� ���"));
    addBattleLogLine(*defenderPlayer, fmt::format("����� ���"));
}

//////////////////////////////////////////////////////////////
// UpdateUnitBattleEffects and helpers
//////////////////////////////////////////////////////////////
void updateCuredUnits(game::IMidgardObjectMap* objectMap,
                      game::BattleMsgData* battleMsgData,
                      game::CResultSender* resultSender)
{
    using namespace game;

    const auto& battleApi = BattleMsgDataApi::get();
    const auto& listApi = UnitInfoListApi::get();
    const auto& idListApi = IdListApi::get();
    const auto& fn = gameFunctions();

    UnitInfoList list;
    listApi.constructor(&list);
    battleApi.getUnitInfos(battleMsgData, &list, /*filterHidden*/ true);

    for (auto& info : list) {
        const CMidgardID unitId = info.unitId1;

        if (!battleApi.getUnitStatus(battleMsgData, &unitId, BattleStatus::Cured))
            continue;

        battleApi.setUnitStatus(battleMsgData, &unitId, BattleStatus::Cured, false);

        const bool paralyzed = battleApi.getUnitStatus(battleMsgData, &unitId,
                                                       BattleStatus::Paralyze);
        const bool petrified = battleApi.getUnitStatus(battleMsgData, &unitId,
                                                       BattleStatus::Petrify);

        if (paralyzed || petrified) {
            const int effect = 5 - (paralyzed ? 1 : 0);
            const bool isAttacker = battleApi.isUnitAttacker(battleMsgData, &unitId);

            BattleAttackInfo* innerInfo = new BattleAttackInfo{};
            allocAndInitBattleAttackInfo(*innerInfo, &unitId, isAttacker, effect,
                                         /*attackNumber*/ 1, &emptyId);
            idListApi.constructor(reinterpret_cast<IdList*>(&innerInfo->unitsInfo));

            BattleAttackInfo* batAttackStatePtr = innerInfo;

            LAttackClass* attackClass = nullptr;
            IAttack* attack = fn.getAttackById(objectMap, &unitId, 1, true);
            if (attack)
                attackClass = attack->vftable->getAttackClass(attack);

            battleApi.setDisableAppliedRound(battleMsgData, &unitId, 0);
            battleApi.setUnitStatus(battleMsgData, &unitId, BattleStatus::Paralyze, false);
            battleApi.setUnitStatus(battleMsgData, &unitId, BattleStatus::Petrify, false);
            battleApi.setUnitStatus(battleMsgData, &unitId, BattleStatus::DisableLong, false);

            resultSender->vftable->sendBattleResultMsg(resultSender, objectMap, battleMsgData,
                                                       reinterpret_cast<const BattleAttackInfo*>(
                                                           &batAttackStatePtr),
                                                       attackClass);

            idListApi.destructor(reinterpret_cast<IdList*>(&innerInfo->unitsInfo));
            delete innerInfo;
        }

        if (battleApi.getUnitStatus(battleMsgData, &unitId, BattleStatus::Transform)) {
            CBatLogicApi::get().applyCBatAttackUntransformEffect(objectMap,
                                                                 const_cast<CMidgardID*>(&unitId),
                                                                 battleMsgData,
                                                                 resultSender, 1);
        }
    }

    listApi.destructor(&list);
}

void unsummonSummonedUnitsFromBattle(game::IMidgardObjectMap* objectMap,
                                     game::BattleMsgData* battleMsgData,
                                     game::CResultSender* resultSender)
{
    using namespace game;

    const auto& battleApi = BattleMsgDataApi::get();
    const auto& listApi = UnitInfoListApi::get();
    const auto& fn = gameFunctions();

    UnitInfoList list;
    listApi.constructor(&list);
    battleApi.getUnitInfos(battleMsgData, &list, true);

    for (auto& info : list) {
        CMidgardID summonUnitId = info.unitId1;

        if (!battleApi.getUnitStatus(battleMsgData, &summonUnitId, BattleStatus::Summon))
            continue;

        CMidUnit* summonUnit = fn.findUnitById(objectMap, &summonUnitId);

        CMidgardID summonOwnerId = emptyId;
        if (UnitInfo* ui = battleApi.getUnitInfoById(battleMsgData, &summonUnitId))
            summonOwnerId = ui->summonOwner;

        CMidUnit* summonOwner = fn.findUnitById(objectMap, &summonOwnerId);

        const bool summonDead = !summonUnit || summonUnit->currentHp <= 0;
        const bool ownerMissingOrDead = !summonOwner || summonOwner->currentHp <= 0;
        const bool ownerRetreated = battleApi.getUnitStatus(battleMsgData, &summonOwnerId,
                                                            BattleStatus::Retreated);

        if (summonDead || ownerMissingOrDead || ownerRetreated) {
            CBatLogicApi::get().applyCBatAttackUnsummonEffect(objectMap, &summonUnitId,
                                                              battleMsgData, resultSender);
        }
    }

    listApi.destructor(&list);
}

// ??? UpdatePoisonEffects ????????????????????????????????????????????????
void updatePoisonEffects(game::IMidgardObjectMap* objectMap,
                        game::BattleMsgData* battleMsgData,
                        game::CResultSender* resultSender,
                        game::CMidgardID* unitId)
{
    using namespace game;
    const auto& battleApi = BattleMsgDataApi::get();

    if (!battleApi.getUnitStatus(battleMsgData, unitId, BattleStatus::Poison))
        return;

    UnitInfo* info = battleApi.getUnitInfoById(battleMsgData, unitId);
    if (!info || info->unitFlags.parts.waited)
        return;

    applyCBatAttackPoisonEffect(objectMap, unitId, battleMsgData, resultSender);

    if (shouldDisablePoisonHooked(battleMsgData, unitId))
        battleApi.setUnitStatus(battleMsgData, unitId, BattleStatus::Poison, false);
}

// ??? UpdateFrostbiteEffects ?????????????????????????????????????????????
void updateFrostbiteEffects(game::IMidgardObjectMap* objectMap,
                            game::BattleMsgData* battleMsgData,
                            game::CResultSender* resultSender,
                            game::CMidgardID* unitId)
{
    using namespace game;
    const auto& battleApi = BattleMsgDataApi::get();

    if (!battleApi.getUnitStatus(battleMsgData, unitId, BattleStatus::Frostbite))
        return;

    UnitInfo* info = battleApi.getUnitInfoById(battleMsgData, unitId);
    if (!info || info->unitFlags.parts.waited)
        return;

    applyCBatAttackFrostbiteEffect(objectMap, unitId, battleMsgData, resultSender);

    if (shouldDisableFrostbiteHooked(battleMsgData, unitId))
        battleApi.setUnitStatus(battleMsgData, unitId, BattleStatus::Frostbite, false);
}

// ??? UpdateBlisterEffects ???????????????????????????????????????????????
void  updateBlisterEffects(game::IMidgardObjectMap* objectMap,
                                 game::BattleMsgData* battleMsgData,
                                 game::CResultSender* resultSender,
                                 game::CMidgardID* unitId)
{
    using namespace game;
    const auto& battleApi = BattleMsgDataApi::get();

    if (!battleApi.getUnitStatus(battleMsgData, unitId, BattleStatus::Blister))
        return;

    UnitInfo* info = battleApi.getUnitInfoById(battleMsgData, unitId);
    if (!info || info->unitFlags.parts.waited)
        return;

    applyCBatAttackBlisterEffect(objectMap, unitId, battleMsgData, resultSender);

    if (shouldDisableBlisterHooked(battleMsgData, unitId))
        battleApi.setUnitStatus(battleMsgData, unitId, BattleStatus::Blister, false);
}

// ??? UpdateTransformEffects ?????????????????????????????????????????????
void updateTransformEffects(game::IMidgardObjectMap* objectMap,
                            game::BattleMsgData* battleMsgData,
                            game::CResultSender* resultSender,
                            game::CMidgardID* unitId)
{
    using namespace game;
    const auto& battleApi = BattleMsgDataApi::get();

    if (!battleApi.getUnitStatus(battleMsgData, unitId, BattleStatus::TransformLong))
        return;

    if (!shouldDisableTransformOtherHooked(battleMsgData, unitId))
        return;

    CBatLogicApi::get().applyCBatAttackUntransformEffect(objectMap, unitId, battleMsgData,
                                                         resultSender, 1);
}

char sendParalyzeUiData(game::IMidgardObjectMap* objectMap,
                        game::BattleMsgData* battleMsgData,
                        game::CResultSender* resultSender,
                        game::CMidgardID* unitId)
{
    using namespace game;

    const auto& battleApi = BattleMsgDataApi::get();
    const auto& idListApi = IdListApi::get();
    const auto& fn = gameFunctions();

    if (!battleApi.getUnitStatus(battleMsgData, unitId, BattleStatus::Paralyze))
        return 0;

    const bool isAttacker = battleApi.isUnitAttacker(battleMsgData, unitId);

    BattleAttackInfo* innerInfo = new BattleAttackInfo{};
    allocAndInitBattleAttackInfo(*innerInfo, unitId, isAttacker,
                                  1, 1, &emptyId);
    idListApi.constructor(reinterpret_cast<IdList*>(&innerInfo->unitsInfo));

    BattleAttackInfo* batAttackStatePtr = innerInfo;

    LAttackClass* attackClass = nullptr;
    if (IAttack* attack = fn.getAttackById(objectMap, unitId, 1, true))
        attackClass = attack->vftable->getAttackClass(attack);

    resultSender->vftable->sendBattleResultMsg(resultSender, objectMap, battleMsgData,
                                               reinterpret_cast<const BattleAttackInfo*>(
                                                   &batAttackStatePtr),
                                               attackClass);

    idListApi.destructor(reinterpret_cast<IdList*>(&innerInfo->unitsInfo));
    delete innerInfo;

    return 1;
}
char sendPetrifyUiData(game::IMidgardObjectMap* objectMap,
                        game::BattleMsgData* battleMsgData,
                        game::CResultSender* resultSender,
                        game::CMidgardID* unitId)
{
    using namespace game;

    const auto& battleApi = BattleMsgDataApi::get();
    const auto& idListApi = IdListApi::get();
    const auto& fn = gameFunctions();

    if (!battleApi.getUnitStatus(battleMsgData, unitId, BattleStatus::Petrify))
        return 0;

    const bool isAttacker = battleApi.isUnitAttacker(battleMsgData, unitId);

    BattleAttackInfo* innerInfo = new BattleAttackInfo{};
    allocAndInitBattleAttackInfo(*innerInfo, unitId, isAttacker,
                                  1, 1, &emptyId);
    idListApi.constructor(reinterpret_cast<IdList*>(&innerInfo->unitsInfo));

    BattleAttackInfo* batAttackStatePtr = innerInfo;

    LAttackClass* attackClass = nullptr;
    if (IAttack* attack = fn.getAttackById(objectMap, unitId, 1, true))
        attackClass = attack->vftable->getAttackClass(attack);

    resultSender->vftable->sendBattleResultMsg(resultSender, objectMap, battleMsgData,
                                               reinterpret_cast<const BattleAttackInfo*>(
                                                   &batAttackStatePtr),
                                               attackClass);

    idListApi.destructor(reinterpret_cast<IdList*>(&innerInfo->unitsInfo));
    delete innerInfo;

    return 1;
}
char sendRetreatOrUnsummonUiData(game::IMidgardObjectMap* objectMap,
                                                 game::BattleMsgData* battleMsgData,
                                                 game::CResultSender* resultSender,
                                                 game::CMidgardID* unitId,
                                                 char a5)
{
    using namespace game;

    const auto& battleApi = BattleMsgDataApi::get();
    const auto& idListApi = IdListApi::get();
    const auto& fn = gameFunctions();

    if (!battleApi.getUnitStatus(battleMsgData, unitId, BattleStatus::Retreat))
        return 0;

    const bool paralyzed = battleApi.getUnitStatus(battleMsgData, unitId, BattleStatus::Paralyze);
    const bool petrified = battleApi.getUnitStatus(battleMsgData, unitId, BattleStatus::Petrify);

    if (a5 || paralyzed || petrified)
        return 1;

    const bool isAttacker = battleApi.isUnitAttacker(battleMsgData, unitId);

    if (battleApi.getUnitStatus(battleMsgData, unitId, BattleStatus::Summon)) {
        CBatLogicApi::get().applyCBatAttackUnsummonEffect(objectMap, unitId, battleMsgData,
                                                          resultSender);
    } else {
        BattleAttackInfo* innerInfo = new BattleAttackInfo{};
        allocAndInitBattleAttackInfo(*innerInfo, unitId, isAttacker, 3, 1, &emptyId);
        idListApi.constructor(reinterpret_cast<IdList*>(&innerInfo->unitsInfo));

        BattleAttackInfo* batAttackStatePtr = innerInfo;

        LAttackClass* attackClass = nullptr;
        if (IAttack* attack = fn.getAttackById(objectMap, unitId, 1, true))
            attackClass = attack->vftable->getAttackClass(attack);

        battleApi.setUnitStatus(battleMsgData, unitId, BattleStatus::Retreat, false);
        battleApi.setUnitStatus(battleMsgData, unitId, BattleStatus::Retreated, true);

        resultSender->vftable->sendBattleResultMsg(resultSender, objectMap, battleMsgData,
                                                   reinterpret_cast<const BattleAttackInfo*>(
                                                       &batAttackStatePtr),
                                                   attackClass);

        idListApi.destructor(reinterpret_cast<IdList*>(&innerInfo->unitsInfo));
        delete innerInfo;
    }

    return 1;
}

void __fastcall updateUnitsBattleEffectsHooked(game::CBatLogic* thisptr,
                                               int /*%edx*/,
                                               game::CResultSender* resultSender)
{
    using namespace game;

    const auto& battleApi = BattleMsgDataApi::get();
    const auto& batApi = CBatLogicApi::get();

    BattleMsgData* battleMsgData = thisptr->battleMsgData;
    IMidgardObjectMap* objectMap = thisptr->objectMap;

    if (isFirstTurn && battleMsgData->battleStateFlags2.parts.shouldUpdateUnitEffects) {
        CMidgardID firstUnitId;
        // getFirstValidTurnUnitIdHooked(thisptr, &firstUnitId);
        CBatLogicApi::get().getFirstValidTurnUnitId(thisptr, &firstUnitId);

        if (firstUnitId != emptyId) {
            BattleMsgDataApi::get().beforeBattleTurn(battleMsgData, objectMap, &firstUnitId);
            isFirstTurn = false;
        }
    }

    updateCuredUnits(objectMap, battleMsgData, resultSender);

    unsummonSummonedUnitsFromBattle(objectMap, battleMsgData, resultSender);

    if (battleMsgData->battleStateFlags2.parts.shouldUpdateUnitEffects) {
        battleMsgData->battleStateFlags2.parts.shouldUpdateUnitEffects = false;

        CMidgardID unitId;
        getFirstValidTurnUnitIdHooked(thisptr, 0, &unitId);

        char v6 = 0;
        bool skipsCurrentTurn = false;

        if (updateUnitBattleTurnHooked(objectMap, battleMsgData, resultSender, &unitId)) {
            v6 = 1;
            skipsCurrentTurn = true;
        }

        updatePoisonEffects(objectMap, battleMsgData, resultSender, &unitId);
        updateFrostbiteEffects(objectMap, battleMsgData, resultSender, &unitId);
        updateBlisterEffects(objectMap, battleMsgData, resultSender, &unitId);
        updateTransformEffects(objectMap, battleMsgData, resultSender, &unitId);

        if (sendParalyzeUiData(objectMap, battleMsgData, resultSender, &unitId))
            skipsCurrentTurn = true;
        if (sendPetrifyUiData(objectMap, battleMsgData, resultSender, &unitId))
            skipsCurrentTurn = true;
        if (sendRetreatOrUnsummonUiData(objectMap, battleMsgData, resultSender, &unitId, v6))
            skipsCurrentTurn = true;

        auto isRetreat = battleApi.getUnitStatus(battleMsgData, &unitId, BattleStatus::Retreated);
        auto isDead = battleApi.getUnitStatus(battleMsgData, &unitId, BattleStatus::Dead);
        auto isXpCounted = battleApi.getUnitStatus(battleMsgData, &unitId, BattleStatus::XpCounted);

        if (isRetreat || isDead || isXpCounted)
            skipsCurrentTurn = true;

        if (skipsCurrentTurn) {
            postProcessUnitAfterTurn(objectMap, battleMsgData, &unitId);

            // CBattleMsgDataRemoveAllUnitAttacks.
            while (battleApi.decreaseUnitAttacks(battleMsgData, &unitId))
                ;

            batApi.postProcessBattleAfterTurn(objectMap, battleMsgData);

            if (battleMsgData->battleStateFlags.parts.afterBattle
                || countUnitsThatCanFight(battleMsgData,  true) == 0
                || countUnitsThatCanFight(battleMsgData, false) == 0) {
                CMidgardID emptyUnit = emptyId;
                updateUnitBattleTurnHooked(objectMap, battleMsgData, resultSender, &emptyUnit);
            }

            // sub_62792B � getNextAttackUnitId.
            CMidgardID nextUnitId;
            getNextAttackUnitId(&nextUnitId, battleMsgData);

            battleApi.afterBattleTurn(battleMsgData, &unitId, &nextUnitId);
            battleApi.beforeBattleTurn(battleMsgData, objectMap, &nextUnitId);
        }
    }
}


//char __fastcall handleDoppelgangerRoundHooked(game::CBatLogic* thisptr, int /*%edx*/)
bool handleDoppelgangerRound(game::CBatLogic* thisptr)
{
    using namespace game;

    const auto& battleApi = BattleMsgDataApi::get();
    const auto& listApi = IdListApi::get();
    const auto& intSetApi = IntSetApi::get();
    const auto& fn = gameFunctions();

    battleApi.randomizeUnitTurnSequence(thisptr->objectMap, thisptr->battleMsgData);

    thisptr->battleMsgData->currentRound = 0;

    IdList unitIdList;
    listApi.constructor(&unitIdList);
    battleApi.copyTurnsOrderIdsToList(thisptr->battleMsgData, &unitIdList);

    IdList doppelgangerUnits;
    listApi.constructor(&doppelgangerUnits);

    for (IdListIterator it = unitIdList.begin(); it != unitIdList.end(); ++it) {
        const CMidgardID unitId = *it;

        if (!fn.unitHasDoppelgangerAttack(thisptr->objectMap, &unitId))
            continue;
        if (battleApi.cannotUseDoppelgangerAttack(&unitId, thisptr->battleMsgData))
            continue;

        listApi.pushBack(&doppelgangerUnits, &unitId);
    }

    battleApi.clearTurnsOrder(thisptr->battleMsgData);

    if (doppelgangerUnits.length == 0) {
        listApi.destructor(&doppelgangerUnits);
        listApi.destructor(&unitIdList);
        return false;
    }

    while (doppelgangerUnits.length > 0) {
        const CMidgardID unitId = *doppelgangerUnits.begin();

        Set<BattleAction> actions;
        intSetApi.constructor(reinterpret_cast<IntSet*>(&actions));

        GroupIdTargetsPair attackTargets;
        attackTargets.first = emptyId;
        intSetApi.constructor(reinterpret_cast<IntSet*>(&attackTargets.second));
        GroupIdTargetsPair item1Targets;
        item1Targets.first = emptyId;
        intSetApi.constructor(reinterpret_cast<IntSet*>(&item1Targets.second));
        GroupIdTargetsPair item2Targets;
        item2Targets.first = emptyId;
        intSetApi.constructor(reinterpret_cast<IntSet*>(&item2Targets.second));

        battleApi.updateBattleActions(thisptr->objectMap, thisptr->battleMsgData,
                                      const_cast<CMidgardID*>(&unitId), &actions, &attackTargets,
                                      &item1Targets, &item2Targets);

        bool hasAttack = false;
        for (auto it = actions.begin(); it != actions.end(); ++it) {
            if (*it == BattleAction::Attack) {
                hasAttack = true;
                break;
            }
        }
        if (hasAttack)
            battleApi.addBattleTurn(thisptr->battleMsgData, const_cast<CMidgardID*>(&unitId), 1);

        listApi.erase(&doppelgangerUnits, doppelgangerUnits.begin());

        intSetApi.destructor(reinterpret_cast<IntSet*>(&item2Targets.second));
        intSetApi.destructor(reinterpret_cast<IntSet*>(&item1Targets.second));
        intSetApi.destructor(reinterpret_cast<IntSet*>(&attackTargets.second));
        intSetApi.destructor(reinterpret_cast<IntSet*>(&actions));
    }

    listApi.destructor(&doppelgangerUnits);
    listApi.destructor(&unitIdList);

    return true;
}

bool __fastcall isBattleOverHooked(game::CBatLogic* thisptr, int /*%edx*/)
{
    using namespace game;

    BattleMsgData* battleMsgData = thisptr ? thisptr->battleMsgData : nullptr;

    if (battleMsgData && battleMsgData->currentRound > 100) {
        return true;
    }

    return getOriginalFunctions().isBattleOver(thisptr);
}

} // namespace hooks
