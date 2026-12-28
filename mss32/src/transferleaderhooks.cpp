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

#include "transferleaderhooks.h"
#include "fortification.h"
#include "game.h"
#include "gameutils.h"
#include "midgardobjectmap.h"
#include "midplayer.h"
#include "midserverlogic.h"
#include "midstack.h"
#include "midunit.h"
#include "originalfunctions.h"
#include "scenarioinfo.h"
#include "ussoldier.h"
#include "utils.h"
#include <spdlog/spdlog.h>

namespace hooks {

static int previousLeaderMaxLevel{};

void rememberLeaderMaxLevel(const game::IMidgardObjectMap* objectMap)
{
    const auto* info = objectMap ? getScenarioInfo(objectMap) : nullptr;
    previousLeaderMaxLevel = info ? info->leaderMaxLevel : 0;
}

static game::CMidStack* getCapitalStack(game::IMidgardObjectMap* objectMap,
                                        const game::CMidgardID& raceId)
{
    using namespace game;

    CMidgardID playerId{emptyId};
    forEachScenarioObject(objectMap, IdType::Player, [&](const IMidScenarioObject* object) {
        const auto* player = static_cast<const CMidPlayer*>(object);
        if (player->raceId == raceId) {
            playerId = player->id;
        }
    });

    if (playerId == emptyId) {
        return nullptr;
    }

    const auto* capital = gameFunctions().findCapitalByPlayerId(&playerId, objectMap);
    if (!capital || capital->stackId == emptyId) {
        return nullptr;
    }

    return getStack(objectMap, &capital->stackId);
}

bool __fastcall transferLeaderHooked(game::TransferredLeaderData** thisptr,
                                     int /*%edx*/,
                                     game::IMidgardObjectMap* objectMap)
{
    using namespace game;

    const auto* data = *thisptr;
    if (auto* unit = static_cast<CMidUnit*>(data->leader.data)) {
        const auto* soldier = gameFunctions().castUnitImplToSoldier(unit->unitImpl);
        const int level = soldier ? soldier->vftable->getLevel(soldier) : 0;
        const int xp = unit->currentXp;

        // The object belongs to the previous scenario that is already unloaded
        if (previousLeaderMaxLevel > 0 && level >= previousLeaderMaxLevel) {
            unit->currentXp = 0;
        }

        auto* stack = getCapitalStack(objectMap, data->raceId);
        const int mapPoints = stack ? stack->upgCount : 0;
        if (stack) {
            // The original function sets the number itself if it is greater than 0
            stack->upgCount = 0;
        }

        spdlog::info("[campaign] Leader is transferred: level {:d} of {:d}, xp {:d} -> {:d}, "
                     "skill points {:d}, removed skill points of the replaced leader {:d}",
                     level, previousLeaderMaxLevel, xp, unit->currentXp, data->upgCount, mapPoints);
    }

    return getOriginalFunctions().transferLeader(thisptr, objectMap);
}

} // namespace hooks
