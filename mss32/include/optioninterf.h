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

#ifndef OPTIONINTERF_H
#define OPTIONINTERF_H

#include "d2assert.h"
#include "interface.h"
#include "smartptr.h"

namespace game {

struct CPhaseGame;
struct ITask;

/** Represents DLG_OPTIONS from Interf.dlg. */
struct COptionInterf : public CInterface
{
    /** Members of CMidPushInterf, CPopupInterf and data of the window. */
    char unknown[28];
};

assert_size(COptionInterf, 36);

namespace COptionInterfApi {

struct Api
{
    /**
     * Save, load, export and quit buttons are hidden if phaseGame is nullptr.
     * Close button calls onClosed functor in this case.
     */
    using Constructor = COptionInterf*(__thiscall*)(COptionInterf* thisptr,
                                                    ITask* task,
                                                    CPhaseGame* phaseGame);
    Constructor constructor;

    using SetOnClosed = void(__thiscall*)(COptionInterf* thisptr, const SmartPointer* functor);
    SetOnClosed setOnClosed;
};

Api& get();

} // namespace COptionInterfApi

} // namespace game

#endif // OPTIONINTERF_H
