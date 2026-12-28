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

#ifndef AUTOSAVEHOOKS_H
#define AUTOSAVEHOOKS_H

#include "d2list.h"
#include "midgardid.h"
#include <cstdint>

namespace game {
struct CCmdGameSavedMsg;
struct CMidServerLogic;
struct CMidgard;
struct CPhaseGame;
struct GameSettings;
struct IEventEffect;
} // namespace game

namespace hooks {

enum class AutosaveEvent
{
    TurnStart,
    TurnEnd,
    BeforeBattle,
};

/**
 * Saves the game to the next slot of the event's ring, see UserSettings::Autosave.
 * Must be called from the server thread, only turns of human players are saved.
 * In network games these are only turns of the host.
 */
void autosave(game::CMidServerLogic* logic, const game::CMidgardID* playerId, AutosaveEvent event);

/** Saves the game after the turn start is completely processed. */
class TurnStartAutosave
{
public:
    TurnStartAutosave(game::CMidServerLogic* logic, const game::CMidgardID* playerId);
    ~TurnStartAutosave();

    TurnStartAutosave(const TurnStartAutosave&) = delete;
    TurnStartAutosave& operator=(const TurnStartAutosave&) = delete;

private:
    game::CMidServerLogic* logic;
    const game::CMidgardID* playerId;
};

/** Disables autosaves while the scenario is being started or restored. */
class AutosaveSuspendScope
{
public:
    AutosaveSuspendScope();
    ~AutosaveSuspendScope();

    AutosaveSuspendScope(const AutosaveSuspendScope&) = delete;
    AutosaveSuspendScope& operator=(const AutosaveSuspendScope&) = delete;
};

/** Marks that the server processes a stack move of the specified player. */
class StackMoveAutosaveScope
{
public:
    explicit StackMoveAutosaveScope(const game::CMidgardID* playerId);
    ~StackMoveAutosaveScope();

    StackMoveAutosaveScope(const StackMoveAutosaveScope&) = delete;
    StackMoveAutosaveScope& operator=(const StackMoveAutosaveScope&) = delete;
};

/**
 * Saves the game if the planned effects of the current stack move contain a battle.
 * The server plans the whole move before applying it, so the stack still has its movement points
 * and stands at its starting position.
 */
void autosaveBeforeBattle(game::CMidServerLogic* logic,
                          const game::List<game::IEventEffect*>* effects);

/**
 * Must be called after the server has set up a player of the started or restored scenario.
 * @param firstPlayer true for the host, he is always set up first.
 * @param newScenario true if the scenario starts from the beginning.
 */
void onPlayerStartedScenario(game::CMidServerLogic* logic, bool firstPlayer, bool newScenario);

/** Saves beginning of the first turn, when everything is ready for the first player. */
void onStartingResourcesGranted();

/** Saves beginning of the first turn in the next scenario of a campaign or a saga. */
bool __fastcall midServerLogicNextScenarioMsgHandlerHooked(game::CMidServerLogic* thisptr,
                                                           int /*%edx*/,
                                                           const void* nextScenarioMsg,
                                                           std::uint32_t playerNetId);

/** Hides autosaves made before battles of the host from the remote players. */
game::CCmdGameSavedMsg* __fastcall cmdGameSavedMsgCtorHooked(game::CCmdGameSavedMsg* thisptr,
                                                             int /*%edx*/,
                                                             bool saved,
                                                             const char* filePath,
                                                             bool autosave);

/** Allows saves to be created in subfolders, the game always uses the save folder itself. */
const char* __fastcall getSaveGameFolderHooked(const game::GameSettings* const* thisptr,
                                               int /*%edx*/);

/** Supports names with a subfolder, for example 'Single/TurnStart_001'. */
bool __fastcall midServerLogicSaveGameHooked(game::CMidServerLogic* thisptr,
                                             int /*%edx*/,
                                             const char* name,
                                             int autosave,
                                             const char* campaignFile,
                                             void* campaignData,
                                             std::uint32_t playerNetId);

/** Adds subfolder to the names of the saves requested by the player. */
void __fastcall sendSaveGameMsgHooked(game::CPhaseGame* thisptr,
                                      int /*%edx*/,
                                      const char* name,
                                      bool autosave);

bool __stdcall isSaveReadOnlyHooked(const char* name);

/** Remembers folder of the save that is loaded while the game is being played. */
void __fastcall loadSaveFileHooked(game::CMidgard* thisptr, int /*%edx*/, const char* filePath);

/** Skips the original autosave of the end turn button if it is disabled. */
void __fastcall sendSaveGameMsgToServerHooked(void* thisptr,
                                              int /*%edx*/,
                                              const char* saveFilename);

bool __fastcall midServerLogicEndTurnHooked(game::CMidServerLogic** thisptr,
                                            int /*%edx*/,
                                            const game::CMidgardID* playerId);

} // namespace hooks

#endif // AUTOSAVEHOOKS_H
