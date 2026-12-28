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

#ifndef SAVECLEANUP_H
#define SAVECLEANUP_H

#include <filesystem>

namespace hooks {

struct SaveCleanupResult
{
    int removed;
    int failed;
    int renamed;
};

/**
 * Deletes files that were not changed for the specified number of months (30 days each):
 * - autosaves created by this library;
 * - copies of saves created by the wrapper in its 'Archive' folders.
 * Other files are never deleted. Subfolders that became empty are deleted too,
 * as well as all the empty folders inside of Single, Hotseat, Network and Campaign.
 * These four folders and the save folder itself are never deleted.
 */
SaveCleanupResult removeOldSaves(const std::filesystem::path& folderPath, int months);

/**
 * Keeps only the specified number of the latest QuickSaveNNN.sg files in each folder:
 * the save folder itself, Single, Hotseat and all the subfolders of Network and Campaign.
 * The wrapper uses the highest existing number + 1 and starts to overwrite a single file after 999,
 * so the remaining files are renumbered from 000 when their numbers become high.
 */
SaveCleanupResult removeExtraQuickSaves(const std::filesystem::path& saveFolder, int maxCount);

} // namespace hooks

#endif // SAVECLEANUP_H
