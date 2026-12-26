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

#ifndef EFFECTBATTLE_H
#define EFFECTBATTLE_H

#include "d2assert.h"
#include "midgardid.h"

namespace game {

struct IEventEffect;

/** Event effect that starts a battle. */
struct CEffectBattle
{
    const void* vftable;
    CMidgardID attackerStackId;
    CMidgardID defenderId; /**< Stack, fortification or ruin. */
    bool swapSides; /**< Meaning assumed: defender attacks first. */
    bool duel;
    char padding[2];
};

assert_size(CEffectBattle, 16);

/** Returns true if specified effect is CEffectBattle. */
bool isEffectBattle(const IEventEffect* effect);

} // namespace game

#endif // EFFECTBATTLE_H
