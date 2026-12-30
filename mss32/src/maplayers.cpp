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

#include "maplayers.h"
#include "dynamiccast.h"
#include "gamereference.h"
#include "gameutils.h"
#include "groundcat.h"
#include "image2decorator.h"
#include "image2memory.h"
#include "image2text.h"
#include "isolayers.h"
#include "mapelement.h"
#include "mapgraphics.h"
#include "mempool.h"
#include "midgardmap.h"
#include "midgardmapfog.h"
#include "midgardplan.h"
#include "midplayer.h"
#include "originalfunctions.h"
#include "phasegame.h"
#include "rendererimpl.h"
#include "rendertypes.h"
#include "scenarioinfo.h"
#include "usersettings.h"
#include "version.h"
#include <array>
#include <cmath>
#include <cstring>
#include <fmt/format.h>
#include <map>
#include <vector>

namespace hooks {

namespace {

using game::CMqPoint;
using game::IdType;

enum class BlockedTile : std::uint8_t
{
    None,
    Terrain, /**< Mountains and landmarks. */
    City,    /**< Capitals and villages. */
    Object,  /**< Sites, ruins, crystals, rods and tombs. */
};

/** Same as size of the grid image. */
constexpr CMqPoint tileSize{62, 32};

constexpr std::uint64_t blockedTilesUpdateIntervalMs{250};

bool mapObjectsVisible{true};

/** Kinds of tiles that are known to the player, updated while the map is drawn. */
struct BlockedTiles
{
    game::CPhaseGame* phaseGame{};
    int mapSize{};
    std::vector<BlockedTile> tiles;
    std::uint64_t updateTime{};
} blockedTiles;

BlockedTile getBlockedTile(IdType objectType)
{
    // Same types are checked by the path search
    switch (objectType) {
    case IdType::Landmark:
        return BlockedTile::Terrain;
    case IdType::Fortification:
        return BlockedTile::City;
    case IdType::Site:
    case IdType::Ruin:
    case IdType::Crystal:
    case IdType::Rod:
    case IdType::Tomb:
        return BlockedTile::Object;
    default:
        return BlockedTile::None;
    }
}

bool isObjectHideable(IdType objectType)
{
    const auto& settings{userSettings().map};

    switch (getBlockedTile(objectType)) {
    case BlockedTile::Terrain:
        return settings.hideLandmarks;
    case BlockedTile::City:
        return settings.hideCities;
    case BlockedTile::Object:
        return settings.hideObjects;
    default:
        return false;
    }
}

void updateBlockedTiles()
{
    using namespace game;

    const auto time{GetTickCount64()};
    if (time - blockedTiles.updateTime < blockedTilesUpdateIntervalMs) {
        return;
    }

    blockedTiles.updateTime = time;

    const int mapSize{blockedTiles.mapSize};
    auto& tiles{blockedTiles.tiles};
    tiles.assign(mapSize * mapSize, BlockedTile::None);

    const auto& phaseApi{CPhaseApi::get()};
    auto phase{&blockedTiles.phaseGame->phase};

    const IMidgardObjectMap* objectMap{phaseApi.getDataCache(phase)};
    const auto playerId{phaseApi.getCurrentPlayerId(phase)};
    const auto player{objectMap && playerId ? getPlayer(objectMap, playerId) : nullptr};
    const auto fog{player ? getFog(objectMap, player) : nullptr};
    const auto map{fog ? getMidgardMap(objectMap) : nullptr};
    const auto plan{map ? getMidgardPlan(objectMap) : nullptr};
    if (!plan) {
        return;
    }

    const auto& idApi{CMidgardIDApi::get()};
    for (const auto elements : {&plan->staticElements, &plan->dynamicElements}) {
        for (auto element = elements->bgn; element != elements->end; ++element) {
            const auto tile{getBlockedTile(idApi.getType(&element->elementId))};
            if (tile != BlockedTile::None && element->x < mapSize && element->y < mapSize) {
                tiles[element->y * mapSize + element->x] = tile;
            }
        }
    }

    for (int y = 0; y < mapSize; ++y) {
        for (int x = 0; x < mapSize; ++x) {
            const CMqPoint position{x, y};
            auto& tile{tiles[y * mapSize + x]};

            // Unexplored objects must not be revealed
            bool fogged{true};
            if (!CMidgardMapFogApi::get().getFog(fog, &fogged, &position) || fogged) {
                tile = BlockedTile::None;
                continue;
            }

            LGroundCategory ground{};
            if (tile == BlockedTile::None
                && CMidgardMapApi::get().getGround(map, &ground, &position, objectMap)
                && ground.id == GroundCategories::get().mountain->id) {
                tile = BlockedTile::Terrain;
            }
        }
    }
}

/**
 * Render queue has a fixed size of 3072 operations per frame, all others are silently ignored.
 * The grid takes most of them on high resolutions, so units and interface disappear.
 */
void reserveRenderOperations(game::IMqRenderer2* renderer)
{
    using namespace game;

    constexpr int reserve{3072};

    auto queue{static_cast<CRendererImpl*>(renderer)->renderQueue};
    if (queue->maxOperations - queue->operationsCount >= reserve) {
        return;
    }

    const int maxOperations{queue->maxOperations * 2};
    const auto& memory{Memory::get()};

    auto operations{
        static_cast<RenderOperation*>(memory.allocate(maxOperations * sizeof(RenderOperation)))};
    // Texture handles are moved, their reference counters stay the same
    std::memcpy(operations, queue->operations, queue->operationsCount * sizeof(RenderOperation));
    memory.freeNonZero(queue->operations);

    queue->operations = operations;
    queue->maxOperations = maxOperations;
}

/** Creates rhombus with a border, ground is visible through its pattern. */
game::IMqImage2* createTileImage(const Color& color)
{
    auto image{createImage2Memory(tileSize.x, tileSize.y, true)};
    const game::Color border{color.r, color.g, color.b, 255};
    const game::Color fill{static_cast<std::uint8_t>(color.r * 3 / 4),
                           static_cast<std::uint8_t>(color.g * 3 / 4),
                           static_cast<std::uint8_t>(color.b * 3 / 4), 255};

    for (int y = 0; y < tileSize.y; ++y) {
        for (int x = 0; x < tileSize.x; ++x) {
            const double distance{std::abs(x + 0.5 - tileSize.x / 2.0) / (tileSize.x / 2.0)
                                  + std::abs(y + 0.5 - tileSize.y / 2.0) / (tileSize.y / 2.0)};
            if (distance > 1.0) {
                // Pixels are transparent by default
                continue;
            }

            if (distance > 0.88) {
                image->pixels[y * tileSize.x + x] = border;
            } else if ((x + y) % 2 == 0) {
                image->pixels[y * tileSize.x + x] = fill;
            }
        }
    }

    image->dirty = true;
    return image;
}

/** Images are never freed: the renderer is destroyed before static objects. */
const game::IMqImage2* getTileImage(BlockedTile tile)
{
    const auto& settings{userSettings().map};
    static const std::array<const game::IMqImage2*, 3> images{
        createTileImage(settings.blockedTerrainColor),
        createTileImage(settings.blockedCityColor),
        createTileImage(settings.blockedObjectColor),
    };

    return tile == BlockedTile::None ? nullptr : images[static_cast<std::size_t>(tile) - 1];
}

void hideBlockedTiles()
{
    game::MapGraphicsApi::get().hideLayerImages(game::isoLayers().symLocationSel);
}

void showBlockedTiles(game::CPhaseGame* phaseGame)
{
    using namespace game;

    if (!userSettings().map.showBlockedTiles || !phaseGame) {
        return;
    }

    const auto objectMap{CPhaseApi::get().getDataCache(&phaseGame->phase)};
    const auto scenarioInfo{objectMap ? getScenarioInfo(objectMap) : nullptr};
    if (!scenarioInfo) {
        return;
    }

    // Images must be ready before the map is drawn
    getTileImage(BlockedTile::None);

    blockedTiles.phaseGame = phaseGame;
    blockedTiles.mapSize = scenarioInfo->mapSize;
    blockedTiles.updateTime = 0;

    const int mapSize{blockedTiles.mapSize};
    for (int y = 0; y < mapSize; ++y) {
        for (int x = 0; x < mapSize; ++x) {
            const CMqPoint mapPosition{x, y};
            const std::size_t index = y * mapSize + x;

            // This layer is under the stacks, the game itself does not use it
            MapGraphicsApi::get().showImageOnMap(
                &mapPosition, isoLayers().symLocationSel,
                createCallbackImage(tileSize,
                                    [index](const IMqImage2*, const ImageRenderParams& params) {
                                        reserveRenderOperations(params.renderer);
                                        updateBlockedTiles();
                                        if (index < blockedTiles.tiles.size()) {
                                            renderImage(getTileImage(blockedTiles.tiles[index]),
                                                        params);
                                        }
                                    }),
                0, 0);
        }
    }
}

/** Images stay on the map all the time, so nothing has to be created again to show them. */
game::IMqImage2* createHideableImage(game::IMqImage2* image)
{
    return createImageDecorator(image,
                                [](const game::IMqImage2* source, const ImageRenderParams& params) {
                                    if (mapObjectsVisible) {
                                        renderImage(source, params);
                                    }
                                });
}

} // namespace

void setMapObjectsVisible(bool visible, game::CPhaseGame* phaseGame)
{
    mapObjectsVisible = visible;

    hideBlockedTiles();
    if (!visible) {
        showBlockedTiles(phaseGame);
    }
}

void toggleMapObjects(game::CPhaseGame* phaseGame)
{
    setMapObjectsVisible(!mapObjectsVisible, phaseGame);
}

void updateMapObjects(game::CPhaseGame* phaseGame)
{
    if (!mapObjectsVisible) {
        setMapObjectsVisible(false, phaseGame);
    }
}

bool isMapObjectsVisible()
{
    return mapObjectsVisible;
}

void makeObjectHideable(game::ImageLayerList* list, const game::IMapElement* mapElement)
{
    using namespace game;

    if (!mapElement || !executableIsGame()) {
        return;
    }

    const auto& rtti{RttiApi::rtti()};
    const auto object{static_cast<const IMidScenarioObject*>(
        RttiApi::get().dynamicCast(mapElement, 0, rtti.IMapElementType, rtti.IMidScenarioObjectType,
                                   0))};
    if (!object || !isObjectHideable(CMidgardIDApi::get().getType(&object->id))) {
        return;
    }

    for (auto& pair : *list) {
        if (pair.first) {
            pair.first = createHideableImage(pair.first);
        }
    }
}

bool __fastcall showMapImageHooked(game::MapGraphics** thisptr,
                                   int /*%edx*/,
                                   const game::CMqPoint* mapPosition,
                                   const game::CIsoLayer* layer,
                                   game::IMqImage2* image,
                                   int a5,
                                   int a6)
{
    const auto& settings{userSettings().map};
    const auto& layers{game::isoLayers()};

    if (image
        && ((settings.hideMountains && layer == layers.mountains)
            || (settings.hideForests && layer == layers.trees))) {
        image = createHideableImage(image);
    }

    return getOriginalFunctions().showMapImage(thisptr, mapPosition, layer, image, a5, a6);
}

namespace {

/**
 * The game doubles numbers from IIsoLay.dbf, so odd ones are never used by its own layers.
 * Images are sorted by layer / 512 first, this layer is above objects, banners, fog and path flags.
 */
const game::CIsoLayer coordinatesLayer{2561};

constexpr game::CMqPoint numberSize{36, 18};
constexpr int colonWidth{2};
/** Size of the default cursor, its hot spot is in the top left corner. */
constexpr CMqPoint cursorSize{24, 50};

bool isTileUnderCursor(const CMqPoint& center)
{
    // Distance between centers of adjacent tiles is 32 and 16 pixels
    const auto& mousePosition{getLastMousePosition()};
    return std::abs(mousePosition.x - center.x) + 2 * std::abs(mousePosition.y - center.y) < 32;
}

/** Texts can not be created while a frame is drawn. */
game::IMqImage2* createNumberImage(int number, const char* alignment, const char* suffix)
{
    using namespace game;

    auto image = static_cast<CImage2Text*>(Memory::get().allocate(sizeof(CImage2Text)));
    CImage2TextApi::get().constructor(image, numberSize.x, numberSize.y);

    const auto text{fmt::format("\\fMedbold;{:s}\\vC;\\c000;255;000;\\o000;000;000;{:d}{:s}",
                                alignment, number, suffix)};
    CImage2TextApi::get().setText(image, text.c_str());
    return image;
}

/**
 * Returns image with the coordinate that is shared by all cells of the same row or column.
 * A map has up to 144x144 cells, separate texts for each of them would take too much memory.
 * Images are never freed: the renderer is destroyed before static objects.
 */
const game::IMqImage2* getNumberImage(int number, bool column)
{
    static std::map<int, game::IMqImage2*> columns;
    static std::map<int, game::IMqImage2*> rows;

    auto& image{(column ? columns : rows)[number]};
    if (!image) {
        image = column ? createNumberImage(number, "\\hR;", ":")
                       : createNumberImage(number, "\\hL;", "");
    }

    return image;
}

} // namespace

game::IMqImage2* createGridCellImage(game::IMqImage2* source)
{
    return createImageDecorator(source,
                                [](const game::IMqImage2* image, const ImageRenderParams& params) {
                                    reserveRenderOperations(params.renderer);
                                    renderImage(image, params);
                                });
}

void showTileCoordinates(int mapSize)
{
    using namespace game;

    if (!userSettings().map.gridCoordinates) {
        return;
    }

    for (int x = 0; x < mapSize; ++x) {
        for (int y = 0; y < mapSize; ++y) {
            const auto column{getNumberImage(x, true)};
            const auto row{getNumberImage(y, false)};
            const auto render = [column, row](const IMqImage2*, const ImageRenderParams& params) {
                if (!params.start) {
                    return;
                }

                const auto offset{params.offset ? *params.offset : CMqPoint{}};
                const CMqPoint center{params.start->x - offset.x + tileSize.x / 2,
                                      params.start->y - offset.y + tileSize.y / 2};
                if (!isTileUnderCursor(center)) {
                    return;
                }

                // Colon is below the cursor so it does not cover the text
                const auto& mousePosition{getLastMousePosition()};
                const int colon{mousePosition.x + cursorSize.x / 2};
                int top{mousePosition.y + cursorSize.y};
                if (params.area && top + numberSize.y > params.area->bottom) {
                    top = mousePosition.y - numberSize.y;
                }

                renderImage(column, params.renderer, {colon - numberSize.x + colonWidth, top},
                            params.area);
                renderImage(row, params.renderer, {colon + colonWidth, top}, params.area);
            };

            const CMqPoint mapPosition{x, y};
            MapGraphicsApi::get().showImageOnMap(&mapPosition, &coordinatesLayer,
                                                 createCallbackImage(tileSize, render), 0, 0);
        }
    }
}

void hideTileCoordinates()
{
    game::MapGraphicsApi::get().hideLayerImages(&coordinatesLayer);
}

} // namespace hooks
