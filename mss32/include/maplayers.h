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

#ifndef MAPLAYERS_H
#define MAPLAYERS_H

#include "imagelayerlist.h"

namespace game {
struct CMqPoint;
struct CPhaseGame;
struct MapGraphics;
} // namespace game

namespace hooks {

/**
 * Hides or shows objects on the strategic map.
 * Tiles blocked by them are highlighted while the objects are hidden.
 */
void toggleMapObjects(game::CPhaseGame* phaseGame);

void setMapObjectsVisible(bool visible, game::CPhaseGame* phaseGame);

/** Must be called when the map is shown, it could be created again for another scenario. */
void updateMapObjects(game::CPhaseGame* phaseGame);

bool isMapObjectsVisible();

/** Creates image of a grid cell. Takes ownership of the source image. */
game::IMqImage2* createGridCellImage(game::IMqImage2* source);

/** Shows coordinates of the tile under the mouse cursor. */
void showTileCoordinates(int mapSize);

void hideTileCoordinates();

/** Allows to hide images of the landmark, city, site etc. along with its shadow and flag. */
void makeObjectHideable(game::ImageLayerList* list, const game::IMapElement* mapElement);

bool __fastcall showMapImageHooked(game::MapGraphics** thisptr,
                                   int /*%edx*/,
                                   const game::CMqPoint* mapPosition,
                                   const game::CIsoLayer* layer,
                                   game::IMqImage2* image,
                                   int a5,
                                   int a6);

} // namespace hooks

#endif // MAPLAYERS_H
