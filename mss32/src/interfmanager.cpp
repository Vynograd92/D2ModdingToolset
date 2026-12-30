/*
 * This file is part of the modding toolset for Disciples 2.
 * (https://github.com/VladimirMakeev/D2ModdingToolset)
 * Copyright (C) 2020 Vladimir Makeev.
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

#include "interfmanager.h"
#include "version.h"
#include <array>

namespace game::CInterfManagerImplApi {

// clang-format off
static std::array<Api, 4> functions = {{
    // Akella
    Api{
        (Api::Get)0x530ae7,
        (Api::OnKeyPress)0x53d79d,
        (Api::OnMousePress)0x53d927,
        (Api::OnMouseMove)0x53d7f7,
        (Api::Draw)0x53da87,
    },
    // Russobit
    Api{
        (Api::Get)0x530ae7,
        (Api::OnKeyPress)0x53d79d,
        (Api::OnMousePress)0x53d927,
        (Api::OnMouseMove)0x53d7f7,
        (Api::Draw)0x53da87,
    },
    // Gog
    Api{
        (Api::Get)0x530014,
        (Api::OnKeyPress)0x53ce49,
        (Api::OnMousePress)0x53cfd3,
        (Api::OnMouseMove)0x53cea3,
        (Api::Draw)0x53d133,
    },
    // Scenario Editor
    Api{
        (Api::Get)0x48bce2,
        (Api::OnKeyPress)nullptr,
        (Api::OnMousePress)nullptr,
        (Api::OnMouseMove)nullptr,
        (Api::Draw)nullptr,
    },
}};
// clang-format on

Api& get()
{
    return functions[static_cast<int>(hooks::gameVersion())];
}

} // namespace game::CInterfManagerImplApi
