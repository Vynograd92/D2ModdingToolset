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

#include "tileinfo.h"
#include "dynamiccast.h"
#include "gamereference.h"
#include "gamereferencedata.h"
#include "gameutils.h"
#include "groundcat.h"
#include "image2decorator.h"
#include "image2text.h"
#include "interfmanager.h"
#include "mapgraphics.h"
#include "maptexts.h"
#include "mempool.h"
#include "middatacache.h"
#include "midgardmap.h"
#include "midgardmapfog.h"
#include "midplayer.h"
#include "phase.h"
#include "terraincat.h"
#include "usersettings.h"
#include <cstring>
#include <fmt/format.h>
#include <map>
#include <string>
#include <utility>

namespace hooks {

namespace {

using game::CMqPoint;

struct Tile
{
    game::GroundId ground;
    game::TerrainId terrain;
};

using TileKey = std::pair<int, int>;

constexpr CMqPoint defaultTextSize{220, 40};
constexpr char defaultFormat[]{"\\fNormal;\\hC;\\vT;\\c255;255;255;\\o000;000;000;"};
/** Size of the default cursor and coordinates below it. */
constexpr CMqPoint cursorSize{24, 68};

/** Images are never freed: the renderer is destroyed before static objects. */
std::map<TileKey, game::IMqImage2*> tileImages;

bool isMapWindow(const game::CInterface* window)
{
    const auto& rttiApi{game::RttiApi::get()};
    const auto type{(*rttiApi.typeIdOperator)(window)};
    return !std::strcmp((*rttiApi.typeInfoRawName)(type), ".?AVCStratInterf@@");
}

bool getMapPosition(CMqPoint& position)
{
    using namespace game;

    const auto& mapGraphicsApi{MapGraphicsApi::get()};
    MapGraphicsPtr mapGraphics{};
    mapGraphicsApi.getMapGraphics(&mapGraphics);

    bool converted{false};
    if (mapGraphics.data && *mapGraphics.data) {
        const auto& area{(*mapGraphics.data)->isoViewArea};
        const auto& mouse{getLastMousePosition()};
        converted = mouse.x >= area.left && mouse.x < area.right && mouse.y >= area.top
                    && mouse.y < area.bottom
                    && mapGraphicsApi.convertMouseToMap(mapGraphics.data, &mouse, &position,
                                                        nullptr);
    }

    mapGraphicsApi.setMapGraphics(&mapGraphics, nullptr);
    return converted;
}

/** Returns false if the tile is not explored. */
bool getTileUnderCursor(Tile& tile)
{
    using namespace game;

    const auto phase{getClientPhase()};
    CMqPoint position{};
    if (!phase || !getMapPosition(position)) {
        return false;
    }

    const IMidgardObjectMap* objectMap{CPhaseApi::get().getDataCache(phase)};
    const auto playerId{CPhaseApi::get().getCurrentPlayerId(phase)};
    const auto player{objectMap && playerId ? getPlayer(objectMap, playerId) : nullptr};
    const auto fog{player ? getFog(objectMap, player) : nullptr};
    bool fogged{true};
    if (!fog || !CMidgardMapFogApi::get().getFog(fog, &fogged, &position) || fogged) {
        return false;
    }

    const auto map{getMidgardMap(objectMap)};
    const auto& mapApi{CMidgardMapApi::get()};
    LGroundCategory ground{};
    LTerrainCategory terrain{};
    if (!map || !mapApi.getGround(map, &ground, &position, objectMap)
        || !mapApi.getTerrain(map, &terrain, &position, objectMap)) {
        return false;
    }

    tile = {ground.id, terrain.id};
    return true;
}

const char* getGroundName(game::GroundId ground)
{
    const auto& grounds{game::GroundCategories::get()};
    if (ground == grounds.water->id) {
        return getReferenceText(ReferenceText::TileWater);
    }

    if (ground == grounds.forest->id) {
        return getReferenceText(ReferenceText::TileForest);
    }

    if (ground == grounds.mountain->id) {
        return getReferenceText(ReferenceText::TileMountain);
    }

    return getReferenceText(ReferenceText::TilePlain);
}

game::IMqImage2* createTileText(game::GroundId ground, game::TerrainId terrain)
{
    using namespace game;

    const auto& place{mapTexts().tile};
    const auto textSize{place.exists() ? place.getSize() : defaultTextSize};
    const auto image{static_cast<CImage2Text*>(Memory::get().allocate(sizeof(CImage2Text)))};
    CImage2TextApi::get().constructor(image, textSize.x, textSize.y);

    const auto text{fmt::format("{:s}{:s}\\n{:s}",
                                place.format.empty() ? defaultFormat : place.format.c_str(),
                                getGroundName(ground), getTerrainOwnerName(terrain))};
    CImage2TextApi::get().setText(image, text.c_str());
    return image;
}

} // namespace

bool isMapVisible(const game::CInterfManagerImpl* manager)
{
    const auto& interfaces{manager->data->interfaces};
    const auto topmost{interfaces.length ? *interfaces.begin() : nullptr};
    return topmost && isMapWindow(topmost);
}

void prepareTileInfo(const game::CInterfManagerImpl* manager)
{
    using namespace game;

    if (!userSettings().map.tileInfo || !tileImages.empty() || !isMapVisible(manager)
        || !isReferenceDataReady()) {
        return;
    }

    const auto& grounds{GroundCategories::get()};
    const auto& terrains{TerrainCategories::get()};
    for (const auto ground : {grounds.plain, grounds.forest, grounds.water, grounds.mountain}) {
        for (const auto terrain : {terrains.human, terrains.heretic, terrains.dwarf,
                                   terrains.undead, terrains.neutral, terrains.elf}) {
            tileImages[{static_cast<int>(ground->id),
                        static_cast<int>(terrain->id)}] = createTileText(ground->id, terrain->id);
        }
    }
}

void drawTileInfo(game::CInterfManagerImpl* manager, game::IMqRenderer2* renderer)
{
    Tile tile{};
    if (!userSettings().map.tileInfo || tileImages.empty() || !isMapVisible(manager)
        || !getTileUnderCursor(tile)) {
        return;
    }

    const auto image{
        tileImages.find({static_cast<int>(tile.ground), static_cast<int>(tile.terrain)})};
    if (image == tileImages.end()) {
        return;
    }

    game::MapGraphicsPtr mapGraphics{};
    const auto& mapGraphicsApi{game::MapGraphicsApi::get()};
    mapGraphicsApi.getMapGraphics(&mapGraphics);
    const auto area{(*mapGraphics.data)->isoViewArea};
    mapGraphicsApi.setMapGraphics(&mapGraphics, nullptr);

    if (mapTexts().tile.exists()) {
        renderImage(image->second, renderer, mapTexts().tile.getPosition(area), &area);
        return;
    }

    const auto& mouse{getLastMousePosition()};
    int top{mouse.y + cursorSize.y};
    if (top + defaultTextSize.y > area.bottom) {
        top = mouse.y - defaultTextSize.y - 18;
    }

    renderImage(image->second, renderer, {mouse.x + cursorSize.x / 2 - defaultTextSize.x / 2, top},
                &area);
}

} // namespace hooks
