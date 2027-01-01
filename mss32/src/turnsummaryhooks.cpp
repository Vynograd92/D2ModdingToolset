/*
 * This file is part of the modding toolset for Disciples 2.
 * (https://github.com/VladimirMakeev/D2ModdingToolset)
 * Copyright (C) 2027 Vladimir Makeev.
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

#include "turnsummaryhooks.h"
#include "dialoginterf.h"
#include "game.h"
#include "gameutils.h"
#include "interfmanager.h"
#include "listbox.h"
#include "mainview2.h"
#include "mempool.h"
#include "midcommandqueue2.h"
#include "midgardid.h"
#include "midtaskopeninterfparam.h"
#include "phasegame.h"
#include "scenarioinfo.h"
#include "task.h"
#include "taskmanager.h"
#include "turnsummaryinterf.h"
#include "utils.h"
#include <spdlog/spdlog.h>

namespace hooks {

namespace {

using TurnSummaryTask = game::CMidTaskOpenInterfParam<game::CTurnSummaryInterf>;

struct TurnSummaryCache
{
    /** Null while the window shows them. */
    game::TurnSummaryActions* actions{};
    game::CMidgardID playerId{game::emptyId};
    int turn{};
};

TurnSummaryCache cache;
/** Actions of the cache that are owned by the opened window. */
game::TurnSummaryActions* shownActions{};

game::ITaskVftable summaryTaskVftable{};
game::ITaskVftable::Destructor freeTaskDestructor{};

int getCurrentTurn(game::CPhaseGame* phaseGame)
{
    const auto objectMap{game::CPhaseApi::get().getDataCache(&phaseGame->phase)};
    const auto info{getScenarioInfo(objectMap)};
    return info ? info->currentTurn : 0;
}

void freeActions(game::TurnSummaryActions* actions)
{
    if (actions) {
        game::CTurnSummaryInterfApi::get().actionsDestructor(actions);
        game::Memory::get().freeNonZero(actions);
    }
}

int getActionsTotal(const game::TurnSummaryActions* actions)
{
    return actions ? (actions->end - actions->bgn) / game::turnSummaryActionSize : 0;
}

void __fastcall summaryTaskDestructor(TurnSummaryTask* thisptr, int /*%edx*/, char flags)
{
    using namespace game;

    if (const auto window{thisptr->interf}) {
        const auto manager{thisptr->interfManager.data};
        manager->CInterfManager::vftable->hideInterface(manager, window);

        if (shownActions && window->actions == shownActions) {
            // Keep them for the next time, unless the game was changed or there are newer ones
            if (cache.playerId != emptyId && !cache.actions) {
                cache.actions = shownActions;
                window->actions = nullptr;
            }

            shownActions = nullptr;
        }

        window->CInterface::vftable->destructor(window, 1);
        thisptr->interf = nullptr;
    }

    freeTaskDestructor(thisptr, flags);
}

/**
 * The original task of the window can not be used: its destructor always calls ProcessCommands
 * and would break the queue when no command is being processed.
 */
TurnSummaryTask* createTask(game::CMainView2* mainView)
{
    using namespace game;

    const auto allocate{Memory::get().allocate};
    const auto holder{&mainView->taskManagerHolder};

    auto task{static_cast<TurnSummaryTask*>(allocate(sizeof(TurnSummaryTask)))};
    CMidFreeTaskApi::get().constructor(task, holder->vftable->getTaskManager(holder));
    if (!freeTaskDestructor) {
        freeTaskDestructor = task->vftable->destructor;
        summaryTaskVftable = *task->vftable;
        summaryTaskVftable.destructor = (ITaskVftable::Destructor)summaryTaskDestructor;
    }

    task->vftable = &summaryTaskVftable;
    task->interf = CTurnSummaryInterfApi::get()
                       .constructor(static_cast<CTurnSummaryInterf*>(
                                        allocate(sizeof(CTurnSummaryInterf))),
                                    task, mainView->phaseGame, nullptr);
    return task;
}

} // namespace

void captureTurnSummary(game::CMainView2* mainView)
{
    using namespace game;

    const auto phaseGame{mainView->phaseGame};

    resetTurnSummary();
    cache.playerId = *CPhaseApi::get().getCurrentPlayerId(&phaseGame->phase);
    cache.turn = getCurrentTurn(phaseGame);

    // The window is never shown, it is the simplest way to copy actions
    auto task{createTask(mainView)};
    const auto window{task->interf};
    std::swap(cache.actions, window->actions);
    window->CInterface::vftable->destructor(window, 1);
    task->interf = nullptr;
    task->vftable->destructor(task, 1);

    spdlog::debug("Turn summary: {:d} events of {:s} are remembered in turn {:d}",
                  getActionsTotal(cache.actions), idToString(&cache.playerId), cache.turn);
}

void showTurnSummary(game::CMainView2* mainView)
{
    using namespace game;

    const auto phaseGame{mainView->phaseGame};
    if (shownActions || !gameFunctions().phaseGameIsClientsTurn(phaseGame)) {
        return;
    }

    const auto& phaseApi{CPhaseApi::get()};
    if (phaseApi.getCommandQueue(&phaseGame->phase)->processingCommand) {
        // The game is about to show something else
        return;
    }

    const auto& playerId{*phaseApi.getCurrentPlayerId(&phaseGame->phase)};
    const auto turn{getCurrentTurn(phaseGame)};
    const bool actual{cache.playerId == playerId && cache.turn == turn};
    if (!actual) {
        resetTurnSummary();
    }

    auto task{createTask(mainView)};
    const auto window{task->interf};
    if (cache.actions) {
        std::swap(cache.actions, window->actions);
        shownActions = window->actions;
        freeActions(cache.actions);
        cache.actions = nullptr;

        const auto dialog{window->popupData->dialog};
        const auto listBox{CDialogInterfApi::get().findListBox(dialog, "LBOX_EVENTS")};
        if (listBox) {
            CListBoxInterfApi::get().setElementsTotal(listBox, getActionsTotal(shownActions));
        }
    }

    spdlog::debug("Turn summary: show {:d} events of {:s} in turn {:d}",
                  getActionsTotal(shownActions), idToString(&playerId), turn);

    const auto manager{task->interfManager.data};
    manager->CInterfManager::vftable->showInterface(manager, window);
    CTaskManagerApi::get().setCurrentTask(task->taskManager, task);
}

void resetTurnSummary()
{
    freeActions(cache.actions);
    cache = {};
}

} // namespace hooks
