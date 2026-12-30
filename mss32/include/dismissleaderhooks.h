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

#ifndef DISMISSLEADERHOOKS_H
#define DISMISSLEADERHOOKS_H

namespace game {
struct CMidgardID;
struct IMidgardObjectMap;
struct CDDStackGroup;
struct IMidDropSource;
struct CMqPoint;
enum class DismissStatus : int;
} // namespace game

namespace hooks {

/** Allows to dismiss a lone leader outside of cities. Used by both client and server. */
game::DismissStatus __stdcall getDismissStatusHooked(const game::IMidgardObjectMap* objectMap,
                                                     const game::CMidgardID* groupId,
                                                     int unitIndex);

/** Leaves items of the leader dismissed outside of cities in a bag nearby. Used by server. */
bool __stdcall dismissLeaderHooked(game::IMidgardObjectMap* objectMap,
                                   const game::CMidgardID* stackId);

/** Allows to dismiss the leader in the window of a stack that is outside of cities. */
int __fastcall stackGroupGetDropResultHooked(game::CDDStackGroup* thisptr,
                                             int /*%edx*/,
                                             game::IMidDropSource* dropSource,
                                             const game::CMqPoint* mousePosition);

/** Closes the window when its leader is dismissed. */
void __fastcall stackGroupOnDismissConfirmedHooked(game::CDDStackGroup* thisptr,
                                                   int /*%edx*/,
                                                   int a2,
                                                   bool confirmed);

} // namespace hooks

#endif // DISMISSLEADERHOOKS_H
