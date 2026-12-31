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

#ifndef UNITXPBAR_H
#define UNITXPBAR_H

namespace game {
struct CMidgardID;
struct CMidUnit;
struct IMidgardObjectMap;
struct IMqImage2;
} // namespace game

namespace hooks {

/** Returns true if experience of units should be shown in descriptions of stacks and cities. */
bool isXpBarInDescriptionVisible(const game::IMidgardObjectMap* objectMap,
                                 const game::CMidgardID& ownerId);

/** Returns portrait with experience bar or the same portrait if the unit can not gain it. */
game::IMqImage2* addXpBar(const game::IMidgardObjectMap* objectMap,
                          const game::CMidUnit* unit,
                          game::IMqImage2* portrait);

/** Adds experience bar to the portrait of the unit. */
game::IMqImage2* __stdcall createUnitPortraitHooked(const game::IMidgardObjectMap* objectMap,
                                                    const game::CMidgardID* unitId,
                                                    int leftSide);

} // namespace hooks

#endif // UNITXPBAR_H
