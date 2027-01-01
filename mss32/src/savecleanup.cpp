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

#include "savecleanup.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <iterator>
#include <regex>
#include <system_error>
#include <vector>

namespace hooks {

namespace fs = std::filesystem;

/** Checks path relative to the save folder. See getEventName and saveToSlot for the names. */
static bool isDisposableSave(const fs::path& path)
{
    using std::regex_constants::icase;

    static const std::wregex rootAutosave{LR"(AutoSave_((Single|Hotseat)_(TurnStart|TurnEnd|Battle)|)"
                                          LR"(Network_(TurnStart|TurnEnd|Battle)(_.+)?)_\d{3}\.sg)",
                                          icase};
    static const std::wregex folderAutosave{LR"((TurnStart|TurnEnd|Battle)_\d{3}\.c?sg)", icase};
    static const std::wregex archiveCopy{LR"(~.+-\d{8}-\d{6}-\d+\.sg)", icase};
    static const std::wregex archiveDate{LR"(\d{8})"};
    static const std::wregex archiveName{LR"(Archive)", icase};

    const auto name{path.filename().wstring()};
    const auto depth = std::distance(path.begin(), path.end());
    if (depth == 1) {
        return std::regex_match(name, rootAutosave);
    }

    // Single/, Hotseat/, Network/<date>/ and Network/<opponents>/<date>/,
    // Campaign/<campaign>/<scenario>/, old versions used <opponents>/
    const bool network = _wcsicmp(path.begin()->c_str(), L"Network") == 0;
    const bool campaign = _wcsicmp(path.begin()->c_str(), L"Campaign") == 0;
    // [SAVE-08] only the known mode folders may hold disposable autosaves; otherwise a user
    // folder that happens to contain a TurnEnd_xxx.sg at depth 2 would be deleted.
    const bool single = _wcsicmp(path.begin()->c_str(), L"Single") == 0;
    const bool hotseat = _wcsicmp(path.begin()->c_str(), L"Hotseat") == 0;
    if ((((single || hotseat) && depth == 2) || (network && depth <= 4) || (campaign && depth == 4))
        && std::regex_match(name, folderAutosave)) {
        return true;
    }

    // Archive/<date>/~<name>-<date>-<time>-<turn>.sg
    const auto date{path.parent_path()};
    return depth >= 3 && std::regex_match(name, archiveCopy)
           && std::regex_match(date.filename().wstring(), archiveDate)
           && std::regex_match(date.parent_path().filename().wstring(), archiveName);
}

/** The game does not overwrite such files too. */
static bool isReadOnly(const fs::path& path)
{
    std::error_code error;
    const auto permissions{fs::status(path, error).permissions()};
    return !error && (permissions & fs::perms::owner_write) == fs::perms::none;
}

/** Never process the whole disk because of a wrong save folder. */
static bool isValidSaveFolder(const fs::path& saveFolder)
{
    return saveFolder.is_absolute() && saveFolder.has_relative_path();
}

/** Without separators at the end the path can be compared with the parents of its files. */
static fs::path removeTrailingSeparators(const fs::path& folder)
{
    auto result{folder.lexically_normal()};
    while (!result.has_filename() && result.has_relative_path()) {
        result = result.parent_path();
    }

    return result;
}

static constexpr const wchar_t* modeFolders[]{L"Single", L"Hotseat", L"Network", L"Campaign"};

/** Checks path relative to the save folder. */
static bool isModeFolder(const fs::path& path)
{
    return std::any_of(std::begin(modeFolders), std::end(modeFolders), [&](const wchar_t* name) {
        return _wcsicmp(path.c_str(), name) == 0;
    });
}

/** Deletes empty folders inside of the mode folders, but not the mode folders themselves. */
static void removeEmptyFolders(const fs::path& saveFolder)
{
    std::vector<fs::path> folders;
    for (const auto* name : modeFolders) {
        std::error_code error;
        fs::recursive_directory_iterator it{saveFolder / name,
                                            fs::directory_options::skip_permission_denied, error};
        for (const fs::recursive_directory_iterator end; !error && it != end;
             it.increment(error)) {
            // Links to other folders are not deleted
            std::error_code folderError;
            if (fs::is_directory(it->symlink_status(folderError))) {
                folders.push_back(it->path());
            }
        }
    }

    // Parents are always found before their subfolders
    for (auto it = folders.rbegin(); it != folders.rend(); ++it) {
        std::error_code error;
        if (fs::is_empty(*it, error) && !error) {
            fs::remove(*it, error);
        }
    }
}

SaveCleanupResult removeOldSaves(const fs::path& folderPath, int months)
{
    SaveCleanupResult result{};
    const auto saveFolder{removeTrailingSeparators(folderPath)};
    if (months <= 0 || !isValidSaveFolder(saveFolder)) {
        return result;
    }

    const auto oldest{fs::file_time_type::clock::now() - std::chrono::hours{24 * 30 * months}};
    std::vector<fs::path> files;

    std::error_code error;
    // Links to other folders are not followed
    fs::recursive_directory_iterator it{saveFolder, fs::directory_options::skip_permission_denied,
                                        error};
    for (const fs::recursive_directory_iterator end; !error && it != end; it.increment(error)) {
        std::error_code fileError;
        if (!it->is_regular_file(fileError) || isReadOnly(it->path())
            || !isDisposableSave(it->path().lexically_relative(saveFolder))) {
            continue;
        }

        const auto time{it->last_write_time(fileError)};
        if (!fileError && time < oldest) {
            files.push_back(it->path());
        }
    }

    for (const auto& file : files) {
        std::error_code fileError;
        if (!fs::remove(file, fileError)) {
            // The second game client could have already deleted it
            result.failed += fileError ? 1 : 0;
            continue;
        }

        ++result.removed;

        // Stops at the first folder that still has something inside
        for (auto folder{file.parent_path()}; folder != saveFolder && folder.has_relative_path();
             folder = folder.parent_path()) {
            if (isModeFolder(folder.lexically_relative(saveFolder))) {
                break;
            }

            if (!fs::is_empty(folder, fileError) || fileError || !fs::remove(folder, fileError)) {
                break;
            }
        }
    }

    removeEmptyFolders(saveFolder);
    return result;
}

static SaveCleanupResult cleanQuickSaves(const fs::path& saveFolder, int maxCount, bool saga)
{
    // Leaves enough free numbers for a single game launch
    constexpr int highNumber{500};

    // The wrapper does not see its own file number 1000
    static const std::wregex simpleSave{LR"(QuickSave(\d{3}|1000)\.sg)",
                                        std::regex_constants::icase};
    static const std::wregex sagaSave{LR"(QuickSave(\d{3}|1000)\.csg)",
                                      std::regex_constants::icase};
    const auto& quickSave = saga ? sagaSave : simpleSave;

    struct QuickSave
    {
        fs::path path;
        fs::file_time_type time;
        int number;
    };

    SaveCleanupResult result{};
    if (maxCount <= 0 || !isValidSaveFolder(saveFolder)) {
        return result;
    }

    std::vector<QuickSave> saves;

    std::error_code error;
    fs::directory_iterator it{saveFolder, error};
    for (const fs::directory_iterator end; !error && it != end; it.increment(error)) {
        std::error_code fileError;
        const auto name{it->path().filename().wstring()};
        std::wsmatch match;
        if (!std::regex_match(name, match, quickSave) || !it->is_regular_file(fileError)) {
            continue;
        }

        const auto time{it->last_write_time(fileError)};
        if (fileError) {
            return result;
        }

        saves.push_back({it->path(), time, std::stoi(match[1].str())});
    }

    if (error) {
        return result;
    }

    // The latest saves first
    std::sort(saves.begin(), saves.end(), [](const QuickSave& a, const QuickSave& b) {
        return a.time != b.time ? a.time > b.time : a.number > b.number;
    });

    while (saves.size() > static_cast<std::size_t>(maxCount)) {
        std::error_code fileError;
        if (isReadOnly(saves.back().path)) {
            // Protected by the player. Numbers can not be changed safely while this file exists
            return result;
        }

        if (fs::remove(saves.back().path, fileError)) {
            ++result.removed;
        } else if (fileError) {
            // Numbers can not be changed safely while this file exists
            ++result.failed;
            return result;
        }

        saves.pop_back();
    }

    // New number is never greater than the current one in this order,
    // so files do not replace each other
    std::sort(saves.begin(), saves.end(),
              [](const QuickSave& a, const QuickSave& b) { return a.number < b.number; });

    if (saves.empty() || saves.back().number < highNumber) {
        return result;
    }

    for (std::size_t i = 0; i < saves.size(); ++i) {
        if (saves[i].number == static_cast<int>(i)) {
            continue;
        }

        char name[32];
        std::snprintf(name, sizeof(name), "QuickSave%03d%s", static_cast<int>(i),
                      saga ? ".csg" : ".sg");

        std::error_code fileError;
        const auto path{saveFolder / name};
        if (fs::exists(path, fileError) || fileError) {
            break;
        }

        fs::rename(saves[i].path, path, fileError);
        if (fileError) {
            break;
        }

        ++result.renamed;
    }

    return result;
}

SaveCleanupResult removeExtraQuickSaves(const fs::path& saveFolder, int maxCount)
{
    if (maxCount <= 0 || !isValidSaveFolder(saveFolder)) {
        return {};
    }

    std::vector<fs::path> folders{saveFolder, saveFolder / "Single", saveFolder / "Hotseat"};

    for (const auto* name : {"Network", "Campaign"}) {
        std::error_code error;
        fs::recursive_directory_iterator it{saveFolder / name,
                                            fs::directory_options::skip_permission_denied, error};
        for (const fs::recursive_directory_iterator end; !error && it != end;
             it.increment(error)) {
            std::error_code fileError;
            if (it->is_directory(fileError)) {
                folders.push_back(it->path());
            }
        }
    }

    SaveCleanupResult total{};
    for (const auto& folder : folders) {
        for (const bool saga : {false, true}) {
            const auto result{cleanQuickSaves(folder, maxCount, saga)};
            total.removed += result.removed;
            total.failed += result.failed;
            total.renamed += result.renamed;
        }
    }

    return total;
}

} // namespace hooks
