/*
 * This file is part of the modding toolset for Disciples 2.
 * (https://github.com/VladimirMakeev/D2ModdingToolset)
 * Copyright (C) 2023 Stanislav Egorov.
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

#include "managestkinterfhooks.h"
#include "button.h"
#include "dialoginterf.h"
#include "game.h"
#include "gameutils.h"
#include "interfaceutils.h"
#include "inventoryview.h"
#include "managestkinterf.h"
#include "mempool.h"
#include "middatacache.h"
#include "middragdropinterfhooks.h"
#include "midstack.h"
#include "midtaskopeninterf.h"
#include "originalfunctions.h"
#include "phasegame.h"
#include "task.h"
#include "taskmanager.h"
#include "usersettings.h"
#include "utils.h"
#include <algorithm>
#include <vector>

namespace hooks {

void __fastcall manageStkInterfOnObjectChangedHooked(game::CManageStkInterf* thisptr,
                                                     int /*%edx*/,
                                                     game::IMidScenarioObject* obj)
{
    if (!inventoryViewOnObjectChanged(thisptr, obj)) {
        return;
    }

    getOriginalFunctions().manageStkInterfOnObjectChanged(thisptr, obj);

    midDragDropInterfResetCurrentSource(thisptr);
}

/**
 * Returns task manager of the strategic map that opened the window.
 * The window has its own task manager: tasks of the map do not work there.
 */
static game::CTaskManager* getTaskManager(const game::CManageStkInterf* window)
{
    const auto task{window->manageStkInterfData->taskOpenInterf};
    return task->vftable->getTaskManager(task);
}

/** Opens other window instead of this one, the window is destroyed after the call. */
static void openWindow(game::CManageStkInterf* window,
                       game::CMidTaskOpenInterfApi::Api::Constructor constructor,
                       const game::CMidgardID& stackId)
{
    using namespace game;

    const auto taskManager{getTaskManager(window)};
    const auto task{static_cast<CMidTaskOpenDragDropInterf*>(
        Memory::get().allocate(sizeof(CMidTaskOpenDragDropInterf)))};
    constructor(task, taskManager, window->manageStkInterfData->phaseGame, &stackId);
    CTaskManagerApi::get().setCurrentTask(taskManager, task);
}

/** Returns sorted ids of own stacks that are outside of cities. */
static std::vector<game::CMidgardID> getOwnStacks(const game::CManageStkInterf* window)
{
    using namespace game;

    const auto phase{&window->manageStkInterfData->phaseGame->phase};
    const IMidgardObjectMap* objectMap{CPhaseApi::get().getDataCache(phase)};
    const auto* currentPlayerId{CPhaseApi::get().getCurrentPlayerId(phase)};
    if (!currentPlayerId) { // [UI-06]
        return {};
    }
    const auto playerId{*currentPlayerId};

    std::vector<CMidgardID> stacks;
    forEachScenarioObject(objectMap, IdType::Stack,
                          [&stacks, &playerId](const IMidScenarioObject* object) {
                              const auto stack{static_cast<const CMidStack*>(object)};
                              if (stack->ownerId == playerId && stack->insideId == emptyId) {
                                  stacks.push_back(stack->id);
                              }
                          });

    std::sort(stacks.begin(), stacks.end(), [](const CMidgardID& first, const CMidgardID& second) {
        return first.value < second.value;
    });
    return stacks;
}

static void switchLeader(game::CManageStkInterf* window, bool next)
{
    const auto stacks{getOwnStacks(window)};
    const auto current{
        std::find(stacks.begin(), stacks.end(), window->manageStkInterfData->stackId)};
    if (stacks.size() < 2 || current == stacks.end()) {
        return;
    }

    const auto total{stacks.size()};
    const auto index{static_cast<std::size_t>(current - stacks.begin())};
    openWindow(window, game::CMidTaskOpenInterfApi::get().manageStackConstructor,
               stacks[(index + (next ? 1 : total - 1)) % total]);
}

static void __fastcall previousLeaderCallback(game::CManageStkInterf* thisptr, int /*%edx*/)
{
    switchLeader(thisptr, false);
}

static void __fastcall nextLeaderCallback(game::CManageStkInterf* thisptr, int /*%edx*/)
{
    switchLeader(thisptr, true);
}

static void __fastcall wandScrollCallback(game::CManageStkInterf* thisptr, int /*%edx*/)
{
    const auto stackId{thisptr->manageStkInterfData->stackId};
    openWindow(thisptr, game::CMidTaskOpenInterfApi::get().wandScrollConstructor, stackId);
}

static void setupButton(game::CManageStkInterf* window,
                        const char* buttonName,
                        void* callback,
                        bool enabled)
{
    const auto dialog{game::CDragAndDropInterfApi::get().getDialog(window)};
    if (!hasControl(dialog, buttonName)) {
        return;
    }

    const auto button{game::CDialogInterfApi::get().findButton(dialog, buttonName)};
    if (button) {
        setButtonCallback(button, callback, window);
        button->vftable->setEnabled(button, enabled);
    }
}

game::CManageStkInterf* __fastcall manageStkInterfCtorHooked(game::CManageStkInterf* thisptr,
                                                             int /*%edx*/,
                                                             game::ITask* task,
                                                             game::CPhaseGame* phaseGame,
                                                             const game::CMidgardID* stackId,
                                                             bool isImportLeader)
{
    using namespace game;

    getOriginalFunctions().manageStkInterfCtor(thisptr, task, phaseGame, stackId, isImportLeader);

    // Nothing can be changed during turns of other players
    const bool active{!isImportLeader && phaseGame
                      && gameFunctions().phaseGameIsClientsTurn(phaseGame)};
    const bool switchEnabled{active && userSettings().stackWindowLeaders
                             && getOwnStacks(thisptr).size() > 1};
    setupButton(thisptr, "BTN_PREV_LEADER", (void*)previousLeaderCallback, switchEnabled);
    setupButton(thisptr, "BTN_NEXT_LEADER", (void*)nextLeaderCallback, switchEnabled);

    // Scrolls are used on the map
    const auto stack{phaseGame ? getStack(CPhaseApi::get().getDataCache(&phaseGame->phase), stackId)
                               : nullptr};
    const auto canUse{gameFunctions().canUseWandsAndScrolls};
    const bool scrollsEnabled{
        active && userSettings().stackWindowScrolls && canUse && stack && stack->insideId == emptyId
        && canUse(CPhaseApi::get().getDataCache(&phaseGame->phase), stackId)};
    setupButton(thisptr, "BTN_WAND_SCROLL", (void*)wandScrollCallback, scrollsEnabled);

    return thisptr;
}

} // namespace hooks
