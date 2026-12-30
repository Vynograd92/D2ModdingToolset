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

#ifndef ITEMPOPUPHOOKS_H
#define ITEMPOPUPHOOKS_H

#include "interface.h"

namespace game {
struct CItemCount;
struct CPhaseGame;
} // namespace game

namespace hooks {

/** Shows several received items in a single window instead of a separate window for each item. */
void __stdcall createItemInterfHooked(void* task,
                                      game::CPhaseGame* phaseGame,
                                      game::CInterface** itemInterf,
                                      game::CItemCount* itemCount);

/**
 * Scrolls items if they do not fit the shown window.
 * The game converts mouse wheel rotations to the arrow keys.
 * Returns true if the key was handled.
 */
bool scrollItemsWindow(int key);

} // namespace hooks

#endif // ITEMPOPUPHOOKS_H
