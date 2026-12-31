/*
 * This file is part of the modding toolset for Disciples 2.
 * (https://github.com/VladimirMakeev/D2ModdingToolset)
 * Copyright (C) 2026 vynograd92.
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

#include "cheathooks.h"
#include "chatinterf.h"
#include "cheatcodes.h"
#include "currency.h"
#include "dialoginterf.h"
#include "editboxinterf.h"
#include "gameutils.h"
#include "midgard.h"
#include "midgardobjectmap.h"
#include "midgardscenariomap.h"
#include "midplayer.h"
#include "midscenvariables.h"
#include "midserverlogic.h"
#include "midstack.h"
#include "originalfunctions.h"
#include "phasegame.h"
#include "racetype.h"
#include "utils.h"
#include "visitors.h"
#include <cstring>
#include <spdlog/spdlog.h>
#include <string>
#include <utility>
#include <vector>

namespace hooks {

/**
 * Nickname of the author of the code and the song "Cryogen" by Muse.
 * Cheat codes of the game are names of songs too.
 */
static constexpr char cryogenCode[] = "cryogen";
static constexpr char showVariablesCode[] = "showvariables";

struct CryogenState
{
    /** Only compared with the current server logic, never dereferenced. */
    const game::CMidServerLogic* serverLogic{};
    game::CMidgardID playerId{};
};

static CryogenState cryogen;

static bool isCode(const char* text, const char* code)
{
    // The game ignores case too
    return text && !_stricmp(text, code);
}

bool isCryogenActive(const game::CMidgardID* playerId)
{
    return cryogen.serverLogic && playerId && *playerId == cryogen.playerId
           && getServerLogic() == cryogen.serverLogic;
}

void resetCryogen()
{
    cryogen = {};
}

static void exploreRuins(game::IMidgardObjectMap* objectMap, const game::CMidgardID* playerId)
{
    using namespace game;

    std::vector<CMidgardID> ruins;
    forEachScenarioObject(objectMap, IdType::Ruin,
                          [&ruins](const IMidScenarioObject* obj) { ruins.push_back(obj->id); });

    for (const auto& ruinId : ruins) {
        CheatCodesApi::get().ruinAddVisitor(&ruinId, playerId, objectMap, 1);
    }
}

static bool applyCryogen(game::CMidServerLogic* serverLogic, const game::CMidgardID* playerId)
{
    using namespace game;

    const auto applyOriginal = getOriginalFunctions().applyCheatCode;

    // Maximum of gold and mana
    applyOriginal(serverLogic, "moneyfornothing", playerId);
    // No fog of war
    applyOriginal(serverLogic, "herecomesthesun", playerId);
    // Spies in the lands of all players
    applyOriginal(serverLogic, "allalongthewatchtower", playerId);

    exploreRuins(CMidServerLogicApi::get().getObjectMap(serverLogic), playerId);

    cryogen.serverLogic = serverLogic;
    cryogen.playerId = *playerId;

    // Restores movement points, see cryogenBeforeSendObjectsChanges
    serverLogic->IMidMsgSender::vftable->sendObjectsChanges(serverLogic);

    spdlog::info("Cheat code '{:s}' is activated", cryogenCode);
    return true;
}

void cryogenOnTurnStart(game::CMidServerLogic* serverLogic, const game::CMidgardID* playerId)
{
    if (isCryogenActive(playerId) && serverLogic == cryogen.serverLogic) {
        getOriginalFunctions().applyCheatCode(serverLogic, "herecomesthesun", playerId);
    }
}

void cryogenBeforeSendObjectsChanges(game::CMidServerLogic* serverLogic)
{
    using namespace game;

    if (!cryogen.serverLogic || serverLogic != cryogen.serverLogic) {
        return;
    }

    const auto& logicApi = CMidServerLogicApi::get();
    if (!logicApi.isCurrentPlayer(serverLogic, &cryogen.playerId)) {
        return;
    }

    IMidgardObjectMap* objectMap = logicApi.getObjectMap(serverLogic);
    if (!objectMap) {
        return;
    }

    std::vector<std::pair<CMidgardID, int>> stacks;
    forEachScenarioObject(objectMap, IdType::Stack, [&](const IMidScenarioObject* obj) {
        const auto stack = static_cast<const CMidStack*>(obj);
        if (stack->ownerId != cryogen.playerId) {
            return;
        }

        const int spent = CheatCodesApi::get().getStackMovementPoints(stack, objectMap)
                          - static_cast<int>(stack->movement);
        if (spent > 0) {
            stacks.emplace_back(stack->id, spent);
        }
    });

    for (const auto& [stackId, spent] : stacks) {
        // Negative value increases movement points
        VisitorApi::get().changeStackMoveAllowance(&stackId, -spent, objectMap, 1);
    }

    // The game compares these turns with the current one,
    // the 'anotherbrickinthewall' code sets zero as well
    const auto player = getPlayer(objectMap, &cryogen.playerId);
    if (player && (player->constructionTurn || player->researchTurn)) {
        auto changed = static_cast<CMidPlayer*>(
            objectMap->vftable->findScenarioObjectByIdForChange(objectMap, &cryogen.playerId));
        changed->constructionTurn = 0;
        changed->researchTurn = 0;
    }
}

bool __stdcall isCheatCodeHooked(const char* text)
{
    return isCode(text, cryogenCode) || getOriginalFunctions().isCheatCode(text);
}

bool __stdcall applyCheatCodeHooked(game::CMidServerLogic* serverLogic,
                                    const char* text,
                                    const game::CMidgardID* playerId)
{
    if (isCode(text, cryogenCode)) {
        return applyCryogen(serverLogic, playerId);
    }

    return getOriginalFunctions().applyCheatCode(serverLogic, text, playerId);
}

bool __fastcall isSpySentToHooked(const game::CMidPlayer* thisptr,
                                  int /*%edx*/,
                                  const game::CMidgardID* playerId)
{
    // The game stores and sends to clients only 3 spies of the player, spies can also be caught
    return getOriginalFunctions().isSpySentTo(thisptr, playerId) || isCryogenActive(&thisptr->id);
}

const game::Bank* __fastcall getRodPlacementCostHooked(const game::GlobalVariables* thisptr,
                                                       int /*%edx*/)
{
    static const game::Bank freeRod{};

    // Other players still pay for their rods
    if (isCryogenActive(&cryogen.playerId) && isCurrentPlayer(&cryogen.playerId)) {
        return &freeRod;
    }

    return getOriginalFunctions().getRodPlacementCost(thisptr);
}

/** Adds lines to the opened chat window the same way the game adds messages of other players. */
static void showScenarioVariables(game::CChatInterf* chatInterf)
{
    using namespace game;

    const auto& phaseApi = CPhaseApi::get();
    CPhase* phase = &chatInterf->phaseGame->phase;
    const auto objectMap = phaseApi.getDataCache(phase);
    const auto player = getPlayer(objectMap, phaseApi.getCurrentPlayerId(phase));
    // Without the race message has no icon
    const LRaceCategory* race = player ? &player->raceType->data->raceType : nullptr;

    // Only the window gets lines, chat history of the client stores 50 last messages
    // and variables would replace messages of players there
    ILoveChat* chat = chatInterf;
    const auto addLine = [chat, race](const std::string& line) {
        chat->vftable->addMessage(chat, race, line.c_str(), false);
    };

    std::size_t variablesTotal = 0;
    const auto variables = getScenarioVariables(objectMap);
    if (variables) {
        for (const auto& [id, variable] : variables->variables) {
            const std::string name(variable.name, strnlen(variable.name, sizeof(variable.name)));

            addLine(fmt::format("{:s} = {:d}", name, variable.value));
            ++variablesTotal;
        }
    }

    if (!variablesTotal) {
        addLine(fmt::format("{:s}: 0", showVariablesCode));
    }
}

unsigned int __fastcall sendChatMessageHooked(game::CChatInterf* thisptr, int /*%edx*/)
{
    using namespace game;

    const auto midgard = CMidgardApi::get().instance();
    const auto data = midgard ? midgard->data : nullptr;
    // Single player has the original code, it writes variables to the chat
    if (data && (data->multiplayerGame || data->hotseatGame) && thisptr->popupData) {
        const auto editBox = CDialogInterfApi::get().findEditBox(thisptr->popupData->dialog,
                                                                 "EDIT_INPUT");
        if (editBox && isCode(editBox->data->editBoxData.inputString.string, showVariablesCode)) {
            // Nothing is sent, other players do not see it
            CEditBoxInterfApi::get().setString(editBox, "");
            showScenarioVariables(thisptr);
            return 0;
        }
    }

    return getOriginalFunctions().sendChatMessage(thisptr);
}

} // namespace hooks
