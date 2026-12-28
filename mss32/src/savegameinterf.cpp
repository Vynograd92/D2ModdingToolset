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

#include "savegameinterf.h"
#include "version.h"
#include <array>

namespace game::CSaveGameInterfApi {

// clang-format off
static std::array<Api, 3> functions = {{
    // Akella
    Api{
        (Api::Constructor)0x4c3c2e,
        (Api::CreateCatalog)0x4c3f77,
        (Api::ButtonCallback)0x4c41eb,
        (Api::ButtonCallback)0x4c4a70,
        (Api::ListBoxUpdateCallback)0x4c4dfd,
        (Api::IsSaveReadOnly)0x4c49a9,
        (Api::SendSaveGameMsg)0x40639b,
    },
    // Russobit
    Api{
        (Api::Constructor)0x4c3c2e,
        (Api::CreateCatalog)0x4c3f77,
        (Api::ButtonCallback)0x4c41eb,
        (Api::ButtonCallback)0x4c4a70,
        (Api::ListBoxUpdateCallback)0x4c4dfd,
        (Api::IsSaveReadOnly)0x4c49a9,
        (Api::SendSaveGameMsg)0x40639b,
    },
    // Gog
    Api{
        (Api::Constructor)0x4c3287,
        (Api::CreateCatalog)0x4c35d0,
        (Api::ButtonCallback)0x4c3844,
        (Api::ButtonCallback)0x4c40c9,
        (Api::ListBoxUpdateCallback)0x4c4456,
        (Api::IsSaveReadOnly)0x4c4002,
        (Api::SendSaveGameMsg)0x406027,
    },
}};
// clang-format on

Api& get()
{
    return functions[static_cast<int>(hooks::gameVersion())];
}

} // namespace game::CSaveGameInterfApi
