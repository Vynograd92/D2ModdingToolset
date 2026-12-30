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

#include "windowfocus.h"
#include "mquikernelsimple.h"
#include "uimanager.h"
#include <cstdint>
#include <spdlog/spdlog.h>

namespace hooks {

static constexpr std::uint32_t focusCheckIntervalMs{250};

static bool isGameInForeground()
{
    // Other windows of the game count too, WM_ACTIVATEAPP describes the whole application
    DWORD processId{};
    GetWindowThreadProcessId(GetForegroundWindow(), &processId);
    return processId == GetCurrentProcessId();
}

static void CALLBACK checkWindowFocus(HWND, UINT, UINT_PTR, DWORD)
{
    using namespace game;

    const auto& managerApi = CUIManagerApi::get();

    UIManagerPtr manager{};
    managerApi.get(&manager);
    const CUIManagerData* managerData{manager.data ? manager.data->data : nullptr};
    auto* kernel = managerData ? managerData->uiKernel : nullptr;
    SmartPointerApi::get().createOrFree((SmartPointer*)&manager, nullptr);

    if (!kernel || !kernel->data || kernel->data->hasFocus) {
        return;
    }

    const HWND window{kernel->vftable->getWindowHandle(kernel)};
    if (!window || IsIconic(window) || !isGameInForeground()) {
        return;
    }

    spdlog::info("Window is active but the game missed it, focus is restored");
    SendMessageA(window, WM_ACTIVATEAPP, TRUE, 0);
}

void startWindowFocusCheck()
{
    // Timer without a window works with any message loop of the main thread
    if (!SetTimer(nullptr, 0, focusCheckIntervalMs, checkWindowFocus)) {
        spdlog::error("Failed to start window focus check, error {:d}", GetLastError());
    }
}

} // namespace hooks
