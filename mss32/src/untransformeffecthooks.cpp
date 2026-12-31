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

#include "untransformeffecthooks.h"
#include "batattackuntransformeffect.h"
#include "batlogic.h"
#include "battleattackinfo.h"
#include "battlemsgdata.h"
#include "game.h"
#include "midunit.h"
#include "unitutils.h"
#include "ussoldier.h"
#include "usunit.h"
#include "visitors.h"
#include "battleloginterf.h"
#include "gameutils.h"
#include "midplayer.h"
#include "fmt/format.h"

namespace hooks {

struct UntransformEffect
{
    game::CMidgardID unitId;
    game::CMidgardID unitImplId;
};

/** Accessed only by the battle logic of the server. */
static std::vector<UntransformEffect> pendingEffects;
/** Effect being shown for a unit that has already been untransformed by a script. */
static const UntransformEffect* currentEffect{};

void __fastcall untransformEffectAttackOnHitHooked(game::CBatAttackUntransformEffect* thisptr,
                                                   int /*%edx*/,
                                                   game::IMidgardObjectMap* objectMap,
                                                   game::BattleMsgData* battleMsgData,
                                                   game::CMidgardID* targetUnitId,
                                                   game::BattleAttackInfo** attackInfo)
{
    using namespace game;

    if (currentEffect && currentEffect->unitId == *targetUnitId) {
        BattleAttackUnitInfo info{};
        info.unitId = currentEffect->unitId;
        info.unitImplId = currentEffect->unitImplId;
        BattleAttackInfoApi::get().addUnitInfo(&(*attackInfo)->unitsInfo, &info);
        return;
    }

    const auto& fn = gameFunctions();
    const auto& battle = BattleMsgDataApi::get();

    const char* BLUE = "\\c000;000;255;";
    const char* RED = "\\c255;000;000;";
    const char* BLACK = "\\c000;000;000;";

    auto colorUnit = [&](const CMidgardID* id, const CMidUnit* unit,
                         const char* fallback) -> std::string {
        const char* name = unit ? getUnitName(unit) : nullptr;
        if (!name)
            return fmt::format("{}{}{}", BLACK, fallback, BLACK);

        const char* color = battle.isUnitAttacker(battleMsgData, id) ? BLUE : RED;
        return fmt::format("{}{}{}", color, name, BLACK);
    };

    const CMidUnit* targetUnit = fn.findUnitById(objectMap, targetUnitId);
    const CMidgardID targetUnitImplId{targetUnit->unitImpl->id};

    int currHp = targetUnit->currentHp;

    const auto targetSoldier = fn.castUnitImplToSoldier(targetUnit->unitImpl);
    bool prevAttackTwice = targetSoldier && targetSoldier->vftable->getAttackTwice(targetSoldier);

    const auto& visitors = VisitorApi::get();
    visitors.undoTransformUnit(targetUnitId, objectMap, 1);

    updateAttackCountAfterTransformation(battleMsgData, targetUnit, prevAttackTwice);

    BattleAttackUnitInfo info{};
    info.unitId = *targetUnitId;
    info.unitImplId = targetUnitImplId;
    BattleAttackInfoApi::get().addUnitInfo(&(*attackInfo)->unitsInfo, &info);

    battle.removeTransformStatuses(targetUnitId, battleMsgData);

    if (targetUnit->keepHp) {
        visitors.changeUnitHp(targetUnitId, (currHp - targetUnit->currentHp), objectMap, true);
        battle.setUnitHp(battleMsgData, targetUnitId, currHp);
    } else
        battle.setUnitHp(battleMsgData, targetUnitId, targetUnit->currentHp);

    const CMidPlayer* player = getPlayerByUnitId(objectMap, targetUnitId);
    std::string msg = fmt::format("\"{}\" ���������������� �������",
                                  colorUnit(targetUnitId, targetUnit, "(����������� ����)"));
    addBattleLogLine(player->id, msg);
}

void requestUntransformEffect(const game::CMidgardID& unitId, const game::CMidgardID& unitImplId)
{
    pendingEffects.push_back({unitId, unitImplId});
}

void showUntransformEffects(game::IMidgardObjectMap* objectMap,
                            game::BattleMsgData* battleMsgData,
                            game::CResultSender* resultSender)
{
    using namespace game;

    if (pendingEffects.empty())
        return;

    const auto& fn = gameFunctions();
    const auto& battle = BattleMsgDataApi::get();

    std::vector<UntransformEffect> effects;
    effects.swap(pendingEffects);

    for (const auto& effect : effects) {
        CMidgardID unitId{effect.unitId};

        if (!battle.getUnitInfoById(battleMsgData, &unitId)
            || battle.getUnitStatus(battleMsgData, &unitId, BattleStatus::Dead)
            || battle.getUnitStatus(battleMsgData, &unitId, BattleStatus::Retreated)
            || battle.getUnitStatus(battleMsgData, &unitId, BattleStatus::Hidden)) {
            continue;
        }

        // Script could transform the unit again
        const CMidUnit* unit = fn.findUnitById(objectMap, &unitId);
        if (!unit || unit->transformed)
            continue;

        // The game creates and sends the message, attack hook does not change the unit
        currentEffect = &effect;
        CBatLogicApi::get().applyCBatAttackUntransformEffect(objectMap, &unitId, battleMsgData,
                                                             resultSender, 1);
        currentEffect = nullptr;
    }
}

void clearUntransformEffects()
{
    pendingEffects.clear();
}

} // namespace hooks
