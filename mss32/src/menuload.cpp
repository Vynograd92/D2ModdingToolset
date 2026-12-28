/*
 * This file is part of the modding toolset for Disciples 2.
 * (https://github.com/VladimirMakeev/D2ModdingToolset)
 * Copyright (C) 2022 Vladimir Makeev.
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

#include "menuload.h"
#include "version.h"
#include <array>

namespace game::CMenuLoadApi {

// clang-format off
static std::array<Api, 3> functions = {{
    // Akella
    Api{
        (Api::ButtonCallback)0x4e0134,
        (Api::CreateHostPlayer)0x4e0ef9,
        (Api::CreateServer)0x4e0a8c,
        (CMenuLoadVftable::CreateScensCatalog)0x4dfc79,
        (Api::ListBoxUpdateCallback)0x4dfebe,
        (Api::SetupGameCatalog)0x4dfbe1,
        (const void*)0x6de11c,
        (const void*)0x6ddce4,
        (const void*)0x6dddac,
        (CMenuLoadVftable::CreateScensCatalog)0x4e1011,
    },
    // Russobit
    Api{
        (Api::ButtonCallback)0x4e0134,
        (Api::CreateHostPlayer)0x4e0ef9,
        (Api::CreateServer)0x4e0a8c,
        (CMenuLoadVftable::CreateScensCatalog)0x4dfc79,
        (Api::ListBoxUpdateCallback)0x4dfebe,
        (Api::SetupGameCatalog)0x4dfbe1,
        (const void*)0x6de11c,
        (const void*)0x6ddce4,
        (const void*)0x6dddac,
        (CMenuLoadVftable::CreateScensCatalog)0x4e1011,
    },
    // Gog
    Api{
        (Api::ButtonCallback)0x4df7b0,
        (Api::CreateHostPlayer)0x4e0575,
        (Api::CreateServer)0x4e0108,
        (CMenuLoadVftable::CreateScensCatalog)0x4df2f5,
        (Api::ListBoxUpdateCallback)0x4df53a,
        (Api::SetupGameCatalog)0x4df25d,
        (const void*)0x6dc0bc,
        (const void*)0x6dbc84,
        (const void*)0x6dbd4c,
        (CMenuLoadVftable::CreateScensCatalog)0x4e06a9,
    },
}};
// clang-format on

Api& get()
{
    return functions[static_cast<int>(hooks::gameVersion())];
}

} // namespace game::CMenuLoadApi
