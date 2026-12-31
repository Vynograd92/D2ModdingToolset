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

#include "midanim2spell.h"
#include "version.h"
#include <array>

namespace game::CMidAnim2SpellApi {

// clang-format off
static std::array<Api, 4> functions = {{
    // Akella
    Api{
        (Api::Create)0x4f5d2e,
        (Api::Destructor)0x4f5e76,
    },
    // Russobit
    Api{
        (Api::Create)0x4f5d2e,
        (Api::Destructor)0x4f5e76,
    },
    // Gog
    Api{
        (Api::Create)0x4f5136,
        (Api::Destructor)0x4f527e,
    },
    // Scenario Editor
    Api{
        (Api::Create)nullptr,
        (Api::Destructor)nullptr,
    },
}};
// clang-format on

Api& get()
{
    return functions[static_cast<int>(hooks::gameVersion())];
}

} // namespace game::CMidAnim2SpellApi
