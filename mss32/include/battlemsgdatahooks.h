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

#ifndef BATTLEMSGDATAHOOKS_H
#define BATTLEMSGDATAHOOKS_H

#include "d2pair.h"
#include "d2set.h"
#include "idlist.h"
#include <vector>

namespace game {
struct CMidgardID;
struct BattleMsgData;
struct IMidgardObjectMap;
struct PossibleTargets;
struct UpdateDisableResult;
struct UnitInfo;
struct TempBattleTurn;
struct IMidMsgSender;
struct CResultSender;

using TargetSet = Set<int>;
using GroupIdTargetsPair = Pair<CMidgardID, TargetSet>;

enum class BattleAction : int;
} // namespace game

namespace hooks {

game::BattleMsgData* __fastcall battleMsgDataCtorHooked(game::BattleMsgData* thisptr, int /*%edx*/);

game::BattleMsgData* __fastcall battleMsgDataCopyCtorHooked(game::BattleMsgData* thisptr,
                                                            int /*%edx*/,
                                                            const game::BattleMsgData* src);

game::BattleMsgData* __fastcall battleMsgDataCopyAssignHooked(game::BattleMsgData* thisptr,
                                                              int /*%edx*/,
                                                              const game::BattleMsgData* src);

game::BattleMsgData* __fastcall battleMsgDataCopyHooked(game::BattleMsgData* thisptr,
                                                        int /*%edx*/,
                                                        const game::BattleMsgData* src);

void __fastcall battleMsgDataDtorHooked(game::BattleMsgData* thisptr, int /*%edx*/);

void __fastcall removeUnitInfoHooked(game::BattleMsgData* thisptr,
                                     int /*%edx*/,
                                     const game::CMidgardID* unitId);

void __stdcall updateBattleActionsHooked(const game::IMidgardObjectMap* objectMap,
                                         const game::BattleMsgData* battleMsgData,
                                         const game::CMidgardID* unitId,
                                         game::Set<game::BattleAction>* actions,
                                         game::GroupIdTargetsPair* attackTargets,
                                         game::GroupIdTargetsPair* item1Targets,
                                         game::GroupIdTargetsPair* item2Targets);

void __fastcall beforeBattleRoundHooked(game::BattleMsgData* thisptr, int /*%edx*/);

void __stdcall aiChooseBattleActionHooked(const game::IMidgardObjectMap* objectMap,
                                          game::BattleMsgData* battleMsgData,
                                          const game::CMidgardID* unitId,
                                          const game::Set<game::BattleAction>* possibleActions,
                                          const game::PossibleTargets* possibleTargets,
                                          game::BattleAction* battleAction,
                                          game::CMidgardID* targetUnitId,
                                          game::CMidgardID* attackerUnitId);

void __fastcall setUnitFlag5Hooked(game::BattleMsgData* battleMsgData,
                                   int /*%edx*/,
                                   game::CMidgardID* unitId,
                                   bool enabled);

game::UpdateDisableResult* __stdcall updateParalyzePetrifyEffectsHooked(
    game::UpdateDisableResult* value,
    game::BattleMsgData* battleMsgData,
    game::UnitInfo* unitInfo,
    game::CMidgardID* unitId);

bool __stdcall shouldDisablePoisonHooked(game::BattleMsgData* battleMsgData,
                                         game::CMidgardID* unitId);

bool __stdcall shouldDisableFrostbiteHooked(game::BattleMsgData* battleMsgData,
                                            game::CMidgardID* unitId);

bool __stdcall shouldDisableBlisterHooked(game::BattleMsgData* battleMsgData,
                                          game::CMidgardID* unitId);

bool __stdcall shouldDisableTransformOtherHooked(game::BattleMsgData* battleMsgData,
                                                 game::CMidgardID* unitId);

void computeUnitsInitiativeAndAttacksInBattle(game::IMidgardObjectMap* objectMap,
                                              game::BattleMsgData* battleMsgData,
                                              std::vector<game::TempBattleTurn>& entries);

bool __stdcall addAdditionalTurnsToHealersHooked(game::IMidgardObjectMap* objectMap,
                                                 game::BattleMsgData* battleMsgData);

bool CheckAndProcessUnitDeath(game::IMidgardObjectMap* objectMap,
                              game::BattleMsgData* battleMsgData,
                              game::CMidgardID* unitId);

void __fastcall copyTurnsOrderIdsToListHooked(game::BattleMsgData* thisptr,
                                              int /*%edx*/,
                                              game::IdList* unitIdList);

void __fastcall clearTurnsOrderHooked(game::BattleMsgData* thisptr, int /*%edx*/);

signed int __fastcall giveAttackHooked(game::BattleMsgData* thisptr,
                                       int /*%edx*/,
                                       game::CMidgardID* unitId,
                                       char attacksCount,
                                       int lastIndex);

// Save BattleMsgData
int __fastcall startBattleHooked(game::IMidMsgSender* thisptr,
                                 int /*%edx*/,
                                 bool duelMode,
                                 const game::CMidgardID* attackerGroupId,
                                 const game::CMidgardID* defenderGroupId);
game::BattleMsgData* __fastcall initWithDataHooked(game::BattleMsgData* battleMsgData,
                                                   int /*%edx*/,
                                                   const game::IMidgardObjectMap* objectMap,
                                                   const game::CMidgardID* stackAttackerId,
                                                   const game::CMidgardID* stackDefenderId);

void applyCBatAttackPoisonEffect(game::IMidgardObjectMap* objectMap,
                                game::CMidgardID* unitId,
                                game::BattleMsgData* battleMsgData,
                                game::CResultSender* resultSender);

void applyCBatAttackFrostbiteEffect(game::IMidgardObjectMap* objectMap,
                                    game::CMidgardID* unitId,
                                    game::BattleMsgData* battleMsgData,
                                    game::CResultSender* resultSender);

void applyCBatAttackBlisterEffect(game::IMidgardObjectMap* objectMap,
                                  game::CMidgardID* unitId,
                                  game::BattleMsgData* battleMsgData,
                                  game::CResultSender* resultSender);

game::BattleMsgData* getServerBattleMsgData();
void setServerBattleMsgData(game::BattleMsgData* msgData);
void clearServerBattleMsgData();

} // namespace hooks

#endif // BATTLEMSGDATAHOOKS_H
