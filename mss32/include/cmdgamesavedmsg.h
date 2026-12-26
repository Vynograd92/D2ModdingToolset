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

#ifndef CMDGAMESAVEDMSG_H
#define CMDGAMESAVEDMSG_H

#include "commandmsg.h"

namespace game {

/** Informs clients that the game was saved, they show the file name. */
struct CCmdGameSavedMsg : public CCommandMsg
{
    bool saved;
    char padding[3];
    char* filePath;
    bool autosave; /**< Requested by the end turn button. */
    char padding2[3];
};

assert_size(CCmdGameSavedMsg, 28);
assert_offset(CCmdGameSavedMsg, filePath, 20);

namespace CCmdGameSavedMsgApi {

struct Api
{
    using Constructor = CCmdGameSavedMsg*(__thiscall*)(CCmdGameSavedMsg* thisptr,
                                                       bool saved,
                                                       const char* filePath,
                                                       bool autosave);
    Constructor constructor;
};

Api& get();

} // namespace CCmdGameSavedMsgApi

} // namespace game

#endif // CMDGAMESAVEDMSG_H
