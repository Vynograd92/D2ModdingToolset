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
#include "editboxinterf.h"
#include "gamecatalog.h"
#include "gamesettings.h"
#include "listbox.h"
#include "loadgameinterf.h"
#include "mempool.h"
#include "menubase.h"
#include "menuload.h"
#include "midgard.h"
#include "originalfunctions.h"
#include "savefolders.h"
#include "savegameinterf.h"
#include "usersettings.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <numeric>
#include <optional>
#include <regex>
#include <spdlog/spdlog.h>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace hooks {

namespace {

namespace fs = std::filesystem;

/** Folder currently shown in the save game interface. Used by the client thread only. */
std::optional<fs::path> saveInterfFolder;

/** Makes sortable text from the folder names like 31-12-2026. */
std::string getSortKey(const std::string& name)
{
    static const std::regex date{R"(\[(\d{2})-(\d{2})-(\d{4})\]\.dir)"};

    std::smatch match;
    if (std::regex_match(name, match, date)) {
        return match[3].str() + match[2].str() + match[1].str();
    }

    return name;
}

/** Files shown by the catalog. */
enum class CatalogFiles
{
    Saves, /**< .sg */
    Sagas, /**< .csg */
    All,
};

game::IGameCatalog* createSagaCatalog(const std::string& folder)
{
    using namespace game;

    const auto& catalogApi = GameCatalogApi::get();
    const auto& memory = Memory::get();

    auto* sagas = (SagaDataArray*)memory.allocate(sizeof(SagaDataArray));
    catalogApi.sagaDataArrayCtor(sagas, folder.c_str(), 0);

    auto* catalog = (CCustomCampaignCatalog*)memory.allocate(sizeof(CCustomCampaignCatalog));
    return catalogApi.sagaCatalogCtor(catalog, sagas);
}

game::IGameCatalog* createSavesCatalog(const std::string& folder,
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

game::IGameCatalog* createFilesCatalog(const std::string& folder,
                                       CatalogFiles files,
                                       game::ICatalogValidate* catalogValidate)
{
    using namespace game;

    switch (files) {
    case CatalogFiles::Saves:
        return createSavesCatalog(folder, catalogValidate);
    case CatalogFiles::Sagas:
        return createSagaCatalog(folder);
    default:
        break;
    }

    auto* saves = createSavesCatalog(folder, catalogValidate);
    auto* sagas = createSagaCatalog(folder);
    auto* catalog = (CMergedCatalog*)Memory::get().allocate(sizeof(CMergedCatalog));
    return GameCatalogApi::get().mergedCatalogCtor(catalog, saves, sagas);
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

        const auto extension{it->path().extension()};
        if (_wcsicmp(extension.c_str(), L".sg") == 0
            || _wcsicmp(extension.c_str(), L".csg") == 0) {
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
                  const fs::path& rootFolder,
                  CatalogFiles catalogFiles,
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
    bool openFolder(const fs::path& folder);
    /** Returns the current folder, relative to the root one. */
    const fs::path& getFolder() const;
    /** Returns index of the first save file, 0 if there are only folders. */
    int getFirstFile() const;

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
    CatalogFiles m_catalogFiles;
    game::ICatalogValidate* m_catalogValidate;
    fs::path m_root;
    fs::path m_current;
    std::vector<Folder> m_folders;
    std::vector<int> m_files; /**< Indices of the game catalog elements in order of showing. */
};

FolderCatalog::FolderCatalog(game::IGameCatalog* rootCatalog,
                             const fs::path& rootFolder,
                             CatalogFiles catalogFiles,
                             game::ICatalogValidate* catalogValidate)
    : m_rootCatalog{rootCatalog}
    , m_catalogFiles{catalogFiles}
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
            const auto first{getSortKey(a.title)};
            const auto second{getSortKey(b.title)};
            return std::lexicographical_compare(first.begin(), first.end(), second.begin(),
                                                second.end(), less);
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

const fs::path& FolderCatalog::getFolder() const
{
    return m_current;
}

int FolderCatalog::getFirstFile() const
{
    return m_files.empty() ? 0 : static_cast<int>(m_folders.size());
}

bool FolderCatalog::openFolder(int index)
{
    // Do not pass a reference, contents of the catalog are about to change
    const auto folder{m_folders[index].path};
    return openFolder(folder);
}

bool FolderCatalog::openFolder(const fs::path& folder)
{
    // The game uses buffers of this size
    constexpr std::size_t maxPathLength{260};

    try {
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

            catalog = createFilesCatalog(fullPath.string(), m_catalogFiles, m_catalogValidate);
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
                                CatalogFiles catalogFiles,
                                game::ICatalogValidate* catalogValidate,
                                const fs::path& folder)
{
    const auto root{getSaveRoot()};
    if (!catalog || root.empty()) {
        return catalog;
    }

    try {
        auto* result = new FolderCatalog(catalog, root, catalogFiles, catalogValidate);
        if (!folder.empty()) {
            // Shows the save folder itself in case of an error
            result->openFolder(folder);
        }

        return result;
    } catch (const std::exception& e) {
        spdlog::error("Can not read subfolders of the save folder: {:s}", e.what());
        return catalog;
    } catch (...) {
        spdlog::error("Can not read subfolders of the save folder: unknown error");
        return catalog;
    }
}

int getFirstFile(const game::IGameCatalog* catalog)
{
    const auto* folderCatalog = FolderCatalog::cast(catalog);
    return folderCatalog ? folderCatalog->getFirstFile() : 0;
}

SaveMode getMenuMode(const game::CMenuLoad* menu)
{
    const auto& menuApi = game::CMenuLoadApi::get();
    const void* vftable = menu->CMenuBase::vftable;
    if (vftable == menuApi.hotseatVftable) {
        return SaveMode::Hotseat;
    }

    if (vftable == menuApi.campaignVftable) {
        return SaveMode::Campaign;
    }

    if (vftable == menuApi.sagaVftable) {
        return SaveMode::Saga;
    }

    // Set by all the menus except for the network ones
    return menu->menuLoadData->useWaitInterf ? SaveMode::Single : SaveMode::Network;
}

/** Player types name of the save there. */
game::CEditBoxInterf* findSaveNameEditBox(game::CSaveGameInterf* interf)
{
    return game::CDialogInterfApi::get().findEditBox(interf->dialog, "EDIT_SAVE_EDIT");
}

/** Shows new contents of the catalog and selects its first save file. */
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
        const int index = getFirstFile(catalog);
        listBoxApi.setSelectedIndex(listBox, index);
        updateCallback(menu, index);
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
    return static_cast<game::CScensCatalog*>(
        wrapCatalog(catalog, CatalogFiles::Saves, catalogValidate,
                    getLoadFolder(getMenuMode(thisptr))));
}

game::CScensCatalog* __fastcall menuLoadCreateSagaCatalogHooked(
    const game::CMenuLoad* thisptr,
    int /*%edx*/,
    game::ICatalogValidate* catalogValidate)
{
    auto* catalog = getOriginalFunctions().menuLoadCreateSagaCatalog(thisptr, catalogValidate);
    return static_cast<game::CScensCatalog*>(
        wrapCatalog(catalog, CatalogFiles::Sagas, nullptr, getLoadFolder(SaveMode::Saga)));
}

void __fastcall menuLoadSetupGameCatalogHooked(game::CMenuLoad* thisptr, int /*%edx*/)
{
    getOriginalFunctions().menuLoadSetupGameCatalog(thisptr);

    // The game selects the first element, skip the folders
    const int index = getFirstFile(thisptr->menuLoadData->gameCatalog);
    if (index > 0) {
        auto* dialog = game::CMenuBaseApi::get().getDialogInterface(thisptr);
        auto* listBox = game::CDialogInterfApi::get().findListBox(dialog, "TLBOX_GAME_SLOT");
        game::CListBoxInterfApi::get().setSelectedIndex(listBox, index);
        game::CMenuLoadApi::get().listBoxUpdateCallback(thisptr, index);
    }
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
    auto* wrapped = wrapCatalog(catalog, CatalogFiles::All, nullptr,
                                getLoadFolder(getCurrentSaveMode()));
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

game::CSaveGameInterf* __fastcall saveGameInterfCtorHooked(game::CSaveGameInterf* thisptr,
                                                           int /*%edx*/,
                                                           game::ITask* task,
                                                           void* a3)
{
    saveInterfFolder.reset();
    return getOriginalFunctions().saveGameInterfCtor(thisptr, task, a3);
}

game::CScensCatalog* __cdecl saveGameInterfCreateCatalogHooked()
{
    auto* catalog = getOriginalFunctions().saveGameInterfCreateCatalog();
    // The folder is already set when the catalog is updated after a file was deleted
    if (!saveInterfFolder) {
        saveInterfFolder = getSaveFolder(getCurrentSaveMode());
    }

    auto* wrapped = wrapCatalog(catalog, isSagaPlayed() ? CatalogFiles::Sagas : CatalogFiles::Saves,
                                nullptr, *saveInterfFolder);
    const auto* folderCatalog = FolderCatalog::cast(wrapped);
    saveInterfFolder = folderCatalog ? folderCatalog->getFolder() : fs::path{};
    // The game accesses this catalog only by its virtual methods
    return static_cast<game::CScensCatalog*>(wrapped);
}

void __fastcall saveGameInterfListBoxUpdateCallbackHooked(game::CSaveGameInterf* thisptr,
                                                          int /*%edx*/,
                                                          int index)
{
    getOriginalFunctions().saveGameInterfListBoxUpdateCallback(thisptr, index);

    const auto* catalog = FolderCatalog::cast(thisptr->data->gameCatalog);
    if (catalog && catalog->isFolder(index)) {
        game::CEditBoxInterfApi::get().setString(findSaveNameEditBox(thisptr), "");
    }
}

void __fastcall saveGameInterfButtonSaveCallbackHooked(game::CSaveGameInterf* thisptr,
                                                       int /*%edx*/)
{
    auto* editBox = findSaveNameEditBox(thisptr);
    const char* name = editBox->data->editBoxData.inputString.string;
    // Player has selected a folder and then entered the name: save to the current folder
    const bool nameEntered = name && *name;

    auto* catalog = thisptr->data->gameCatalog;
    if (nameEntered
        || !openSelectedFolder(thisptr, thisptr->dialog, "TLBOX_SAVE_LIST", catalog,
                               game::CSaveGameInterfApi::get().listBoxUpdateCallback)) {
        getOriginalFunctions().saveGameInterfButtonSaveCallback(thisptr);
        return;
    }

    saveInterfFolder = FolderCatalog::cast(catalog)->getFolder();
    // The same as when the interface opens, prevents accidental overwriting
    game::CEditBoxInterfApi::get().setString(editBox, "");
}

void __fastcall saveGameInterfButtonDeleteCallbackHooked(game::CSaveGameInterf* thisptr,
                                                         int /*%edx*/)
{
    if (const auto* catalog = FolderCatalog::cast(thisptr->data->gameCatalog)) {
        auto* listBox = game::CDialogInterfApi::get().findListBox(thisptr->dialog,
                                                                  "TLBOX_SAVE_LIST");
        const int index = game::CListBoxInterfApi::get().selectedIndex(listBox);
        if (index < 0 || index >= catalog->getCount() || catalog->isFolder(index)) {
            return;
        }
    }

    getOriginalFunctions().saveGameInterfButtonDeleteCallback(thisptr);
}

std::filesystem::path getSaveInterfFolder()
{
    return saveInterfFolder ? *saveInterfFolder : fs::path{};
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
