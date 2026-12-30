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

#ifndef OBJECTCOORDINATES_H
#define OBJECTCOORDINATES_H

#include "interface.h"

namespace game {
struct CDialogInterf;
struct IEncLayout;
struct IEncParam;
struct IMapElement;
struct IMidgardObjectMap;
struct CMqRect;
} // namespace game

namespace hooks {

/**
 * Adds position of the map element to the text of its description window
 * if it is allowed by the user settings.
 * Position is placed right after the name when the text contains it, otherwise at the end.
 */
void addMapElementCoordinates(game::CDialogInterf* dialog,
                              const char* textBoxName,
                              const game::IMapElement& mapElement,
                              const char* objectName = nullptr);

game::IEncLayout* __stdcall createEncLayoutHooked(game::CInterface* parent,
                                                  const game::CMqRect* area,
                                                  game::IEncParam* encParam,
                                                  const game::IMidgardObjectMap* objectMap);

} // namespace hooks

#endif // OBJECTCOORDINATES_H
