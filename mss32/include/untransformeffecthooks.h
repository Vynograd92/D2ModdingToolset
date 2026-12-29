/*
 * This file is part of the modding toolset for Disciples 2.
 * (https://github.com/VladimirMakeev/D2ModdingToolset)
 * Copyright (C) 2022 Stanislav Egorov.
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

#ifndef UNTRANSFORMEFFECTHOOKS_H
#define UNTRANSFORMEFFECTHOOKS_H

namespace game {
struct CBatAttackUntransformEffect;
struct IMidgardObjectMap;
struct BattleMsgData;
struct CMidgardID;
struct BattleAttackInfo;
struct CResultSender;
} // namespace game

namespace hooks {

void __fastcall untransformEffectAttackOnHitHooked(game::CBatAttackUntransformEffect* thisptr,
                                                   int /*%edx*/,
                                                   game::IMidgardObjectMap* objectMap,
                                                   game::BattleMsgData* battleMsgData,
                                                   game::CMidgardID* targetUnitId,
                                                   game::BattleAttackInfo** attackInfo);

/**
 * Remembers a unit that was untransformed by a script.
 * Players will see the effect after the call to showUntransformEffects.
 * @param[in] unitImplId id of the unit implementation before it was untransformed.
 */
void requestUntransformEffect(const game::CMidgardID& unitId, const game::CMidgardID& unitImplId);

/** Shows animations of the units untransformed by scripts to all players in battle. */
void showUntransformEffects(game::IMidgardObjectMap* objectMap,
                            game::BattleMsgData* battleMsgData,
                            game::CResultSender* resultSender);

void clearUntransformEffects();

} // namespace hooks

#endif // UNTRANSFORMEFFECTHOOKS_H
