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

#include "quicksavehook.h"
// TODO: If more strategic interface hotkeys are added, rename this file to better reflect its
// broader purpose.
#include "game.h"
#include "inventoryview.h"
#include "mainview2.h"
#include "mainview2hooks.h"
#include "maplayers.h"
#include "midgard.h"
#include "midmusic.h"
#include "savefolders.h"
#include "turnreplay.h"
#include "turnsummaryhooks.h"
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <settings.h>
#include <spdlog/spdlog.h>
#include <usersettings.h>
using namespace game;

namespace hooks {
using KeyHandler = int(__thiscall*)(void* thisPtr, int key, int a3);

KeyHandler originalKeyHandler = nullptr;

constexpr const char* QuickSaveName = "QuickSave";

bool isHotkeyPressed(const Hotkey& hotkey, int key)
{
    // Virtual key codes of letters are always in upper case,
    // codes of numpad and function keys match lower case letters and must not be converted
    if (static_cast<std::uint32_t>(key & 0xffff) != hotkey.key) {
        return false;
    }

    if (hotkey.ctrl != ((GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0))
        return false;

    if (hotkey.shift != ((GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0))
        return false;

    if (hotkey.alt != ((GetAsyncKeyState(VK_MENU) & 0x8000) != 0))
        return false;

    return true;
}

/** The same checks as in the original key handler. */
static bool canPlayerAct(void* thisPtr)
{
    // Meaning unknown, the original handler ignores keys when this id is set
    constexpr std::size_t unknownIdOffset{240};
    if (*reinterpret_cast<const int*>(reinterpret_cast<char*>(thisPtr) + unknownIdOffset) > 0) {
        return false;
    }

    auto phaseGame = gameFunctions().stratInterfGetPhaseGame(thisPtr);
    return gameFunctions().phaseGameIsClientsTurn(phaseGame);
}

/** The original handler loads only QuickSave.sg from the save folder. */
static void loadLatestQuickSave()
{
    const auto file{findLatestQuickSave(getCurrentSaveMode())};
    if (file.empty()) {
        spdlog::info("There are no quick saves to load, autosave folder is '{:s}'",
                     getAutosaveFolder().string());
        return;
    }

    spdlog::info("Quick load '{:s}'", file.string());

    const auto& musicApi = CMidMusicApi::get();
    SmartPtr<CMidMusic> music{};
    musicApi.getInstance(&music);
    musicApi.stop(music.data);
    musicApi.createOrFreePtr(&music, nullptr);

    const auto& midgardApi = CMidgardApi::get();
    midgardApi.loadSaveFile(midgardApi.instance(), file.string().c_str());
}

int __fastcall hookedKeyHandler(void* thisPtr, void*, int key, int a3)
{
    auto realThis = reinterpret_cast<char*>(thisPtr) - 4;

    if (isHotkeyPressed(userSettings().hotkeys.quickSave, key)) {
        // Turns of other players must not be saved, order of turns is wrong in such saves
        if (!canPlayerAct(thisPtr)) {
            return 1;
        }

        gameFunctions().sendSaveGameMsgToServer(realThis, QuickSaveName);
        return 1;
    }

    if (isHotkeyPressed(userSettings().hotkeys.openSelectedObject, key)) {
        auto phaseGame = gameFunctions().stratInterfGetPhaseGame(thisPtr);
        const bool clientsTurn = gameFunctions().phaseGameIsClientsTurn(phaseGame);

        if (!clientsTurn) {
            openInventoryView(static_cast<CMainView2*>(thisPtr), true);
            return 1;
        }

        gameFunctions().stratInterfOpenSelectedObject(realThis);
        return 1;
    }

    if (isHotkeyPressed(userSettings().hotkeys.toggleMapObjects, key)) {
        toggleMapObjects(gameFunctions().stratInterfGetPhaseGame(thisPtr));
        updateObjectsButton(static_cast<CMainView2*>(thisPtr));
        return 1;
    }

    if (userSettings().turnReplay.enabled) {
        const auto& hotkeys{userSettings().hotkeys};
        if (isHotkeyPressed(hotkeys.replayOwnTurn, key)) {
            startTurnReplay(TurnReplay::Own);
            return 1;
        }

        if (isHotkeyPressed(hotkeys.replayOtherTurns, key)) {
            startTurnReplay(TurnReplay::Others);
            return 1;
        }
    }

    if (userSettings().turnSummary.enabled
        && isHotkeyPressed(userSettings().hotkeys.turnSummary, key)) {
        if (canPlayerAct(thisPtr)) {
            showTurnSummary(static_cast<CMainView2*>(thisPtr));
        }

        return 1;
    }

    // The same key as in the own turn, its button is absent during turns of other players
    const Hotkey openCapital{'A'};
    if (isHotkeyPressed(openCapital, key)
        && !gameFunctions().phaseGameIsClientsTurn(
            gameFunctions().stratInterfGetPhaseGame(thisPtr))) {
        openCapitalView(static_cast<CMainView2*>(thisPtr));
        return 1;
    }

    const Hotkey quickLoad{'L', true};
    if (userSettings().saveFolders.enabled && isHotkeyPressed(quickLoad, key)
        && getCurrentSaveMode() != SaveMode::Network && !isSagaPlayed()) {
        if (canPlayerAct(thisPtr)) {
            try {
                loadLatestQuickSave();
            } catch (const std::exception& e) {
                spdlog::error("Failed to load quick save: {:s}", e.what());
            }
        }

        return 1;
    }

    return originalKeyHandler(thisPtr, key, a3);
}
} // namespace hooks
