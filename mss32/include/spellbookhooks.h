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

#ifndef SPELLBOOKHOOKS_H
#define SPELLBOOKHOOKS_H

#include "imagepointlist.h"

namespace game {
struct CDialogInterf;
struct CMidgardID;
struct CPhaseGame;

namespace SpellBookInterfApi {
struct CSpellBook;
}
} // namespace game

namespace hooks {

/** Shows costs with icons of mana and adds total of research and casting costs. */
void __stdcall showResearchSpellHooked(const game::CMidgardID* spellId,
                                       game::CPhaseGame* phaseGame,
                                       game::CDialogInterf* dialog);

/** Shows casting cost with icons of mana. */
void __stdcall showCastSpellHooked(void* spellInterf,
                                   const game::CMidgardID* spellId,
                                   game::CPhaseGame* phaseGame,
                                   game::CDialogInterf* dialog);

/** Shows how many times the spell was cast this turn. */
void __fastcall spellBookDrawListItemHooked(game::SpellBookInterfApi::CSpellBook* thisptr,
                                            int /*%edx*/,
                                            game::ImagePointList* contents,
                                            const game::CMqRect* lineArea,
                                            int index,
                                            bool selected);

} // namespace hooks

#endif // SPELLBOOKHOOKS_H
