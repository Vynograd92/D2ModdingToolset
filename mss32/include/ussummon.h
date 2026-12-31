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

#ifndef USSUMMON_H
#define USSUMMON_H

#include "usunitextension.h"

namespace game {

struct IUsSummonVftable;

/** Unit that is summoned by a spell. */
struct IUsSummon : public IUsUnitExtensionT<IUsSummonVftable>
{ };

struct IUsSummonVftable : public IUsUnitExtensionVftable
{
    /** Returns number of group positions the unit takes: 1 or 2. */
    using GetPositionsCount = int(__thiscall*)(const IUsSummon* thisptr);
    GetPositionsCount getPositionsCount;

    /** Returns number of turns the unit lives, LIFE_TIME in GUnits.dbf. */
    using GetLifeTime = int(__thiscall*)(const IUsSummon* thisptr);
    GetLifeTime getLifeTime;
};

assert_vftable_size(IUsSummonVftable, 3);

} // namespace game

#endif // USSUMMON_H
