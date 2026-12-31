/*
 * This file is part of the modding toolset for Disciples 2.
 * (https://github.com/Rapthos/Experimental-version)
 * Copyright (C) 2026 Rapthos.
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

#ifndef VISITORCREATEBAG_H
#define VISITORCREATEBAG_H

#include "d2assert.h"
#include "mqpoint.h"
#include "visitors.h"

namespace game {

struct CVisitorCreateBag : public CScenarioVisitor
{
    CMqPoint position;
    int flags;
};

assert_size(CVisitorCreateBag, 20);
assert_offset(CVisitorCreateBag, position, 8);
assert_offset(CVisitorCreateBag, flags, 16);

namespace CVisitorCreateBagApi {

struct Api
{
    using CanApply = bool(__thiscall*)(const CVisitorCreateBag* thisptr);
    CanApply canApply;

    using Apply = bool(__thiscall*)(const CVisitorCreateBag* thisptr);
    Apply apply;
};

Api& get();

} // namespace CVisitorCreateBagApi

} // namespace game

#endif // VISITORCREATEBAG_H
