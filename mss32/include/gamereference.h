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

#ifndef GAMEREFERENCE_H
#define GAMEREFERENCE_H

#include "interfmanager.h"
#include "mqpoint.h"
#include <cstdint>

namespace hooks {

/**
 * Game reference window: units, items, spells, buildings and modifiers.
 * It is drawn above the current interface and is not known to the interface manager,
 * so it works in battle and during turns of other players. Game objects are only read.
 */

void __fastcall interfManagerOnKeyPressHooked(game::CInterfManagerImpl* thisptr,
                                              int /*%edx*/,
                                              std::uint32_t message,
                                              std::uint32_t key,
                                              std::uint32_t lParam);

void __fastcall interfManagerOnMousePressHooked(game::CInterfManagerImpl* thisptr,
                                                int /*%edx*/,
                                                std::uint32_t mouseButton,
                                                std::uint32_t a3,
                                                const game::CMqPoint* point);

void __fastcall interfManagerOnMouseMoveHooked(game::CInterfManagerImpl* thisptr,
                                               int /*%edx*/,
                                               std::uint32_t a2,
                                               const game::CMqPoint* point);

void __fastcall interfManagerDrawHooked(game::CMqPresentationManager::IPresentation* thisptr,
                                        int /*%edx*/,
                                        game::IMqRenderer2* renderer);

/** Opens the window, must be called while an input event is processed. */
void openGameReference();

/** Images are created in advance if there is a button of the window. */
void requestGameReferencePreload();

/** Returns position of the mouse in the coordinates of the interface. */
const game::CMqPoint& getLastMousePosition();

} // namespace hooks

#endif // GAMEREFERENCE_H
