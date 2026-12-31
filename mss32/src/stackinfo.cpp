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

#include "stackinfo.h"
#include "game.h"
#include "gamereferencedata.h"
#include "gameutils.h"
#include "midstack.h"
#include "midunit.h"
#include "ordercat.h"
#include "scenarioinfo.h"
#include "settings.h"
#include "ussummon.h"
#include <algorithm>
#include <fmt/format.h>

namespace hooks {

static bool isInfoVisible(Settings::StackInfo setting, const game::CMidgardID& ownerId)
{
    return setting == Settings::StackInfo::All
           || (setting == Settings::StackInfo::Own && isClientPlayer(ownerId));
}

std::string getLifeTimeText(const game::IMidgardObjectMap* objectMap,
                            const game::CMidUnit* unit,
                            const game::IUsUnit* unitImpl)
{
    using namespace game;

    const auto setting{gameSettings().showSummonLifeTime};
    const auto castToSummon{gameFunctions().castUnitImplToSummon};
    if (setting == Settings::StackInfo::None || !castToSummon || !unitImpl) {
        return {};
    }

    const auto summon{castToSummon(unitImpl)};
    if (!summon) {
        return {};
    }

    const int lifeTime{summon->vftable->getLifeTime(summon)};
    if (!unit || !objectMap) {
        return std::to_string(lifeTime);
    }

    // The same condition is used by the game to remove the stack, units of other stacks are not
    // removed: for example, those that are summoned in battle
    const auto stack{getStackByUnitId(objectMap, &unit->id)};
    const auto scenarioInfo{getScenarioInfo(objectMap)};
    if (!stack || stack->leaderId != unit->id || !scenarioInfo
        || !isInfoVisible(setting, stack->ownerId)) {
        return {};
    }

    const int turnsLeft{unit->creation + lifeTime - scenarioInfo->currentTurn};
    return fmt::format("{:d}/{:d}", (std::max)(turnsLeft, 0), lifeTime);
}

std::string getOrderText(const game::CMidStack* stack)
{
    using namespace game;
    using Text = ReferenceText;

    if (!stack || !isInfoVisible(gameSettings().showStackOrder, stack->ownerId)) {
        return {};
    }

    switch (stack->order.id) {
    case OrderId::Normal:
        return getReferenceText(Text::OrderNormal);
    case OrderId::Stand:
        return getReferenceText(Text::OrderStand);
    case OrderId::Guard:
        return getReferenceText(Text::OrderGuard);
    case OrderId::AttackStack:
        return getReferenceText(Text::OrderAttackStack);
    case OrderId::DefendStack:
        return getReferenceText(Text::OrderDefendStack);
    case OrderId::SecureCity:
        return getReferenceText(Text::OrderSecureCity);
    case OrderId::Roam:
        return getReferenceText(Text::OrderRoam);
    case OrderId::MoveToLocation:
        return getReferenceText(Text::OrderMoveToLocation);
    case OrderId::DefendLocation:
        return getReferenceText(Text::OrderDefendLocation);
    case OrderId::Bezerk:
        return getReferenceText(Text::OrderBezerk);
    case OrderId::Assist:
        return getReferenceText(Text::OrderAssist);
    case OrderId::Steal:
        return getReferenceText(Text::OrderSteal);
    case OrderId::DefendCity:
        return getReferenceText(Text::OrderDefendCity);
    default:
        return {};
    }
}

} // namespace hooks
