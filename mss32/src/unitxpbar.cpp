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

#include "unitxpbar.h"
#include "cheatcodes.h"
#include "game.h"
#include "gameutils.h"
#include "image2decorator.h"
#include "image2memory.h"
#include "midgardobjectmap.h"
#include "midplayer.h"
#include "midunit.h"
#include "phase.h"
#include "racecategory.h"
#include "racetype.h"
#include "settings.h"
#include "originalfunctions.h"
#include "unitutils.h"
#include "usersettings.h"
#include "ussoldier.h"
#include <algorithm>
#include <memory>

namespace hooks {

static constexpr int barHeight{7};
static constexpr int barMargin{2};

static game::Color toGameColor(const Color& color)
{
    return game::Color(color.r, color.g, color.b, 255);
}

/** Units with maximum level do not need experience. */
static bool canGainXp(const game::IMidgardObjectMap* objectMap, const game::CMidUnit* unit)
{
    using namespace game;

    // Dead units do not gain experience
    if (unit->currentHp <= 0 || !canUnitGainXp(unit->unitImpl)) {
        return false;
    }

    const auto playerId{getPlayerIdByUnitId(objectMap, &unit->id)};
    if (playerId == emptyId) {
        return true;
    }

    // The same check is used by the game to show 'Max' in the unit description
    const auto& fn{gameFunctions()};
    return !fn.isUnitTierMax(objectMap, &playerId, &unit->id)
           || fn.isUnitLevelNotMax(objectMap, &playerId, &unit->id);
}

static game::IMqImage2* createBarImage(int width, int xp, int xpNext)
{
    const auto& settings{userSettings().unitXpBar};
    const auto border{toGameColor(settings.borderColor)};
    const auto fill{toGameColor(settings.fillColor)};
    const auto empty{toGameColor(settings.emptyColor)};

    const int innerWidth{width - 2};
    const int filled{static_cast<int>(static_cast<long long>(innerWidth) * xp / xpNext)};

    auto image{createImage2Memory(width, barHeight)};
    for (int y = 0; y < barHeight; ++y) {
        for (int x = 0; x < width; ++x) {
            const bool isBorder{x == 0 || y == 0 || x == width - 1 || y == barHeight - 1};
            image->pixels[y * width + x] = isBorder ? border : (x - 1 < filled ? fill : empty);
        }
    }

    image->dirty = true;
    return image;
}

bool isXpBarInDescriptionVisible(const game::IMidgardObjectMap* objectMap,
                                 const game::CMidgardID& ownerId)
{
    using namespace game;

    if (isClientPlayer(ownerId)) {
        return userSettings().unitXpBar.showInDescriptions;
    }

    const auto owner{ownerId != emptyId ? getPlayer(objectMap, &ownerId) : nullptr};
    if (!owner || owner->raceType->data->raceType.id == RaceCategories::get().neutral->id) {
        return gameSettings().showNeutralXpBar;
    }

    if (!gameSettings().showSpiedXpBar) {
        return false;
    }

    // There is no phase in the scenario editor
    const auto phase{getClientPhase()};
    const auto playerId{phase ? CPhaseApi::get().getCurrentPlayerId(phase) : nullptr};
    const auto player{playerId ? getPlayer(objectMap, playerId) : nullptr};
    const auto isSpySentTo{CheatCodesApi::get().isSpySentTo};
    return player && isSpySentTo && isSpySentTo(player, &ownerId);
}

game::IMqImage2* addXpBar(const game::IMidgardObjectMap* objectMap,
                          const game::CMidUnit* unit,
                          game::IMqImage2* portrait)
{
    using namespace game;

    if (!portrait) {
        return nullptr;
    }

    const auto soldier{unit ? gameFunctions().castUnitImplToSoldier(unit->unitImpl) : nullptr};
    const int xpNext{soldier ? soldier->vftable->getXpNext(soldier) : 0};
    CMqPoint size{};
    portrait->vftable->getSize(portrait, &size);
    const int width{size.x - barMargin * 2};
    if (xpNext <= 0 || width < 10 || !canGainXp(objectMap, unit)) {
        return portrait;
    }

    // Portrait is created again each time the unit is changed
    const std::shared_ptr<IMqImage2> bar{
        createBarImage(width, std::clamp(unit->currentXp, 0, xpNext), xpNext), ImageDeleter{}};
    return createImageDecorator(
        portrait, [bar](const IMqImage2* source, const ImageRenderParams& params) {
            renderImage(source, params);
            if (params.start) {
                renderImage(bar.get(), params.renderer,
                            {params.start->x + barMargin, params.start->y + barMargin},
                            params.area);
            }
        });
}

game::IMqImage2* __stdcall createUnitPortraitHooked(const game::IMidgardObjectMap* objectMap,
                                                    const game::CMidgardID* unitId,
                                                    int leftSide)
{
    using namespace game;

    const auto portrait{getOriginalFunctions().createUnitPortrait(objectMap, unitId, leftSide)};
    return addXpBar(objectMap,
                    static_cast<const CMidUnit*>(
                        objectMap->vftable->findScenarioObjectById(objectMap, unitId)),
                    portrait);
}

} // namespace hooks
