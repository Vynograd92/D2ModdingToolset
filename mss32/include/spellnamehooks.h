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

#ifndef SPELLNAMEHOOKS_H
#define SPELLNAMEHOOKS_H

namespace game {
struct CMidAnim2Spell;
struct CMidAnim2System;
struct CMidgardID;
struct CMqPoint;
} // namespace game

namespace hooks {

/** Shows name of the spell on the strategic map while its animation is played. */
game::CMidAnim2Spell* __stdcall createSpellAnimHooked(const game::CMidgardID* spellId,
                                                      const game::CMqPoint* mapPosition,
                                                      game::CMidAnim2System* animSystem);

void __fastcall spellAnimDtorHooked(game::CMidAnim2Spell* thisptr, int /*%edx*/);

} // namespace hooks

#endif // SPELLNAMEHOOKS_H
