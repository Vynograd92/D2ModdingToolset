/*
 * This file is part of the modding toolset for Disciples 2.
 * (https://github.com/VladimirMakeev/D2ModdingToolset)
 * Copyright (C) 2022 Stanislav Egorov.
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

#include "enclayoutstackhooks.h"
#include "borderedimg.h"
#include "dialoginterf.h"
#include "enclayoutcityhooks.h"
#include "gamereferencedata.h"
#include "gameutils.h"
#include "interfaceutils.h"
#include "midstack.h"
#include "midunit.h"
#include "objectcoordinates.h"
#include "originalfunctions.h"
#include "pictureinterf.h"
#include "stackinfo.h"
#include "textboxinterf.h"
#include "unitutils.h"
#include "unitxpbar.h"
#include "utils.h"
#include <fmt/format.h>
#include <string>

namespace hooks {

static std::string getXpKilledField(const game::IMidgardObjectMap* objectMap,
                                    const game::CMidStack* stack)
{
    return getNumberText(getGroupXpKilled(objectMap, &stack->group), false);
}

static void setTxtXpKilled(game::CDialogInterf* dialog,
                           const game::IMidgardObjectMap* objectMap,
                           const game::CMidStack* stack)
{
    if (!stack) {
        return;
    }

    using namespace game;

    static const char controlName[]{"TXT_XP_KILLED"};
    const auto& dialogApi{CDialogInterfApi::get()};

    if (!dialogApi.findControl(dialog, controlName)) {
        return;
    }

    auto textBox{dialogApi.findTextBox(dialog, controlName)};
    if (!textBox) {
        return;
    }

    std::string text{textBox->data->text.string};

    if (replace(text, "%XPKILL%", getXpKilledField(objectMap, stack))) {
        CTextBoxInterfApi::get().setString(textBox, text.c_str());
    }
}

/**
 * Shows the text in the control, adds it to the text of the fallback control
 * if the dialog does not have the first one.
 */
static void addStackInfo(game::CDialogInterf* dialog,
                         const char* controlName,
                         const char* fallbackName,
                         ReferenceText caption,
                         const std::string& value)
{
    using namespace game;

    const auto& dialogApi{CDialogInterfApi::get()};
    const bool hasControl{dialogApi.findControl(dialog, controlName) != nullptr};
    if (!hasControl && (value.empty() || !dialogApi.findControl(dialog, fallbackName))) {
        return;
    }

    const auto textBox{dialogApi.findTextBox(dialog, hasControl ? controlName : fallbackName)};
    if (!textBox) {
        return;
    }

    auto text{value.empty() ? std::string{}
                            : fmt::format("{:s}: {:s}", getReferenceText(caption), value)};
    if (!hasControl && textBox->data->text.string) {
        text = fmt::format("{:s}, {:s}", textBox->data->text.string, text);
    }

    CTextBoxInterfApi::get().setString(textBox, text.c_str());
}

static void addStackInfo(game::CDialogInterf* dialog,
                         const game::IMidgardObjectMap* objectMap,
                         const game::CMidStack* stack)
{
    using namespace game;

    const auto leader{static_cast<const CMidUnit*>(
        objectMap->vftable->findScenarioObjectById(objectMap, &stack->leaderId))};
    addStackInfo(dialog, "TXT_LIFE_TIME", "TXT_BATTLES", ReferenceText::LifeTime,
                 leader ? getLifeTimeText(objectMap, leader, leader->unitImpl) : "");
    addStackInfo(dialog, "TXT_ORDER", "TXT_RACE", ReferenceText::Order, getOrderText(stack));
}

/** Replaces portraits of units with the same ones that have experience bars. */
static void addXpBars(game::CDialogInterf* dialog,
                      const game::IMidgardObjectMap* objectMap,
                      const game::CMidStack* stack)
{
    using namespace game;

    // Stack that is not explored yet has a different window
    const auto& dialogApi{CDialogInterfApi::get()};
    if (!hasControl(dialog, "IMG_UNIT_1")
        || !isXpBarInDescriptionVisible(objectMap, stack->ownerId)) {
        return;
    }

    for (int position = 0; position < 6; ++position) {
        const auto unitId{CMidUnitGroupApi::get().getUnitIdByPosition(&stack->group, position)};
        const auto unit{*unitId != emptyId
                            ? static_cast<const CMidUnit*>(
                                  objectMap->vftable->findScenarioObjectById(objectMap, unitId))
                            : nullptr};
        if (!unit) {
            continue;
        }

        const auto pictureName{fmt::format("IMG_UNIT_{:d}", position + 1)};
        const auto picture{dialogApi.findPicture(dialog, pictureName.c_str())};
        const bool small{isUnitSmall(unit)};
        if (picture) {
            const auto face{addXpBar(objectMap, unit, createUnitFaceImage(unit, true))};
            // The game has already changed size of the picture to the size of the portrait
            const CMqPoint offset{};
            CPictureInterfApi::get().setImage(
                picture,
                createBorderedImage(face, small ? BorderType::UnitSmall : BorderType::UnitLarge),
                &offset);
        }

        if (!small) {
            ++position;
        }
    }
}

void __fastcall encLayoutStackUpdateHooked(game::CEncLayoutStack* thisptr,
                                           int /*%edx*/,
                                           const game::IMidgardObjectMap* objectMap,
                                           const game::CMidStack* stack,
                                           game::CDialogInterf* dialog)
{
    getOriginalFunctions().encLayoutStackUpdate(thisptr, objectMap, stack, dialog);

    setTxtXpKilled(thisptr->dialog, objectMap, stack);

    if (stack) {
        // Stack that is not explored yet has a different window
        addMapElementCoordinates(thisptr->dialog, "TXT_NAME", *stack);
        addMapElementCoordinates(thisptr->dialog, "TXT_INFO", *stack);
        addStackInfo(thisptr->dialog, objectMap, stack);
        addXpBars(thisptr->dialog, objectMap, stack);
    }
}

} // namespace hooks
