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

#ifndef TURNREPLAY_H
#define TURNREPLAY_H

#include "d2list.h"

namespace game {
struct CCommandMsg;
struct CInterfManagerImpl;
struct CMidAnim2System;
struct CMidgardID;
struct IMidAnim2;
struct IMidgardObjectMap;
struct IMqRenderer2;
} // namespace game

namespace hooks {

enum class TurnReplay
{
    Own,    /**< The latest turn of the player. */
    Others, /**< Turns of all other players after it. */
};

/** Remembers what the player sees on the map and stops the replay when the game animates it. */
bool __stdcall createCommandMsgAnimationHooked(const game::CMidgardID* playerId,
                                               const game::CMidgardID* turnPlayerId,
                                               const game::CCommandMsg* command,
                                               const game::IMidgardObjectMap* objectMap,
                                               game::CMidAnim2System* animSystem,
                                               game::List<game::IMidAnim2*>* animations);

/** Shows recorded actions above the strategic map, state of the game is not changed. */
void startTurnReplay(TurnReplay replay);

void stopTurnReplay();

bool isTurnReplayActive();

void drawTurnReplay(const game::CInterfManagerImpl* manager, game::IMqRenderer2* renderer);

} // namespace hooks

#endif // TURNREPLAY_H
