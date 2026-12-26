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

#ifndef LOADGAMEINTERF_H
#define LOADGAMEINTERF_H

#include "d2assert.h"

namespace game {

struct CDialogInterf;
struct IGameCatalog;
struct ITask;

struct CLoadGameInterfData
{
    IGameCatalog* gameCatalog;
    void* messageBox;
    int unknown;
    int unknown2;
};

assert_size(CLoadGameInterfData, 16);

/** Represents DLG_LOAD_GAME, shown when the game is loaded from the strategic map. */
struct CLoadGameInterf
{
    char unknown[16];
    CDialogInterf* dialog;
    char unknown2[12];
    CLoadGameInterfData* data;
};

assert_offset(CLoadGameInterf, dialog, 16);
assert_offset(CLoadGameInterf, data, 32);

namespace CLoadGameInterfApi {

struct Api
{
    using Constructor = CLoadGameInterf*(__thiscall*)(CLoadGameInterf* thisptr,
                                                      ITask* task,
                                                      void* a3);
    Constructor constructor;

    /** Asks for confirmation and loads the selected save. */
    using ButtonCallback = void(__thiscall*)(CLoadGameInterf* thisptr);
    ButtonCallback buttonLoadCallback;

    using ListBoxUpdateCallback = void(__thiscall*)(CLoadGameInterf* thisptr, int index);
    ListBoxUpdateCallback listBoxUpdateCallback;
};

Api& get();

} // namespace CLoadGameInterfApi

} // namespace game

#endif // LOADGAMEINTERF_H
