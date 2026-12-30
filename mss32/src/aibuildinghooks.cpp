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

#include "aibuildinghooks.h"
#include "bindings/buildingview.h"
#include "bindings/idview.h"
#include "bindings/playerview.h"
#include "buildingtype.h"
#include "game.h"
#include "gameutils.h"
#include "globaldata.h"
#include "idlist.h"
#include "midgardid.h"
#include "midplayer.h"
#include "originalfunctions.h"
#include "scripts.h"
#include "utils.h"
#include <algorithm>
#include <filesystem>
#include <sol/sol.hpp>
#include <spdlog/spdlog.h>
#include <stdexcept>
#include <utility>
#include <vector>

namespace hooks {

static const game::TBuildingType* findBuilding(const game::CMidgardID& buildingId)
{
    using namespace game;

    const auto& globalApi = GlobalDataApi::get();
    const GlobalData* global = *globalApi.getGlobalData();

    return (const TBuildingType*)globalApi.findById(global->buildings, &buildingId);
}

static std::vector<bindings::BuildingView> getAvailableBuildings(
    const game::IMidgardObjectMap* objectMap,
    const game::CMidgardID* playerId)
{
    using namespace game;

    const auto& listApi = IdListApi::get();

    IdList ids{};
    listApi.constructor(&ids);
    gameFunctions().getAvailableBuildings(&ids, objectMap, playerId);

    std::vector<bindings::BuildingView> buildings;
    for (const auto& id : ids) {
        if (const auto* building = findBuilding(id)) {
            buildings.emplace_back(building);
        }
    }

    listApi.destructor(&ids);
    return buildings;
}

/** Allows script to replace building chosen by the game. */
static void chooseBuildingByScript(game::CMidgardID* buildingId,
                                   const game::IMidgardObjectMap* objectMap,
                                   const game::CMidgardID* playerId)
{
    using namespace game;

    static const auto path{scriptsFolder() / "building.lua"};
    static std::optional<sol::environment> env;
    // Protected function is used because errors of the regular one do not unwind Lua stack
    static const auto chooseBuilding = [] {
        return getScriptFunction(path, "chooseAiBuilding", env, false, true)
                   ? getProtectedScriptFunction(env.value(), "chooseAiBuilding")
                   : std::nullopt;
    }();
    if (!chooseBuilding) {
        return;
    }

    const auto* player = getPlayer(objectMap, playerId);
    if (!player) {
        return;
    }

    const auto buildings = getAvailableBuildings(objectMap, playerId);
    if (buildings.empty()) {
        return;
    }

    try {
        std::optional<bindings::BuildingView> gameChoice;
        if (*buildingId != emptyId) {
            if (const auto* building = findBuilding(*buildingId)) {
                gameChoice = bindings::BuildingView{building};
            }
        }

        const bindings::PlayerView playerView{player, objectMap};
        const sol::protected_function_result callResult = (*chooseBuilding)(playerView,
                                                                            sol::as_table(
                                                                                buildings),
                                                                            gameChoice);
        if (!callResult.valid()) {
            const sol::error error = callResult;
            throw std::runtime_error(error.what());
        }

        const sol::object result = callResult;
        if (!result.valid() || result.get_type() == sol::type::nil) {
            return;
        }

        if (!result.is<bindings::IdView>()) {
            spdlog::error("chooseAiBuilding should return building id or nil");
            return;
        }

        const CMidgardID chosenId = result.as<bindings::IdView>();
        const bool available = std::any_of(buildings.begin(), buildings.end(),
                                           [&chosenId](const bindings::BuildingView& building) {
                                               return building.getId().id == chosenId;
                                           });
        if (!available) {
            spdlog::error("chooseAiBuilding returned building {:s} that is not available",
                          idToString(&chosenId));
            return;
        }

        *buildingId = chosenId;
    } catch (const std::exception& e) {
        spdlog::error("Failed to run '{:s}': {:s}", path.string(), e.what());

        // AI makes many decisions per turn, do not repeat the message for each of them
        static bool messageShown{false};
        if (std::exchange(messageShown, true)) {
            return;
        }

        showErrorMessageBox(fmt::format("Failed to run '{:s}' script.\n"
                                        "Reason: '{:s}'",
                                        path.string(), e.what()));
    }
}

// The game makes a decision in the following order, it stops as soon as building is chosen:
// 1. special building, only if there is no temple in the capital
// 2. building for units
// 3. special building
// The hooks below call the script exactly once per decision.

game::CMidgardID* __stdcall aiChooseUnitBuildingHooked(game::CMidgardID* buildingId,
                                                       const game::IMidgardObjectMap* objectMap,
                                                       const game::CMidgardID* playerId)
{
    using namespace game;

    getOriginalFunctions().aiChooseUnitBuilding(buildingId, objectMap, playerId);
    if (*buildingId == emptyId) {
        // Make the last step here, so the script knows the final choice even if it is empty
        getOriginalFunctions().aiChooseSpecialBuilding(buildingId, objectMap, playerId);
    }

    chooseBuildingByScript(buildingId, objectMap, playerId);
    return buildingId;
}

game::CMidgardID* __stdcall aiChooseSpecialBuildingHooked(game::CMidgardID* buildingId,
                                                          const game::IMidgardObjectMap* objectMap,
                                                          const game::CMidgardID* playerId)
{
    using namespace game;

    getOriginalFunctions().aiChooseSpecialBuilding(buildingId, objectMap, playerId);
    if (*buildingId != emptyId) {
        chooseBuildingByScript(buildingId, objectMap, playerId);
    }

    return buildingId;
}

} // namespace hooks
