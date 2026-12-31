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

#ifndef INVENTORYVIEW_H
#define INVENTORYVIEW_H

#include <cstdint>

namespace game {
struct CMainView2;
struct CInterfManagerImpl;
struct CMidCommandQueue2;
struct CMidDragDropInterf;
struct CMqPoint;
struct IMidScenarioObject;
} // namespace game

namespace hooks {

/**
 * Shows window of player's own stack or city during turns of other players, only for viewing.
 * Capital without a hero is shown with openCapitalView, as in the own turn.
 * Object under the cursor is preferred to the selected one.
 * @param useSelection show selected object when there is no suitable object under the cursor.
 */
void openInventoryView(game::CMainView2* mainView, bool useSelection);

/** Shows buildings, magic tower and garrison of player's own capital, only for viewing. */
void openCapitalView(game::CMainView2* mainView);

/** Opens the window by double click on the map. Must be called after the event is processed. */
void inventoryViewOnMousePress(const game::CInterfManagerImpl* manager, std::uint32_t mouseButton);

/**
 * Keeps controls that change something disabled, the game can enable them again.
 * Closes the window when it is necessary. Must be called after input events are processed.
 */
void updateInventoryView(const game::CInterfManagerImpl* manager);

/**
 * Closes the window later if it shows the changed object.
 * Returns false if the window must not know about the change: CCityStackInterf expects that
 * only the shown stack can change and starts to show any other one, including enemy stacks.
 */
bool inventoryViewOnObjectChanged(const game::CMidDragDropInterf* window,
                                  const game::IMidScenarioObject* object);

void __fastcall commandQueueMessageCallbackHooked(game::CMidCommandQueue2* thisptr,
                                                  int /*%edx*/,
                                                  unsigned int wParam,
                                                  long lParam);

bool __fastcall dragDropHandleMouseWithoutSourceHooked(game::CMidDragDropInterf* thisptr,
                                                       int /*%edx*/,
                                                       std::uint32_t mouseButton,
                                                       const game::CMqPoint* mousePosition);

} // namespace hooks

#endif // INVENTORYVIEW_H
