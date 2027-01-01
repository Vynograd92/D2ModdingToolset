/*
 * This file is part of the modding toolset for Disciples 2.
 * (https://github.com/VladimirMakeev/D2ModdingToolset)
 * Copyright (C) 2020 Vladimir Makeev.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#include "usersettings.h"

#include "scripts.h"
#include "utils.h"

#include <algorithm>
#include <limits>
#include <string>
#include <unordered_map>
#include <spdlog/spdlog.h>

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

namespace hooks {

template <typename T>
static T readSetting(const sol::table& table,
                     const char* name,
                     T def,
                     T min = std::numeric_limits<T>::min(),
                     T max = std::numeric_limits<T>::max())
{
    return std::clamp<T>(table.get_or(name, def), min, max);
}

static std::string readSetting(const sol::table& table, const char* name, const std::string& def)
{
    return table.get_or(name, def);
}

static Color readColor(const sol::table& table, const Color& def)
{
    Color color{};
    color.r = readSetting(table, "red", def.r);
    color.g = readSetting(table, "green", def.g);
    color.b = readSetting(table, "blue", def.b);

    return color;
}

static void readCustomSortSettings(const sol::table& table, UserSettings& settings)
{
    settings.customSortOrder.clear();

    auto arr = table.get<sol::optional<sol::table>>("customSortOrder");
    if (!arr.has_value())
        return;

    for (auto& kv : arr.value())
        settings.customSortOrder.push_back(kv.second.as<std::string>());
}

static std::uint32_t parseKeyCode(std::string key)
{
    std::transform(key.begin(), key.end(), key.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });

    if (key.empty())
        return 0;

    if (key.size() == 1)
        return key[0];

    static const std::unordered_map<std::string, std::uint32_t> keys = {
        {"TAB", VK_TAB},           {"SPACE", VK_SPACE},     {"ENTER", VK_RETURN},
        {"RETURN", VK_RETURN},     {"ESC", VK_ESCAPE},      {"ESCAPE", VK_ESCAPE},
        {"BACKSPACE", VK_BACK},    {"DELETE", VK_DELETE},   {"INSERT", VK_INSERT},
        {"HOME", VK_HOME},         {"END", VK_END},         {"PAGEUP", VK_PRIOR},
        {"PAGEDOWN", VK_NEXT},

        {"LEFT", VK_LEFT},         {"RIGHT", VK_RIGHT},     {"UP", VK_UP},
        {"DOWN", VK_DOWN},

        {"CTRL", VK_CONTROL},      {"SHIFT", VK_SHIFT},     {"ALT", VK_MENU},

        {"NUM0", VK_NUMPAD0},      {"NUM1", VK_NUMPAD1},    {"NUM2", VK_NUMPAD2},
        {"NUM3", VK_NUMPAD3},      {"NUM4", VK_NUMPAD4},    {"NUM5", VK_NUMPAD5},
        {"NUM6", VK_NUMPAD6},      {"NUM7", VK_NUMPAD7},    {"NUM8", VK_NUMPAD8},
        {"NUM9", VK_NUMPAD9},

        {"PLUS", VK_OEM_PLUS},     {"MINUS", VK_OEM_MINUS}, {"COMMA", VK_OEM_COMMA},
        {"PERIOD", VK_OEM_PERIOD},
    };

    auto it = keys.find(key);
    if (it != keys.end())
        return it->second;

    if (key[0] == 'F') {
        int number = std::atoi(key.c_str() + 1);
        if (number >= 1 && number <= 24)
            return VK_F1 + number - 1;
    }

    return 0;
}

static std::string keyCodeToString(std::uint32_t key)
{
    if (key >= 'A' && key <= 'Z')
        return std::string(1, static_cast<char>(key));

    if (key >= '0' && key <= '9')
        return std::string(1, static_cast<char>(key));

    if (key >= VK_F1 && key <= VK_F24)
        return "F" + std::to_string(key - VK_F1 + 1);

    switch (key) {
    case VK_TAB:
        return "TAB";
    case VK_SPACE:
        return "SPACE";
    case VK_RETURN:
        return "ENTER";
    case VK_ESCAPE:
        return "ESC";
    case VK_BACK:
        return "BACKSPACE";
    case VK_DELETE:
        return "DELETE";
    case VK_INSERT:
        return "INSERT";
    case VK_HOME:
        return "HOME";
    case VK_END:
        return "END";
    case VK_PRIOR:
        return "PAGEUP";
    case VK_NEXT:
        return "PAGEDOWN";

    case VK_LEFT:
        return "LEFT";
    case VK_RIGHT:
        return "RIGHT";
    case VK_UP:
        return "UP";
    case VK_DOWN:
        return "DOWN";

    case VK_NUMPAD0:
        return "NUM0";
    case VK_NUMPAD1:
        return "NUM1";
    case VK_NUMPAD2:
        return "NUM2";
    case VK_NUMPAD3:
        return "NUM3";
    case VK_NUMPAD4:
        return "NUM4";
    case VK_NUMPAD5:
        return "NUM5";
    case VK_NUMPAD6:
        return "NUM6";
    case VK_NUMPAD7:
        return "NUM7";
    case VK_NUMPAD8:
        return "NUM8";
    case VK_NUMPAD9:
        return "NUM9";

    case VK_OEM_PLUS:
        return "PLUS";
    case VK_OEM_MINUS:
        return "MINUS";
    case VK_OEM_COMMA:
        return "COMMA";
    case VK_OEM_PERIOD:
        return "PERIOD";
    }

    return "";
}
static void readHotkey(const sol::table& table, const char* name, Hotkey& value, const Hotkey& def)
{
    auto hotkey = table.get<sol::optional<sol::table>>(name);
    if (!hotkey.has_value()) {
        value = def;
        return;
    }

    value.key = parseKeyCode(readSetting(hotkey.value(), "key", keyCodeToString(def.key)));

    value.ctrl = readSetting(hotkey.value(), "ctrl", def.ctrl);
    value.shift = readSetting(hotkey.value(), "shift", def.shift);
    value.alt = readSetting(hotkey.value(), "alt", def.alt);
}

static void readHotkeySettings(const sol::table& table, Hotkeys& value)
{
    const auto& def = defaultUserSettings().hotkeys;

    value = def;

    auto category = table.get<sol::optional<sol::table>>("hotkeys");
    if (!category.has_value())
        return;

    readHotkey(category.value(), "openSelectedObject", value.openSelectedObject,
               def.openSelectedObject);

    readHotkey(category.value(), "quickSave", value.quickSave, def.quickSave);

    readHotkey(category.value(), "customPathLayer", value.customPathLayer, def.customPathLayer);

    readHotkey(category.value(), "gameReference", value.gameReference, def.gameReference);

    readHotkey(category.value(), "toggleMapObjects", value.toggleMapObjects, def.toggleMapObjects);

    readHotkey(category.value(), "battleOptions", value.battleOptions, def.battleOptions);
    readHotkey(category.value(), "replayOwnTurn", value.replayOwnTurn, def.replayOwnTurn);
    readHotkey(category.value(), "replayOtherTurns", value.replayOtherTurns, def.replayOtherTurns);
    readHotkey(category.value(), "turnSummary", value.turnSummary, def.turnSummary);
}

static void readUnitEncyclopediaSettings(const sol::table& table, UnitEncyclopedia& value)
{
    const auto& def = defaultUserSettings().unitEncyclopedia;

    auto category = table.get<sol::optional<sol::table>>("unitEncyclopedia");
    if (!category.has_value()) {
        value = def;

        // Backward compatibility
        value.detailedAttackDescription = readSetting(table, "detailedAttackDescription",
                                                      def.detailedAttackDescription);
        return;
    }

    value.detailedUnitDescription = readSetting(category.value(), "detailedUnitDescription",
                                                def.detailedUnitDescription);

    value.detailedAttackDescription = readSetting(category.value(), "detailedAttackDescription",
                                                  def.detailedAttackDescription);

    value.displayDynamicUpgradeValues = readSetting(category.value(), "displayDynamicUpgradeValues",
                                                    def.displayDynamicUpgradeValues);

    value.displayBonusHp = readSetting(category.value(), "displayBonusHp", def.displayBonusHp);

    value.displayBonusXp = readSetting(category.value(), "displayBonusXp", def.displayBonusXp);

    value.displayInfiniteAttackIndicator = readSetting(category.value(),
                                                       "displayInfiniteAttackIndicator",
                                                       def.displayInfiniteAttackIndicator);

    value.displayCriticalHitTextInAttackName = readSetting(category.value(),
                                                           "displayCriticalHitTextInAttackName",
                                                           def.displayCriticalHitTextInAttackName);

    value.updateOnShiftKeyPress = readSetting(category.value(), "updateOnShiftKeyPress",
                                              def.updateOnShiftKeyPress);

    value.updateOnCtrlKeyPress = readSetting(category.value(), "updateOnCtrlKeyPress",
                                             def.updateOnCtrlKeyPress);

    value.updateOnAltKeyPress = readSetting(category.value(), "updateOnAltKeyPress",
                                            def.updateOnAltKeyPress);

}
static void readMovementDisplaySettings(const sol::table& table, MovementDisplay& value)
{
    const auto& def = defaultUserSettings().movementDisplay;

    value = def;

    auto movement = table.get<sol::optional<sol::table>>("movementCost");
    if (!movement.has_value())
        return;

    value.show = readSetting(movement.value(), "show", def.show);

    value.showMovementAfterAction = readSetting(movement.value(), "showMovementAfterAction",
                                                def.showMovementAfterAction);

    value.previewWhileWaiting = readSetting(movement.value(), "previewWhileWaiting",
                                            def.previewWhileWaiting);

    auto textColor = movement.value().get<sol::optional<sol::table>>("textColor");

    if (textColor.has_value())
        value.textColor = readColor(textColor.value(), def.textColor);

    auto outlineColor = movement.value().get<sol::optional<sol::table>>("outlineColor");

    if (outlineColor.has_value())
        value.outlineColor = readColor(outlineColor.value(), def.outlineColor);
}

static void readStrategicMapSettings(const sol::table& table, StrategicMap& value)
{
    const auto& def = defaultUserSettings().map;

    value = def;

    auto map = table.get<sol::optional<sol::table>>("strategicMap");
    if (!map.has_value())
        return;

    value.gridCoordinates = readSetting(map.value(), "gridCoordinates", def.gridCoordinates);
    value.inventoryOnOtherTurns = readSetting(map.value(), "inventoryOnOtherTurns",
                                              def.inventoryOnOtherTurns);
    value.objectCoordinates = readSetting(map.value(), "objectCoordinates", def.objectCoordinates);
    value.buildingIndicator = readSetting(map.value(), "buildingIndicator", def.buildingIndicator);
    value.spellIndicator = readSetting(map.value(), "spellIndicator", def.spellIndicator);
    value.tileInfo = readSetting(map.value(), "tileInfo", def.tileInfo);
    value.spellNames = readSetting(map.value(), "spellNames", def.spellNames);

    auto tiles = map.value().get<sol::optional<sol::table>>("blockedTiles");
    if (tiles.has_value()) {
        value.showBlockedTiles = readSetting(tiles.value(), "show", def.showBlockedTiles);

        const auto readTileColor = [&tiles](const char* name, Color& color) {
            auto table = tiles.value().get<sol::optional<sol::table>>(name);
            if (table.has_value())
                color = readColor(table.value(), color);
        };

        readTileColor("terrainColor", value.blockedTerrainColor);
        readTileColor("cityColor", value.blockedCityColor);
        readTileColor("objectColor", value.blockedObjectColor);
    }

    auto objects = map.value().get<sol::optional<sol::table>>("hiddenObjects");
    if (!objects.has_value())
        return;

    value.hideMountains = readSetting(objects.value(), "mountains", def.hideMountains);
    value.hideLandmarks = readSetting(objects.value(), "landmarks", def.hideLandmarks);
    value.hideForests = readSetting(objects.value(), "forests", def.hideForests);
    value.hideCities = readSetting(objects.value(), "cities", def.hideCities);
    value.hideObjects = readSetting(objects.value(), "objects", def.hideObjects);
}

static void readTurnReplaySettings(const sol::table& table, TurnReplaySettings& value)
{
    const auto& def = defaultUserSettings().turnReplay;

    value = def;

    auto replay = table.get<sol::optional<sol::table>>("turnReplay");
    if (!replay.has_value())
        return;

    value.enabled = readSetting(replay.value(), "enabled", def.enabled);
    value.tileTime = readSetting(replay.value(), "tileTime", def.tileTime, 20, 5000);
    value.eventTime = readSetting(replay.value(), "eventTime", def.eventTime, 100, 10000);
}

static void readTurnSummarySettings(const sol::table& table, TurnSummarySettings& value)
{
    const auto& def = defaultUserSettings().turnSummary;

    value = def;

    auto summary = table.get<sol::optional<sol::table>>("turnSummary");
    if (!summary.has_value())
        return;

    value.enabled = readSetting(summary.value(), "enabled", def.enabled);
}

static void readUnitXpBarSettings(const sol::table& table, UnitXpBar& value)
{
    const auto& def = defaultUserSettings().unitXpBar;

    value = def;

    auto bar = table.get<sol::optional<sol::table>>("unitXpBar");
    if (!bar.has_value())
        return;

    value.show = readSetting(bar.value(), "show", def.show);
    value.showInDescriptions = readSetting(bar.value(), "showInDescriptions",
                                           def.showInDescriptions);

    const auto readBarColor = [&bar](const char* name, Color& color) {
        auto table = bar.value().get<sol::optional<sol::table>>(name);
        if (table.has_value())
            color = readColor(table.value(), color);
    };

    readBarColor("borderColor", value.borderColor);
    readBarColor("fillColor", value.fillColor);
    readBarColor("emptyColor", value.emptyColor);
}

static void readLobbySettings(const sol::table& table, Lobby& value)
{
    const auto& def = defaultUserSettings().lobby;

    value.server.ip = def.server.ip;
    value.server.port = def.server.port;
    value.client.port = def.client.port;

    auto lobby = table.get<sol::optional<sol::table>>("lobby");
    if (!lobby.has_value())
        return;

    auto server = lobby.value().get<sol::optional<sol::table>>("server");

    if (server.has_value()) {
        value.server.ip = readSetting(server.value(), "ip", def.server.ip);

        value.server.port = readSetting(server.value(), "port", def.server.port);
    }

    auto client = lobby.value().get<sol::optional<sol::table>>("client");

    if (client.has_value()) {
        value.client.port = readSetting(client.value(), "port", def.client.port);
    }
}
static void readSaveGameSettings(const sol::table& table, UserSettings& settings)
{
    const auto& def = defaultUserSettings();

    settings.autosave = def.autosave;
    settings.saveFolders = def.saveFolders;
    settings.saveMaxAgeMonths = def.saveMaxAgeMonths;
    settings.quickSavesMax = def.quickSavesMax;

    auto saveGame = table.get<sol::optional<sol::table>>("saveGame");
    if (!saveGame.has_value())
        return;

    auto autosave = saveGame.value().get<sol::optional<sol::table>>("autoSave");
    if (autosave.has_value()) {
        auto& value = settings.autosave;
        value.slots = readSetting(autosave.value(), "slots", def.autosave.slots, 0, 999);
        value.turnStart = readSetting(autosave.value(), "turnStart", def.autosave.turnStart);
        value.turnEnd = readSetting(autosave.value(), "turnEnd", def.autosave.turnEnd);
        value.beforeBattle = readSetting(autosave.value(), "beforeBattle",
                                         def.autosave.beforeBattle);
        value.original = readSetting(autosave.value(), "original", def.autosave.original);
    }

    auto folders = saveGame.value().get<sol::optional<sol::table>>("folders");
    if (folders.has_value()) {
        auto& value = settings.saveFolders;
        value.enabled = readSetting(folders.value(), "enabled", def.saveFolders.enabled);
        value.sortByDate = readSetting(folders.value(), "sortByDate", def.saveFolders.sortByDate);
    }

    auto cleanup = saveGame.value().get<sol::optional<sol::table>>("cleanup");
    if (cleanup.has_value()) {
        settings.saveMaxAgeMonths = readSetting(cleanup.value(), "maxAgeMonths",
                                                def.saveMaxAgeMonths, 0, 12);
        settings.quickSavesMax = readSetting(cleanup.value(), "quickSaves", def.quickSavesMax, 0,
                                             500);
    }
}

static void readUserSettings(const sol::table& table, UserSettings& settings)
{
    settings.showBanners = readSetting(table, "showBanners", defaultUserSettings().showBanners);

    settings.showResources = readSetting(table, "showResources",
                                         defaultUserSettings().showResources);

    settings.showLandConverted = readSetting(table, "showLandConverted",
                                             defaultUserSettings().showLandConverted);
    settings.hideBuildingPopup = readSetting(table, "hideBuildingPopup",
                                              defaultUserSettings().hideBuildingPopup);
    settings.skipIntroVideos = readSetting(table, "skipIntroVideos",
                                           defaultUserSettings().skipIntroVideos);
    settings.skipMenuAnimations = readSetting(table, "skipMenuAnimations",
                                              defaultUserSettings().skipMenuAnimations);
    settings.showItemsTogether = readSetting(table, "showItemsTogether",
                                             defaultUserSettings().showItemsTogether);
    settings.spellCostIcons = readSetting(table, "spellCostIcons",
                                          defaultUserSettings().spellCostIcons);
    settings.spellUses = readSetting(table, "spellUses", defaultUserSettings().spellUses);
    settings.battleOptions = readSetting(table, "battleOptions",
                                         defaultUserSettings().battleOptions);
    settings.stackWindowLeaders = readSetting(table, "stackWindowLeaders",
                                              defaultUserSettings().stackWindowLeaders);
    settings.stackWindowScrolls = readSetting(table, "stackWindowScrolls",
                                              defaultUserSettings().stackWindowScrolls);
    settings.carryOverItemsMax = readSetting(table, "carryOverItemsMax",
                                             defaultUserSettings().carryOverItemsMax, 0);

    readSaveGameSettings(table, settings);
    readCustomSortSettings(table, settings);
    readHotkeySettings(table, settings.hotkeys);
    readUnitEncyclopediaSettings(table, settings.unitEncyclopedia);
    readMovementDisplaySettings(table, settings.movementDisplay);
    readStrategicMapSettings(table, settings.map);
    readUnitXpBarSettings(table, settings.unitXpBar);
    readTurnReplaySettings(table, settings.turnReplay);
    readTurnSummarySettings(table, settings.turnSummary);
    readLobbySettings(table, settings.lobby);
}

const UserSettings& baseUserSettings()
{
    static UserSettings settings;
    static bool initialized = false;

    if (!initialized) {

        settings.showBanners = false;
        settings.showResources = false;
        settings.showLandConverted = false;
        settings.hideBuildingPopup = false;
        settings.skipIntroVideos = false;
        settings.skipMenuAnimations = false;
        settings.showItemsTogether = false;
        settings.spellCostIcons = false;
        settings.spellUses = false;
        settings.battleOptions = false;
        settings.stackWindowLeaders = false;
        settings.stackWindowScrolls = false;

        settings.turnReplay = {false, 180, 1200};
        settings.turnSummary = {false};

        settings.unitXpBar.show = false;
        settings.unitXpBar.showInDescriptions = false;
        settings.unitXpBar.borderColor = {255, 255, 255};
        settings.unitXpBar.fillColor = {60, 200, 40};
        settings.unitXpBar.emptyColor = {12, 60, 12};

        settings.carryOverItemsMax = 5;

        settings.saveFolders.enabled = false;
        settings.saveFolders.sortByDate = true;
        settings.saveMaxAgeMonths = 0;
        settings.quickSavesMax = 0;

        settings.autosave.slots = 0;
        settings.autosave.turnStart = true;
        settings.autosave.turnEnd = true;
        settings.autosave.beforeBattle = true;
        settings.autosave.original = true;

        settings.unitEncyclopedia.detailedUnitDescription = false;
        settings.unitEncyclopedia.detailedAttackDescription = false;
        settings.unitEncyclopedia.displayDynamicUpgradeValues = false;
        settings.unitEncyclopedia.displayBonusHp = false;
        settings.unitEncyclopedia.displayBonusXp = false;
        settings.unitEncyclopedia.displayInfiniteAttackIndicator = false;
        settings.unitEncyclopedia.displayCriticalHitTextInAttackName = false;
        settings.unitEncyclopedia.updateOnShiftKeyPress = false;
        settings.unitEncyclopedia.updateOnCtrlKeyPress = false;
        settings.unitEncyclopedia.updateOnAltKeyPress = false;

        settings.movementDisplay.show = false;
        settings.movementDisplay.showMovementAfterAction = false;
        settings.movementDisplay.previewWhileWaiting = false;
        settings.movementDisplay.textColor = {200, 200, 200};
        settings.movementDisplay.outlineColor = {0, 0, 0};

        settings.map.gridCoordinates = false;
        settings.map.inventoryOnOtherTurns = false;
        settings.map.objectCoordinates = false;
        settings.map.buildingIndicator = false;
        settings.map.spellIndicator = false;
        settings.map.tileInfo = false;
        settings.map.spellNames = false;
        settings.map.hideMountains = true;
        settings.map.hideLandmarks = true;
        settings.map.hideForests = true;
        settings.map.hideCities = true;
        settings.map.hideObjects = true;
        settings.map.showBlockedTiles = true;
        settings.map.blockedTerrainColor = {125, 28, 20};
        settings.map.blockedCityColor = {32, 62, 125};
        settings.map.blockedObjectColor = {145, 112, 26};

        settings.hotkeys.openSelectedObject.key = 'I';
        settings.hotkeys.openSelectedObject.ctrl = false;
        settings.hotkeys.openSelectedObject.shift = false;
        settings.hotkeys.openSelectedObject.alt = false;

        settings.hotkeys.quickSave.key = 'Q';
        settings.hotkeys.quickSave.ctrl = true;
        settings.hotkeys.quickSave.shift = false;
        settings.hotkeys.quickSave.alt = false;

        settings.hotkeys.customPathLayer.key = VK_SHIFT;
        settings.hotkeys.customPathLayer.ctrl = false;
        settings.hotkeys.customPathLayer.shift = false;
        settings.hotkeys.customPathLayer.alt = false;

        // Disabled without a key
        settings.hotkeys.gameReference.key = 0;
        settings.hotkeys.gameReference.ctrl = false;
        settings.hotkeys.gameReference.shift = false;
        settings.hotkeys.gameReference.alt = false;

        // Disabled without a key
        settings.hotkeys.toggleMapObjects.key = 0;
        settings.hotkeys.toggleMapObjects.ctrl = false;
        settings.hotkeys.toggleMapObjects.shift = false;
        settings.hotkeys.toggleMapObjects.alt = false;

        settings.hotkeys.battleOptions.key = 'O';
        settings.hotkeys.battleOptions.ctrl = false;
        settings.hotkeys.battleOptions.shift = false;
        settings.hotkeys.battleOptions.alt = false;

        settings.hotkeys.replayOwnTurn = {'T'};
        settings.hotkeys.replayOtherTurns = {'E'};
        settings.hotkeys.turnSummary = {'Y'};

        initialized = true;
    }

    return settings;
}

/** All features are disabled by default to keep the original behavior of the game. */
const UserSettings& defaultUserSettings()
{
    return baseUserSettings();
}



static std::optional<sol::environment> settingsEnvironment;

const sol::environment* userSettingsEnvironment()
{
    return settingsEnvironment ? &*settingsEnvironment : nullptr;
}

static void initializeUserSettings(UserSettings& value)
{
    value = defaultUserSettings();

    const auto path{scriptsFolder() / "userSettings.lua"};

    try {

        settingsEnvironment = executeUserSettingsFile(path);

        if (settingsEnvironment) {
            const sol::table& table = (*settingsEnvironment)["settings"];
            readUserSettings(table, value);
        }

    } catch (const std::exception& e) {

        showErrorMessageBox(fmt::format("Failed to read script '{:s}'.\n"
                                        "Reason: '{:s}'",
                                        path.string(), e.what()));
    }
}

static UserSettings& getUserSettings()
{
    static UserSettings settings;
    static bool initialized = false;

    if (!initialized) {
        initializeUserSettings(settings);
        initialized = true;
    }

    return settings;
}

const UserSettings& userSettings()
{
    return getUserSettings();
}

Lobby& lobbySettings()
{
    return getUserSettings().lobby;
}



} // namespace hooks
