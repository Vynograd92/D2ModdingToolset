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

#ifndef VISITORCREATEBAGHOOKS_H
#define VISITORCREATEBAGHOOKS_H

namespace game {
struct CVisitorCreateBag;
struct CMqPoint;
struct CPhaseGame;
struct CMidgardID;

}

namespace hooks {

bool __fastcall CVisitorCreateBagCanApplyHooked(game::CVisitorCreateBag* thisptr, void* /*edx*/);

bool _stdcall canPickupDropBagAtPositionHooked(game::CPhaseGame* phaseGame,
                                               const game::CMqPoint* mapPosition,
                                               bool dropBag,
                                               const game::CMidgardID* stackId);

} // namespace hooks

#endif // VISITORCREATEBAGHOOKS_H
