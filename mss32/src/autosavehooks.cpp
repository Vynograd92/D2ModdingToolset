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
#include "cmdgamesavedmsg.h"
#include "effectbattle.h"
#include "game.h"
#include "gamesettings.h"
#include "midgard.h"
#include "midserverlogic.h"
#include "netmsg.h"
#include "netplayerinfo.h"
#include "originalfunctions.h"
#include "usersettings.h"
#include "version.h"
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <intrin.h>
#include <map>
#include <set>
#include <spdlog/spdlog.h>
#include <string>
#include <system_error>
#include <utility>

namespace hooks {

namespace {

// All of the hooks below run on the server thread.
thread_local int suspendCount{};
thread_local const game::CMidgardID* movingPlayerId{};
thread_local const game::CMidgardID* savedMsgRecipientId{};
thread_local game::CMidServerLogic* startingScenario{};
thread_local std::string scenarioStartSaveName;
/** Names of the remote players by their player ids. Kept when AI replaces the player. */
thread_local std::map<int, std::string> opponents;
/** Used by the game instead of the save folder while autosave is being created. */
thread_local const char* saveFolderOverride{};

/** Resets temporary state of the hooks even if the game fails to save. */
struct SaveCallScope
{
    SaveCallScope(const game::CMidgardID* recipientId, const char* folder)
    {
        savedMsgRecipientId = recipientId;
        saveFolderOverride = folder;
    }

    ~SaveCallScope()
    {
        savedMsgRecipientId = nullptr;
        saveFolderOverride = nullptr;
    }

    SaveCallScope(const SaveCallScope&) = delete;
    SaveCallScope& operator=(const SaveCallScope&) = delete;
};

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

const char* getModeName(const game::CMidServerLogicCoreData* data)
{
    // Hotseat is a multiplayer game too
    if (data->hotseatGame) {
        return "Hotseat";
    }

    return data->multiplayerGame ? "Network" : "Single";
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

/**
 * Returns folder name for autosaves of a network game, it consists of the remote players names.
 * Returns empty string if autosaves should be created in the save folder.
 */
std::string getOpponentsFolder(const game::CMidServerLogicCoreData* data)
{
    // Otherwise player will not see the saves
    if (!userSettings().saveFolders.enabled || !isNetworkGame(data) || !data->players) {
        return {};
    }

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

    std::multiset<std::string> names;
    for (const auto& opponent : opponents) {
        names.insert(opponent.second);
    }

    std::string result;
    for (const auto& name : names) {
        result += (result.empty() ? "" : "_") + name;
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
        const char* extension = campaignFile && *campaignFile ? ".csg" : ".sg";

        std::string opponentsFolder;
        if (name.empty()) {
            auto prefix{fmt::format("AutoSave_{:s}_{:s}{:s}", getModeName(core),
                                    getEventName(event), getPlayersSuffix(core))};

            // Load menus do not show saga saves in subfolders
            const auto subfolder{campaignFile && *campaignFile ? std::string{}
                                                               : getOpponentsFolder(core)};
            if (!subfolder.empty()) {
                const auto path{std::filesystem::path{folder} / subfolder};
                std::error_code error;
                std::filesystem::create_directories(path, error);
                if (std::filesystem::is_directory(path, error)) {
                    opponentsFolder = path.string();
                    folder = opponentsFolder.c_str();
                    prefix = getEventName(event);
                } else {
                    spdlog::error("Failed to create autosave folder '{:s}'", path.string());
                }
            }

            name = chooseSlot(folder, prefix, extension, userSettings().autosave.slots);
        }

        // The game uses buffers of this size, one character is for the path separator
        constexpr std::size_t maxPathLength{260};
        if (std::strlen(folder) + 1 + name.length() + std::strlen(extension) >= maxPathLength) {
            spdlog::error("Autosave '{:s}{:s}' is skipped, its path is too long", name, extension);
            return {};
        }

        // Do not reveal battles of the host to the remote players.
        // While the scenario starts, only its first player is ready to receive messages.
        const bool hideFromOthers = isNetworkGame(core) && event == AutosaveEvent::BeforeBattle;
        const SaveCallScope saveCallScope{hideFromOthers || startingScenario ? playerId : nullptr,
                                          opponentsFolder.empty() ? nullptr
                                                                  : opponentsFolder.c_str()};
        // The game saves only requests of the host.
        // The autosave flag is for saves requested by the end turn button, it affects interface.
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

} // namespace

void autosave(game::CMidServerLogic* logic, const game::CMidgardID* playerId, AutosaveEvent event)
{
    saveToSlot(logic, playerId, event);
}

void onPlayerStartedScenario(game::CMidServerLogic* logic, bool firstPlayer, bool newScenario)
{
    startingScenario = nullptr;

    if (firstPlayer) {
        scenarioStartSaveName.clear();
        opponents.clear();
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
