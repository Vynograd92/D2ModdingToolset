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

#ifndef SAVEFOLDERSHOOKS_H
#define SAVEFOLDERSHOOKS_H

namespace game {
struct CLoadGameInterf;
struct CMenuLoad;
struct CScensCatalog;
struct ICatalogValidate;
struct IGameCatalog;
struct ITask;
struct String;
} // namespace game

namespace hooks {

/*
 * Subfolders of the save folder in the load game menus and in the load game interface.
 * Catalog of the game is wrapped by another one that puts folders before the save files,
 * so all the game code that works with files stays the same.
 */

game::CScensCatalog* __fastcall menuLoadCreateScensCatalogHooked(
    const game::CMenuLoad* thisptr,
    int /*%edx*/,
    game::ICatalogValidate* catalogValidate);

void __fastcall menuLoadButtonLoadCallbackHooked(game::CMenuLoad* thisptr, int /*%edx*/);

game::CLoadGameInterf* __fastcall loadGameInterfCtorHooked(game::CLoadGameInterf* thisptr,
                                                           int /*%edx*/,
                                                           game::ITask* task,
                                                           void* a3);

void __fastcall loadGameInterfButtonLoadCallbackHooked(game::CLoadGameInterf* thisptr,
                                                       int /*%edx*/);

void __stdcall getCatalogDescriptionTextsHooked(const game::IGameCatalog* catalog,
                                                int index,
                                                game::String* description,
                                                game::String* info);

} // namespace hooks

#endif // SAVEFOLDERSHOOKS_H
