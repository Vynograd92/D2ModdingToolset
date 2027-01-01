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

#ifndef MAPTEXTS_H
#define MAPTEXTS_H

#include "mqpoint.h"
#include "mqrect.h"
#include <string>

namespace game {
struct CDialogInterf;
} // namespace game

namespace hooks {

/** Place and format of the text that is drawn above the strategic map. */
struct MapText
{
    /** Position in the window 800x600. */
    game::CMqRect area{};
    /** Font, color and alignment, empty if they are not specified. */
    std::string format;

    bool exists() const
    {
        return area.right > area.left;
    }

    game::CMqPoint getSize() const
    {
        return {area.right - area.left, area.bottom - area.top};
    }

    /** The text keeps distance to the nearest edges of the map or to its center. */
    game::CMqPoint getPosition(const game::CMqRect& mapArea) const;
};

struct MapTexts
{
    MapText replay;
    MapText tile;
};

/** Reads optional texts of DLG_MAP_TEXTS from Interf.dlg, any dialog can be passed. */
void loadMapTexts(game::CDialogInterf* dialog);

const MapTexts& mapTexts();

} // namespace hooks

#endif // MAPTEXTS_H
