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

#ifndef TILEINFO_H
#define TILEINFO_H

namespace game {
struct CInterfManagerImpl;
struct IMqRenderer2;
} // namespace game

namespace hooks {

/** Returns true if nothing covers the strategic map. */
bool isMapVisible(const game::CInterfManagerImpl* manager);

/** Creates texts, they can not be created while a frame is drawn. */
void prepareTileInfo(const game::CInterfManagerImpl* manager);

/** Shows ground and owner of the tile under the cursor when nothing covers the strategic map. */
void drawTileInfo(game::CInterfManagerImpl* manager, game::IMqRenderer2* renderer);

} // namespace hooks

#endif // TILEINFO_H
