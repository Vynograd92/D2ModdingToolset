/*
 * This file is part of the modding toolset for Disciples 2.
 * (https://github.com/VladimirMakeev/D2ModdingToolset)
 * Copyright (C) 2021 Vladimir Makeev.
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

#ifndef ENCPARAM_H
#define ENCPARAM_H

namespace game {

struct CMidgardID;
struct IEncParamVftable;

/** Interface for ingame encyclopedia parameters. */
struct IEncParam
{
    IEncParamVftable* vftable;
};

struct IEncParamVftable
{
    using Destructor = void(__thiscall*)(IEncParam* thisptr, char flags);
    Destructor destructor;

    using GetType = int(__thiscall*)(const IEncParam* thisptr);
    GetType getType;

    /** Returns true if parameters describe an object with id. */
    using HasId = bool(__thiscall*)(const IEncParam* thisptr);
    HasId hasId;

    using GetId = const CMidgardID*(__thiscall*)(const IEncParam* thisptr);
    GetId getId;
};

} // namespace game

#endif // ENCPARAM_H
