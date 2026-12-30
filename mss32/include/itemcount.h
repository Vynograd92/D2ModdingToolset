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

#ifndef ITEMCOUNT_H
#define ITEMCOUNT_H

#include "d2assert.h"
#include "midgardid.h"
#include <cstddef>

namespace game {

/** Item type and number of such items. */
struct ItemCountEntry
{
    CMidgardID itemId;
    int count;
    char unknown[12];
};

assert_size(ItemCountEntry, 20);
assert_offset(ItemCountEntry, count, 4);

struct CItemCountData
{
    ItemCountEntry* bgn;
    ItemCountEntry* end;
};

/** Groups items by their type. */
struct CItemCount
{
    void* vftable;
    CItemCountData* data;
};

assert_offset(CItemCount, data, 4);

namespace CItemCountApi {

struct Api
{
    using RemoveAt = void*(__thiscall*)(CItemCount* thisptr, int index);
    RemoveAt removeAt;
};

Api& get();

} // namespace CItemCountApi

} // namespace game

#endif // ITEMCOUNT_H
