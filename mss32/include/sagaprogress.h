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

#ifndef SAGAPROGRESS_H
#define SAGAPROGRESS_H

namespace game {
struct CMidServerLogicCoreData;
}

namespace hooks {

/**
 * Saves of custom sagas contain only the current scenario and the following ones, but the game
 * continues to use scenario index of the file it was loaded from. When this file is overwritten in
 * one of the next scenarios, the index points to a wrong scenario: each following save
 * loses one more scenario and the game skips all of them after the victory.
 *
 * Functions below remember which scenarios are left and keep the index in accordance with the file.
 * Must be called on the server thread.
 */

/** Must be called when scenario is started or loaded, before it can be saved. */
void onSagaScenarioStarted(const game::CMidServerLogicCoreData* data);

/**
 * Compares scenario index with the saga file and corrects it.
 * @param event short description for the log.
 * @returns false if the file does not contain the current scenario and must not be used by the game.
 */
bool updateSagaScenarioIndex(const char* event);

/** Logs the scenario that is about to be started. */
void onSagaNextScenario(const game::CMidServerLogicCoreData* data);

/** Checks and logs result of the transition. */
void onSagaNextScenarioStarted(const game::CMidServerLogicCoreData* data, bool started);

} // namespace hooks

#endif // SAGAPROGRESS_H
