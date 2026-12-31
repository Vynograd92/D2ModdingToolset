/*
 * This file is part of the modding toolset for Disciples 2.
 * (https://github.com/Rapthos/Experimental-version)
 * Copyright (C) 2026 Rapthos.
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

#include "visitorcreatebaghooks.h"
#include "phasegame.h"
#include "midstack.h"
#include "groundcat.h"
#include "gameutils.h"
#include "midgard.h"
#include "midgardmap.h"
#include "midgardplan.h"
#include "visitorcreatebag.h"

namespace hooks { 

bool __fastcall CVisitorCreateBagCanApplyHooked(game::CVisitorCreateBag* thisptr, void* /*edx*/)
{
    using namespace game;

    const auto& idApi = CMidgardIDApi::get();
    const auto& mapApi = CMidgardMapApi::get();
    const auto& planApi = CMidgardPlanApi::get();
    const auto& groundCategories = GroundCategories::get();

    auto* map = hooks::getMidgardMap(thisptr->objectMap);
    if (!map)
        return false;

    LGroundCategory ground{};

    CMqPoint position{thisptr->position.x, thisptr->position.y};

    if (!mapApi.getGround(map, &ground, &position, thisptr->objectMap))
        return false;

    if (ground.id != groundCategories.plain->id && ground.id != groundCategories.water->id
        && ground.id != groundCategories.forest->id)
        return false;

    auto* plan = hooks::getMidgardPlan(thisptr->objectMap);
    if (!plan)
        return false;

    IdList objectIds;
    IdListApi::get().constructor(&objectIds);

    planApi.getObjectsAtPoint(plan, &objectIds, &position);

    char result = true;

    for (auto it = objectIds.begin(); it != objectIds.end(); ++it) {
        IdType type = idApi.getType(&*it);

        if (type != IdType::Tomb) {
            result = false;
            break;
        }
    }

    IdListApi::get().destructor(&objectIds);
    return result;
}

bool _stdcall canPickupDropBagAtPositionHooked(game::CPhaseGame* phaseGame,
                                               const game::CMqPoint* mapPosition,
                                               bool dropBag,
                                               const game::CMidgardID* stackId)
{
    using namespace game;

    auto& phaseApi = CPhaseApi::get();
    auto& phaseGameApi = CPhaseGameApi::get();
    auto& planApi = CMidgardPlanApi::get();
    auto& idListApi = IdListApi::get();
    auto& idApi = CMidgardIDApi::get();
    auto& visitor = VisitorApi::get();

    IMidgardObjectMap* objectMap = phaseApi.getDataCache(&phaseGame->phase);
    auto* stack = (CMidStack*)objectMap->vftable->findScenarioObjectById(objectMap, stackId);
    if (!stack)
        return false;

    int dx = stack->position.x - mapPosition->x;
    int dy = stack->position.y - mapPosition->y;

    if (dx < -1 || dx > 1 || dy < -1 || dy > 1)
        return false;

    if (phaseGameApi.checkObjectLock(phaseGame))
        return false;

    auto* plan = hooks::getMidgardPlan(objectMap);
    if (!plan)
        return false;

    IdList objectIds;
    idListApi.constructor(&objectIds);

    planApi.getObjectsAtPoint(plan, &objectIds, mapPosition);

    bool result = false;
    bool foundOther = false;

    for (auto it = objectIds.begin(); it != objectIds.end(); ++it) {
        const CMidgardID& objectId = *it;
        IdType type = idApi.getType(&objectId);

        if (type == IdType::Bag) {
            result = true;
            break;
        }

        if (type == IdType::Tomb)
            break;

        if (type != IdType::Road) {
            foundOther = true;
            break;
        }
    }

    if (!foundOther && !result && dropBag) {
        result = visitor.createBag(mapPosition, 0, objectMap, 0);
    }

    idListApi.destructor(&objectIds);
    return result;
}

} // namespace hooks
