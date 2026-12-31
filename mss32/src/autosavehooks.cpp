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

#include "autosavehooks.h"
#include "cheathooks.h"
#include "campaigninfo.h"
#include "cmdgamesavedmsg.h"
#include "effectbattle.h"
#include "game.h"
#include "gamesettings.h"
#include "midgard.h"
#include "midserverlogic.h"
#include "netmsg.h"
#include "netplayerinfo.h"
#include "originalfunctions.h"
#include "sagafile.h"
#include "sagaprogress.h"
#include "savefolders.h"
#include "savefoldershooks.h"
#include "savegameinterf.h"
#include "transferleaderhooks.h"
#include "usersettings.h"
#include "version.h"
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <intrin.h>
#include <iterator>
#include <map>
#include <regex>
#include <set>
#include <spdlog/spdlog.h>
#include <string>
#include <system_error>
#include <utility>

namespace hooks {

namespace {

constexpr char quickSaveName[]{"QuickSave"};

// All of the hooks below run on the server thread.
thread_local int suspendCount{};
thread_local const game::CMidgardID* movingPlayerId{};
thread_local const game::CMidgardID* savedMsgRecipientId{};
thread_local game::CMidServerLogic* startingScenario{};
thread_local std::string scenarioStartSaveName;
/** Names of the remote players by their player ids. Kept when AI replaces the player. */
thread_local std::map<int, std::string> opponents;
/** Date when the current game was started for the first time, DD-MM-YYYY. */
thread_local std::string gameStartDate;
/** Used when there are no remote players in the restored network game. */
thread_local std::string restoredOpponents;
/** Used by the game instead of the save folder, both on the server and on the client. */
thread_local const char* saveFolderOverride{};

struct SavedMsgRecipientScope
{
    explicit SavedMsgRecipientScope(const game::CMidgardID* recipientId)
    {
        savedMsgRecipientId = recipientId;
    }

    ~SavedMsgRecipientScope()
    {
        savedMsgRecipientId = nullptr;
    }

    SavedMsgRecipientScope(const SavedMsgRecipientScope&) = delete;
    SavedMsgRecipientScope& operator=(const SavedMsgRecipientScope&) = delete;
};

/** Changes the save folder for the game functions called by the current thread. */
struct SaveFolderScope
{
    /** Empty folder means the save folder itself. */
    explicit SaveFolderScope(const std::string& folder)
    {
        saveFolderOverride = folder.empty() ? nullptr : folder.c_str();
    }

    ~SaveFolderScope()
    {
        saveFolderOverride = nullptr;
    }

    SaveFolderScope(const SaveFolderScope&) = delete;
    SaveFolderScope& operator=(const SaveFolderScope&) = delete;
};

/**
 * The game uses buffers of 260 characters and creates temporary files in the same folder,
 * one character is for the path separator.
 */
bool isPathTooLong(std::size_t folderLength, std::size_t nameLength, const char* extension)
{
    constexpr std::size_t maxPathLength{246};
    return folderLength + 1 + nameLength + std::strlen(extension) >= maxPathLength;
}

const char* getEventName(AutosaveEvent event)
{
    switch (event) {
    case AutosaveEvent::TurnStart:
        return "TurnStart";
    case AutosaveEvent::TurnEnd:
        return "TurnEnd";
    default:
        return "Battle";
    }
}

bool isEventEnabled(AutosaveEvent event)
{
    const auto& settings = userSettings().autosave;
    if (settings.slots <= 0) {
        return false;
    }

    switch (event) {
    case AutosaveEvent::TurnStart:
        return settings.turnStart;
    case AutosaveEvent::TurnEnd:
        return settings.turnEnd;
    default:
        return settings.beforeBattle;
    }
}

bool isNetworkGame(const game::CMidServerLogicCoreData* data)
{
    return data->multiplayerGame && !data->hotseatGame;
}

/**
 * Returns true if turn of the specified player can be saved.
 * Restored network game is always continued by the host, so turns of the remote players are skipped.
 */
bool canSaveTurn(const game::CMidServerLogicCoreData* data, const game::CMidgardID* playerId)
{
    const auto* players = data->players;
    if (!players) {
        return false;
    }

    return std::any_of(players->bgn, players->end, [=](const game::NetPlayerInfo& info) {
        return info.playerId == *playerId && info.controlledByHuman
               && (!isNetworkGame(data) || info.playerNetId == data->playerNetId);
    });
}

/** Returns player name that is safe to use as a part of a file name. */
std::string getFileNamePart(const char* playerName)
{
    // Several names must fit into the path and into the list of saves
    constexpr std::size_t maxLength{16};

    std::string result{playerName ? playerName : ""};
    if (result.length() > maxLength) {
        result.resize(maxLength);
    }

    for (auto& c : result) {
        if (c == ' ') {
            c = '-';
            continue;
        }

        // The game treats text after the last dot as extension and replaces %KEYWORDS%
        if (static_cast<unsigned char>(c) < ' ' || std::strchr("<>:\"/\\|?*.%", c)) {
            c = '_';
        }
    }

    // Windows does not create files and folders with names of devices
    static const std::regex deviceName{R"((con|prn|aux|nul|com\d|lpt\d)\s*)",
                                       std::regex::icase};
    if (std::regex_match(result, deviceName)) {
        result.insert(result.begin(), '_');
    }

    return result;
}

/** Returns "_Host_Player2_Player3" for network games, otherwise empty string. */
std::string getPlayersSuffix(const game::CMidServerLogicCoreData* data)
{
    if (!isNetworkGame(data) || !data->players) {
        return {};
    }

    // The game copies these names to the scenario when players enter it,
    // at the start of the first turn only the host has already done that.
    // Do not use sessionPlayers, it is always empty in the custom lobby.
    std::string host;
    std::multiset<std::string> others;
    for (const auto* info = data->players->bgn; info != data->players->end; ++info) {
        // AI and neutral players belong to the server
        if (info->playerNetId == game::serverNetPlayerId) {
            continue;
        }

        auto name{getFileNamePart(info->name)};
        if (name.empty()) {
            continue;
        }

        if (info->playerNetId == data->playerNetId) {
            host = std::move(name);
        } else {
            others.insert(std::move(name));
        }
    }

    std::string result{host.empty() ? host : "_" + host};
    for (const auto& name : others) {
        result += "_" + name;
    }

    return result;
}

/** Returns names of the remote players separated by underscore. */
std::string getOpponents(const game::CMidServerLogicCoreData* data)
{
    if (data->players) {
        for (const auto* info = data->players->bgn; info != data->players->end; ++info) {
            // AI and neutral players belong to the server
            if (info->playerNetId == game::serverNetPlayerId
                || info->playerNetId == data->playerNetId) {
                continue;
            }

            auto name{getFileNamePart(info->name)};
            if (!name.empty()) {
                opponents[info->playerId.value] = std::move(name);
            }
        }
    }

    std::multiset<std::string> names;
    for (const auto& opponent : opponents) {
        names.insert(opponent.second);
    }

    std::string result;
    for (const auto& name : names) {
        result += (result.empty() ? "" : "_") + name;
    }

    return result.empty() ? restoredOpponents : result;
}

std::string getCurrentDate()
{
    const std::time_t now{std::time(nullptr)};
    std::tm local{};
    char buffer[16]{};
    if (localtime_s(&local, &now) == 0) {
        std::strftime(buffer, sizeof(buffer), "%d-%m-%Y", &local);
    }

    return buffer;
}

/** Finds out where to continue saving the started or restored game. */
void initializeGameFolder(const game::CMidServerLogicCoreData* data, bool newScenario)
{
    static const std::regex date{R"(\d{2}-\d{2}-\d{4})"};

    gameStartDate = getCurrentDate();
    restoredOpponents.clear();

    auto loadedFolder{takeLoadedFolder()};
    if (newScenario) {
        // The folder is left from a save that was chosen in the menu, but its game did not start
        loadedFolder.reset();
    }

    if (getSaveMode(data) == SaveMode::Saga) {
        const auto& midgardApi = game::CMidgardApi::get();
        const auto* midgard = midgardApi.instance();
        loadedFolder = getFileFolder(midgardApi.getScenarioFilePath(midgard));
    }

    if (!loadedFolder) {
        return;
    }

    setLastUsedFolder(getSaveMode(data), *loadedFolder);

    // Network/<Opponents>/<Date>
    const auto folderDate{loadedFolder->filename().string()};
    if (!isNetworkGame(data) || loadedFolder->empty()
        || *loadedFolder->begin() != getSaveModeFolder(SaveMode::Network)
        || !std::regex_match(folderDate, date)) {
        return;
    }

    gameStartDate = folderDate;
    if (std::distance(loadedFolder->begin(), loadedFolder->end()) == 3) {
        restoredOpponents = loadedFolder->parent_path().filename().string();
    }
}

/** Returns folder for autosaves of the current game and shares it with the client thread. */
std::filesystem::path updateAutosaveFolder(const game::CMidServerLogicCoreData* data)
{
    std::filesystem::path folder{getSaveModeFolder(getSaveMode(data))};
    if (isNetworkGame(data)) {
        const auto names{getOpponents(data)};
        if (!names.empty()) {
            folder /= names;
        }

        folder /= gameStartDate.empty() ? getCurrentDate() : gameStartDate;
    }

    const auto campaign{getCampaignInfo(data)};
    if (campaign) {
        folder /= getSafeFolderName(campaign->name);
        folder /= getSafeFolderName(campaign->scenario);
    }

    static thread_local std::filesystem::path loggedFolder;
    if (campaign && loggedFolder != folder) {
        spdlog::info("[campaign] {:s} '{:s}', scenario '{:s}', save folder '{:s}'",
                     campaign->saga ? "Saga" : "Campaign", campaign->name, campaign->scenario,
                     folder.string());
    }
    loggedFolder = folder;

    setCampaignPlayed(campaign && !campaign->saga);
    setAutosaveFolder(folder);
    return folder;
}

using FileNames = std::set<std::filesystem::path>;

FileNames getQuickSaves(const std::filesystem::path& folder)
{
    constexpr wchar_t prefix[]{L"QuickSave"};
    constexpr std::size_t prefixLength{std::size(prefix) - 1};

    FileNames result;
    std::error_code error;
    for (std::filesystem::directory_iterator it{folder, error}, end; !error && it != end;
         it.increment(error)) {
        auto name{it->path().filename()};
        if (_wcsnicmp(name.c_str(), prefix, prefixLength) == 0) {
            result.insert(std::move(name));
        }
    }

    return result;
}

/** Returns first unused slot name or the one that was written the longest time ago. */
std::string chooseSlot(const std::filesystem::path& folder,
                       const std::string& prefix,
                       const char* extension,
                       int slots)
{
    std::string oldest;
    std::filesystem::file_time_type oldestTime{};

    for (int slot = 1; slot <= slots; ++slot) {
        auto name{fmt::format("{:s}_{:03d}", prefix, slot)};

        std::error_code error;
        const auto time{std::filesystem::last_write_time(folder / (name + extension), error)};
        if (error) {
            return name;
        }

        if (oldest.empty() || time < oldestTime) {
            oldest = std::move(name);
            oldestTime = time;
        }
    }

    return oldest;
}

/**
 * Saves the game, returns name of the created save file or empty string.
 * Overwrites the specified save file or chooses the next slot if the name is empty.
 */
std::string saveToSlot(game::CMidServerLogic* logic,
                       const game::CMidgardID* playerId,
                       AutosaveEvent event,
                       std::string name = {})
{
    using namespace game;

    if (suspendCount || !isEventEnabled(event) || !logic || !playerId) {
        return {};
    }

    const auto* core = logic->coreData;
    if (!core || !core->objectMap || !canSaveTurn(core, playerId)) {
        return {};
    }

    const auto& midgardApi = CMidgardApi::get();
    auto* midgard = midgardApi.instance();
    if (!midgard || !midgard->data || !midgard->data->settings || !*midgard->data->settings) {
        return {};
    }

    const char* folder = (*midgard->data->settings)->saveGameFolder.string;
    if (!folder) {
        return {};
    }

    try {
        // Saga saves contain both the campaign and the current scenario
        const char* campaignFile = midgardApi.getScenarioFilePath(midgard);
        const bool saga = campaignFile && *campaignFile;
        const char* extension = saga ? ".csg" : ".sg";

        const bool useFolders = userSettings().saveFolders.enabled;
        const auto subfolder{useFolders ? updateAutosaveFolder(core) : std::filesystem::path{}};

        if (name.empty()) {
            const auto mode = core->hotseatGame       ? SaveMode::Hotseat
                              : core->multiplayerGame ? SaveMode::Network
                                                      : SaveMode::Single;
            const auto prefix{useFolders ? std::string{getEventName(event)}
                                         : fmt::format("AutoSave_{:s}_{:s}{:s}",
                                                       getSaveModeFolder(mode),
                                                       getEventName(event),
                                                       getPlayersSuffix(core))};

            name = (subfolder
                    / chooseSlot(folder / subfolder, prefix, extension,
                                 userSettings().autosave.slots))
                       .string();
        }

        if (isPathTooLong(std::strlen(folder), name.length(), extension)) {
            spdlog::error("Autosave '{:s}{:s}' is skipped, its path is too long", name, extension);
            return {};
        }

        // Do not reveal battles of the host to the remote players.
        // While the scenario starts, only its first player is ready to receive messages.
        const bool hideFromOthers = isNetworkGame(core) && event == AutosaveEvent::BeforeBattle;
        const SavedMsgRecipientScope recipientScope{hideFromOthers || startingScenario ? playerId
                                                                                       : nullptr};
        // The game saves only requests of the host.
        // The autosave flag is for saves requested by the end turn button, it affects interface.
        // Folder of the name is processed by midServerLogicSaveGameHooked.
        const bool saved = CMidServerLogicApi::get().saveGame(logic, name.c_str(), false,
                                                              campaignFile,
                                                              midgardApi.getCampaignData(midgard),
                                                              core->playerNetId);

        if (saved) {
            spdlog::info("Autosave '{:s}{:s}' in '{:s}'", name, extension, folder);
            return name;
        }

        spdlog::error("Failed to create autosave '{:s}{:s}'", name, extension);
    } catch (const std::exception& e) {
        spdlog::error("Failed to create autosave: {:s}", e.what());
    } catch (...) {
        spdlog::error("Failed to create autosave: unknown error");
    }

    return {};
}

void saveScenarioStart(game::CMidServerLogic* logic)
{
    const auto* core = logic->coreData;
    const auto* players = core ? core->players : nullptr;
    const int index = logic->currentPlayerIndex;
    if (!players || index < 0 || static_cast<std::size_t>(index) >= players->size()) {
        return;
    }

    startingScenario = logic;
    scenarioStartSaveName = saveToSlot(logic, &players->bgn[index].playerId,
                                       AutosaveEvent::TurnStart, scenarioStartSaveName);
    startingScenario = nullptr;
}

/** Returns true if the save was requested by the end turn button. */
bool isEndTurnSaveRequest(std::uintptr_t returnAddress)
{
    switch (gameVersion()) {
    case GameVersion::Akella:
    case GameVersion::Russobit:
        return returnAddress == 0x48fead;
    case GameVersion::Gog:
        return returnAddress == 0x48f9e7;
    default:
        return false;
    }
}

/** Returns true if the name was entered by the player in the save game interface. */
bool isSaveInterfRequest(std::uintptr_t returnAddress)
{
    switch (gameVersion()) {
    case GameVersion::Akella:
    case GameVersion::Russobit:
        return returnAddress == 0x4c4a6e;
    case GameVersion::Gog:
        return returnAddress == 0x4c40c7;
    default:
        return false;
    }
}

} // namespace

void autosave(game::CMidServerLogic* logic, const game::CMidgardID* playerId, AutosaveEvent event)
{
    saveToSlot(logic, playerId, event);
}

void onPlayerStartedScenario(game::CMidServerLogic* logic, bool firstPlayer, bool newScenario)
{
    startingScenario = nullptr;

    const auto* core = logic->coreData;
    if (core && firstPlayer) {
        onSagaScenarioStarted(core);
    }

    if (core && userSettings().saveFolders.enabled) {
        try {
            if (firstPlayer) {
                opponents.clear();
                initializeGameFolder(core, newScenario);
            }

            // Quick saves need the folder even if autosaves are disabled
            updateAutosaveFolder(core);
        } catch (const std::exception& e) {
            spdlog::error("Failed to choose folder for autosaves: {:s}", e.what());
        }
    }

    if (firstPlayer) {
        scenarioStartSaveName.clear();
        // Starting resources are not granted yet, see onStartingResourcesGranted
        startingScenario = newScenario ? logic : nullptr;
        return;
    }

    // Hotseat players are set up one by one and only in a new scenario, include all of them
    if (logic->coreData && logic->coreData->hotseatGame && logic->turnNumberIsZero
        && !scenarioStartSaveName.empty()) {
        saveScenarioStart(logic);
    }
}

void onStartingResourcesGranted()
{
    if (auto* logic = std::exchange(startingScenario, nullptr)) {
        saveScenarioStart(logic);
    }
}

bool __fastcall midServerLogicNextScenarioMsgHandlerHooked(game::CMidServerLogic* thisptr,
                                                           int /*%edx*/,
                                                           const void* nextScenarioMsg,
                                                           std::uint32_t playerNetId)
{
    resetCryogen();
    onSagaNextScenario(thisptr->coreData);
    rememberLeaderMaxLevel(thisptr->coreData->objectMap);
    const bool result = getOriginalFunctions()
                            .midServerLogicNextScenarioMsgHandler(thisptr, nextScenarioMsg,
                                                                  playerNetId);
    onSagaNextScenarioStarted(thisptr->coreData, result);

    // The game grants starting resources only when a new game is started from the menu,
    // onStartingResourcesGranted is not called here. The first turn is already set up.
    startingScenario = nullptr;
    if (result) {
        saveScenarioStart(thisptr);
    }

    return result;
}

game::CCmdGameSavedMsg* __fastcall cmdGameSavedMsgCtorHooked(game::CCmdGameSavedMsg* thisptr,
                                                             int /*%edx*/,
                                                             bool saved,
                                                             const char* filePath,
                                                             bool autosave)
{
    getOriginalFunctions().cmdGameSavedMsgCtor(thisptr, saved, filePath, autosave);

    if (savedMsgRecipientId) {
        thisptr->playerId = *savedMsgRecipientId;
    }

    return thisptr;
}

const char* __fastcall getSaveGameFolderHooked(const game::GameSettings* const* thisptr,
                                               int /*%edx*/)
{
    return saveFolderOverride ? saveFolderOverride
                              : getOriginalFunctions().getSaveGameFolder(thisptr);
}

/**
 * The window of saving waits for this message, the original function always sends it.
 * Requests of the remote players are ignored in the same way as the game does.
 */
static void sendSaveFailedMsg(game::CMidServerLogic* logic,
                              const char* name,
                              bool autosave,
                              std::uint32_t playerNetId)
{
    using namespace game;

    const auto* data = logic->coreData;
    if (!data || (!data->hotseatGame && playerNetId != data->playerNetId)) {
        return;
    }

    // CMidServerLogicCore::sendNetMsg
    using SendNetMsg = void(__thiscall*)(CMidServerLogicCore* thisptr, const CNetMsg* message);
    constexpr std::size_t sendNetMsgIndex{3};

    CCmdGameSavedMsg message{};
    CCmdGameSavedMsgApi::get().constructor(&message, false, name ? name : "", autosave);
    const auto sendNetMsg = static_cast<const SendNetMsg*>(logic->CMidServerLogicCore::vftable)
        [sendNetMsgIndex];
    auto* netMessage = reinterpret_cast<CNetMsg*>(&message);
    sendNetMsg(logic, netMessage);
    message.vftable->destructor(netMessage, 0);
}

bool __fastcall midServerLogicSaveGameHooked(game::CMidServerLogic* thisptr,
                                             int /*%edx*/,
                                             const char* name,
                                             int autosave,
                                             const char* campaignFile,
                                             void* campaignData,
                                             std::uint32_t playerNetId)
{
    const auto& midgardApi = game::CMidgardApi::get();
    const bool saga = campaignFile && *campaignFile;
    if (saga) {
        // The game does not check the index and reads scenarios out of bounds
        if (!updateSagaScenarioIndex("Before saving")) {
            spdlog::error("[campaign] '{:s}' is not saved", name ? name : "");
            sendSaveFailedMsg(thisptr, name, autosave != 0, playerNetId);
            return false;
        }

        // The index could change while the request was waiting
        campaignData = midgardApi.getCampaignData(midgardApi.instance());
    }

    const auto save = [&](const char* saveName) {
        const bool result = getOriginalFunctions().midServerLogicSaveGame(thisptr, saveName,
                                                                          autosave, campaignFile,
                                                                          campaignData,
                                                                          playerNetId);
        if (saga) {
            updateSagaScenarioIndex("After saving");
        }

        return result;
    };

    const auto root{getSaveRoot()};
    if (!name || root.empty()) {
        return save(name);
    }

    if (!userSettings().saveFolders.enabled) {
        return save(name);
    }

    const std::filesystem::path path{name};
    auto subfolder{path.parent_path()};
    if (!isSafeSubfolder(subfolder)) {
        spdlog::error("Wrong save folder '{:s}'", subfolder.string());
        sendSaveFailedMsg(thisptr, name, autosave != 0, playerNetId);
        return false;
    }

    std::error_code error;
    const auto fileName{path.filename().string()};
    const char* extension{saga ? ".csg" : ".sg"};
    auto folder{root / subfolder};
    std::filesystem::create_directories(folder, error);
    if (!std::filesystem::is_directory(folder, error)
        || isPathTooLong(folder.string().length(), fileName.length(), extension)) {
        // It is better to have the save in the main folder than not to have it at all
        spdlog::error("Can not save '{:s}' to folder '{:s}', the main one is used", fileName,
                      folder.string());
        subfolder.clear();
        folder = root;
    }

    const std::filesystem::path expected{fileName + extension};
    const auto quickSaves{getQuickSaves(folder)};
    const auto previousTime{std::filesystem::last_write_time(folder / expected, error)};
    const bool existed = !error;

    const auto folderPath{folder.string()};
    bool saved{};
    {
        const SaveFolderScope folderScope{folderPath};
        saved = save(fileName.c_str());
    }

    if (!saved) {
        return false;
    }

    // While Ctrl is pressed the wrapper writes any save to QuickSaveNNN.sg of the same folder
    auto newQuickSaves{getQuickSaves(folder)};
    const bool expectedCreated = newQuickSaves.count(expected) && !quickSaves.count(expected);
    if (!saga && !expectedCreated) {
        for (const auto& file : newQuickSaves) {
            if (quickSaves.count(file)) {
                continue;
            }

            std::filesystem::rename(folder / file, folder / expected, error);
            if (error) {
                spdlog::error("Failed to rename '{:s}' to '{:s}': {:s}", file.string(),
                              expected.string(), error.message());
            }
            break;
        }
    }

    // The game informs only clients about errors
    const auto time{std::filesystem::last_write_time(folder / expected, error)};
    if (error || (existed && time == previousTime)) {
        spdlog::error("Save file '{:s}' was not written", (subfolder / expected).string());
        return false;
    }

    spdlog::info("Saved '{:s}'", (subfolder / expected).string());
    if (saga) {
        spdlog::info("[campaign] Scenarios in the save: {:d}",
                     readSagaScenarios(folder / expected).size());
    }

    if (thisptr->coreData) {
        setLastUsedFolder(getSaveMode(thisptr->coreData), subfolder);
    }

    return true;
}

void __fastcall sendSaveGameMsgHooked(game::CPhaseGame* thisptr,
                                      int /*%edx*/,
                                      const char* name,
                                      bool autosave)
{
    const auto& original = getOriginalFunctions().sendSaveGameMsg;
    if (!name) {
        original(thisptr, name, autosave);
        return;
    }

    const bool saveInterf = isSaveInterfRequest(
        reinterpret_cast<std::uintptr_t>(_ReturnAddress()));

    try {
        std::filesystem::path folder;
        std::string fileName{name};
        if (!saveInterf) {
            // Quick save, the original autosave or save at the start of a campaign
            folder = getAutosaveFolder();
            if (fileName == quickSaveName) {
                fileName = chooseQuickSaveName(getSaveRoot() / folder, isSagaPlayed());
            }
        } else {
            folder = getSaveInterfFolder();
            setSaveFolder(getCurrentSaveMode(), folder);
        }

        original(thisptr, (folder / fileName).string().c_str(), autosave);
    } catch (const std::exception& e) {
        spdlog::error("Failed to choose folder for the save '{:s}': {:s}", name, e.what());
        original(thisptr, name, autosave);
    }
}

bool __stdcall isSaveReadOnlyHooked(const char* name)
{
    auto folder{(getSaveRoot() / getSaveInterfFolder()).string()};
    if (isPathTooLong(folder.length(), name ? std::strlen(name) : 0, ".csg")) {
        // The save will be created in the main folder, see midServerLogicSaveGameHooked
        folder.clear();
    }

    const SaveFolderScope folderScope{folder};
    return getOriginalFunctions().isSaveReadOnly(name);
}

void __fastcall loadSaveFileHooked(game::CMidgard* thisptr, int /*%edx*/, const char* filePath)
{
    setLoadedFile(filePath);
    getOriginalFunctions().loadSaveFile(thisptr, filePath);
}

void __fastcall sendSaveGameMsgToServerHooked(void* thisptr,
                                              int /*%edx*/,
                                              const char* saveFilename)
{
    // Quick save uses the same function
    const auto& settings = userSettings().autosave;
    if (settings.slots > 0 && !settings.original
        && isEndTurnSaveRequest(reinterpret_cast<std::uintptr_t>(_ReturnAddress()))) {
        return;
    }

    getOriginalFunctions().sendSaveGameMsgToServer(thisptr, saveFilename);
}

TurnStartAutosave::TurnStartAutosave(game::CMidServerLogic* logic,
                                     const game::CMidgardID* playerId)
    : logic{logic}
    , playerId{playerId}
{ }

TurnStartAutosave::~TurnStartAutosave()
{
    autosave(logic, playerId, AutosaveEvent::TurnStart);
}

AutosaveSuspendScope::AutosaveSuspendScope()
{
    ++suspendCount;
}

AutosaveSuspendScope::~AutosaveSuspendScope()
{
    --suspendCount;
}

StackMoveAutosaveScope::StackMoveAutosaveScope(const game::CMidgardID* playerId)
{
    movingPlayerId = playerId;
}

StackMoveAutosaveScope::~StackMoveAutosaveScope()
{
    movingPlayerId = nullptr;
}

void autosaveBeforeBattle(game::CMidServerLogic* logic,
                          const game::List<game::IEventEffect*>* effects)
{
    // Only the first list belongs to the move itself
    const auto* playerId = std::exchange(movingPlayerId, nullptr);
    if (!playerId || !effects) {
        return;
    }

    for (const auto* effect : *effects) {
        if (game::isEffectBattle(effect)) {
            autosave(logic, playerId, AutosaveEvent::BeforeBattle);
            return;
        }
    }
}

bool __fastcall midServerLogicEndTurnHooked(game::CMidServerLogic** thisptr,
                                            int /*%edx*/,
                                            const game::CMidgardID* playerId)
{
    // The turn still belongs to the player, so the restored game continues at its very end
    if (thisptr && *thisptr && playerId
        && game::CMidServerLogicApi::get().isCurrentPlayer(*thisptr, playerId)) {
        autosave(*thisptr, playerId, AutosaveEvent::TurnEnd);
    }

    return getOriginalFunctions().midServerLogicEndTurn(thisptr, playerId);
}

} // namespace hooks
