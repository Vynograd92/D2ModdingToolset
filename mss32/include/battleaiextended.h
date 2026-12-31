/*
 * This file is part of the modding toolset for Disciples 2.
 * (https://github.com/Rapthos/Experimental-version/)
 * Copyright (C) 2027 Rapthos.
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

#ifndef BATTLEAIEXTENDED_H
#define BATTLEAIEXTENDED_H

#include "d2pair.h"
#include "d2set.h"
#include "idlist.h"
#include <vector>

namespace game {
struct CMidgardID;
struct BattleMsgData;
struct IMidgardObjectMap;
struct PossibleTargets;

enum class BattleAction : int;
} // namespace game


namespace hooks { 
	char aiChooseBattleActionReversed(const game::IMidgardObjectMap* objectMap,
                                  game::BattleMsgData* battleMsgData,
                                  const game::CMidgardID* unitId,
                                  const game::Set<game::BattleAction>* possibleActions,
                                  const game::PossibleTargets* possibleTargets,
                                  game::BattleAction* battleAction,
                                  game::CMidgardID* targetUnitId,
                                  game::CMidgardID* attackerUnitId);
}

#endif // BATTLEAIEXTENDED_H
