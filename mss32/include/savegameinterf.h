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

#ifndef SAVEGAMEINTERF_H
#define SAVEGAMEINTERF_H

#include "d2assert.h"
#include "uievent.h"

namespace game {

struct CDialogInterf;
struct CPhaseGame;
struct ITask;
struct CScensCatalog;
struct IGameCatalog;

struct CSaveGameInterfData
{
    IGameCatalog* gameCatalog;
    bool unknown;
    char padding[3];
    /** Postpones the save until the message about it is shown. */
    UiEvent saveEvent;
};

assert_size(CSaveGameInterfData, 32);

/** Represents DLG_SAVE_GAME, shown when the player saves the game on the strategic map. */
struct CSaveGameInterf
{
    char unknown[16];
    CDialogInterf* dialog;
    char unknown2[16];
    CSaveGameInterfData* data;
};

assert_offset(CSaveGameInterf, dialog, 16);
assert_offset(CSaveGameInterf, data, 36);

namespace CSaveGameInterfApi {

struct Api
{
    using Constructor = CSaveGameInterf*(__thiscall*)(CSaveGameInterf* thisptr,
                                                      ITask* task,
                                                      void* a3);
    Constructor constructor;

    /** Creates catalog of the save folder. Called again after a file is deleted. */
    using CreateCatalog = CScensCatalog*(__cdecl*)();
    CreateCatalog createCatalog;

    /** Validates name of the save, asks for confirmation if the file exists. */
    using ButtonCallback = void(__thiscall*)(CSaveGameInterf* thisptr);
    ButtonCallback buttonSaveCallback;

    /** Asks for confirmation and deletes the selected save. */
    ButtonCallback buttonDeleteCallback;

    /** Shows description of the selected save and copies its name to the edit box. */
    using ListBoxUpdateCallback = void(__thiscall*)(CSaveGameInterf* thisptr, int index);
    ListBoxUpdateCallback listBoxUpdateCallback;

    /** Returns true if the save file exists and can not be overwritten. */
    using IsSaveReadOnly = bool(__stdcall*)(const char* name);
    IsSaveReadOnly isSaveReadOnly;

    /**
     * Sends CSaveGameMsg to the server.
     * @param autosave true if the save was not requested from the save game interface.
     */
    using SendSaveGameMsg = void(__thiscall*)(CPhaseGame* thisptr, const char* name, bool autosave);
    SendSaveGameMsg sendSaveGameMsg;
};

Api& get();

} // namespace CSaveGameInterfApi

} // namespace game

#endif // SAVEGAMEINTERF_H
