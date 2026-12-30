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

#include "strategicindicators.h"
#include "button.h"
#include "dialoginterf.h"
#include "gameutils.h"
#include "image2decorator.h"
#include "image2memory.h"
#include "mainview2.h"
#include "midplayer.h"
#include "originalfunctions.h"
#include "phasegame.h"
#include "scenarioinfo.h"
#include "usersettings.h"
#include <algorithm>
#include <cmath>
#include <spdlog/spdlog.h>

namespace hooks {

/** Turn when the player did something for the last time. */
using PlayerTurn = int game::CMidPlayer::*;

static constexpr int markSize{16};

/** Returns distance from the point to the line segment. */
static double getDistance(double x, double y, double x1, double y1, double x2, double y2)
{
    const double dx{x2 - x1};
    const double dy{y2 - y1};
    const double t{std::clamp(((x - x1) * dx + (y - y1) * dy) / (dx * dx + dy * dy), 0.0, 1.0)};
    return std::hypot(x - (x1 + t * dx), y - (y1 + t * dy));
}

/** Creates white tick on a green circle. */
static game::IMqImage2* createMarkImage()
{
    using game::Color;

    static constexpr double center{markSize / 2.0};
    static constexpr double radius{7.8};
    static constexpr double borderWidth{1.3};
    static constexpr double tickWidth{1.25};

    auto image = createImage2Memory(markSize, markSize, true);
    for (int row = 0; row < markSize; ++row) {
        for (int column = 0; column < markSize; ++column) {
            const double x{column + 0.5};
            const double y{row + 0.5};
            const double distance{std::hypot(x - center, y - center)};
            if (distance > radius) {
                // Pixels are transparent by default
                continue;
            }

            const double tick{(std::min)(getDistance(x, y, 4.3, 8.3, 7.0, 11.0),
                                         getDistance(x, y, 7.0, 11.0, 11.7, 5.2))};

            Color color{Color(40, 140, 40, 255)};
            if (distance > radius - borderWidth) {
                color = Color(20, 40, 12, 255);
            } else if (tick < tickWidth) {
                color = Color(255, 255, 255, 255);
            }

            image->pixels[row * markSize + column] = color;
        }
    }

    image->dirty = true;
    return image;
}

static bool isDoneThisTurn(game::CPhaseGame* phaseGame, PlayerTurn turn)
{
    using namespace game;

    const auto& phaseApi{CPhaseApi::get()};
    auto phase{&phaseGame->phase};

    const IMidgardObjectMap* objectMap{phaseApi.getDataCache(phase)};
    const auto playerId{phaseApi.getCurrentPlayerId(phase)};
    if (!objectMap || !playerId) {
        return false;
    }

    const auto player{getPlayer(objectMap, playerId)};
    const auto scenarioInfo{getScenarioInfo(objectMap)};
    return player && scenarioInfo && player->*turn == scenarioInfo->currentTurn;
}

static void addMark(game::CDialogInterf* dialog,
                    const char* buttonName,
                    game::CPhaseGame* phaseGame,
                    PlayerTurn turn)
{
    using namespace game;

    const auto& dialogApi{CDialogInterfApi::get()};
    if (!dialogApi.findControl(dialog, buttonName)) {
        return;
    }

    auto button{dialogApi.findButton(dialog, buttonName)};
    if (!button) {
        return;
    }

    // Never freed: the renderer is destroyed before static objects
    static const IMqImage2* const markImage{createMarkImage()};

    // State is checked each time the button is drawn, so there is no need to track its changes
    const auto render = [phaseGame, turn](const IMqImage2* source,
                                          const ImageRenderParams& params) {
        renderImage(source, params);
        if (!params.start || !isDoneThisTurn(phaseGame, turn)) {
            return;
        }

        CMqPoint size{};
        source->vftable->getSize(source, &size);
        renderImage(markImage, params.renderer,
                    {params.start->x + size.x - markSize, params.start->y + size.y - markSize},
                    params.area);
    };

    auto data{button->buttonData};
    const auto decorate = [&](IMqImage2*& image, ButtonState state) {
        if (!image) {
            return;
        }

        // The game frees the current image when a new one is set, but now it is a part of the new
        // one
        auto source{image};
        image = nullptr;
        button->vftable->setImage(button, createImageDecorator(source, render), state);
    };

    decorate(data->normalStateImage, ButtonState::Normal);
    decorate(data->hoveredStateImage, ButtonState::Hovered);
    decorate(data->clickedStateImage, ButtonState::Clicked);
    decorate(data->disabledStateImage, ButtonState::Disabled);
}

game::CDialogInterf* __fastcall stratInterfShowMainDialogHooked(void* thisptr, int /*%edx*/)
{
    using namespace game;

    auto dialog{getOriginalFunctions().stratInterfShowMainDialog(thisptr)};
    if (!dialog) {
        return dialog;
    }

    // CStratInterf starts with the pointer to ISelectObject vftable
    auto mainView{reinterpret_cast<CMainView2*>(static_cast<char*>(thisptr) + 4)};
    const auto& settings{userSettings().map};

    if (settings.buildingIndicator) {
        addMark(dialog, "BTN_CAPITAL", mainView->phaseGame, &CMidPlayer::constructionTurn);
    }

    if (settings.spellIndicator) {
        addMark(dialog, "BTN_CAST_SPELL", mainView->phaseGame, &CMidPlayer::researchTurn);
    }

    return dialog;
}

} // namespace hooks
