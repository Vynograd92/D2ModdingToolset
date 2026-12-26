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

#include "savefoldershooks.h"
#include "button.h"
#include "d2string.h"
#include "dialoginterf.h"
#include "gamecatalog.h"
#include "gamesettings.h"
#include "listbox.h"
#include "loadgameinterf.h"
#include "mempool.h"
#include "menubase.h"
#include "menuload.h"
#include "midgard.h"
#include "originalfunctions.h"
#include "usersettings.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <numeric>
#include <spdlog/spdlog.h>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace hooks {

namespace {

namespace fs = std::filesystem;

const char* getSaveGameFolder()
{
    const auto* midgard = game::CMidgardApi::get().instance();
    if (!midgard || !midgard->data || !midgard->data->settings || !*midgard->data->settings) {
        return nullptr;
    }

    return (*midgard->data->settings)->saveGameFolder.string;
}

game::IGameCatalog* createFilesCatalog(const std::string& folder,
                                       game::ICatalogValidate* catalogValidate)
{
    using namespace game;

    const auto& catalogApi = GameCatalogApi::get();
    const auto& memory = Memory::get();

    auto* scenarios = (ScenarioDataArrayWrapped*)memory.allocate(sizeof(ScenarioDataArrayWrapped));
    catalogApi.scenarioDataArrayCtor(scenarios, "", folder.c_str(), catalogValidate, nullptr);

    auto* catalog = (CScensCatalog*)memory.allocate(sizeof(CScensCatalog));
    return catalogApi.scensCatalogCtor(catalog, scenarios);
}

struct FolderInfo
{
    fs::file_time_type time;
    int savesCount;
};

FolderInfo getFolderInfo(const fs::directory_entry& folder)
{
    std::error_code error;
    // Overwriting a file does not change time of its folder, so the newest file is used
    FolderInfo result{(fs::file_time_type::min)(), 0};
    for (fs::directory_iterator it{folder.path(), error}, end; !error && it != end;
         it.increment(error)) {
        std::error_code fileError;
        if (it->is_directory(fileError)) {
            continue;
        }

        const auto time{it->last_write_time(fileError)};
        if (!fileError) {
            result.time = (std::max)(result.time, time);
        }

        if (_wcsicmp(it->path().extension().c_str(), L".sg") == 0) {
            ++result.savesCount;
        }
    }

    if (result.time == (fs::file_time_type::min)()) {
        const auto time{folder.last_write_time(error)};
        if (!error) {
            result.time = time;
        }
    }

    return result;
}

/** Returns indices of the catalog elements in order they should be shown. */
std::vector<int> sortFiles(const game::IGameCatalog* catalog)
{
    const int count = catalog->vftable->getCount(catalog);
    if (!userSettings().saveFolders.sortByDate) {
        // Already sorted by the game
        std::vector<int> result(count);
        std::iota(result.begin(), result.end(), 0);
        return result;
    }

    std::vector<std::pair<fs::file_time_type, int>> files;
    for (int i = 0; i < count; ++i) {
        std::error_code error;
        const auto time{fs::last_write_time(catalog->vftable->getFilePath(catalog, i), error)};
        files.push_back({error ? fs::file_time_type::min() : time, i});
    }

    std::stable_sort(files.begin(), files.end(),
                     [](const auto& a, const auto& b) { return a.first > b.first; });

    std::vector<int> result;
    for (const auto& file : files) {
        result.push_back(file.second);
    }

    return result;
}

/** Shows subfolders first, then elements of the game catalog. */
class FolderCatalog : public game::IGameCatalog
{
public:
    /** Takes ownership of the root catalog. */
    FolderCatalog(game::IGameCatalog* rootCatalog,
                  const char* rootFolder,
                  game::ICatalogValidate* catalogValidate);

    static FolderCatalog* cast(game::IGameCatalog* catalog);
    static const FolderCatalog* cast(const game::IGameCatalog* catalog);

    int getCount() const;
    bool isFolder(int index) const;
    /**
     * Returns path of the current folder for the 'level up' element,
     * otherwise name of the folder and number of saves in it.
     */
    std::string getFolderText(int index) const;
    /** Returns false if the folder can not be opened, contents stay the same in this case. */
    bool openFolder(int index);

private:
    struct Folder
    {
        fs::path path;     /**< Relative to the root folder. */
        std::string title; /**< Has fake extension because the game removes it. */
        FolderInfo info;
    };

    ~FolderCatalog();

    static game::IGameCatalogVftable* getVftable();
    static std::vector<Folder> readFolders(const fs::path& root, const fs::path& current);

    game::IGameCatalog* files() const
    {
        return m_folderCatalog ? m_folderCatalog : m_rootCatalog;
    }

    /** Returns index of the element in the game catalog or -1. */
    int fileIndex(int index) const;

    static void __fastcall destructor(FolderCatalog* thisptr, int /*%edx*/, char flags);
    static int __fastcall getCount(const FolderCatalog* thisptr, int /*%edx*/);
    static const char* __fastcall getFilePath(const FolderCatalog* thisptr, int, int index);
    static const char* __fastcall getName(const FolderCatalog* thisptr, int, int index);
    static const char* __fastcall getDescription(const FolderCatalog* thisptr, int, int index);
    static int __fastcall getTurn(const FolderCatalog* thisptr, int, int index);
    static game::Category<int>* __fastcall getDifficulty(const FolderCatalog* thisptr,
                                                         int,
                                                         game::Category<int>* difficulty,
                                                         int index);
    static const game::Category<int>* __fastcall getRace(const FolderCatalog* thisptr,
                                                         int,
                                                         int index);
    static game::CMidgardID* __fastcall getCampaignId(const FolderCatalog* thisptr,
                                                      int,
                                                      game::CMidgardID* campaignId,
                                                      int index);
    static int __fastcall method9(const FolderCatalog* thisptr, int, int index);
    static void __fastcall getRaces(const FolderCatalog* thisptr,
                                    int,
                                    int index,
                                    game::CategoryList* races);

    game::IGameCatalog* m_rootCatalog;
    game::IGameCatalog* m_folderCatalog{};
    game::ICatalogValidate* m_catalogValidate;
    fs::path m_root;
    fs::path m_current;
    std::vector<Folder> m_folders;
    std::vector<int> m_files; /**< Indices of the game catalog elements in order of showing. */
};

FolderCatalog::FolderCatalog(game::IGameCatalog* rootCatalog,
                             const char* rootFolder,
                             game::ICatalogValidate* catalogValidate)
    : m_rootCatalog{rootCatalog}
    , m_catalogValidate{catalogValidate}
    , m_root{rootFolder}
    , m_folders{readFolders(m_root, {})}
    , m_files{sortFiles(rootCatalog)}
{
    vftable = getVftable();
}

FolderCatalog::~FolderCatalog()
{
    if (m_folderCatalog) {
        m_folderCatalog->vftable->destructor(m_folderCatalog, 1);
    }

    if (m_rootCatalog) {
        m_rootCatalog->vftable->destructor(m_rootCatalog, 1);
    }
}

FolderCatalog* FolderCatalog::cast(game::IGameCatalog* catalog)
{
    return catalog && catalog->vftable == getVftable() ? static_cast<FolderCatalog*>(catalog)
                                                       : nullptr;
}

const FolderCatalog* FolderCatalog::cast(const game::IGameCatalog* catalog)
{
    return cast(const_cast<game::IGameCatalog*>(catalog));
}

game::IGameCatalogVftable* FolderCatalog::getVftable()
{
    using Vftable = game::IGameCatalogVftable;

    static Vftable vftable{
        (Vftable::Destructor)destructor,
        (Vftable::GetCount)(int(__fastcall*)(const FolderCatalog*, int))getCount,
        (Vftable::GetString)getFilePath,
        (Vftable::GetString)getName,
        (Vftable::GetString)getDescription,
        (Vftable::GetInt)getTurn,
        (Vftable::GetDifficulty)getDifficulty,
        (Vftable::GetRace)getRace,
        (Vftable::GetCampaignId)getCampaignId,
        (Vftable::GetInt)method9,
        (Vftable::GetRaces)getRaces,
    };

    return &vftable;
}

std::vector<FolderCatalog::Folder> FolderCatalog::readFolders(const fs::path& root,
                                                              const fs::path& current)
{
    std::vector<Folder> folders;

    std::error_code error;
    for (fs::directory_iterator it{root / current, error}, end; !error && it != end;
         it.increment(error)) {
        std::error_code typeError;
        if (!it->is_directory(typeError)) {
            continue;
        }

        try {
            const auto name{it->path().filename()};
            folders.push_back({current / name, "[" + name.string() + "].dir", getFolderInfo(*it)});
        } catch (const std::exception&) {
            // The game is not able to open paths with characters missing in the system code page
        }
    }

    if (userSettings().saveFolders.sortByDate) {
        std::stable_sort(folders.begin(), folders.end(),
                         [](const Folder& a, const Folder& b) { return a.info.time > b.info.time; });
    } else {
        const auto less = [](unsigned char a, unsigned char b) {
            return std::tolower(a) < std::tolower(b);
        };
        std::sort(folders.begin(), folders.end(), [&less](const Folder& a, const Folder& b) {
            return std::lexicographical_compare(a.title.begin(), a.title.end(), b.title.begin(),
                                                b.title.end(), less);
        });
    }

    if (!current.empty()) {
        folders.insert(folders.begin(), {current.parent_path(), "[..].dir", {}});
    }

    return folders;
}

int FolderCatalog::getCount() const
{
    return static_cast<int>(m_folders.size() + m_files.size());
}

bool FolderCatalog::isFolder(int index) const
{
    return index >= 0 && index < static_cast<int>(m_folders.size());
}

int FolderCatalog::fileIndex(int index) const
{
    const int file = index - static_cast<int>(m_folders.size());
    return file >= 0 && file < static_cast<int>(m_files.size()) ? m_files[file] : -1;
}

std::string FolderCatalog::getFolderText(int index) const
{
    const bool levelUp = index == 0 && !m_current.empty();
    // Backslash starts formatting commands in the game texts
    if (levelUp) {
        return m_current.generic_string();
    }

    const auto& folder = m_folders[index];
    return fmt::format("{:s} ({:d})", folder.path.filename().string(), folder.info.savesCount);
}

bool FolderCatalog::openFolder(int index)
{
    // The game uses buffers of this size
    constexpr std::size_t maxPathLength{260};

    try {
        const auto folder{m_folders[index].path};
        game::IGameCatalog* catalog{};

        auto folders{readFolders(m_root, folder)};
        if (!folder.empty()) {
            const auto fullPath{m_root / folder};
            for (const auto& entry : fs::directory_iterator{fullPath}) {
                if (entry.path().native().length() >= maxPathLength) {
                    spdlog::error("Can not open save folder '{:s}', file paths are too long",
                                  fullPath.string());
                    return false;
                }
            }

            catalog = createFilesCatalog(fullPath.string(), m_catalogValidate);
        }

        auto files{sortFiles(catalog ? catalog : m_rootCatalog)};

        if (m_folderCatalog) {
            m_folderCatalog->vftable->destructor(m_folderCatalog, 1);
        }

        m_folderCatalog = catalog;
        m_files = std::move(files);
        m_current = folder;
        m_folders = std::move(folders);
        return true;
    } catch (const std::exception& e) {
        spdlog::error("Can not open save folder: {:s}", e.what());
        return false;
    } catch (...) {
        spdlog::error("Can not open save folder: unknown error");
        return false;
    }
}

void __fastcall FolderCatalog::destructor(FolderCatalog* thisptr, int /*%edx*/, char flags)
{
    if (flags & 1) {
        delete thisptr;
    } else {
        thisptr->~FolderCatalog();
    }
}

int __fastcall FolderCatalog::getCount(const FolderCatalog* thisptr, int /*%edx*/)
{
    return thisptr->getCount();
}

const char* __fastcall FolderCatalog::getFilePath(const FolderCatalog* thisptr, int, int index)
{
    if (thisptr->isFolder(index)) {
        return thisptr->m_folders[index].title.c_str();
    }

    const auto* catalog = thisptr->files();
    const int file = thisptr->fileIndex(index);
    return file < 0 ? "" : catalog->vftable->getFilePath(catalog, file);
}

const char* __fastcall FolderCatalog::getName(const FolderCatalog* thisptr, int, int index)
{
    const auto* catalog = thisptr->files();
    const int file = thisptr->fileIndex(index);
    return file < 0 ? "" : catalog->vftable->getName(catalog, file);
}

const char* __fastcall FolderCatalog::getDescription(const FolderCatalog* thisptr, int, int index)
{
    const auto* catalog = thisptr->files();
    const int file = thisptr->fileIndex(index);
    return file < 0 ? "" : catalog->vftable->getDescription(catalog, file);
}

int __fastcall FolderCatalog::getTurn(const FolderCatalog* thisptr, int, int index)
{
    const auto* catalog = thisptr->files();
    const int file = thisptr->fileIndex(index);
    return file < 0 ? 0 : catalog->vftable->getTurn(catalog, file);
}

game::Category<int>* __fastcall FolderCatalog::getDifficulty(const FolderCatalog* thisptr,
                                                             int,
                                                             game::Category<int>* difficulty,
                                                             int index)
{
    const auto* catalog = thisptr->files();
    const int file = thisptr->fileIndex(index);
    if (file < 0) {
        *difficulty = {};
        return difficulty;
    }

    return catalog->vftable->getDifficulty(catalog, difficulty, file);
}

const game::Category<int>* __fastcall FolderCatalog::getRace(const FolderCatalog* thisptr,
                                                             int,
                                                             int index)
{
    static const game::Category<int> emptyRace{};

    const auto* catalog = thisptr->files();
    const int file = thisptr->fileIndex(index);
    return file < 0 ? &emptyRace : catalog->vftable->getRace(catalog, file);
}

game::CMidgardID* __fastcall FolderCatalog::getCampaignId(const FolderCatalog* thisptr,
                                                          int,
                                                          game::CMidgardID* campaignId,
                                                          int index)
{
    const auto* catalog = thisptr->files();
    const int file = thisptr->fileIndex(index);
    if (file < 0) {
        *campaignId = game::emptyId;
        return campaignId;
    }

    return catalog->vftable->getCampaignId(catalog, campaignId, file);
}

int __fastcall FolderCatalog::method9(const FolderCatalog* thisptr, int, int index)
{
    const auto* catalog = thisptr->files();
    const int file = thisptr->fileIndex(index);
    return file < 0 ? 0 : catalog->vftable->method9(catalog, file);
}

void __fastcall FolderCatalog::getRaces(const FolderCatalog* thisptr,
                                        int,
                                        int index,
                                        game::CategoryList* races)
{
    const auto* catalog = thisptr->files();
    const int file = thisptr->fileIndex(index);
    if (file >= 0) {
        catalog->vftable->getRaces(catalog, file, races);
    }
}

/** Returns the same catalog if it can not be wrapped. */
game::IGameCatalog* wrapCatalog(game::IGameCatalog* catalog,
                                game::ICatalogValidate* catalogValidate)
{
    const char* folder = getSaveGameFolder();
    if (!catalog || !folder || !*folder) {
        return catalog;
    }

    try {
        return new FolderCatalog(catalog, folder, catalogValidate);
    } catch (const std::exception& e) {
        spdlog::error("Can not read subfolders of the save folder: {:s}", e.what());
        return catalog;
    } catch (...) {
        spdlog::error("Can not read subfolders of the save folder: unknown error");
        return catalog;
    }
}

/** Shows new contents of the catalog and selects its first element. */
template <typename T, typename Callback>
void updateListBox(T* menu,
                   game::CDialogInterf* dialog,
                   const char* listBoxName,
                   const game::IGameCatalog* catalog,
                   Callback updateCallback)
{
    const auto& dialogApi = game::CDialogInterfApi::get();
    const auto& listBoxApi = game::CListBoxInterfApi::get();

    const int count = catalog->vftable->getCount(catalog);
    if (auto* button = dialogApi.findButton(dialog, "BTN_LOAD")) {
        button->vftable->setEnabled(button, count > 0);
    }

    auto* listBox = dialogApi.findListBox(dialog, listBoxName);
    listBoxApi.setElementsTotal(listBox, count);
    if (count > 0) {
        listBoxApi.setSelectedIndex(listBox, 0);
        updateCallback(menu, 0);
    }
}

/** Returns true if a folder is selected, opens it. */
template <typename T, typename Callback>
bool openSelectedFolder(T* menu,
                        game::CDialogInterf* dialog,
                        const char* listBoxName,
                        game::IGameCatalog* catalog,
                        Callback updateCallback)
{
    auto* folderCatalog = FolderCatalog::cast(catalog);
    if (!folderCatalog) {
        return false;
    }

    const auto& listBoxApi = game::CListBoxInterfApi::get();
    auto* listBox = game::CDialogInterfApi::get().findListBox(dialog, listBoxName);
    const int index = listBoxApi.selectedIndex(listBox);
    if (!folderCatalog->isFolder(index)) {
        return false;
    }

    // Scroll to the beginning while the old contents are still there
    listBoxApi.setSelectedIndex(listBox, 0);
    if (folderCatalog->openFolder(index)) {
        updateListBox(menu, dialog, listBoxName, catalog, updateCallback);
    }

    return true;
}

} // namespace

game::CScensCatalog* __fastcall menuLoadCreateScensCatalogHooked(
    const game::CMenuLoad* thisptr,
    int /*%edx*/,
    game::ICatalogValidate* catalogValidate)
{
    auto* catalog = getOriginalFunctions().menuLoadCreateScensCatalog(thisptr, catalogValidate);
    // The game accesses this catalog only by its virtual methods
    return static_cast<game::CScensCatalog*>(wrapCatalog(catalog, catalogValidate));
}

void __fastcall menuLoadButtonLoadCallbackHooked(game::CMenuLoad* thisptr, int /*%edx*/)
{
    auto* dialog = game::CMenuBaseApi::get().getDialogInterface(thisptr);
    if (!openSelectedFolder(thisptr, dialog, "TLBOX_GAME_SLOT",
                            thisptr->menuLoadData->gameCatalog,
                            game::CMenuLoadApi::get().listBoxUpdateCallback)) {
        getOriginalFunctions().menuLoadButtonLoadCallback(thisptr);
    }
}

game::CLoadGameInterf* __fastcall loadGameInterfCtorHooked(game::CLoadGameInterf* thisptr,
                                                           int /*%edx*/,
                                                           game::ITask* task,
                                                           void* a3)
{
    getOriginalFunctions().loadGameInterfCtor(thisptr, task, a3);

    auto& catalog = thisptr->data->gameCatalog;
    auto* wrapped = wrapCatalog(catalog, nullptr);
    if (wrapped != catalog) {
        catalog = wrapped;
        updateListBox(thisptr, thisptr->dialog, "TLBOX_GAME_LIST", catalog,
                      game::CLoadGameInterfApi::get().listBoxUpdateCallback);
    }

    return thisptr;
}

void __fastcall loadGameInterfButtonLoadCallbackHooked(game::CLoadGameInterf* thisptr,
                                                       int /*%edx*/)
{
    if (!openSelectedFolder(thisptr, thisptr->dialog, "TLBOX_GAME_LIST",
                            thisptr->data->gameCatalog,
                            game::CLoadGameInterfApi::get().listBoxUpdateCallback)) {
        getOriginalFunctions().loadGameInterfButtonLoadCallback(thisptr);
    }
}

void __stdcall getCatalogDescriptionTextsHooked(const game::IGameCatalog* catalog,
                                                int index,
                                                game::String* description,
                                                game::String* info)
{
    const auto* folderCatalog = FolderCatalog::cast(catalog);
    if (!folderCatalog || !folderCatalog->isFolder(index)) {
        getOriginalFunctions().getCatalogDescriptionTexts(catalog, index, description, info);
        return;
    }

    const auto& stringApi = game::StringApi::get();
    stringApi.initFromString(description, folderCatalog->getFolderText(index).c_str());
    stringApi.initFromString(info, "");
}

} // namespace hooks
