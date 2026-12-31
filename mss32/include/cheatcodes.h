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

#ifndef CHEATCODES_H
#define CHEATCODES_H

namespace game {

struct Bank;
struct CChatInterf;
struct CMidgardID;
struct CMidPlayer;
struct CMidServerLogic;
struct CMidStack;
struct GlobalVariables;
struct IMidgardObjectMap;

namespace CheatCodesApi {

struct Api
{
    /** Returns true if text of the chat message is one of the cheat codes. */
    using IsCheatCode = bool(__stdcall*)(const char* text);
    IsCheatCode isCheatCode;

    /**
     * Applies effects of the cheat code on the server.
     * The game calls it only in single player.
     */
    using ApplyCheatCode = bool(__stdcall*)(CMidServerLogic* serverLogic,
                                            const char* text,
                                            const CMidgardID* playerId);
    ApplyCheatCode applyCheatCode;

    /**
     * Marks ruin as explored by the player, spies do the same.
     * Uses CVisitorRuinAddVisiter.
     */
    using RuinAddVisitor = bool(__stdcall*)(const CMidgardID* ruinId,
                                            const CMidgardID* playerId,
                                            IMidgardObjectMap* objectMap,
                                            int apply);
    RuinAddVisitor ruinAddVisitor;

    /** Returns true if the player has a spy in the lands of the other player. */
    using IsSpySentTo = bool(__thiscall*)(const CMidPlayer* thisptr, const CMidgardID* playerId);
    IsSpySentTo isSpySentTo;

    using GetRodPlacementCost = const Bank*(__thiscall*)(const GlobalVariables* thisptr);
    GetRodPlacementCost getRodPlacementCost;

    /** Returns maximum movement points of the stack. */
    using GetStackMovementPoints = int(__thiscall*)(const CMidStack* thisptr,
                                                    const IMidgardObjectMap* objectMap);
    GetStackMovementPoints getStackMovementPoints;

    /** Sends text from the edit box of the chat window. */
    using SendChatMessage = unsigned int(__thiscall*)(CChatInterf* thisptr);
    SendChatMessage sendChatMessage;
};

Api& get();

} // namespace CheatCodesApi

} // namespace game

#endif // CHEATCODES_H
