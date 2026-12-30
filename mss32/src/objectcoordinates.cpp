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

#include "objectcoordinates.h"
#include "dialoginterf.h"
#include "dynamiccast.h"
#include "enclayout.h"
#include "encparam.h"
#include "mapelement.h"
#include "midgardobjectmap.h"
#include "midsite.h"
#include "originalfunctions.h"
#include "textboxinterf.h"
#include "usersettings.h"
#include <algorithm>
#include <fmt/format.h>
#include <string>

namespace hooks {

/** Line breaks are stored as characters or as escape sequences. */
static std::size_t getFirstLineEnd(const std::string& text)
{
    return (std::min)({text.find('\n'), text.find("\\n"), text.size()});
}

void addMapElementCoordinates(game::CDialogInterf* dialog,
                              const char* textBoxName,
                              const game::IMapElement& mapElement,
                              const char* objectName)
{
    using namespace game;

    if (!userSettings().map.objectCoordinates || !dialog) {
        return;
    }

    const auto& dialogApi{CDialogInterfApi::get()};
    if (!dialogApi.findControl(dialog, textBoxName)) {
        return;
    }

    auto textBox{dialogApi.findTextBox(dialog, textBoxName)};
    if (!textBox || !textBox->data || !textBox->data->text.string) {
        return;
    }

    std::string text{textBox->data->text.string};
    const auto coordinates{
        fmt::format("({:d}, {:d})", mapElement.position.x, mapElement.position.y)};
    if (text.find(coordinates) != std::string::npos) {
        // Text was not changed since the last update
        return;
    }

    const std::string name{objectName ? objectName : ""};
    const auto position{name.empty() ? std::string::npos : text.find(name)};
    if (position != std::string::npos) {
        text.insert(position + name.size(), " " + coordinates);
    } else {
        // The first line is a title, the rest of the text can be too long to be shown completely
        text.insert(getFirstLineEnd(text), " " + coordinates);
    }

    CTextBoxInterfApi::get().setString(textBox, text.c_str());
}

game::IEncLayout* __stdcall createEncLayoutHooked(game::CInterface* parent,
                                                  const game::CMqRect* area,
                                                  game::IEncParam* encParam,
                                                  const game::IMidgardObjectMap* objectMap)
{
    using namespace game;

    auto layout{getOriginalFunctions().createEncLayout(parent, area, encParam, objectMap)};
    if (!userSettings().map.objectCoordinates || !layout || !encParam->vftable->hasId(encParam)) {
        return layout;
    }

    const CMidgardID objectId{*encParam->vftable->getId(encParam)};

    switch (CMidgardIDApi::get().getType(&objectId)) {
    case IdType::Landmark:
    case IdType::Bag:
    case IdType::Site:
    case IdType::Tomb:
    case IdType::Rod:
    case IdType::Crystal:
        break;
    default:
        // Stacks, cities and ruins add their positions each time the window is updated.
        // Other objects are not on the map.
        return layout;
    }

    const auto& rtti{RttiApi::rtti()};
    const auto& dynamicCast{RttiApi::get().dynamicCast};

    auto object{objectMap->vftable->findScenarioObjectById(objectMap, &objectId)};
    if (!object) {
        return layout;
    }

    auto mapElement{(const IMapElement*)dynamicCast(object, 0, rtti.IMidScenarioObjectType,
                                                    rtti.IMapElementType, 0)};
    if (!mapElement) {
        return layout;
    }

    auto site{
        (const CMidSite*)dynamicCast(object, 0, rtti.IMidScenarioObjectType, rtti.CMidSiteType, 0)};

    addMapElementCoordinates(layout->dialog, "TXT_INFO", *mapElement,
                             site ? site->title.string : nullptr);
    return layout;
}

} // namespace hooks
