/*
 * This file is part of the modding toolset for Disciples 2.
 * (https://github.com/VladimirMakeev/D2ModdingToolset)
 * Copyright (C) 2027 Vladimir Makeev.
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

#ifndef TURNSUMMARYINTERF_H
#define TURNSUMMARYINTERF_H

#include "d2assert.h"
#include "midpopupinterf.h"

namespace game {

struct CCommandMsg;
struct CPhaseGame;
struct ITask;

/** std::vector of TurnSummaryAction, each element is 84 bytes long. */
struct TurnSummaryActions
{
    char* bgn;
    char* end;
    char* allocatedMemEnd;
    void* allocator;
};

assert_size(TurnSummaryActions, 16);

static constexpr int turnSummaryActionSize{84};

/** Shows events that happened since the previous turn of the player, DLG_TURNSUMMARY. */
struct CTurnSummaryInterf : public CMidPopupInterf
{
    /** Rows of LBOX_EVENTS, freed by the destructor of the window. Can be null there. */
    TurnSummaryActions* actions;
};

assert_size(CTurnSummaryInterf, 36);
assert_offset(CTurnSummaryInterf, actions, 32);

namespace CTurnSummaryInterfApi {

struct Api
{
    /**
     * Copies actions of the current player from CTurnSummary scenario object.
     * The server removes them from the object right after it sends CCmdTurnSummaryMsg,
     * so they are only available while that command is being processed.
     * @param message not used by the game.
     */
    using Constructor = CTurnSummaryInterf*(__thiscall*)(CTurnSummaryInterf* thisptr,
                                                         ITask* task,
                                                         CPhaseGame* phaseGame,
                                                         const CCommandMsg* message);
    Constructor constructor;

    /** Destroys elements and frees their memory, but not the object itself. */
    using ActionsDestructor = void(__thiscall*)(TurnSummaryActions* thisptr);
    ActionsDestructor actionsDestructor;
};

Api& get();

} // namespace CTurnSummaryInterfApi

} // namespace game

#endif // TURNSUMMARYINTERF_H
