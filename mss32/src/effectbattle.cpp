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

#include "effectbattle.h"
#include "version.h"
#include <array>

namespace game {

// clang-format off
static const std::array<const void*, 3> vftables = {{
    // Akella
    (const void*)0x6d0a5c,
    // Russobit
    (const void*)0x6d0a5c,
    // Gog
    (const void*)0x6ce9fc,
}};
// clang-format on

bool isEffectBattle(const IEventEffect* effect)
{
    if (!effect) {
        return false;
    }

    const auto* battle = reinterpret_cast<const CEffectBattle*>(effect);
    return battle->vftable == vftables[static_cast<int>(hooks::gameVersion())];
}

} // namespace game
