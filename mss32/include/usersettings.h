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
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef USERSETTINGS_H
#define USERSETTINGS_H

#include <cstdint>
#include <string>
#include <vector>
#include <sol/sol.hpp>

namespace hooks {

struct Color
{
    std::uint8_t r{};
    std::uint8_t g{};
    std::uint8_t b{};
};

struct Hotkey
{
    std::uint32_t key{'I'};

    bool ctrl{false};
    bool shift{false};
    bool alt{false};
};

struct Hotkeys
{
    Hotkey openSelectedObject;
    Hotkey quickSave;
    Hotkey customPathLayer;
    Hotkey gameReference;
    Hotkey toggleMapObjects;
    Hotkey battleOptions;
    Hotkey replayOwnTurn;
    Hotkey replayOtherTurns;
    Hotkey turnSummary;
};

struct UnitEncyclopedia
{
    bool detailedUnitDescription;
    bool detailedAttackDescription;
    bool displayDynamicUpgradeValues;
    bool displayBonusHp;
    bool displayBonusXp;
    bool displayInfiniteAttackIndicator;
    bool displayCriticalHitTextInAttackName;
    bool updateOnShiftKeyPress;
    bool updateOnCtrlKeyPress;
    bool updateOnAltKeyPress;
};

/**
 * Controls movement cost display on the strategic map.
 */
struct MovementDisplay
{
    Color textColor{};
    Color outlineColor{};

    bool show{};
    bool showMovementAfterAction{};

    bool previewWhileWaiting{};
};

/** Controls additional information on the strategic map. */
struct StrategicMap
{
    /** Show coordinates of the tile under the cursor together with the grid. */
    bool gridCoordinates;
    /** Allow to view own stacks and cities during turns of other players. */
    bool inventoryOnOtherTurns;
    /** Show coordinates of objects in their description windows. */
    bool objectCoordinates;
    /** Mark capital button when a building was constructed this turn. */
    bool buildingIndicator;
    /** Mark spell book button when a spell was learned this turn. */
    bool spellIndicator;

    /** Objects hidden by the hotkey or the button. */
    bool hideMountains;
    bool hideLandmarks;
    bool hideForests;
    /** Capitals and villages. */
    bool hideCities;
    /** Sites, ruins, crystals, rods and tombs. */
    bool hideObjects;

    /** Highlight impassable tiles while objects are hidden. */
    bool showBlockedTiles;
    Color blockedTerrainColor;
    Color blockedCityColor;
    Color blockedObjectColor;

    /** Show ground and owner of the tile under the cursor. */
    bool tileInfo;
    /** Show names of spells near their animation. */
    bool spellNames;
};

/** Replays of turns on the strategic map. */
struct TurnReplaySettings
{
    bool enabled;
    /** Time in milliseconds to move a stack to the next tile. */
    int tileTime;
    /** Time in milliseconds to show everything except movement. */
    int eventTime;
};

/** Allows to show the turn summary window again. */
struct TurnSummarySettings
{
    bool enabled;
};

/** Controls experience bar on portraits of units in stack and city windows. */
struct UnitXpBar
{
    bool show;
    bool showInDescriptions; /**< Own stacks and cities, right click on the map. */
    Color borderColor;
    Color fillColor;
    Color emptyColor;
};

/** Controls rotating autosaves created by the game host. */
struct Autosave
{
    /** Number of save files for each event, 0 disables rotating autosaves. */
    int slots;
    bool turnStart;
    bool turnEnd;
    bool beforeBattle;
    /** Keep the original autosave too. Ignored when rotating autosaves are disabled. */
    bool original;
};

/** Controls subfolders of the save folder shown when loading a game. */
struct SaveFolders
{
    bool enabled;
    /** Sort folders and files by modification time, the newest are first. Otherwise by name. */
    bool sortByDate;
};

struct Lobby
{
    struct Server
    {
        std::string ip{"104.248.139.25"};
        std::uint16_t port{61111};
    } server;

    struct Client
    {
        // 0 means auto-assign by OS
        std::uint16_t port{0};
    } client;

    // Stores login information while the game is running,
    // not loaded from userSettings.lua.
    std::string password;
};

struct UserSettings
{
    bool showBanners;
    bool showResources;
    bool showLandConverted;
    bool hideBuildingPopup;
    /** Do not play sf.bik and intro.bik at the start of the game. */
    bool skipIntroVideos;
    /** Switch between menus without transition animations. */
    bool skipMenuAnimations;
    /** Show all received items in a single window. */
    bool showItemsTogether;
    /** Show costs with icons of mana and their total in spell books. */
    bool spellCostIcons;
    /** Show how many times a spell was cast this turn in the spell book. */
    bool spellUses;
    /** Allow to open options window in battle. */
    bool battleOptions;
    /** Enable buttons that switch leaders in the stack window. */
    bool stackWindowLeaders;
    /** Enable button that opens window with scrolls and wands from the stack window. */
    bool stackWindowScrolls;

    int carryOverItemsMax;

    Autosave autosave;
    SaveFolders saveFolders;
    /** Older autosaves are deleted when the game starts, 0 disables this. */
    int saveMaxAgeMonths;
    /** Number of the latest quick saves to keep when the game starts, 0 keeps all of them. */
    int quickSavesMax;

    std::vector<std::string> customSortOrder;

    Hotkeys hotkeys;

    UnitEncyclopedia unitEncyclopedia;

    MovementDisplay movementDisplay;

    StrategicMap map;

    UnitXpBar unitXpBar;
    TurnReplaySettings turnReplay;
    TurnSummarySettings turnSummary;

    Lobby lobby;
};

const UserSettings& baseUserSettings();
const UserSettings& defaultUserSettings();

const UserSettings& userSettings();

const sol::environment* userSettingsEnvironment();

Lobby& lobbySettings();

} // namespace hooks

#endif // USERSETTINGS_H
