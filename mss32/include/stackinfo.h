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

#ifndef STACKINFO_H
#define STACKINFO_H

#include <string>

namespace game {
struct CMidStack;
struct CMidUnit;
struct IMidgardObjectMap;
struct IUsUnit;
} // namespace game

namespace hooks {

/**
 * Returns how many turns are left and life time of the summoned unit, for example '8/13'.
 * Only life time is returned if the unit is not placed on the map.
 * Returns empty string if the unit lives forever or the player should not know it.
 */
std::string getLifeTimeText(const game::IMidgardObjectMap* objectMap,
                            const game::CMidUnit* unit,
                            const game::IUsUnit* unitImpl);

/** Returns name of the order or empty string if the player should not know it. */
std::string getOrderText(const game::CMidStack* stack);

} // namespace hooks

#endif // STACKINFO_H
