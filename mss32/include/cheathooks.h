/*
 * This file is part of the modding toolset for Disciples 2.
 * (https://github.com/VladimirMakeev/D2ModdingToolset)
 * Copyright (C) 2026 vynograd92.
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

#ifndef CHEATHOOKS_H
#define CHEATHOOKS_H

namespace game {

struct Bank;
struct CChatInterf;
struct CMidgardID;
struct CMidPlayer;
struct CMidServerLogic;
struct GlobalVariables;

} // namespace game

namespace hooks {

/** Returns true if effects of the 'cryogen' code are active for the player. */
bool isCryogenActive(const game::CMidgardID* playerId);

/** Turns the 'cryogen' code off, it works only until the end of the scenario. */
void resetCryogen();

/** Removes the fog of war that appeared since the previous turn of the player. */
void cryogenOnTurnStart(game::CMidServerLogic* serverLogic, const game::CMidgardID* playerId);

/** Restores movement points, construction and spell research before clients get the changes. */
void cryogenBeforeSendObjectsChanges(game::CMidServerLogic* serverLogic);

bool __stdcall isCheatCodeHooked(const char* text);

bool __stdcall applyCheatCodeHooked(game::CMidServerLogic* serverLogic,
                                    const char* text,
                                    const game::CMidgardID* playerId);

bool __fastcall isSpySentToHooked(const game::CMidPlayer* thisptr,
                                  int /*%edx*/,
                                  const game::CMidgardID* playerId);

const game::Bank* __fastcall getRodPlacementCostHooked(const game::GlobalVariables* thisptr,
                                                       int /*%edx*/);

/** Shows scenario variables to the player who asks for them in a network or hotseat game. */
unsigned int __fastcall sendChatMessageHooked(game::CChatInterf* thisptr, int /*%edx*/);

} // namespace hooks

#endif // CHEATHOOKS_H
