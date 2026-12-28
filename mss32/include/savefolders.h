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

#ifndef SAVEFOLDERS_H
#define SAVEFOLDERS_H

#include <filesystem>
#include <optional>

namespace game {
struct CMidServerLogicCoreData;
} // namespace game

namespace hooks {

/*
 * Layout of the save folder when UserSettings::SaveFolders is enabled:
 *   Single/<Event>_<Slot>.sg
 *   Hotseat/<Event>_<Slot>.sg
 *   Network/<Opponents>/<DD-MM-YYYY>/<Event>_<Slot>.sg
 *   Campaign/<Campaign>/<Scenario>/<Event>_<Slot>.sg
 *   Campaign/<Saga>/<Scenario>/<Event>_<Slot>.csg
 * All the folders here are relative to the save folder, empty path means the save folder itself.
 * Functions are thread safe: the server creates saves, the client shows them.
 */

enum class SaveMode
{
    Single,
    Hotseat,
    Network,
    Campaign, /**< Original campaigns, the game uses the same .sg files for them. */
    Saga,     /**< Custom sagas, .csg files. */
};

/** Returns empty path if the save folder is unknown. */
std::filesystem::path getSaveRoot();

/** Returns mode of the game that is currently played by the client. */
SaveMode getCurrentSaveMode();
SaveMode getSaveMode(const game::CMidServerLogicCoreData* data);

/** Tells the client thread that the current single player game is a part of a campaign. */
void setCampaignPlayed(bool played);

/** Returns true if custom saga (.csg) is played. */
bool isSagaPlayed();

const char* getSaveModeFolder(SaveMode mode);

/** Returns false for absolute paths and for paths that lead out of the save folder. */
bool isSafeSubfolder(const std::filesystem::path& folder);

/** Folder where autosaves and quick saves of the current game are created. */
std::filesystem::path getAutosaveFolder();
void setAutosaveFolder(const std::filesystem::path& folder);

/** Folder to show in the load menus: where the last save was created or loaded from. */
std::filesystem::path getLoadFolder(SaveMode mode);
void setLastUsedFolder(SaveMode mode, const std::filesystem::path& folder);

/**
 * Folder to show in the save game interface and to create saves of the player in.
 * This is the last folder chosen by the player there, the autosave folder by default.
 */
std::filesystem::path getSaveFolder(SaveMode mode);
void setSaveFolder(SaveMode mode, const std::filesystem::path& folder);

/** Returns folder of the file, empty optional if the file is not in the save folder. */
std::optional<std::filesystem::path> getFileFolder(const char* filePath);

/** Remembers the save file that is about to be loaded. Files of sagas are ignored. */
void setLoadedFile(const char* filePath);
/** Returns folder of the file set by setLoadedFile and forgets it. */
std::optional<std::filesystem::path> takeLoadedFolder();

/** Returns "QuickSaveNNN", the wrapper chooses the same number if Ctrl is still pressed. */
std::string chooseQuickSaveName(const std::filesystem::path& folder, bool saga);
/**
 * Returns full path of the latest quick save or empty path. Searches in the autosave folder,
 * in the last used folder of the mode and in the save folder itself.
 */
std::filesystem::path findLatestQuickSave(SaveMode mode);

} // namespace hooks

#endif // SAVEFOLDERS_H
