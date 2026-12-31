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

#ifndef MIDANIM2SPELL_H
#define MIDANIM2SPELL_H

#include "midanim2base.h"

namespace game {

struct CMidAnim2System;
struct CMidgardID;
struct CMqPoint;

/** Animation of a spell on the strategic map. */
struct CMidAnim2Spell : public CMidAnim2Base
{
    int* frames;
    void* spellData;
};

assert_size(CMidAnim2Spell, 16);

namespace CMidAnim2SpellApi {

struct Api
{
    /** Shows images of the spell on the map, returns nullptr in case of error. */
    using Create = CMidAnim2Spell*(__stdcall*)(const CMidgardID* spellId,
                                               const CMqPoint* mapPosition,
                                               CMidAnim2System* animSystem);
    Create create;

    /** Does not free memory of the object. */
    using Destructor = void(__thiscall*)(CMidAnim2Spell* thisptr);
    Destructor destructor;
};

Api& get();

} // namespace CMidAnim2SpellApi

} // namespace game

#endif // MIDANIM2SPELL_H
