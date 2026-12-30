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

#include "dismissleaderhooks.h"
#include "ddstackgroup.h"
#include "dynamiccast.h"
#include "game.h"
#include "gameutils.h"
#include "midgardobjectmap.h"
#include "midgardplan.h"
#include "midstack.h"
#include "originalfunctions.h"
#include "resetstackext.h"
#include "settings.h"
#include "task.h"
#include "taskmanager.h"
#include <cstring>
#include <optional>
#include <spdlog/spdlog.h>

namespace hooks {

game::DismissStatus __stdcall getDismissStatusHooked(const game::IMidgardObjectMap* objectMap,
                                                     const game::CMidgardID* groupId,
                                                     int unitIndex)
{
    using game::DismissStatus;

    const auto status{getOriginalFunctions().getDismissStatus(objectMap, groupId, unitIndex)};
    if (status == DismissStatus::LeaderOutsideCity && gameSettings().dismissLeaderOutsideCity) {
        // The remaining checks are for guardians and for units leaving a group of several units
        return DismissStatus::Allowed;
    }

    return status;
}

/** Creates bag on a tile next to the stack, bag can not be placed under it. */
static std::optional<game::CMidgardID> createBagNearby(game::IMidgardObjectMap* objectMap,
                                                       const game::CMqPoint& position)
{
    using namespace game;

    const auto createBag{gameFunctions().createBag};

    for (int y = position.y - 1; y <= position.y + 1; ++y) {
        for (int x = position.x - 1; x <= position.x + 1; ++x) {
            const CMqPoint tile{x, y};
            // The first call only checks that the tile is suitable
            if (!createBag(&tile, 0, objectMap, 0) || !createBag(&tile, 0, objectMap, 1)) {
                continue;
            }

            const IdType bagType{IdType::Bag};
            const auto bagId{
                CMidgardPlanApi::get().getObjectId(getMidgardPlan(objectMap), &tile, &bagType)};
            if (bagId) {
                return *bagId;
            }
        }
    }

    return std::nullopt;
}

/** Returns false if there is no place for items, they must not stay in the scenario without owner.
 */
static bool leaveItemsInBag(game::IMidgardObjectMap* objectMap, const game::CMidgardID& stackId)
{
    using namespace game;

    const auto stack{getStack(objectMap, &stackId)};
    if (!stack || stack->insideId != emptyId) {
        // The game leaves items in the city itself
        return true;
    }

    const CMidInventory* inventory{&stack->inventory};
    int count{inventory->vftable->getItemsCount(inventory)};
    if (!count) {
        return true;
    }

    const auto bagId{createBagNearby(objectMap, stack->position)};
    if (!bagId) {
        spdlog::info("Leader is not dismissed, there is no place for a bag with items");
        return false;
    }

    // Equipped items are in the inventory too, the game takes them off
    while (count-- > 0) {
        const CMidgardID itemId{*inventory->vftable->getItem(inventory, 0)};
        if (!gameFunctions().moveItem(objectMap, &stackId, &*bagId, &itemId)) {
            spdlog::error("Failed to move item of the dismissed leader to a bag");
            return false;
        }
    }

    return true;
}

bool __stdcall dismissLeaderHooked(game::IMidgardObjectMap* objectMap,
                                   const game::CMidgardID* stackId)
{
    using namespace game;

    if (gameSettings().dismissLeaderOutsideCity) {
        const auto stack{getStack(objectMap, stackId)};
        const int leaderIndex{
            stack ? CMidUnitGroupApi::get().getUnitPosition(&stack->group, &stack->leaderId) : -1};

        if (leaderIndex >= 0
            && gameFunctions().getDismissStatus(objectMap, stackId, leaderIndex)
                   == DismissStatus::Allowed
            && !leaveItemsInBag(objectMap, *stackId)) {
            return false;
        }
    }

    return getOriginalFunctions().dismissLeader(objectMap, stackId);
}

/** Returns true if the group is shown in the window of a stack that is outside of cities. */
static bool isManageStackWindow(const game::CDDStackGroup* group)
{
    using namespace game;

    const auto window{group->data->dragDropInterf};
    if (!window) {
        return false;
    }

    const auto& rttiApi{RttiApi::get()};
    const auto type{(*rttiApi.typeIdOperator)(window)};
    return !std::strcmp((*rttiApi.typeInfoRawName)(type), ".?AVCManageStkInterf@@");
}

static bool __fastcall isStackErasable(const game::IResetStackExt* /*thisptr*/, int /*%edx*/)
{
    return true;
}

int __fastcall stackGroupGetDropResultHooked(game::CDDStackGroup* thisptr,
                                             int /*%edx*/,
                                             game::IMidDropSource* dropSource,
                                             const game::CMqPoint* mousePosition)
{
    using namespace game;

    const auto getDropResult{getOriginalFunctions().stackGroupGetDropResult};
    if (!isManageStackWindow(thisptr)) {
        return getDropResult(thisptr, dropSource, mousePosition);
    }

    // The window can not exist without its stack, so the last unit of the stack is not accepted.
    // The game uses this object here only to check that. The window is closed on confirmation.
    const auto previous{thisptr->data->resetStackExt};
    IResetStackExtVftable vftable{};
    if (previous) {
        vftable = *previous->vftable;
    }
    vftable.isStackErasable = (IResetStackExtVftable::IsStackErasable)&isStackErasable;
    IResetStackExt resetStackExt{&vftable};

    auto data{thisptr->data};

    data->resetStackExt = &resetStackExt;
    const int result{getDropResult(thisptr, dropSource, mousePosition)};
    data->resetStackExt = previous;

    return result;
}

void __fastcall stackGroupOnDismissConfirmedHooked(game::CDDStackGroup* thisptr,
                                                   int /*%edx*/,
                                                   int a2,
                                                   bool confirmed)
{
    using namespace game;

    ITask* task{};
    if (confirmed && isManageStackWindow(thisptr)) {
        const auto objectMap{thisptr->data->objectMap};
        const auto& groupId{thisptr->unitGroupData->groupId};
        const auto stack{getStack(objectMap, &groupId)};
        const int leaderIndex{
            stack ? CMidUnitGroupApi::get().getUnitPosition(&stack->group, &stack->leaderId) : -1};
        // Only the leader is left and the original function will send the request
        if (leaderIndex >= 0 && CMidUnitGroupApi::get().getUnitsCount(&stack->group) == 1
            && gameFunctions().getDismissStatus(objectMap, &groupId, leaderIndex)
                   == DismissStatus::Allowed) {
            task = thisptr->data->task;
        }
    }

    getOriginalFunctions().stackGroupOnDismissConfirmed(thisptr, a2, confirmed);

    if (task) {
        // Close the window before the stack is erased, the same way as its close button does
        CTaskManagerApi::get().setCurrentTask(task->vftable->getTaskManager(task), nullptr);
    }
}

} // namespace hooks
