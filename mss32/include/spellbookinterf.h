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

#ifndef SPELLBOOKINTERF_H
#define SPELLBOOKINTERF_H

#include "imagepointlist.h"

namespace game {

struct Bank;
struct CDialogInterf;
struct CMidgardID;
struct CPhaseGame;
struct IMidgardObjectMap;

/** Functions of DLG_RESEARCH_SPELL and DLG_CAST_SPELL. */
namespace SpellBookInterfApi {

struct CSpellBookVftable;

/** Base class of windows with lists of spells: CSpellKnownInterf, CSpellCastInterf, etc. */
struct CSpellBook
{
    CSpellBookVftable* vftable;
};

struct CSpellBookVftable
{
    void* interfaceMethods[34];
    void* unknown[2];

    using GetSpellLevel = int(__thiscall*)(const CSpellBook* thisptr);
    GetSpellLevel getSpellLevel;

    void* unknown2[2];

    /** Returns id of the spell by its level and position in the list. */
    using GetSpellId = const CMidgardID*(__thiscall*)(const CSpellBook* thisptr,
                                                      int level,
                                                      int index);
    GetSpellId getSpellId;
};

assert_offset(CSpellBookVftable, getSpellLevel, 0x90);
assert_offset(CSpellBookVftable, getSpellId, 0x9c);

struct Api
{
    /** Shows description and costs of the spell selected in DLG_RESEARCH_SPELL. */
    using ShowResearchSpell = void(__stdcall*)(const CMidgardID* spellId,
                                               CPhaseGame* phaseGame,
                                               CDialogInterf* dialog);
    ShowResearchSpell showResearchSpell;

    /** Shows description and costs of the spell selected in DLG_CAST_SPELL. */
    using ShowCastSpell = void(__stdcall*)(void* spellInterf,
                                           const CMidgardID* spellId,
                                           CPhaseGame* phaseGame,
                                           CDialogInterf* dialog);
    ShowCastSpell showCastSpell;

    /**
     * Returns false if lord of the player can not research the spell.
     * Mages pay half of the cost from GSpellR.dbf.
     */
    using GetResearchCost = bool(__stdcall*)(Bank* cost,
                                             const IMidgardObjectMap* objectMap,
                                             const CMidgardID* playerId,
                                             const CMidgardID* spellId);
    GetResearchCost getResearchCost;

    /** Draws icon, name and casting cost of the spell. CSpellBook vftable index is 45. */
    using DrawListItem = void(__thiscall*)(CSpellBook* thisptr,
                                           ImagePointList* contents,
                                           const CMqRect* lineArea,
                                           int index,
                                           bool selected);
    DrawListItem drawListItem;
};

Api& get();

} // namespace SpellBookInterfApi

} // namespace game

#endif // SPELLBOOKINTERF_H
