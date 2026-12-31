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

#include "spellnamehooks.h"
#include "globaldata.h"
#include "image2decorator.h"
#include "image2text.h"
#include "isolayers.h"
#include "mapgraphics.h"
#include "mempool.h"
#include "midanim2spell.h"
#include "originalfunctions.h"
#include "strategicspell.h"
#include "utils.h"
#include <fmt/format.h>
#include <memory>
#include <string>

namespace hooks {

/** Layer above everything else on the map, see coordinatesLayer in maplayers.cpp. */
static const game::CIsoLayer spellNameLayer{2563};

static constexpr game::CMqPoint tileSize{62, 32};
static constexpr game::CMqPoint nameSize{300, 24};
/** Distance between the tile and the text. */
static constexpr int nameOffset{6};

/** Animation that owns the text on the map. */
static const game::CMidAnim2Spell* namedAnimation{};

static std::string getSpellName(const game::CMidgardID& spellId)
{
    using namespace game;

    const auto& globalApi{GlobalDataApi::get()};
    const auto spell{static_cast<const TStrategicSpell*>(
        globalApi.findById((*globalApi.getGlobalData())->spells, &spellId))};
    return spell ? getGlobalText(spell->data->name.id) : std::string{};
}

static game::IMqImage2* createNameImage(const std::string& name)
{
    using namespace game;

    const auto text{static_cast<CImage2Text*>(Memory::get().allocate(sizeof(CImage2Text)))};
    CImage2TextApi::get().constructor(text, nameSize.x, nameSize.y);
    CImage2TextApi::get()
        .setText(text,
                 fmt::format("\\fMedBold;\\hC;\\vC;\\c255;240;160;\\o000;000;000;{:s}", name).c_str());

    // The image must have size of a tile to be placed correctly
    const std::shared_ptr<IMqImage2> image{text, ImageDeleter{}};
    return createCallbackImage(tileSize, [image](const IMqImage2*, const ImageRenderParams& params) {
        if (!params.start) {
            return;
        }

        const auto offset{params.offset ? *params.offset : CMqPoint{}};
        renderImage(image.get(), params.renderer,
                    {params.start->x - offset.x + (tileSize.x - nameSize.x) / 2,
                     params.start->y - offset.y + tileSize.y + nameOffset},
                    params.area);
    });
}

game::CMidAnim2Spell* __stdcall createSpellAnimHooked(const game::CMidgardID* spellId,
                                                      const game::CMqPoint* mapPosition,
                                                      game::CMidAnim2System* animSystem)
{
    using namespace game;

    const auto animation{
        getOriginalFunctions().createSpellAnim(spellId, mapPosition, animSystem)};
    const auto name{animation ? getSpellName(*spellId) : std::string{}};
    if (!name.empty()) {
        const auto& mapGraphics{MapGraphicsApi::get()};
        mapGraphics.hideLayerImages(&spellNameLayer);
        mapGraphics.showImageOnMap(mapPosition, &spellNameLayer, createNameImage(name), 0, 0);
        namedAnimation = animation;
    }

    return animation;
}

void __fastcall spellAnimDtorHooked(game::CMidAnim2Spell* thisptr, int /*%edx*/)
{
    if (thisptr == namedAnimation) {
        namedAnimation = nullptr;

        // The game destroys graphics of the map before animations when the scenario is closed
        const auto& mapGraphics{game::MapGraphicsApi::get()};
        game::MapGraphicsPtr graphics{};
        mapGraphics.getMapGraphics(&graphics);
        const bool hasMap{graphics.data && *graphics.data};
        mapGraphics.setMapGraphics(&graphics, nullptr);
        if (hasMap) {
            mapGraphics.hideLayerImages(&spellNameLayer);
        }
    }

    getOriginalFunctions().spellAnimDtor(thisptr);
}

} // namespace hooks
