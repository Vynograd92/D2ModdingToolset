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

#ifndef CBATLOGICHOOKS_H
#define CBATLOGICHOOKS_H

namespace game {
struct CBatLogic;
struct CResultSender;
struct CMidgardID;
struct IMidgardObjectMap;
struct BattleMsgData;
struct BattleAttackInfo;
} // namespace game

namespace hooks {

game::CBatLogic* __fastcall batLogicCtorHooked(game::CBatLogic* thisptr,
                                               int /*%edx*/,
                                               game::IMidgardObjectMap* objectMap,
                                               game::BattleMsgData* battleMsgData);

game::CBatLogic* __fastcall batLogicDtorHooked(game::CBatLogic* thisptr);

int countUnitsThatCanFight(game::BattleMsgData* battleMsgData, bool isAttacker);

void postProcessUnitAfterTurn(game::IMidgardObjectMap* objectMap,
                              game::BattleMsgData* battleMsgData,
                              const game::CMidgardID* unitId);

void __fastcall battleTurnHooked(game::CBatLogic* thisptr,
                                 int /*%edx*/,
                                 game::CResultSender* resultSender,
                                 int groupBattleCondition,
                                 game::CMidgardID* a4,
                                 game::CMidgardID* a5);

void __fastcall updateGroupsIfBattleIsOverHooked(game::CBatLogic* thisptr,
                                                 int /*%edx*/,
                                                 game::CResultSender* resultSender);

void allocAndInitBattleAttackInfo(game::BattleAttackInfo& info,
                                  const game::CMidgardID* unitId,
                                  bool attacker,
                                  int attackEffect,
                                  int attackNumber,
                                  const game::CMidgardID* itemId);

void __fastcall updateUnitsBattleEffectsHooked(game::CBatLogic* thisptr,
                                               int /*%edx*/,
                                               game::CResultSender* resultSender);

bool __fastcall isBattleOverHooked(game::CBatLogic* thisptr, int /*%edx*/);

bool handleDoppelgangerRound(game::CBatLogic* thisptr);

game::CMidgardID* __fastcall getFirstValidTurnUnitIdHooked(game::CBatLogic* thisptr,
                                                           int /*%edx*/,
                                                           game::CMidgardID* value);

} // namespace hooks

#endif // CBATLOGICHOOKS_H
