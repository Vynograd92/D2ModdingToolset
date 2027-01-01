/*
 * This file is part of the modding toolset for Disciples 2.
 * (https://github.com/VladimirMakeev/D2ModdingToolset)
 * Copyright (C) 2027 Vladimir Makeev.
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

#ifndef TURNSUMMARYHOOKS_H
#define TURNSUMMARYHOOKS_H

namespace game {
struct CMainView2;
}

namespace hooks {

/**
 * Remembers events shown at the start of the turn.
 * Must be called before the game processes CCmdTurnSummaryMsg.
 */
void captureTurnSummary(game::CMainView2* mainView);

/** Shows the window with events remembered in this turn, it is empty if there were none. */
void showTurnSummary(game::CMainView2* mainView);

/** Forgets remembered events, they must not outlive the game they belong to. */
void resetTurnSummary();

} // namespace hooks

#endif // TURNSUMMARYHOOKS_H
