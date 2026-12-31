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

#include "battleoptions.h"
#include "battleviewerinterf.h"
#include "dialoginterf.h"
#include "dynamiccast.h"
#include "interfaceutils.h"
#include "interfmanager.h"
#include "mempool.h"
#include "menubase.h"
#include "optioninterf.h"
#include "originalfunctions.h"
#include "usersettings.h"
#include <cstring>

namespace hooks {

static bool isBattleWindow(const game::CInterface* window)
{
    const auto& rttiApi{game::RttiApi::get()};
    const auto type{(*rttiApi.typeIdOperator)(window)};
    return !std::strcmp((*rttiApi.typeInfoRawName)(type), ".?AVCBattleViewerInterf@@");
}

/** The same way as the main menu does, see CreateMainMenuOptionsWrapper (Akella 0x4e8f00). */
static void __fastcall optionsClosedCallback(game::COptionInterf* thisptr, int /*%edx*/)
{
    using namespace game;

    InterfManagerImplPtr manager{};
    CInterfManagerImplApi::get().get(&manager);
    manager.data->CInterfManager::vftable->hideInterface(manager.data, thisptr);
    SmartPointerApi::get().createOrFree((SmartPointer*)&manager, nullptr);

    thisptr->CInterface::vftable->destructor(thisptr, 1);
}

bool openBattleOptions(game::CInterfManagerImpl* manager)
{
    using namespace game;

    const auto& optionsApi{COptionInterfApi::get()};
    const auto topmost{manager->CInterfManager::vftable->getTopmostInterface(manager)};
    if (!userSettings().battleOptions || !optionsApi.constructor || !topmost
        || !isBattleWindow(topmost)) {
        return false;
    }

    // There is no phase game: buttons that can break the battle are hidden,
    // the battle continues to process messages of the server under the window
    const auto options{optionsApi.constructor(static_cast<COptionInterf*>(Memory::get().allocate(
                                                  sizeof(COptionInterf))),
                                              nullptr, nullptr)};

    SmartPointer functor{};
    const auto callback{(CMenuBaseApi::Api::ButtonCallback)optionsClosedCallback};
    CMenuBaseApi::get().createButtonFunctor(&functor, 0, (CMenuBase*)options, &callback);
    optionsApi.setOnClosed(options, &functor);
    SmartPointerApi::get().createOrFreeNoDtor(&functor, nullptr);

    manager->CInterfManager::vftable->showInterface(manager, options);
    return true;
}

static void __fastcall optionsButtonCallback(void* /*thisptr*/, int /*%edx*/)
{
    using namespace game;

    InterfManagerImplPtr manager{};
    CInterfManagerImplApi::get().get(&manager);
    openBattleOptions(manager.data);
    SmartPointerApi::get().createOrFree((SmartPointer*)&manager, nullptr);
}

game::CBattleViewerInterf* __fastcall battleViewerInterfCtorHooked(
    game::CBattleViewerInterf* thisptr,
    int /*%edx*/,
    game::ITask* task,
    const game::BattleMsgData* battleMsgData,
    const game::IMidgardObjectMap* objectMap,
    int backgroundIndex,
    bool playerIsAttacker,
    int battleSpeed,
    bool battleAnimations,
    game::IBatNotify* battleNotify,
    bool stickyEncyclopedia,
    bool flippedBattle)
{
    using namespace game;

    getOriginalFunctions().battleViewerInterfCtor(thisptr, task, battleMsgData, objectMap,
                                                  backgroundIndex, playerIsAttacker, battleSpeed,
                                                  battleAnimations, battleNotify,
                                                  stickyEncyclopedia, flippedBattle);

    const auto dialog{game::CDragAndDropInterfApi::get().getDialog(thisptr)};
    // The button is created from its own dialog: wide battle replaces DLG_BATTLE_A completely
    static constexpr char templateName[]{"DLG_BATTLE_OPTIONS"};
    static constexpr char buttonName[]{"BTN_OPTIONS"};
    const auto& dialogApi{CDialogInterfApi::get()};
    if (!hasControl(dialog, buttonName)
        && dialogApi.showControl(dialog, templateName, buttonName)) {
        const auto button{dialogApi.findControl(dialog, buttonName)};
        const auto dialogArea{dialog->vftable->getArea(dialog)};

        // Position is set for 800x600 window, buttons are at the bottom center of the wide one
        const int offsetX{(dialogArea->right - dialogArea->left - 800) / 2};
        const int offsetY{dialogArea->bottom - dialogArea->top - 600};
        auto area{*button->vftable->getArea(button)};
        area.left += offsetX;
        area.right += offsetX;
        area.top += offsetY;
        area.bottom += offsetY;
        button->vftable->setArea(button, &area);

        setButtonCallback(dialog, buttonName, optionsButtonCallback, thisptr);
    }

    return thisptr;
}

} // namespace hooks
