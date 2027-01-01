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

#include "maptexts.h"
#include "dialoginterf.h"
#include "interface.h"
#include "interfaceutils.h"
#include "textboxinterf.h"

namespace hooks {

static MapTexts texts;

static constexpr game::CMqPoint templateSize{800, 600};

/** Returns shift of the text from its position in the template. */
static int getShift(int begin, int end, int templateLength, int length)
{
    const int center{(begin + end) / 2};
    if (center < templateLength / 3) {
        return 0;
    }

    const int difference{length - templateLength};
    return center > templateLength * 2 / 3 ? difference : difference / 2;
}

game::CMqPoint MapText::getPosition(const game::CMqRect& mapArea) const
{
    return {mapArea.left + area.left
                + getShift(area.left, area.right, templateSize.x, mapArea.right - mapArea.left),
            mapArea.top + area.top
                + getShift(area.top, area.bottom, templateSize.y, mapArea.bottom - mapArea.top)};
}

static MapText readMapText(game::CDialogInterf* dialog, const char* name)
{
    using namespace game;

    MapText result{};
    const auto& dialogApi{CDialogInterfApi::get()};
    if (hasControl(dialog, name)) {
        return result;
    }

    // The control is created only to read its properties. The game does not set area that is outside
    // of the screen, so the dialog is moved to its corner while the control is created
    auto& dialogArea{dialog->interfaceData->area};
    const auto previousArea{dialogArea};
    dialogArea = {0, 0, templateSize.x, templateSize.y};
    const bool shown{dialogApi.showControl(dialog, "DLG_MAP_TEXTS", name)};
    dialogArea = previousArea;

    if (!shown) {
        return result;
    }

    if (const auto textBox{dialogApi.findTextBox(dialog, name)}) {
        result.area = *textBox->vftable->getArea(textBox);
        // Format can not be longer than 31 characters, so the rest of tags is in the text
        for (const auto& part : {textBox->data->format.string, textBox->data->text.string}) {
            result.format += part ? part : "";
        }
    }

    dialogApi.hideControl(dialog, name);
    return result;
}

void loadMapTexts(game::CDialogInterf* dialog)
{
    texts.replay = readMapText(dialog, "TXT_REPLAY");
    texts.tile = readMapText(dialog, "TXT_TILE");
}

const MapTexts& mapTexts()
{
    return texts;
}

} // namespace hooks
