/*
 * This file is part of the modding toolset for Disciples 2.
 * (https://github.com/bartonsun/D2ModdingToolset)
 * Copyright (C) 2026 Max Vynogradov.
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

#ifndef BATTLEOPTIONS_H
#define BATTLEOPTIONS_H

namespace game {
struct CBattleViewerInterf;
struct CInterfManagerImpl;
struct IBatNotify;
struct IMidgardObjectMap;
struct ITask;
struct BattleMsgData;
} // namespace game

namespace hooks {

/** Opens options window if battle is the topmost one. Returns false otherwise. */
bool openBattleOptions(game::CInterfManagerImpl* manager);

/** Assigns optional BTN_OPTIONS button. */
game::CBattleViewerInterf* __fastcall battleViewerInterfCtorHooked(
    game::CBattleViewerInterf* thisptr,
    int /*%edx*/,
    game::ITask* task,
    const game::BattleMsgData* battleMsgData,
    const game::IMidgardObjectMap* objectMap,
    int backgroundIndex,
    bool playerIsAttacker,
    int battleSpeed,
    bool battleAnimations,
    game::IBatNotify* battleNotify,
    bool stickyEncyclopedia,
    bool flippedBattle);

} // namespace hooks

#endif // BATTLEOPTIONS_H
