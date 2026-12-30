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

#ifndef WINDOWFOCUS_H
#define WINDOWFOCUS_H

namespace hooks {

/**
 * Starts periodic check that wakes up the game when it misses activation of its window.
 * The game sleeps while it thinks that the window has no focus. It gets the focus state from
 * WM_ACTIVATEAPP, but once overwrites it at the start of the message loop. When another window is
 * in foreground at that moment, WM_ACTIVATEAPP was already received and never comes again:
 * the window stays black until it is minimized and restored.
 * Must be called from the main thread.
 */
void startWindowFocusCheck();

} // namespace hooks

#endif // WINDOWFOCUS_H
