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

namespace game {

struct Bank;
struct CDialogInterf;
struct CMidgardID;
struct CPhaseGame;
struct IMidgardObjectMap;

/** Functions of DLG_RESEARCH_SPELL and DLG_CAST_SPELL. */
namespace SpellBookInterfApi {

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
};

Api& get();

} // namespace SpellBookInterfApi

} // namespace game

#endif // SPELLBOOKINTERF_H
