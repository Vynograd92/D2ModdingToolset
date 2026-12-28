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

#ifndef STACKCREATIONHOOKS_H
#define STACKCREATIONHOOKS_H

namespace game {
struct IMqImage2;
struct LRaceCategory;
} // namespace game

namespace hooks {

/**
 * The game searches for a separate image G000UU9997CREA8 when stack of the elves is created,
 * but it was never added to game resources. Animation without an image ends immediately
 * and does not play its sound. Uses image of the other races when there is no separate one.
 */
game::IMqImage2* __stdcall getStackCreationImageHooked(const game::LRaceCategory* race);

} // namespace hooks

#endif // STACKCREATIONHOOKS_H
