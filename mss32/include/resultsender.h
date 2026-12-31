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

#ifndef CRESULTSENDER_H
#define CRESULTSENDER_H

namespace game {

struct IMidMsgSender;
struct CBatLogic;
struct IMidgardObjectMap;
struct BattleMsgData;
struct BattleAttackInfo;
struct LAttackClass;
struct CResultSender;

struct CResultSenderVftable
{
    using SendBattleResultMsg = void(__thiscall*)(const CResultSender* thisptr,
                                                  const IMidgardObjectMap* objectMap,
                                                  BattleMsgData* battleMsgData,
                                                  const BattleAttackInfo* attackInfo,
                                                  const LAttackClass* attackClass);

    SendBattleResultMsg sendBattleResultMsg;
};

struct CResultSender
{
    const CResultSenderVftable* vftable;
    CBatLogic* batLogic;
    IMidMsgSender* msgSender;
    int unknown;
};

namespace CResultSenderApi {

const void* vftable();

using CreateCResultSender = char(__stdcall*)(IMidMsgSender* midMsgSender,
                                             IMidgardObjectMap* objectMap,
                                             BattleMsgData* battleMsgData);

struct Api
{
    CreateCResultSender createCResultSender;
};

Api& get();

} // namespace CResultSenderApi

} // namespace game

#endif // CRESULTSENDER_H
