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

#include "inventoryview.h"
#include "buildstructinterf.h"
#include "button.h"
#include "capitalinterf.h"
#include "citystackinterf.h"
#include "commandmsg.h"
#include "dialoginterf.h"
#include "dynamiccast.h"
#include "fortification.h"
#include "game.h"
#include "gamereference.h"
#include "gameutils.h"
#include "image2memory.h"
#include "image2scaled.h"
#include "interfmanager.h"
#include "mainview2.h"
#include "managestkinterf.h"
#include "mapgraphics.h"
#include "mempool.h"
#include "menubase.h"
#include "midcommandqueue2.h"
#include "middatacache.h"
#include "middragdropinterf.h"
#include "midfreetask.h"
#include "midgard.h"
#include "midgardplan.h"
#include "midstack.h"
#include "midtaskopeninterf.h"
#include "originalfunctions.h"
#include "phasegame.h"
#include "taskmanager.h"
#include "togglebutton.h"
#include "usersettings.h"
#include "utils.h"
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <cstdlib>
#include <cstring>
#include <set>
#include <spdlog/spdlog.h>
#include <string>

namespace hooks {

namespace {

using game::CMidgardID;
using game::CommandMsgId;
using game::IdType;

/** An object from the opened window has changed, the window is closed when it is safe. */
bool closeRequested{false};

/** Windows that are already prepared for viewing. */
std::set<const game::CInterface*> preparedWindows;

bool isType(const void* object, const char* typeName)
{
    const auto& rttiApi{game::RttiApi::get()};
    const auto type{(*rttiApi.typeIdOperator)(object)};
    return !std::strcmp((*rttiApi.typeInfoRawName)(type), typeName);
}

bool isStackWindow(const game::CInterface* window)
{
    return isType(window, ".?AVCManageStkInterf@@");
}

bool isCapitalWindow(const game::CInterface* window)
{
    return isType(window, ".?AVCCapitalInterf@@");
}

bool isBuildWindow(const game::CInterface* window)
{
    return isType(window, ".?AVCBuildStructInterf@@");
}

bool isSpellWindow(const game::CInterface* window)
{
    return isType(window, ".?AVCSpellResInterf@@");
}

/** Returns true if the window shows own stack or city while other player makes a turn. */
bool isInventoryView(const game::CInterface* window)
{
    if (!isStackWindow(window) && !isType(window, ".?AVCCityStackInterf@@")) {
        return false;
    }

    // There is no strategic map when a leader is chosen in the menu
    const auto phaseGame{static_cast<const game::CMidDragDropInterf*>(window)->phaseGame};
    return phaseGame && !game::gameFunctions().phaseGameIsClientsTurn(phaseGame);
}

const CMidgardID& getShownObjectId(const game::CMidDragDropInterf* window)
{
    using namespace game;

    // The window is a part of the larger object
    if (isStackWindow(window)) {
        return static_cast<const CManageStkInterf*>(window)->manageStkInterfData->stackId;
    }

    constexpr auto offset{offsetof(CCityStackInterf, dragDropInterf)};
    const auto address{reinterpret_cast<const char*>(window) - offset};
    return reinterpret_cast<const CCityStackInterf*>(address)->data->fortificationId;
}

/** Returns id of the player's capital or empty id if it is lost. */
CMidgardID getCapitalId(const game::CPhaseGame* phaseGame)
{
    using namespace game;

    const auto& phaseApi{CPhaseApi::get()};
    auto phase{const_cast<CPhase*>(&phaseGame->phase)};
    auto playerId{*phaseApi.getCurrentPlayerId(phase)};
    const auto capital{
        gameFunctions().findCapitalByPlayerId(&playerId, phaseApi.getDataCache(phase))};
    return capital ? capital->id : emptyId;
}

/** Windows that are opened during turns of other players. */
struct InventoryView
{
    /** The window that is opened over the map, other ones are opened from it. */
    game::CInterface* window{};
    game::CMainView2* map{};
    game::CPhaseGame* phaseGame{};
    CMidgardID objectId{};
};

/** The state is not stored because the game can close the window at any time. */
InventoryView findInventoryView(const game::CInterfManagerImpl* manager)
{
    using namespace game;

    if (!manager || !manager->data) {
        return {};
    }

    InventoryView view{};
    for (const auto window : manager->data->interfaces) {
        if (!window) {
            continue;
        }

        // The topmost window is the first one, so the last found is the one over the map
        if (isInventoryView(window)) {
            const auto dragDrop{static_cast<CMidDragDropInterf*>(window)};
            view.window = window;
            view.phaseGame = dragDrop->phaseGame;
            view.objectId = getShownObjectId(dragDrop);
        } else if (isCapitalWindow(window)) {
            view.window = window;
            view.phaseGame = static_cast<CCapitalInterf*>(window)->phaseGame;
            view.objectId = getCapitalId(view.phaseGame);
        } else if (isType(window, ".?AVCStratInterf@@")) {
            view.map = static_cast<CMainView2*>(window);
        }
    }

    // The capital opened by the game replaces the map, it must not be touched
    if (!view.window || !view.map || gameFunctions().phaseGameIsClientsTurn(view.phaseGame)) {
        return {};
    }

    return view;
}

const game::IMidScenarioObject* findObject(const game::IMidgardObjectMap* objectMap,
                                           const CMidgardID& id)
{
    return objectMap->vftable->findScenarioObjectById(objectMap, &id);
}

IdType getIdType(const CMidgardID& id)
{
    return game::CMidgardIDApi::get().getType(&id);
}

const game::CFortification* getFortification(const game::IMidgardObjectMap* objectMap,
                                             const CMidgardID& id)
{
    return getIdType(id) == IdType::Fortification
               ? static_cast<const game::CFortification*>(findObject(objectMap, id))
               : nullptr;
}

void addContents(std::set<CMidgardID>& ids,
                 const game::CMidUnitGroup& group,
                 const game::CMidInventory& inventory)
{
    for (const auto* id{group.units.bgn}; id != group.units.end; ++id) {
        ids.insert(*id);
    }

    const int count{inventory.vftable->getItemsCount(&inventory)};
    for (int i = 0; i < count; ++i) {
        ids.insert(*inventory.vftable->getItem(&inventory, i));
    }
}

/**
 * Returns ids of all objects that are visible in the window, nothing if the main one is lost.
 * Only objects of the player are returned: a captured city has an enemy stack inside.
 */
std::set<CMidgardID> getShownIds(game::CPhaseGame* phaseGame, const CMidgardID& objectId)
{
    using namespace game;

    const auto objectMap{CPhaseApi::get().getDataCache(&phaseGame->phase)};
    const auto playerId{*CPhaseApi::get().getCurrentPlayerId(&phaseGame->phase)};

    std::set<CMidgardID> ids;
    auto stackId{objectId};
    if (getIdType(objectId) != IdType::Stack) {
        const auto fortification{getFortification(objectMap, objectId)};
        if (!fortification || fortification->ownerId != playerId) {
            return ids;
        }

        ids.insert(objectId);
        addContents(ids, fortification->group, fortification->inventory);
        stackId = fortification->stackId;
        if (stackId == emptyId) {
            return ids;
        }
    }

    const auto stack{static_cast<const CMidStack*>(findObject(objectMap, stackId))};
    if (stack && stack->ownerId == playerId) {
        ids.insert(stackId);
        addContents(ids, stack->group, stack->inventory);
    }

    return ids;
}

game::CTaskManager* getTaskManager(game::CMainView2* mainView)
{
    const auto holder{&mainView->taskManagerHolder};
    return holder->vftable->getTaskManager(holder);
}

void closeInventoryView(const InventoryView& view, const char* reason)
{
    using namespace game;

    spdlog::debug("Inventory view is closed: {:s}", reason);
    closeRequested = false;
    preparedWindows.clear();

    const auto setCurrentTask{CTaskManagerApi::get().setCurrentTask};
    if (isCapitalWindow(view.window)) {
        // Windows opened from the capital are closed before it
        setCurrentTask(getTaskManager(static_cast<CMainView2*>(view.window)), nullptr);
    }

    // The same way as the close button does, the game returns to waiting for the turn
    setCurrentTask(getTaskManager(view.map), nullptr);
}

InventoryView getInventoryView()
{
    using namespace game;

    InterfManagerImplPtr manager{};
    CInterfManagerImplApi::get().get(&manager);
    const auto view{findInventoryView(manager.data)};
    SmartPointerApi::get().createOrFree((SmartPointer*)&manager, nullptr);
    return view;
}

void __fastcall capitalBackButtonHandler(game::CMenuBase*, int /*%edx*/)
{
    // The original handler creates the map again
    const auto view{getInventoryView()};
    if (view.window) {
        closeInventoryView(view, "back button");
    }
}

void __fastcall forbiddenButtonHandler(game::CMenuBase*, int /*%edx*/)
{ }

void setButtonHandler(game::CDialogInterf* dialog,
                      const char* buttonName,
                      void(__fastcall* handler)(game::CMenuBase*, int))
{
    using namespace game;

    if (!CDialogInterfApi::get().findControl(dialog, buttonName)) {
        return;
    }

    const auto button{CDialogInterfApi::get().findButton(dialog, buttonName)};
    if (!button) {
        return;
    }

    SmartPointer functor{};
    const auto callback{(CMenuBaseApi::Api::ButtonCallback)handler};
    // Handlers do not use the object
    CMenuBaseApi::get().createButtonFunctor(&functor, 0, (CMenuBase*)dialog, &callback);
    button->vftable->setOnClickedFunctor(button, &functor);
    SmartPointerApi::get().createOrFreeNoDtor(&functor, nullptr);
}

void disableButton(game::CDialogInterf* dialog, const char* buttonName)
{
    using namespace game;

    if (!CDialogInterfApi::get().findControl(dialog, buttonName)) {
        return;
    }

    const auto button{CDialogInterfApi::get().findButton(dialog, buttonName)};
    if (button && button->vftable->isEnabled(button)) {
        button->vftable->setEnabled(button, false);
    }
}

/** Dialog of windows with buildings and spells. */
game::CDialogInterf* getPushInterfDialog(game::CInterface* window)
{
    return reinterpret_cast<game::CBuildStructInterf*>(window)->dialog;
}

/** DLG_CAPITAL is shown in place of the map controls. */
game::CDialogInterf* getCapitalDialog(game::CInterface* window)
{
    return reinterpret_cast<game::CDialogInterf*>(
        static_cast<game::CMainView2*>(window)->popupDialog);
}

void disableControls(game::CMidDragDropInterf* window)
{
    using namespace game;

    // Names of other controls depend on the mod, so only harmless ones are listed.
    // Previous and next city buttons are not here: they change selection of the player
    static const std::set<std::string> allowedControls{"BTN_CLOSE",           "BTN_UP_ABILITIES",
                                                       "BTN_DOWN_ABILITIES",  "BTN_UP_INVENTORY",
                                                       "BTN_DOWN_INVENTORY",  "BTN_LUP_INVENTORY",
                                                       "BTN_LDOWN_INVENTORY", "BTN_RUP_INVENTORY",
                                                       "BTN_RDOWN_INVENTORY", "TOG_PAPERDOLL"};

    const auto findControl{CDialogInterfApi::get().findControl};
    const auto dialog{CDragAndDropInterfApi::get().getDialog(window)};

    for (const auto& child : dialog->data->childControls) {
        const char* name{child.first};
        const bool isButton{!std::strncmp(name, "BTN_", 4)};
        const bool isToggle{!std::strncmp(name, "TOG_", 4)};
        if ((!isButton && !isToggle) || allowedControls.count(name)) {
            continue;
        }

        const auto control{findControl(dialog, name)};
        if (!control) {
            continue;
        }

        if (isButton) {
            const auto button{reinterpret_cast<CButtonInterf*>(control)};
            if (button->vftable->isEnabled(button)) {
                button->vftable->setEnabled(button, false);
            }
        } else {
            const auto toggle{reinterpret_cast<CToggleButton*>(control)};
            if (toggle->vftable->isEnabled(toggle)) {
                toggle->vftable->setEnabled(toggle, false);
            }
        }
    }
}

/** Item transfer buttons have the same image for normal and disabled states. */
void darkenTransferButtons(game::CMidDragDropInterf* window)
{
    using namespace game;

    const auto dialog{CDragAndDropInterfApi::get().getDialog(window)};
    for (const auto& child : dialog->data->childControls) {
        if (std::strncmp(child.first, "BTN_TRANSF_", 11)) {
            continue;
        }

        const auto button{reinterpret_cast<CButtonInterf*>(
            CDialogInterfApi::get().findControl(dialog, child.first))};
        const auto source{button ? button->buttonData->disabledStateImage : nullptr};
        if (!source) {
            continue;
        }

        CMqPoint size{};
        source->vftable->getSize(source, &size);
        const auto image{static_cast<CImage2Memory*>(createScaledImage(source, size))};
        if (!image) {
            continue;
        }

        for (auto& pixel : image->pixels) {
            const bool transparent{pixel.r == 255 && pixel.g == 0 && pixel.b == 255};
            if (!transparent) {
                pixel = game::Color(pixel.r / 3, pixel.g / 3, pixel.b / 3, pixel.a);
            }
        }

        image->dirty = true;
        button->vftable->setImage(button, image, ButtonState::Disabled);
    }
}

void removeNotify(const game::CPhaseGame* phaseGame, void* notify)
{
    using namespace game;

    const auto dataCache{CPhaseApi::get().getDataCache(const_cast<CPhase*>(&phaseGame->phase))};
    CMidDataCache2Api::get().removeNotify((CMidDataCache2*)dataCache,
                                          (CMidDataCache2::INotify*)notify);
}

/** Makes changes that are necessary only once for each window. */
void prepareWindow(game::CInterface* window, const game::CPhaseGame* phaseGame)
{
    if (isInventoryView(window)) {
        darkenTransferButtons(static_cast<game::CMidDragDropInterf*>(window));
        return;
    }

    // The windows show leader and resources of any changed city or player,
    // so they must not know about changes made by other players
    if (isBuildWindow(window)) {
        removeNotify(phaseGame,
                     &reinterpret_cast<game::CBuildStructInterf*>(window)->notifyVftable);
        setButtonHandler(getPushInterfDialog(window), "BTN_BUILD", forbiddenButtonHandler);
    } else if (isSpellWindow(window)) {
        // INotify is the first base class of CSpellResInterf, the window is the second one
        removeNotify(phaseGame, reinterpret_cast<void**>(window) - 1);
        setButtonHandler(getPushInterfDialog(window), "BTN_RESEARCH_SPELL", forbiddenButtonHandler);
    }
}

/** Forbids everything that changes the game in all opened windows. */
void restrictWindows(const game::CInterfManagerImpl* manager, const InventoryView& view)
{
    std::set<const game::CInterface*> windows;
    for (const auto window : manager->data->interfaces) {
        if (!window) {
            continue;
        }

        const bool stackOrCity{isInventoryView(window)};
        const bool capital{!stackOrCity && isCapitalWindow(window)};
        const bool build{!stackOrCity && !capital && isBuildWindow(window)};
        const bool spells{!stackOrCity && !capital && !build && isSpellWindow(window)};
        if (!stackOrCity && !capital && !build && !spells) {
            continue;
        }

        windows.insert(window);
        if (!preparedWindows.count(window)) {
            prepareWindow(window, view.phaseGame);
        }

        if (stackOrCity) {
            disableControls(static_cast<game::CMidDragDropInterf*>(window));
        } else if (capital) {
            disableButton(getCapitalDialog(window), "BTN_EXIT_CAPITAL");
        } else if (build) {
            disableButton(getPushInterfDialog(window), "BTN_BUILD");
        } else {
            disableButton(getPushInterfDialog(window), "BTN_RESEARCH_SPELL");
        }
    }

    preparedWindows = std::move(windows);
}

using CapitalViewTask = game::CMidTaskOpenInterfParam<game::CCapitalInterf>;

game::ITaskVftable capitalViewTaskVftable{};
game::ITaskVftable::Destructor freeTaskDestructor{};

void __fastcall capitalViewTaskDestructor(CapitalViewTask* thisptr, int /*%edx*/, char flags)
{
    using namespace game;

    if (thisptr->interf) {
        const auto manager{thisptr->interfManager.data};
        manager->CInterfManager::vftable->hideInterface(manager, thisptr->interf);
        thisptr->interf->CInterface::vftable->destructor(thisptr->interf, 1);
        thisptr->interf = nullptr;
    }

    freeTaskDestructor(thisptr, flags);
}

/**
 * Shows the capital over the map.
 * The game replaces the map with it, but the map must process commands of other players.
 */
game::ITask* createCapitalViewTask(game::CTaskManager* taskManager, game::CPhaseGame* phaseGame)
{
    using namespace game;

    const auto allocate{Memory::get().allocate};

    auto task{static_cast<CapitalViewTask*>(allocate(sizeof(CapitalViewTask)))};
    CMidFreeTaskApi::get().constructor(task, taskManager);
    if (!freeTaskDestructor) {
        freeTaskDestructor = task->vftable->destructor;
        capitalViewTaskVftable = *task->vftable;
        capitalViewTaskVftable.destructor = (ITaskVftable::Destructor)capitalViewTaskDestructor;
    }

    task->vftable = &capitalViewTaskVftable;
    task->interf = CCapitalInterfApi::get().constructor(static_cast<CCapitalInterf*>(
                                                            allocate(sizeof(CCapitalInterf))),
                                                        phaseGame);

    // Only the map must process commands, otherwise each one is removed from the queue twice
    auto& commandNotify{task->interf->notify1};
    if (commandNotify) {
        const auto notify{static_cast<CMidCommandQueue2::INotifyCQ*>(commandNotify)};
        commandNotify = nullptr;
        notify->vftable->destructor(notify, 1);
    }

    // The capital shows a leader from any changed city
    removeNotify(phaseGame, static_cast<CMidDataCache2::INotify*>(task->interf));

    const auto dialog{getCapitalDialog(task->interf)};
    setButtonHandler(dialog, "BTN_BACK", capitalBackButtonHandler);
    setButtonHandler(dialog, "BTN_EXIT_CAPITAL", forbiddenButtonHandler);
    disableButton(dialog, "BTN_EXIT_CAPITAL");

    const auto manager{task->interfManager.data};
    manager->CInterfManager::vftable->showInterface(manager, task->interf);
    return task;
}

/** Returns true if the command does not show anything to the player and does not change the turn.
 */
bool isBackgroundCommand(CommandMsgId id)
{
    switch (id) {
    case CommandMsgId::EraseObject:
    case CommandMsgId::UpdateObject:
    case CommandMsgId::MoveStack:
    case CommandMsgId::MoveStackEnd:
    case CommandMsgId::StackVisit:
    case CommandMsgId::StackDestroyed:
    case CommandMsgId::StackAppear:
    case CommandMsgId::StackIllusion:
    case CommandMsgId::StackAction:
    case CommandMsgId::BeginTurn:
    case CommandMsgId::EndTurn:
    case CommandMsgId::BreakRod:
    case CommandMsgId::DropRod:
    case CommandMsgId::CastSpell:
    case CommandMsgId::TerrainChange:
    case CommandMsgId::MapChange:
    case CommandMsgId::RemoveLandmark:
    case CommandMsgId::ChangeLandmark:
    case CommandMsgId::OccupyCity:
    case CommandMsgId::CityGrow:
    case CommandMsgId::LootRuin:
    case CommandMsgId::PickupBag:
    case CommandMsgId::OpenBag:
    case CommandMsgId::CloseBag:
    case CommandMsgId::GameSaved:
    case CommandMsgId::CreateStack:
    case CommandMsgId::ChangeOwner:
    case CommandMsgId::ChangeOrder:
    case CommandMsgId::ChangeFog:
    case CommandMsgId::ChatMessage:
    case CommandMsgId::RemoveRiot:
    case CommandMsgId::QueueCommands:
    case CommandMsgId::UnpauseAi:
        return true;
    default:
        return false;
    }
}

bool containsShownObject(const game::CCommandMsg* command, const InventoryView& view)
{
    if (!command->ids) {
        return false;
    }

    const auto shownIds{getShownIds(view.phaseGame, view.objectId)};
    for (const auto& id : *command->ids) {
        if (shownIds.count(id)) {
            return true;
        }
    }

    return false;
}

/** Hotseat players share the screen, inventories of the previous player must not be shown. */
bool isHotseatGame()
{
    const auto data{game::CMidgardApi::get().instance()->data};
    return data->multiplayerGame && data->hotseatGame;
}

/** Returns id of the object to show: stack outside of cities or city. */
CMidgardID getOwnObject(const game::IMidgardObjectMap* objectMap,
                        const CMidgardID& playerId,
                        CMidgardID id)
{
    using namespace game;

    if (getIdType(id) == IdType::Stack) {
        const auto stack{static_cast<const CMidStack*>(findObject(objectMap, id))};
        if (!stack || stack->ownerId != playerId) {
            return emptyId;
        }

        if (stack->insideId == emptyId) {
            return id;
        }

        id = stack->insideId;
    }

    const auto fortification{getFortification(objectMap, id)};
    return fortification && fortification->ownerId == playerId ? id : emptyId;
}

CMidgardID getObjectUnderCursor(const game::IMidgardObjectMap* objectMap,
                                const CMidgardID& playerId)
{
    using namespace game;

    const auto& mapGraphicsApi{MapGraphicsApi::get()};
    CMqPoint tile{};

    MapGraphicsPtr mapGraphics{};
    mapGraphicsApi.getMapGraphics(&mapGraphics);
    const bool converted{mapGraphics.data
                         && mapGraphicsApi.convertMouseToMap(mapGraphics.data,
                                                             &getLastMousePosition(), &tile,
                                                             nullptr)};
    mapGraphicsApi.setMapGraphics(&mapGraphics, nullptr);
    if (!converted) {
        return emptyId;
    }

    const auto plan{getMidgardPlan(objectMap)};
    for (const auto type : {IdType::Stack, IdType::Fortification}) {
        const auto id{CMidgardPlanApi::get().getObjectId(plan, &tile, &type)};
        if (!id) {
            continue;
        }

        const auto ownId{getOwnObject(objectMap, playerId, *id)};
        if (ownId != emptyId) {
            return ownId;
        }
    }

    return emptyId;
}

CMidgardID getSelectedObject(const game::CMainView2* mainView,
                             const game::IMidgardObjectMap* objectMap,
                             const CMidgardID& playerId)
{
    using namespace game;

    // CStratInterf::pairs: the last selection of each player, CMainView2 is its base class
    constexpr std::size_t selectionOffset{204};
    constexpr int selectionsTotal{4};

    const auto selections{reinterpret_cast<const Pair<CMidgardID, CMidgardID>*>(
        reinterpret_cast<const char*>(mainView) + selectionOffset)};
    for (int i = 0; i < selectionsTotal; ++i) {
        if (selections[i].first == playerId) {
            return getOwnObject(objectMap, playerId, selections[i].second);
        }
    }

    return emptyId;
}

bool canOpenView(game::CPhaseGame* phaseGame)
{
    using namespace game;

    if (!userSettings().map.inventoryOnOtherTurns
        || !CMidTaskOpenInterfApi::get().manageStackConstructor || !phaseGame || isHotseatGame()) {
        return false;
    }

    // Battle or a message is about to be shown
    const auto& queueApi{CMidCommandQueue2Api::get()};
    const auto queue{CPhaseApi::get().getCommandQueue(&phaseGame->phase)};
    if (queue->processingCommand) {
        const auto command{queueApi.front(queue)};
        const auto id{command ? command->vftable->getId(command) : CommandMsgId::QueueCommands};
        // The host waits for the end of AI turn with a special task while QueueCommands is
        // processed. Destruction of that task resumes the queue too early
        if (id == CommandMsgId::QueueCommands || !isBackgroundCommand(id)) {
            spdlog::debug("Inventory view is refused because of command {:d}", (int)id);
            return false;
        }
    }

    return true;
}

/** The game opens garrison instead of the capital when there is a hero inside. */
bool isHeroInCity(const game::IMidgardObjectMap* objectMap, const CMidgardID& cityId)
{
    using namespace game;

    const auto city{static_cast<const CFortification*>(
        objectMap->vftable->findScenarioObjectById(objectMap, &cityId))};
    return city && city->stackId != emptyId;
}

} // namespace

void openCapitalView(game::CMainView2* mainView)
{
    using namespace game;

    const auto phaseGame{mainView->phaseGame};
    if (!CCapitalInterfApi::get().constructor || !canOpenView(phaseGame)) {
        return;
    }

    const auto capitalId{getCapitalId(phaseGame)};
    if (capitalId == emptyId) {
        return;
    }

    closeRequested = false;
    const auto taskManager{getTaskManager(mainView)};
    CTaskManagerApi::get().setCurrentTask(taskManager,
                                          createCapitalViewTask(taskManager, phaseGame));
    spdlog::debug("Capital view is opened for {:s}", idToString(&capitalId));
}

void openInventoryView(game::CMainView2* mainView, bool useSelection)
{
    using namespace game;

    const auto phaseGame{mainView->phaseGame};
    if (!canOpenView(phaseGame)) {
        return;
    }

    const auto objectMap{CPhaseApi::get().getDataCache(&phaseGame->phase)};
    const auto playerId{*CPhaseApi::get().getCurrentPlayerId(&phaseGame->phase)};

    auto objectId{getObjectUnderCursor(objectMap, playerId)};
    if (objectId == emptyId && useSelection) {
        objectId = getSelectedObject(mainView, objectMap, playerId);
    }

    if (objectId == emptyId) {
        return;
    }

    if (objectId == getCapitalId(phaseGame) && CCapitalInterfApi::get().constructor
        && !isHeroInCity(objectMap, objectId)) {
        openCapitalView(mainView);
        return;
    }

    const auto& taskApi{CMidTaskOpenInterfApi::get()};
    const auto taskManager{getTaskManager(mainView)};
    const auto constructor{getIdType(objectId) == IdType::Stack ? taskApi.manageStackConstructor
                                                                : taskApi.cityStackConstructor};

    closeRequested = false;
    auto task{static_cast<CMidTaskOpenDragDropInterf*>(
        Memory::get().allocate(sizeof(CMidTaskOpenDragDropInterf)))};
    constructor(task, taskManager, phaseGame, &objectId);
    CTaskManagerApi::get().setCurrentTask(taskManager, task);

    spdlog::debug("Inventory view is opened for {:s}", idToString(&objectId));
}

void inventoryViewOnMousePress(const game::CInterfManagerImpl* manager, std::uint32_t mouseButton)
{
    static DWORD lastPressTime{0};
    static game::CMqPoint lastPressPosition{-1, -1};
    static bool doubleClicked{false};

    // The first interface is the topmost one, the map must not be covered by messages and menus.
    // Other buttons and clicks outside of the map interrupt the double click
    const auto& interfaces{manager->data->interfaces};
    const bool leftButton{mouseButton == WM_LBUTTONDOWN || mouseButton == WM_LBUTTONUP};
    if (!leftButton || !interfaces.length || !isType(*interfaces.begin(), ".?AVCStratInterf@@")) {
        lastPressTime = 0;
        doubleClicked = false;
        return;
    }

    // The game window does not receive double clicks, only separate ones
    if (mouseButton == WM_LBUTTONDOWN) {
        const auto time{GetTickCount()};
        const auto& position{getLastMousePosition()};
        doubleClicked = lastPressTime && time - lastPressTime <= GetDoubleClickTime()
                        && std::abs(position.x - lastPressPosition.x)
                               <= GetSystemMetrics(SM_CXDOUBLECLK)
                        && std::abs(position.y - lastPressPosition.y)
                               <= GetSystemMetrics(SM_CYDOUBLECLK);
        // The third click is not a double one
        lastPressTime = doubleClicked ? 0 : time;
        lastPressPosition = position;
        return;
    }

    // The map must get the whole click before the window covers it
    if (!doubleClicked) {
        return;
    }

    doubleClicked = false;
    const auto mainView{static_cast<game::CMainView2*>(*interfaces.begin())};
    if (mainView->phaseGame && !game::gameFunctions().phaseGameIsClientsTurn(mainView->phaseGame)) {
        openInventoryView(mainView, false);
    }
}

void updateInventoryView(const game::CInterfManagerImpl* manager)
{
    const auto view{findInventoryView(manager)};
    if (!view.window) {
        closeRequested = false;
        preparedWindows.clear();
        return;
    }

    if (game::CMidgardApi::get().instance()->data->closeGameMsgBox) {
        closeInventoryView(view, "exit from the game is requested");
    } else if (closeRequested || getShownIds(view.phaseGame, view.objectId).empty()) {
        closeInventoryView(view, "shown object has changed");
    } else {
        restrictWindows(manager, view);
    }
}

bool inventoryViewOnObjectChanged(const game::CMidDragDropInterf* window,
                                  const game::IMidScenarioObject* object)
{
    if (!object || !isInventoryView(window)) {
        return true;
    }

    const auto shownIds{getShownIds(window->phaseGame, getShownObjectId(window))};
    if (!shownIds.count(object->id)) {
        // Lost objects must not be shown until the window is closed too
        closeRequested = closeRequested || shownIds.empty();
        return false;
    }

    // The window can not be closed here, the game goes through the list with its subscriptions
    closeRequested = true;
    return true;
}

void __fastcall commandQueueMessageCallbackHooked(game::CMidCommandQueue2* thisptr,
                                                  int /*%edx*/,
                                                  unsigned int wParam,
                                                  long lParam)
{
    using namespace game;

    // Subscribers must not be removed after the first of them is notified about the command
    if (thisptr->currentNotify == thisptr->notifyList.begin()) {
        InterfManagerImplPtr manager{};
        CInterfManagerImplApi::get().get(&manager);
        const auto view{findInventoryView(manager.data)};
        if (view.window) {
            // A window could be opened by a hotkey after the last input event
            restrictWindows(manager.data, view);
        }
        SmartPointerApi::get().createOrFree((SmartPointer*)&manager, nullptr);

        const auto command{view.window ? CMidCommandQueue2Api::get().front(thisptr) : nullptr};
        const auto canIgnore{thisptr->commandCanIgnore};
        if (command && !(canIgnore && canIgnore->vftable->canIgnore(canIgnore, command))) {
            const auto id{command->vftable->getId(command)};
            const auto playerId{CPhaseApi::get().getCurrentPlayerId(&view.phaseGame->phase)};
            // The window can be used without restrictions after that
            const bool ownTurn{id == CommandMsgId::BeginTurn && command->playerId == *playerId};
            if (ownTurn || !isBackgroundCommand(id)) {
                spdlog::debug("Command {:d} needs attention of the player", (int)id);
                closeInventoryView(view, "event");
            } else if (closeRequested || containsShownObject(command, view)) {
                spdlog::debug("Command {:d} changes shown object", (int)id);
                closeInventoryView(view, "shown object has changed");
            }
        }
    }

    getOriginalFunctions().commandQueueMessageCallback(thisptr, wParam, lParam);
}

bool __fastcall dragDropHandleMouseWithoutSourceHooked(game::CMidDragDropInterf* thisptr,
                                                       int /*%edx*/,
                                                       std::uint32_t mouseButton,
                                                       const game::CMqPoint* mousePosition)
{
    // Right button shows descriptions, everything else moves or uses units and items
    if (mouseButton != WM_RBUTTONDOWN && mouseButton != WM_RBUTTONUP && isInventoryView(thisptr)) {
        return false;
    }

    return getOriginalFunctions().dragDropHandleMouseWithoutSource(thisptr, mouseButton,
                                                                   mousePosition);
}

} // namespace hooks
