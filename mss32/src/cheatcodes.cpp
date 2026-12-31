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

#include "cheatcodes.h"
#include "version.h"
#include <array>

namespace game::CheatCodesApi {

// clang-format off
static std::array<Api, 4> functions = {{
    // Akella
    Api{
        (Api::IsCheatCode)0x4303ca,
        (Api::ApplyCheatCode)0x430567,
        (Api::RuinAddVisitor)0x5e908d,
        (Api::IsSpySentTo)0x5e59a5,
        (Api::GetRodPlacementCost)0x5886ab,
        (Api::GetStackMovementPoints)0x5ee375,
        (Api::SendChatMessage)0x4bb7b1,
    },
    // Russobit
    Api{
        (Api::IsCheatCode)0x4303ca,
        (Api::ApplyCheatCode)0x430567,
        (Api::RuinAddVisitor)0x5e908d,
        (Api::IsSpySentTo)0x5e59a5,
        (Api::GetRodPlacementCost)0x5886ab,
        (Api::GetStackMovementPoints)0x5ee375,
        (Api::SendChatMessage)0x4bb7b1,
    },
    // Gog
    Api{
        (Api::IsCheatCode)0x42fe8f,
        (Api::ApplyCheatCode)0x43002c,
        (Api::RuinAddVisitor)0x5e7d8c,
        (Api::IsSpySentTo)0x5e46c2,
        (Api::GetRodPlacementCost)0x587851,
        (Api::GetStackMovementPoints)0x5ed035,
        (Api::SendChatMessage)0x4bae09,
    },
    // Scenario Editor
    Api{
        (Api::IsCheatCode)nullptr,
        (Api::ApplyCheatCode)nullptr,
        (Api::RuinAddVisitor)nullptr,
        (Api::IsSpySentTo)nullptr,
        (Api::GetRodPlacementCost)nullptr,
        (Api::GetStackMovementPoints)nullptr,
        (Api::SendChatMessage)nullptr,
    },
}};
// clang-format on

Api& get()
{
    return functions[static_cast<int>(hooks::gameVersion())];
}

} // namespace game::CheatCodesApi
