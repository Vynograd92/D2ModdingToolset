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

#include "midtaskopeninterf.h"
#include "version.h"
#include <array>

namespace game::CMidTaskOpenInterfApi {

// clang-format off
static std::array<Api, 4> functions = {{
    // Akella
    Api{
        (Api::Constructor)0x492b19,
        (Api::Constructor)0x4870b5,
        (Api::Constructor)0x492c3b,
    },
    // Russobit
    Api{
        (Api::Constructor)0x492b19,
        (Api::Constructor)0x4870b5,
        (Api::Constructor)0x492c3b,
    },
    // Gog
    Api{
        (Api::Constructor)0x4925cf,
        (Api::Constructor)0x486c8e,
        (Api::Constructor)0x4926f1,
    },
    // Scenario Editor
    Api{
        (Api::Constructor)nullptr,
        (Api::Constructor)nullptr,
        (Api::Constructor)nullptr,
    },
}};
// clang-format on

Api& get()
{
    return functions[static_cast<int>(hooks::gameVersion())];
}

} // namespace game::CMidTaskOpenInterfApi
