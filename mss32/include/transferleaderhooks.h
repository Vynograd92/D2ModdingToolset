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

#ifndef TRANSFERLEADERHOOKS_H
#define TRANSFERLEADERHOOKS_H

namespace game {
struct IMidgardObjectMap;
struct TransferredLeaderData;
} // namespace game

namespace hooks {

/** Must be called on the server thread before the next scenario of a campaign is loaded. */
void rememberLeaderMaxLevel(const game::IMidgardObjectMap* objectMap);

/**
 * The game changes number of skill points only if the transferred leader has unspent ones.
 * Otherwise he gets the points of the leader that was placed in the capital by the map author.
 * Also removes experience that the leader gained at the maximum level of the previous scenario.
 */
bool __fastcall transferLeaderHooked(game::TransferredLeaderData** thisptr,
                                     int /*%edx*/,
                                     game::IMidgardObjectMap* objectMap);

} // namespace hooks

#endif // TRANSFERLEADERHOOKS_H
