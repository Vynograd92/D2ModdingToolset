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

#include "savefolders.h"
#include "campaigninfo.h"
#include "gamesettings.h"
#include "midgard.h"
#include "midserverlogiccore.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <regex>
#include <spdlog/spdlog.h>
#include <string>
#include <system_error>
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

namespace hooks {

namespace {

namespace fs = std::filesystem;

/** Folder paths that are kept between game launches in SaveGame/folders.ini */
class StoredFolders
{
public:
    explicit StoredFolders(const char* section)
        : section{section}
    { }

    /** Returns empty optional if there is no such folder anymore. */
    std::optional<fs::path> get(SaveMode mode)
    {
        const auto root{getSaveRoot()};
        if (root.empty()) {
            return {};
        }

        std::string value;
        {
            const std::lock_guard<std::mutex> lock{mutex};
            value = read(mode, root);
        }

        if (value.empty()) {
            return {};
        }

        const fs::path folder{value == rootValue ? fs::path{} : fs::path{value}};
        std::error_code error;
        if (!isSafeSubfolder(folder) || !fs::is_directory(root / folder, error)) {
            return {};
        }

        return folder;
    }

    /** Empty optional removes the stored value. */
    void set(SaveMode mode, const std::optional<fs::path>& folder)
    {
        const auto root{getSaveRoot()};
        if (root.empty()) {
            return;
        }

        const auto value{!folder ? std::string{} : folder->empty() ? rootValue : folder->string()};

        const std::lock_guard<std::mutex> lock{mutex};
        if (read(mode, root) == value) {
            return;
        }

        // Works until the game is closed even if the file can not be changed
        values[index(mode)] = value;
        if (!WritePrivateProfileStringA(section, getKey(mode),
                                        value.empty() ? nullptr : value.c_str(),
                                        getFilePath(root).c_str())) {
            spdlog::error("Failed to write '{:s}', error {:d}", getFilePath(root), GetLastError());
        }
    }

private:
    /** Campaigns and sagas are in the same folder but their menus show different files. */
    static const char* getKey(SaveMode mode)
    {
        return mode == SaveMode::Saga ? "Saga" : getSaveModeFolder(mode);
    }

    static std::size_t index(SaveMode mode)
    {
        return static_cast<std::size_t>(mode);
    }

    static std::string getFilePath(const fs::path& root)
    {
        return (root / "folders.ini").string();
    }

    std::string& read(SaveMode mode, const fs::path& root)
    {
        auto& value = values[index(mode)];
        if (!value) {
            char buffer[MAX_PATH]{};
            GetPrivateProfileStringA(section, getKey(mode), "", buffer, sizeof(buffer),
                                     getFilePath(root).c_str());
            value = buffer;
        }

        return *value;
    }

    /** Empty value means that nothing is stored. */
    const std::string rootValue{"."};
    const char* section;
    std::array<std::optional<std::string>, 5> values;
    std::mutex mutex;
};

StoredFolders& lastUsedFolders()
{
    static StoredFolders folders{"Load"};
    return folders;
}

StoredFolders& chosenFolders()
{
    static StoredFolders folders{"Save"};
    return folders;
}

std::atomic_bool campaignPlayed{};
std::mutex stateMutex;
fs::path autosaveFolder;
std::optional<fs::path> loadedFolder;

const game::CMidgardData* getMidgardData()
{
    const auto* midgard = game::CMidgardApi::get().instance();
    return midgard ? midgard->data : nullptr;
}

/** Calls the function with path, number and time of each quick save. */
template <typename T>
void forEachQuickSave(const fs::path& folder, bool saga, T callback)
{
    static const std::wregex saves{LR"(QuickSave(\d{3})?\.sg)", std::regex_constants::icase};
    static const std::wregex sagaSaves{LR"(QuickSave(\d{3})?\.csg)", std::regex_constants::icase};
    const auto& quickSave = saga ? sagaSaves : saves;

    std::error_code error;
    fs::directory_iterator it{folder, error};
    for (const fs::directory_iterator end; !error && it != end; it.increment(error)) {
        const auto name{it->path().filename().wstring()};
        std::wsmatch match;
        std::error_code fileError;
        if (!std::regex_match(name, match, quickSave)) {
            continue;
        }

        const auto time{it->last_write_time(fileError)};
        if (!fileError) {
            callback(it->path(), match[1].matched ? std::stoi(match[1].str()) : -1, time);
        }
    }
}

} // namespace

fs::path getSaveRoot()
{
    const auto* data = getMidgardData();
    if (!data || !data->settings || !*data->settings) {
        return {};
    }

    const char* folder = (*data->settings)->saveGameFolder.string;
    return folder ? fs::path{folder} : fs::path{};
}

SaveMode getCurrentSaveMode()
{
    const auto* data = getMidgardData();
    if (!data || !data->multiplayerGame) {
        if (isSagaPlayed()) {
            return SaveMode::Saga;
        }

        return campaignPlayed ? SaveMode::Campaign : SaveMode::Single;
    }

    return data->hotseatGame ? SaveMode::Hotseat : SaveMode::Network;
}

SaveMode getSaveMode(const game::CMidServerLogicCoreData* data)
{
    // Hotseat is a multiplayer game too
    if (data->hotseatGame) {
        return SaveMode::Hotseat;
    }

    if (data->multiplayerGame) {
        return SaveMode::Network;
    }

    const auto campaign{getCampaignInfo(data)};
    if (!campaign) {
        return SaveMode::Single;
    }

    return campaign->saga ? SaveMode::Saga : SaveMode::Campaign;
}

void setCampaignPlayed(bool played)
{
    campaignPlayed = played;
}

bool isSagaPlayed()
{
    const auto& midgardApi = game::CMidgardApi::get();
    const auto* midgard = midgardApi.instance();
    if (!midgard || !midgard->data) {
        return false;
    }

    const char* campaignFile = midgardApi.getScenarioFilePath(midgard);
    return campaignFile && *campaignFile;
}

const char* getSaveModeFolder(SaveMode mode)
{
    switch (mode) {
    case SaveMode::Hotseat:
        return "Hotseat";
    case SaveMode::Network:
        return "Network";
    case SaveMode::Campaign:
    case SaveMode::Saga:
        return "Campaign";
    default:
        return "Single";
    }
}

bool isSafeSubfolder(const fs::path& folder)
{
    return !folder.has_root_name() && !folder.has_root_directory()
           && std::none_of(folder.begin(), folder.end(),
                           [](const fs::path& part) { return part == ".."; });
}

fs::path getAutosaveFolder()
{
    {
        const std::lock_guard<std::mutex> lock{stateMutex};
        if (!autosaveFolder.empty()) {
            return autosaveFolder;
        }
    }

    return getSaveModeFolder(getCurrentSaveMode());
}

void setAutosaveFolder(const fs::path& folder)
{
    const std::lock_guard<std::mutex> lock{stateMutex};
    autosaveFolder = folder;
}

fs::path getLoadFolder(SaveMode mode)
{
    if (auto folder{lastUsedFolders().get(mode)}) {
        return *folder;
    }

    // Show old saves until the new folders appear
    std::error_code error;
    const fs::path folder{getSaveModeFolder(mode)};
    return fs::is_directory(getSaveRoot() / folder, error) ? folder : fs::path{};
}

void setLastUsedFolder(SaveMode mode, const fs::path& folder)
{
    lastUsedFolders().set(mode, folder);
}

fs::path getSaveFolder(SaveMode mode)
{
    if (auto folder{chosenFolders().get(mode)}) {
        return *folder;
    }

    auto folder{getAutosaveFolder()};
    std::error_code error;
    fs::create_directories(getSaveRoot() / folder, error);
    if (error) {
        spdlog::error("Failed to create save folder '{:s}': {:s}", folder.string(),
                      error.message());
        return {};
    }

    return folder;
}

void setSaveFolder(SaveMode mode, const fs::path& folder)
{
    // Return to the autosave folder means that it should be followed in the next games too
    if (folder == getAutosaveFolder()) {
        chosenFolders().set(mode, {});
    } else {
        chosenFolders().set(mode, folder);
    }
}

std::optional<fs::path> getFileFolder(const char* filePath)
{
    const auto root{getSaveRoot()};
    if (!filePath || !*filePath || root.empty()) {
        return {};
    }

    const auto folder{fs::path{filePath}.parent_path().lexically_relative(root)};
    if (folder == ".") {
        return fs::path{};
    }

    if (folder.empty() || !isSafeSubfolder(folder)) {
        return {};
    }

    return folder;
}

void setLoadedFile(const char* filePath)
{
    std::optional<fs::path> folder;
    if (filePath) {
        const fs::path path{filePath};
        // The game unpacks current scenario of a saga to this file
        const bool saga = _wcsicmp(path.filename().c_str(), L"D2CC_Current.sg") == 0
                          || _wcsicmp(path.extension().c_str(), L".sg") != 0;
        if (!saga) {
            folder = getFileFolder(filePath);
        }
    }

    const std::lock_guard<std::mutex> lock{stateMutex};
    loadedFolder = folder;
}

std::optional<fs::path> takeLoadedFolder()
{
    const std::lock_guard<std::mutex> lock{stateMutex};
    std::optional<fs::path> result;
    result.swap(loadedFolder);
    return result;
}

std::string chooseQuickSaveName(const fs::path& folder, bool saga)
{
    constexpr int lastNumber{999};

    int highest{-1};
    int oldest{};
    std::optional<fs::file_time_type> oldestTime;
    forEachQuickSave(folder, saga, [&](const fs::path&, int number, fs::file_time_type time) {
        highest = (std::max)(highest, number);
        if (number >= 0 && (!oldestTime || time < *oldestTime)) {
            oldestTime = time;
            oldest = number;
        }
    });

    return fmt::format("QuickSave{:03d}", highest < lastNumber ? highest + 1 : oldest);
}

fs::path findLatestQuickSave(SaveMode mode)
{
    const auto root{getSaveRoot()};
    if (root.empty()) {
        return {};
    }

    fs::path result;
    fs::file_time_type resultTime{};
    // A game loaded from the folder of another mode has no quick saves in its own one yet
    for (const auto& folder : {getAutosaveFolder(), getLoadFolder(mode), fs::path{}}) {
        forEachQuickSave(root / folder, false,
                         [&](const fs::path& path, int, fs::file_time_type time) {
                             if (result.empty() || time > resultTime) {
                                 result = path;
                                 resultTime = time;
                             }
                         });
    }

    return result;
}

} // namespace hooks
