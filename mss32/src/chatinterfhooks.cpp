/*
 * This file is part of the modding toolset for Disciples 2.
 * (https://github.com/VladimirMakeev/D2ModdingToolset)
 * Copyright (C) 2026 vynograd92.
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

#include "chatinterfhooks.h"
#include "chatinterf.h"
#include "dialoginterf.h"
#include "interfaceutils.h"
#include "listbox.h"
#include "originalfunctions.h"
#include <Windows.h>
#include <string>

namespace hooks {

static bool isKeyDown(int key)
{
    return (GetAsyncKeyState(key) & 0x8000) != 0;
}

/** Returns selected line of the chat window or all lines. */
static std::string getChatText(const game::CChatInterf* chatInterf, bool allLines)
{
    using namespace game;

    if (!chatInterf->chatData || !chatInterf->popupData) {
        return {};
    }

    const auto& messages = chatInterf->chatData->chatMessages;
    const int total = static_cast<int>(messages.end - messages.bgn);

    if (!allLines) {
        const auto listBox = CDialogInterfApi::get().findListBox(chatInterf->popupData->dialog,
                                                                 "LBOX_TEXT_AREA");
        const int index = listBox ? CListBoxInterfApi::get().selectedIndex(listBox) : -1;
        const char* message = index >= 0 && index < total ? messages.bgn[index].message : nullptr;
        return message ? message : "";
    }

    std::string text;
    for (int i = 0; i < total; ++i) {
        if (i) {
            text += "\r\n";
        }

        if (messages.bgn[i].message) {
            text += messages.bgn[i].message;
        }
    }

    return text;
}

int __fastcall chatInterfHandleKeyboardHooked(game::CInterface* thisptr,
                                              int /*%edx*/,
                                              int key,
                                              int a3)
{
    using namespace game;

    // AltGr is reported as Ctrl + Alt
    if (key == 'C' && isKeyDown(VK_CONTROL) && !isKeyDown(VK_MENU)) {
        const auto popup = reinterpret_cast<CMidPopupInterf*>(thisptr);
        const auto text = getChatText(static_cast<const CChatInterf*>(popup), isKeyDown(VK_SHIFT));
        if (!text.empty()) {
            copyToClipboard(text);
        }

        return 1;
    }

    return getOriginalFunctions().chatInterfHandleKeyboard(thisptr, key, a3);
}

} // namespace hooks
