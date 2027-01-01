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

#include "gamereferencedata.h"
#include "attack.h"
#include "attackclasscat.h"
#include "attackimpl.h"
#include "attackreachcat.h"
#include "attacksourcecat.h"
#include "attackutils.h"
#include "buildingtype.h"
#include "categoryids.h"
#include "currency.h"
#include "customattacks.h"
#include "customattackutils.h"
#include "custommodifier.h"
#include "custommodifiers.h"
#include "dynupgrade.h"
#include "faceimg.h"
#include "game.h"
#include "gameimagedata.h"
#include "gameimages.h"
#include "gameutils.h"
#include "globaldata.h"
#include "idlist.h"
#include "immunecat.h"
#include "interfaceutils.h"
#include "itembase.h"
#include "itemcategory.h"
#include "itemequipment.h"
#include "itempotionboost.h"
#include "itemspell.h"
#include "itemtypelist.h"
#include "itemutils.h"
#include "lordtype.h"
#include "racetype.h"
#include "restrictions.h"
#include "scripts.h"
#include "settings.h"
#include "strategicspell.h"
#include "terraincat.h"
#include "unitcat.h"
#include "unitmodifier.h"
#include "unitutils.h"
#include "usracialsoldier.h"
#include "ussoldier.h"
#include "usstackleader.h"
#include "usunitimpl.h"
#include "utils.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <spdlog/spdlog.h>
#include <map>
#include <set>

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

namespace hooks {

using Text = ReferenceText;

struct TextPair
{
    /** Name of the text in gameReferenceTexts.lua. */
    const char* key;
    /** Used when there is no text in the script. */
    const char* english;
};

// clang-format off
static const std::array<TextPair, static_cast<std::size_t>(Text::Count)> referenceTexts = {{
    TextPair{"units", "Units"}, // Units
    TextPair{"items", "Items"}, // Items
    TextPair{"spells", "Spells"}, // Spells
    TextPair{"spellBook", "Spell book"}, // SpellBook
    TextPair{"lords", "Lords"}, // Lords
    TextPair{"evolution", "Evolution"}, // Evolution
    TextPair{"buildings", "Buildings"}, // Buildings
    TextPair{"modifiers", "Modifiers"}, // Modifiers
    TextPair{"search", "Search"}, // Search
    TextPair{"all", "All"}, // All
    TextPair{"race", "Race"}, // Race
    TextPair{"category", "Category"}, // Category
    TextPair{"level", "Level"}, // Level
    TextPair{"sortByName", "By name"}, // SortByName
    TextPair{"sortById", "By id"}, // SortById
    TextPair{"sortByLevel", "By level"}, // SortByLevel
    TextPair{"shown", "Shown"}, // Shown
    TextPair{"hint", "Right click - copy, Ctrl+C - copy ID"}, // Hint
    TextPair{"copied", "Copied"}, // Copied
    TextPair{"back", "Back"}, // Back
    TextPair{"nothing", "Nothing found"}, // Nothing
    TextPair{"noName", "no name"}, // NoName
    TextPair{"health", "Hit points"}, // Health
    TextPair{"armor", "Armor"}, // Armor
    TextPair{"regeneration", "Regeneration"}, // Regeneration
    TextPair{"xpNext", "XP to level"}, // XpNext
    TextPair{"xpKilled", "XP for kill"}, // XpKilled
    TextPair{"large", "large"}, // Large
    TextPair{"move", "Movement"}, // Move
    TextPair{"scout", "Scouting"}, // Scout
    TextPair{"leadership", "Leadership"}, // Leadership
    TextPair{"negotiate", "Negotiation"}, // Negotiate
    TextPair{"attack", "Attack"}, // Attack
    TextPair{"attackSecond", "Second attack"}, // AttackSecond
    TextPair{"attackAlternative", "Alternative attack"}, // AttackAlternative
    TextPair{"attackTwice", "Attacks twice"}, // AttackTwice
    TextPair{"source", "Source"}, // Source
    TextPair{"accuracy", "Accuracy"}, // Accuracy
    TextPair{"damage", "Damage"}, // Damage
    TextPair{"heal", "Heal"}, // Heal
    TextPair{"initiative", "Initiative"}, // Initiative
    TextPair{"targets", "Targets"}, // Targets
    TextPair{"infinite", "Long lasting effect"}, // Infinite
    TextPair{"critDamage", "Critical hit"}, // CritDamage
    TextPair{"critChance", "Critical chance"}, // CritChance
    TextPair{"shatterDamage", "Armor damage"}, // ShatterDamage
    TextPair{"shatterMax", "Maximum"}, // ShatterMax
    TextPair{"perHit", "per hit"}, // PerHit
    TextPair{"inTotal", "in total"}, // InTotal
    TextPair{"drain", "Life drain"}, // Drain
    TextPair{"splitDamage", "Damage is split between targets"}, // SplitDamage
    TextPair{"wards", "Wards"}, // Wards
    TextPair{"immunity", "Immunity"}, // Immunity
    TextPair{"resistance", "Resistance"}, // Resistance
    TextPair{"costEnroll", "Hiring"}, // CostEnroll
    TextPair{"costRevive", "Revival"}, // CostRevive
    TextPair{"costHeal", "Healing"}, // CostHeal
    TextPair{"costTraining", "Training"}, // CostTraining
    TextPair{"costBuild", "Building cost"}, // CostBuild
    TextPair{"costCast", "Casting"}, // CostCast
    TextPair{"costResearch", "Research"}, // CostResearch
    TextPair{"costTotal", "Total"}, // CostTotal
    TextPair{"costResearchAndCast", "Research + casting"}, // CostResearchAndCast
    TextPair{"foundItems", ""}, // FoundItems
    TextPair{"value", "Price"}, // Value
    TextPair{"hiredIn", "Hired in"}, // HiredIn
    TextPair{"upgradedIn", "Upgraded in"}, // UpgradedIn
    TextPair{"upgradedFrom", "Upgraded from"}, // UpgradedFrom
    TextPair{"upgradesTo", "Upgrades to"}, // UpgradesTo
    TextPair{"requires", "Requires"}, // Requires
    TextPair{"unlocks", "Unlocks"}, // Unlocks
    TextPair{"unitsOfBuilding", "Units"}, // UnitsOfBuilding
    TextPair{"unit", "Unit"}, // Unit
    TextPair{"spell", "Spell"}, // Spell
    TextPair{"modifier", "Modifier"}, // Modifier
    TextPair{"area", "Area"}, // Area
    TextPair{"restoreMove", "Restores movement"}, // RestoreMove
    TextPair{"gold", "gold"}, // Gold
    TextPair{"manaInfernal", "infernal mana"}, // ManaInfernal
    TextPair{"manaLife", "life mana"}, // ManaLife
    TextPair{"manaDeath", "death mana"}, // ManaDeath
    TextPair{"manaRunic", "runic mana"}, // ManaRunic
    TextPair{"manaGrove", "grove mana"}, // ManaGrove
    TextPair{"script", "Script"}, // Script
    TextPair{"levelShort", "lvl"}, // LevelShort
    TextPair{"baseLevel", "base"}, // BaseLevel
    TextPair{"perks", "Leader abilities"}, // Perks
    TextPair{"perkFormat", "name [priority for AI]"}, // PerkFormat
    TextPair{"spellCount", "Spells"}, // SpellCount
    TextPair{"ownBuildings", "Only for this lord"}, // OwnBuildings
    TextPair{"levelThreshold", "Level / threshold"}, // LevelThreshold
    TextPair{"xpRequired", "XP required"}, // XpRequired
    TextPair{"ability", "Ability"}, // Ability
    TextPair{"usedByUnits", "Native for units"}, // UsedByUnits
    TextPair{"summons", "Summons"}, // Summons
    TextPair{"transformsInto", "Transforms into"}, // TransformsInto
    TextPair{"noProtection", "none"}, // NoProtection
    TextPair{"lifeTime", "Life time"}, // LifeTime
    TextPair{"order", "Order"}, // Order
    TextPair{"orderNormal", "Normal"}, // OrderNormal
    TextPair{"orderStand", "Stand"}, // OrderStand
    TextPair{"orderGuard", "Guard"}, // OrderGuard
    TextPair{"orderAttackStack", "Attack stack"}, // OrderAttackStack
    TextPair{"orderDefendStack", "Defend stack"}, // OrderDefendStack
    TextPair{"orderSecureCity", "Secure city"}, // OrderSecureCity
    TextPair{"orderRoam", "Roam"}, // OrderRoam
    TextPair{"orderMoveToLocation", "Move to location"}, // OrderMoveToLocation
    TextPair{"orderDefendLocation", "Defend location"}, // OrderDefendLocation
    TextPair{"orderBezerk", "Berserk"}, // OrderBezerk
    TextPair{"orderAssist", "Assist"}, // OrderAssist
    TextPair{"orderSteal", "Steal"}, // OrderSteal
    TextPair{"orderDefendCity", "Defend city"}, // OrderDefendCity
    TextPair{"tilePlain", "Plain"}, // TilePlain
    TextPair{"tileForest", "Forest"}, // TileForest
    TextPair{"tileWater", "Water"}, // TileWater
    TextPair{"tileMountain", "Mountains"}, // TileMountain
    TextPair{"tileNeutral", "Neutral land"}, // TileNeutral
    TextPair{"replay", "Turn replay"}, // Replay
    TextPair{"replayEmpty", "There is nothing to replay"}, // ReplayEmpty
    TextPair{"replayBattle", "Battle"}, // ReplayBattle
    TextPair{"replayNewStack", "New stack"}, // ReplayNewStack
    TextPair{"replayItems", "Items are picked up"}, // ReplayItems
    TextPair{"replayRuin", "Ruin is looted"}, // ReplayRuin
    TextPair{"replayCapture", "City is captured"}, // ReplayCapture
    TextPair{"replayMerchant", "Merchant"}, // ReplayMerchant
    TextPair{"replayMageTower", "Mage tower"}, // ReplayMageTower
    TextPair{"replayMercenaries", "Mercenary camp"}, // ReplayMercenaries
    TextPair{"replayTrainer", "Trainer"}, // ReplayTrainer
    TextPair{"replayResourceMarket", "Resource market"}, // ReplayResourceMarket
}};
// clang-format on

static constexpr char labelColor[]{"\\c096;052;020;"};
static constexpr char valueColor[]{"\\c016;012;008;"};
static constexpr char linkColor[]{"\\c140;020;010;"};
static constexpr char titleColor[]{"\\c070;020;005;"};
static constexpr unsigned int cyrillicCodePage{1251};

static const game::GlobalData* getGlobal()
{
    const auto data = game::GlobalDataApi::get().getGlobalData();
    return data ? *data : nullptr;
}

/** Removes color, font and alignment specifiers used in texts of the game. */
static std::string stripSpecifiers(const char* text)
{
    std::string result;
    if (!text) {
        return result;
    }

    while (*text) {
        if (*text != '\\' || !text[1]) {
            const char ch = *text++;
            if (isResourceIcon(ch)) {
                const bool beforeValue = isValueStart(*text);
                result += beforeValue ? "" : " ";
                result += getResourceName(static_cast<ResourceIcon>(ch));
                result += beforeValue ? " " : "";
                continue;
            }

            result += (ch == '\r' || ch == '\n' || ch == '\t') ? ' ' : ch;
            continue;
        }

        const char specifier = text[1];
        text += 2;
        if (specifier == 'n' || specifier == 't') {
            result += ' ';
            continue;
        }

        const bool color = specifier == 'c' || specifier == 'b' || specifier == 'o';
        for (int i = 0; i < (color ? 3 : 1); ++i) {
            const char* end = std::strchr(text, ';');
            // Not a specifier at all, keep the rest of the text
            if (!end || end - text > 12) {
                break;
            }

            text = end + 1;
        }
    }

    const auto first = result.find_first_not_of(' ');
    if (first == std::string::npos) {
        return {};
    }

    return result.substr(first, result.find_last_not_of(' ') - first + 1);
}

using UnitImpls = std::vector<std::pair<game::CMidgardID, const game::TUsUnitImpl*>>;

/**
 * Returns units from the database.
 * The game adds leveled units to the same storage during battles, its server does this in another
 * thread. The storage is read only once, before a scenario starts. Units are never removed from it.
 */
static const UnitImpls& getUnits()
{
    using namespace game;

    static UnitImpls result;
    static const void* storage{};

    const auto map = getGlobal()->units->map;
    if (storage != map) {
        storage = map;
        result.clear();
        for (auto it = map->data.bgn; it != map->data.end; ++it) {
            if (it->second && CMidgardIDApi::get().getType(&it->first) == IdType::UnitGlobal) {
                result.push_back({it->first, it->second});
            }
        }
    }

    return result;
}

static bool hasCyrillicNames()
{
    int total = 0;
    int cyrillic = 0;
    for (const auto& [id, unit] : getUnits()) {
        if (total >= 200) {
            break;
        }

        const auto soldier = game::gameFunctions().castUnitImplToSoldier(unit);
        const char* name = soldier ? soldier->vftable->getName(soldier) : nullptr;
        if (!name || !*name) {
            continue;
        }

        ++total;
        // Several letters in a row, single ones are used in other European languages too
        int letters = 0;
        for (; *name && letters < 3; ++name) {
            letters = static_cast<unsigned char>(*name) >= 0xc0 ? letters + 1 : 0;
        }

        if (letters >= 3) {
            ++cyrillic;
        }
    }

    return cyrillic * 2 > total;
}

static bool isRussian()
{
    static const bool result = hasCyrillicNames();
    return result;
}

unsigned int getReferenceCodePage()
{
    return isRussian() ? cyrillicCodePage : GetACP();
}

std::wstring referenceTextToWide(const std::string& text)
{
    const auto length = static_cast<int>(text.size());
    std::wstring result(MultiByteToWideChar(getReferenceCodePage(), 0, text.c_str(), length,
                                            nullptr, 0),
                        L'\0');
    MultiByteToWideChar(getReferenceCodePage(), 0, text.c_str(), length, result.data(),
                        static_cast<int>(result.size()));
    return result;
}

std::string referenceTextFromWide(const std::wstring& text)
{
    const auto length = static_cast<int>(text.size());
    std::string result(WideCharToMultiByte(getReferenceCodePage(), 0, text.c_str(), length, nullptr,
                                           0, nullptr, nullptr),
                       '\0');
    WideCharToMultiByte(getReferenceCodePage(), 0, text.c_str(), length, result.data(),
                        static_cast<int>(result.size()), nullptr, nullptr);
    return result;
}

std::string referenceTextToLower(const std::string& text)
{
    auto wide = referenceTextToWide(text);
    if (!wide.empty()) {
        CharLowerBuffW(wide.data(), static_cast<DWORD>(wide.size()));
    }

    return referenceTextFromWide(wide);
}

/** Converts text from UTF-8 to the code page of the game, text in other encodings is not changed.
 */
static std::string textToGameCodePage(const std::string& text)
{
    const int size = static_cast<int>(text.size());
    // Text has at least as many bytes as wide characters
    std::wstring wide(text.size(), L'\0');
    const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.c_str(), size,
                                           wide.data(), size);
    if (length <= 0) {
        return text;
    }

    wide.resize(length);
    return referenceTextFromWide(wide);
}

/** Checks for text ids from TApp.dbf, for example X005TA0200. */
static bool isInterfaceTextId(const std::string& text)
{
    return text.length() == 10 && std::toupper(static_cast<unsigned char>(text[0])) == 'X'
           && std::toupper(static_cast<unsigned char>(text[4])) == 'T'
           && std::toupper(static_cast<unsigned char>(text[5])) == 'A'
           && std::all_of(text.begin() + 6, text.end(),
                          [](unsigned char ch) { return std::isxdigit(ch) != 0; });
}

static std::map<std::string, std::string> readTexts()
{
    std::map<std::string, std::string> result;

    const auto path{scriptsFolder() / "gameReferenceTexts.lua"};
    if (!std::filesystem::exists(path)) {
        return result;
    }

    try {
        // The file is not included in the hash of scripts that is checked in network games.
        // It has its own Lua state without any functions, so it can not affect other scripts
        sol::state lua;
        lua.safe_script(readFile(path), sol::script_throw_on_error);

        const sol::optional<sol::table> texts = lua["gameReferenceTexts"];
        if (!texts) {
            return result;
        }

        const sol::optional<sol::table> language = (*texts)[isRussian() ? "ru" : "en"];
        for (const auto& [key, value] : language.value_or(lua.create_table())) {
            if (!key.is<std::string>() || !value.is<std::string>()) {
                continue;
            }

            const auto text = value.as<std::string>();
            result[key.as<std::string>()] = isInterfaceTextId(text) ? getInterfaceText(text.c_str())
                                                                    : textToGameCodePage(text);
        }

        // Texts from TApp.dbf are preferred, texts of the script are used when there are no such ids
        const sol::optional<sol::table> ids = (*texts)["ids"];
        for (const auto& [key, value] : ids.value_or(lua.create_table())) {
            if (!key.is<std::string>() || !value.is<std::string>()) {
                continue;
            }

            const auto id = value.as<std::string>();
            if (id.empty()) {
                continue;
            }

            const auto text = isInterfaceTextId(id) ? getInterfaceText(id.c_str()) : "";
            if (text.empty()) {
                spdlog::warn("Text '{:s}' of '{:s}' in gameReferenceTexts.lua is not found", id,
                             key.as<std::string>());
                continue;
            }

            result[key.as<std::string>()] = text;
        }
    } catch (const std::exception& e) {
        showErrorMessageBox(fmt::format("Failed to read script '{:s}'.\n"
                                        "Reason: '{:s}'",
                                        path.string(), e.what()));
    }

    return result;
}

static const char* getText(const char* key, const char* defaultText)
{
    static const auto texts = readTexts();

    const auto it = texts.find(key);
    return it != texts.end() && !it->second.empty() ? it->second.c_str() : defaultText;
}

const char* getReferenceText(ReferenceText text)
{
    const auto& pair = referenceTexts[static_cast<std::size_t>(text)];
    return getText(pair.key, pair.english);
}

bool isReferenceDataReady()
{
    const auto global = getGlobal();
    return global && global->initialized && global->units && global->units->map && global->itemTypes
           && global->itemTypes->data && global->spells && global->buildings && global->modifiers;
}

void prepareReferenceData()
{
    getUnits();
}

static std::string idToText(const game::CMidgardID& id)
{
    return idToString(&id);
}

static bool isEmpty(const game::CMidgardID& id)
{
    return id == game::emptyId || id == game::invalidId;
}

/** Data of some mods and of the original game can be incomplete. */
static game::CMidgardID getId(const game::CMidgardID* id)
{
    return id ? *id : game::emptyId;
}

static game::CMidgardID getRaceId(const game::IUsSoldier* soldier)
{
    return getId(soldier->vftable->getRaceId(soldier));
}

static const char* getGlobalText(const game::TextAndId& text)
{
    if (!text.texts || isEmpty(text.id)) {
        return "";
    }

    const char* result = game::GlobalDataApi::get().findTextById(text.texts, &text.id);
    return result ? result : "";
}

template <typename T>
static const T* findObject(const void* collection, const game::CMidgardID& id)
{
    if (isEmpty(id)) {
        return nullptr;
    }

    return static_cast<const T*>(game::GlobalDataApi::get().findById(collection, &id));
}

static const game::TUsUnitImpl* findUnit(const game::CMidgardID& id)
{
    return findObject<game::TUsUnitImpl>(getGlobal()->units, id);
}

static const game::CItemBase* findItem(const game::CMidgardID& id)
{
    return isEmpty(id) ? nullptr
                       : game::GlobalDataApi::get().findItemById(getGlobal()->itemTypes, &id);
}

static const game::TStrategicSpell* findSpell(const game::CMidgardID& id)
{
    return findObject<game::TStrategicSpell>(getGlobal()->spells, id);
}

static const game::TBuildingType* findBuilding(const game::CMidgardID& id)
{
    return findObject<game::TBuildingType>(getGlobal()->buildings, id);
}

static const game::TRaceType* findRace(const game::CMidgardID& id)
{
    const auto races = getGlobal()->races;
    return races && *races ? findObject<game::TRaceType>(races, id) : nullptr;
}

static const game::TLordType* findLord(const game::CMidgardID& id)
{
    const auto lords = getGlobal()->lords;
    return lords && *lords ? findObject<game::TLordType>(lords, id) : nullptr;
}

static const game::TUnitModifier* findModifier(const game::CMidgardID& id)
{
    return findObject<game::TUnitModifier>(getGlobal()->modifiers, id);
}

static const game::IUsSoldier* getSoldier(const game::TUsUnitImpl* unit)
{
    return unit ? game::gameFunctions().castUnitImplToSoldier(unit) : nullptr;
}

static const CCustomModifier* getCustomModifier(const game::TUnitModifier* modifier)
{
    if (!modifier || !modifier->data || !modifier->data->modifier) {
        return nullptr;
    }

    return castModifierToCustomModifier(modifier->data->modifier);
}

/** Names of modifiers are not stored in the game, only custom ones have a description. */
static const char* getModifierName(const game::TUnitModifier* modifier)
{
    const auto custom = getCustomModifier(modifier);
    if (!custom || isEmpty(custom->descTxt)) {
        return "";
    }

    // Default text of modifiers without name, see unitmodifierhooks.cpp
    game::CMidgardID missingName{};
    game::CMidgardIDApi::get().fromString(&missingName, "x000tg6000");
    if (custom->descTxt == missingName) {
        return "";
    }

    const char* result = game::GlobalDataApi::get().findTextById(getGlobal()->texts,
                                                                 &custom->descTxt);
    return result ? result : "";
}

/** Returns script of the custom modifier, empty for other modifiers. */
static std::string getScriptName(const game::TUnitModifier* modifier)
{
    const auto custom = getCustomModifier(modifier);
    if (!custom) {
        return {};
    }

    // Backslash starts a text specifier
    std::string script{custom->scriptFileName};
    std::replace(script.begin(), script.end(), '\\', '/');
    return script;
}

ReferenceSection getReferenceSection(const game::CMidgardID& id)
{
    using game::IdType;

    switch (game::CMidgardIDApi::get().getType(&id)) {
    case IdType::UnitGlobal:
        return ReferenceSection::Units;
    case IdType::ItemGlobal:
        return ReferenceSection::Items;
    case IdType::Spell:
        return ReferenceSection::Spells;
    case IdType::Building:
        return ReferenceSection::Buildings;
    case IdType::UnitModifier:
        return ReferenceSection::Modifiers;
    }

    return ReferenceSection::Count;
}

static const char* getObjectName(const game::CMidgardID& id)
{
    switch (getReferenceSection(id)) {
    case ReferenceSection::Units: {
        const auto soldier = getSoldier(findUnit(id));
        return soldier ? soldier->vftable->getName(soldier) : nullptr;
    }
    case ReferenceSection::Items: {
        const auto item = findItem(id);
        return item ? getGlobalText(item->data->name) : nullptr;
    }
    case ReferenceSection::Spells: {
        const auto spell = findSpell(id);
        return spell ? getGlobalText(spell->data->name) : nullptr;
    }
    case ReferenceSection::Buildings: {
        const auto building = findBuilding(id);
        return building ? getGlobalText(building->data->name) : nullptr;
    }
    case ReferenceSection::Modifiers:
        return getModifierName(findModifier(id));
    }

    return nullptr;
}

static int getBuildingLevel(const game::TBuildingType* building)
{
    if (building->data->category.id != game::BuildingId::Unit) {
        return 0;
    }

    return static_cast<const game::TBuildingUnitUpgType*>(building)->level;
}

/** Calls handler for each unit from the database that has racial soldier data. */
template <typename Handler>
static void forEachRacialSoldier(Handler handler)
{
    using namespace game;

    for (const auto& [id, unit] : getUnits()) {
        if (const auto soldier = gameFunctions().castUnitImplToRacialSoldier(unit)) {
            handler(id, soldier);
        }
    }
}

/** Calls handler for each lord that has data. */
template <typename Handler>
static void forEachLord(Handler handler)
{
    const auto lords = getGlobal()->lords;
    if (!lords || !*lords) {
        return;
    }

    const auto& data = (*lords)->data;
    for (auto it = data.bgn; it != data.end; ++it) {
        if (it->second && it->second->data) {
            handler(it->first, *it->second->data);
        }
    }
}

/** Returns units with their direct upgrades. */
static std::map<game::CMidgardID, std::vector<game::CMidgardID>> getUnitUpgrades()
{
    std::map<game::CMidgardID, std::vector<game::CMidgardID>> result;
    forEachRacialSoldier([&](const game::CMidgardID& unitId, const game::IUsRacialSoldier* racial) {
        const auto previousId = getId(racial->vftable->getPrevUnitImplId(racial));
        if (!isEmpty(previousId)) {
            result[previousId].push_back(unitId);
        }
    });
    return result;
}

/** Returns levels of spells that lords of the race can research. */
static std::set<int> getRaceSpellLevels(const game::CMidgardID& raceId)
{
    std::set<int> result;
    forEachLord([&](const game::CMidgardID&, const game::TLordTypeData& data) {
        if (data.raceId != raceId || !data.spellList) {
            return;
        }

        for (const auto& spellCost : data.spellList->data) {
            if (const auto spell = findSpell(spellCost.first)) {
                result.insert(spell->data->level);
            }
        }
    });

    return result;
}

/** Category index of races is always small, the rest of its bits store level of the spells. */
static constexpr int spellBookLevelShift{5};

/** Entries need different ids, this one is made of race and spell level. */
static game::CMidgardID getSpellBookId(const game::CMidgardID& raceId, int level)
{
    using namespace game;

    const auto& idApi = CMidgardIDApi::get();
    CMidgardID result{};
    idApi.fromParts(&result, idApi.getCategory(&raceId),
                    idApi.getCategoryIndex(&raceId) | (level << spellBookLevelShift),
                    idApi.getType(&raceId), idApi.getTypeIndex(&raceId));
    return result;
}

static std::string getRaceName(int raceId);
static std::string getUnitCategoryName(game::UnitId id);
static std::string getLordCategoryName(game::LordId id);

std::vector<ReferenceEntry> getReferenceEntries(ReferenceSection section)
{
    using namespace game;

    std::vector<ReferenceEntry> result;
    if (!isReferenceDataReady()) {
        return result;
    }

    const auto addEntry = [&result](const CMidgardID& id, const char* name, int group, int level) {
        ReferenceEntry entry{id, idToText(id), stripSpecifiers(name), {}, {}, group, level};
        entry.searchText = referenceTextToLower(entry.name + ' ' + entry.idText);
        result.push_back(std::move(entry));
    };

    const auto global = getGlobal();
    switch (section) {
    case ReferenceSection::Units: {
        for (const auto& [id, unit] : getUnits()) {
            if (const auto soldier = getSoldier(unit)) {
                addEntry(id, soldier->vftable->getName(soldier), getRaceId(soldier).value,
                         soldier->vftable->getLevel(soldier));
                result.back().type = getUnitCategoryName(unit->category.id);
            }
        }
        break;
    }
    case ReferenceSection::Items: {
        const auto& items = global->itemTypes->data->data;
        for (auto it = items.bgn; it != items.end; ++it) {
            const auto item = it->second;
            const auto category = item->vftable->getCategory(item);
            addEntry(it->first, getGlobalText(item->data->name),
                     category ? static_cast<int>(category->id) : emptyCategoryId, 0);
        }
        break;
    }
    case ReferenceSection::Spells: {
        const auto& spells = (*global->spells)->data;
        for (auto it = spells.bgn; it != spells.end; ++it) {
            const auto data = it->second->data;
            addEntry(it->first, getGlobalText(data->name), static_cast<int>(data->spellCategory.id),
                     data->level);
        }
        break;
    }
    case ReferenceSection::Buildings: {
        const auto& buildings = (*global->buildings)->data;
        for (auto it = buildings.bgn; it != buildings.end; ++it) {
            const auto data = it->second->data;
            addEntry(it->first, getGlobalText(data->name), static_cast<int>(data->category.id),
                     getBuildingLevel(it->second));
        }
        break;
    }
    case ReferenceSection::Modifiers: {
        const auto& modifiers = (*global->modifiers)->data;
        for (auto it = modifiers.bgn; it != modifiers.end; ++it) {
            std::string name{getModifierName(it->second)};
            const auto script = getScriptName(it->second);
            if (!script.empty()) {
                name += name.empty() ? script : " (" + script + ")";
            }

            addEntry(it->first, name.c_str(), static_cast<int>(it->second->data->group.id), 0);
        }
        break;
    }
    case ReferenceSection::Lords: {
        forEachLord([&](const CMidgardID& lordId, const TLordTypeData& data) {
            // Lords with race that is not playable are not used by the game
            const auto race = findRace(data.raceId);
            if (race && race->data->playable) {
                // Names of lords do not start with their race or category, use the same for all
                const auto name = getRaceName(data.raceId.value) + " - "
                                  + getLordCategoryName(data.lordCategory.id);
                addEntry(lordId, name.c_str(), data.raceId.value, 0);
                result.back().searchText += ' '
                                            + referenceTextToLower(
                                                stripSpecifiers(getGlobalText(data.name)));
            }
        });
        break;
    }
    case ReferenceSection::Evolution: {
        const auto upgrades = getUnitUpgrades();
        for (const auto& [unitId, upgraded] : upgrades) {
            const auto unit = findUnit(unitId);
            const auto soldier = getSoldier(unit);
            const auto racial = unit ? gameFunctions().castUnitImplToRacialSoldier(unit) : nullptr;
            if (!soldier || !racial
                || !isEmpty(getId(racial->vftable->getPrevUnitImplId(racial)))) {
                continue;
            }

            const int raceId = getRaceId(soldier).value;
            const auto name = getRaceName(raceId) + " - "
                              + stripSpecifiers(soldier->vftable->getName(soldier));
            addEntry(unitId, name.c_str(), raceId, 0);
        }
        break;
    }
    case ReferenceSection::SpellBook: {
        if (!global->races || !*global->races) {
            break;
        }

        const auto& races = (*global->races)->data;
        for (auto it = races.bgn; it != races.end; ++it) {
            if (!it->second->data->playable) {
                continue;
            }

            for (const int level : getRaceSpellLevels(it->first)) {
                addEntry(getSpellBookId(it->first, level), getGlobalText(it->second->data->name),
                         it->first.value, level);
                result.back().idText = idToText(it->first);
            }
        }
        break;
    }
    }

    return result;
}

template <typename T>
static std::string getTableText(const game::CEnumConstantTable<T>* table, int id)
{
    if (!table) {
        return {};
    }

    for (auto it = table->bgn; it != table->end; ++it) {
        if (static_cast<int>(it->id) == id) {
            return it->name ? it->name : "";
        }
    }

    return {};
}

static std::string getRaceName(int raceId)
{
    using namespace game;

    CMidgardID id;
    id.value = raceId;
    const auto race = findRace(id);
    return race ? stripSpecifiers(getGlobalText(race->data->name)) : idToText(id);
}

std::string getTerrainOwnerName(game::TerrainId terrainId)
{
    using namespace game;

    if (terrainId != TerrainCategories::get().neutral->id) {
        const auto races = getGlobal()->races;
        if (races && *races) {
            const auto& entries = (*races)->data;
            for (auto it = entries.bgn; it != entries.end; ++it) {
                const auto data = it->second->data;
                if (data->playable && getTerrainCategory(&data->raceType)->id == terrainId) {
                    return stripSpecifiers(getGlobalText(data->name));
                }
            }
        }
    }

    return getReferenceText(Text::TileNeutral);
}

struct GroupName
{
    int id;
    /** Name of the text in gameReferenceTexts.lua. */
    const char* key;
    /** Used when there is no text in the script. */
    const char* english;
};

template <std::size_t N>
static std::string findGroupName(const GroupName (&names)[N], int id)
{
    for (const auto& name : names) {
        if (name.id != id) {
            continue;
        }

        return getText(name.key, name.english);
    }

    return {};
}

std::string getReferenceGroupName(ReferenceSection section, int group)
{
    using namespace game;

    // clang-format off
    static const GroupName items[]{
        {static_cast<int>(ItemId::Armor), "itemArmor", "Armor"},
        {static_cast<int>(ItemId::Jewel), "itemJewel", "Artifact"},
        {static_cast<int>(ItemId::Weapon), "itemWeapon", "Weapon"},
        {static_cast<int>(ItemId::Banner), "itemBanner", "Banner"},
        {static_cast<int>(ItemId::PotionBoost), "itemPotionBoost", "Boost potion"},
        {static_cast<int>(ItemId::PotionHeal), "itemPotionHeal", "Healing potion"},
        {static_cast<int>(ItemId::PotionRevive), "itemPotionRevive", "Revive potion"},
        {static_cast<int>(ItemId::PotionPermanent), "itemPotionPermanent", "Permanent potion"},
        {static_cast<int>(ItemId::Scroll), "itemScroll", "Scroll"},
        {static_cast<int>(ItemId::Wand), "itemWand", "Staff"},
        {static_cast<int>(ItemId::Valuable), "itemValuable", "Valuable"},
        {static_cast<int>(ItemId::Orb), "itemOrb", "Orb"},
        {static_cast<int>(ItemId::Talisman), "itemTalisman", "Talisman"},
        {static_cast<int>(ItemId::TravelItem), "itemTravelItem", "Travel item"},
        {static_cast<int>(ItemId::Special), "itemSpecial", "Special"},
    };
    static const GroupName spells[]{
        {static_cast<int>(SpellId::Attack), "spellAttack", "Attack"},
        {static_cast<int>(SpellId::Lower), "spellLower", "Curse"},
        {static_cast<int>(SpellId::Heal), "spellHeal", "Heal"},
        {static_cast<int>(SpellId::Boost), "spellBoost", "Boost"},
        {static_cast<int>(SpellId::Summon), "spellSummon", "Summon"},
        {static_cast<int>(SpellId::Fog), "spellFog", "Fog"},
        {static_cast<int>(SpellId::Unfog), "spellUnfog", "Reveal"},
        {static_cast<int>(SpellId::RestoreMove), "spellRestoreMove", "Movement"},
        {static_cast<int>(SpellId::Invisibility), "spellInvisibility", "Invisibility"},
        {static_cast<int>(SpellId::RemoveRod), "spellRemoveRod", "Remove rod"},
        {static_cast<int>(SpellId::ChangeTerrain), "spellChangeTerrain", "Terrain"},
        {static_cast<int>(SpellId::GiveWards), "spellGiveWards", "Wards"},
    };
    static const GroupName buildings[]{
        {static_cast<int>(BuildingId::Guild), "buildingGuild", "Guild"},
        {static_cast<int>(BuildingId::Heal), "buildingHeal", "Temple"},
        {static_cast<int>(BuildingId::Magic), "buildingMagic", "Magic tower"},
        {static_cast<int>(BuildingId::Unit), "buildingUnit", "Units"},
    };
    // clang-format on

    std::string result;
    switch (section) {
    case ReferenceSection::Units:
    case ReferenceSection::Lords:
    case ReferenceSection::Evolution:
    case ReferenceSection::SpellBook:
        return getRaceName(group);
    case ReferenceSection::Items:
        result = findGroupName(items, group);
        break;
    case ReferenceSection::Spells:
        result = findGroupName(spells, group);
        break;
    case ReferenceSection::Buildings:
        result = findGroupName(buildings, group);
        if (result.empty()) {
            result = getTableText(getGlobal()->buildingCategories, group);
        }
        break;
    case ReferenceSection::Modifiers:
        result = getTableText(getGlobal()->modifGroups, group);
        break;
    }

    return result.empty() ? std::to_string(group) : result;
}

static std::string getUnitCategoryName(game::UnitId id)
{
    // clang-format off
    static const GroupName names[]{
        {static_cast<int>(game::UnitId::Soldier), "unitSoldier", "Soldier"},
        {static_cast<int>(game::UnitId::Noble), "unitNoble", "Thief"},
        {static_cast<int>(game::UnitId::Leader), "unitLeader", "Leader"},
        {static_cast<int>(game::UnitId::Summon), "unitSummon", "Summon"},
        {static_cast<int>(game::UnitId::Illusion), "unitIllusion", "Illusion"},
        {static_cast<int>(game::UnitId::Guardian), "unitGuardian", "Guardian"},
    };
    // clang-format on

    const auto result = findGroupName(names, static_cast<int>(id));
    return result.empty() ? std::to_string(static_cast<int>(id)) : result;
}

static std::string getLordCategoryName(game::LordId id)
{
    // clang-format off
    static const GroupName names[]{
        {static_cast<int>(game::LordId::Mage), "lordMage", "Mage"},
        {static_cast<int>(game::LordId::Warrior), "lordWarrior", "Warrior"},
        {static_cast<int>(game::LordId::Diplomat), "lordDiplomat", "Guildmaster"},
    };
    // clang-format on

    const auto result = findGroupName(names, static_cast<int>(id));
    return result.empty() ? std::to_string(static_cast<int>(id)) : result;
}

/** Returns the first color specifier of the text, default color if there is none. */
static std::string getTextColor(const std::string& text, const char* defaultColor)
{
    const auto start = text.find("\\c");
    auto end = start;
    for (int i = 0; i < 3 && end != std::string::npos; ++i) {
        end = text.find(';', end + 1);
    }

    return end == std::string::npos ? defaultColor : text.substr(start, end - start + 1);
}

/** Collects lines of the card. */
class CardBuilder
{
public:
    explicit CardBuilder(ReferenceCard& card)
        : card{card}
    { }

    void field(Text label, const std::string& value, int indent = 0)
    {
        if (value.empty()) {
            return;
        }

        const std::string labelText{getReferenceText(label)};
        ReferenceLine line;
        line.text = fmt::format("{:s}{:s}:", labelColor, labelText);
        line.value = valueColor + value;
        line.copyText = labelText + ": " + stripSpecifiers(value.c_str());
        line.indent = indent;
        card.lines.push_back(std::move(line));
    }

    void field(Text label, int value, int indent = 0)
    {
        field(label, std::to_string(value), indent);
    }

    /** Adds field that stands out among the others. */
    void emphasizedField(Text label, const std::string& value)
    {
        if (value.empty()) {
            return;
        }

        field(label, value);
        auto& line = card.lines.back();
        line.text = "\\fMedBold;" + line.text;
        line.emphasized = true;
    }

    void listField(Text label, const std::string& value)
    {
        field(label, value.empty() ? getReferenceText(Text::NoProtection) : value);
        card.lines.back().list = true;
    }

    /** Moves lines starting from the specified one to the right, icon is placed in the free space.
     */
    void addIcon(std::size_t firstLine, const game::CMidgardID& id)
    {
        static constexpr int iconIndent{40};
        static constexpr int iconValueColumn{78};

        if (firstLine >= card.lines.size()) {
            return;
        }

        card.lines[firstLine].icon = id;
        for (auto i = firstLine; i < card.lines.size(); ++i) {
            // Costs are below the icon, they need the whole width of the page
            if (card.lines[i].emphasized) {
                continue;
            }

            card.lines[i].indent = iconIndent;
            card.lines[i].valueColumn = iconValueColumn;
        }
    }

    std::size_t getLinesCount() const
    {
        return card.lines.size();
    }

    void tree(std::vector<ReferenceTreeNode> nodes)
    {
        ReferenceLine line;
        line.tree = std::move(nodes);
        card.lines.push_back(std::move(line));
    }

    void cells(std::vector<ReferenceCell> cells)
    {
        ReferenceLine line;
        line.cells = std::move(cells);
        card.lines.push_back(std::move(line));
    }

    /** Adds unit characteristic with its growth per level. */
    void stat(Text label, const std::string& value, const std::string& growth)
    {
        field(label, value);
        if (!value.empty() && !growth.empty()) {
            card.lines.back().value += fmt::format(" {:s}({:s})", labelColor, growth);
        }
    }

    /** Adds text to the value of the last field. */
    void addValue(const std::string& value)
    {
        card.lines.back().value += fmt::format(" {:s}{:s}", valueColor, value);
        card.lines.back().copyText += ' ' + value;
    }

    /** Adds field only if value is not zero. */
    void optionalField(Text label, int value, int indent = 0)
    {
        if (value) {
            field(label, value, indent);
        }
    }

    void title(const std::string& text, const game::CMidgardID& link = game::emptyId)
    {
        ReferenceLine line;
        line.text = fmt::format("\\fMedBold;{:s}{:s}", titleColor, text);
        line.copyText = stripSpecifiers(text.c_str());
        line.link = link;
        card.lines.push_back(std::move(line));
    }

    void text(const char* value, int indent = 0)
    {
        ReferenceLine line;
        line.copyText = stripSpecifiers(value);
        if (line.copyText.empty()) {
            return;
        }

        line.text = std::string{valueColor} + value;
        line.indent = indent;
        card.lines.push_back(std::move(line));
    }

    void space()
    {
        if (!card.lines.empty() && !card.lines.back().separator) {
            ReferenceLine line;
            line.separator = true;
            card.lines.push_back(std::move(line));
        }
    }

    /** Adds object that is opened by click. */
    void link(const game::CMidgardID& id, int indent = 0, const Text* label = nullptr)
    {
        if (isEmpty(id)) {
            return;
        }

        const auto idText = idToText(id);
        auto name = stripSpecifiers(getObjectName(id));
        if (name.empty() && getReferenceSection(id) == ReferenceSection::Modifiers) {
            name = getScriptName(findModifier(id));
        }

        if (name.empty()) {
            name = idText;
        }

        ReferenceLine line;
        if (label) {
            line.text = fmt::format("{:s}{:s}: ", labelColor, getReferenceText(*label));
        }

        line.text += fmt::format("{:s}{:s}", linkColor, name);
        if (name != idText) {
            line.text += fmt::format(" {:s}{:s}", labelColor, idText);
        }

        line.copyText = idText;
        line.indent = indent;
        if (getReferenceSection(id) != ReferenceSection::Count) {
            line.link = id;
        }

        card.lines.push_back(std::move(line));
    }

    void link(Text label, const game::CMidgardID& id, int indent = 0)
    {
        link(id, indent, &label);
    }

    void links(Text label, const std::vector<game::CMidgardID>& ids)
    {
        if (ids.empty()) {
            return;
        }

        ReferenceLine line;
        line.text = fmt::format("{:s}{:s}:", labelColor, getReferenceText(label));
        for (const auto& id : ids) {
            line.copyText += (line.copyText.empty() ? "" : " ") + idToText(id);
        }

        card.lines.push_back(std::move(line));
        for (const auto& id : ids) {
            link(id, 12);
        }
    }

    /** Adds picture in a row, it is placed together with the previous ones. */
    void picture(const std::string& caption, const game::CMidgardID& id)
    {
        if (isEmpty(id) || getReferenceSection(id) == ReferenceSection::Count) {
            return;
        }

        if (card.lines.empty() || card.lines.back().pictures.empty()) {
            card.lines.emplace_back();
        }

        const auto name = stripSpecifiers(getObjectName(id));
        card.lines.back().pictures.push_back({id, caption, name.empty() ? idToText(id) : name});
    }

    void pictures(Text label, const std::vector<game::CMidgardID>& ids)
    {
        for (const auto& id : ids) {
            picture(getReferenceText(label), id);
        }
    }

    /** Adds line with two columns. */
    void row(const std::string& label, const std::string& value)
    {
        ReferenceLine line;
        line.text = labelColor + label;
        line.value = valueColor + value;
        line.copyText = label + ' ' + stripSpecifiers(value.c_str());
        card.lines.push_back(std::move(line));
    }

private:
    ReferenceCard& card;
};

/** Returns text with icons of resources placed before their values, see ResourceIcon. */
static std::string bankToText(const game::Bank& bank)
{
    std::string result;
    const auto add = [&result](ResourceIcon icon, int value) {
        if (value) {
            result += fmt::format("{:s}{:c}{:d}", result.empty() ? "" : ", ",
                                  static_cast<char>(icon), value);
        }
    };

    add(ResourceIcon::Gold, bank.gold);
    add(ResourceIcon::InfernalMana, bank.infernalMana);
    add(ResourceIcon::LifeMana, bank.lifeMana);
    add(ResourceIcon::DeathMana, bank.deathMana);
    add(ResourceIcon::RunicMana, bank.runicMana);
    add(ResourceIcon::GroveMana, bank.groveMana);
    return result;
}

/** Returns zero for a free object, where bankToText returns empty string. */
static std::string costToText(const game::Bank& cost)
{
    const auto text = bankToText(cost);
    return text.empty() ? "0" : text;
}

static std::string bankToText(const game::Bank* bank)
{
    return bank ? bankToText(*bank) : std::string{};
}

static std::string getReachText(const game::LAttackReach* reach)
{
    using game::AttackReachId;

    if (!reach) {
        return {};
    }

    // Custom reaches can be without texts
    const auto toText = [](const char* reachTextId, const char* targetsTextId) {
        const auto reachText = getInterfaceText(reachTextId);
        const auto targetsText = getInterfaceText(targetsTextId);
        const char* separator = reachText.empty() || targetsText.empty() ? "" : ", ";
        return reachText + separator + targetsText;
    };

    switch (reach->id) {
    case AttackReachId::All:
        return toText("X005TA0200", "X005TA0674");
    case AttackReachId::Any:
        return toText("X005TA0200", "X005TA0675");
    case AttackReachId::Adjacent:
        return toText("X005TA0201", "X005TA0675");
    }

    for (const auto& custom : getCustomAttacks().reaches) {
        if (custom.reach.id == reach->id) {
            return toText(custom.reachTxt.c_str(), custom.targetsTxt.c_str());
        }
    }

    return {};
}

/** Upgrades that unit gets with levels, the same as in units generated by the game. */
struct UnitGrowth
{
    game::CDynUpgrade* before{};
    game::CDynUpgrade* after{};
    int beforeCount{};
    int afterCount{};

    int apply(int value, int game::CDynUpgrade::* field) const
    {
        return value + (before ? before->*field * beforeCount : 0)
               + (after ? after->*field * afterCount : 0);
    }

    std::string apply(const game::Bank* cost, game::Bank game::CDynUpgrade::* field) const
    {
        if (!cost) {
            return {};
        }

        game::Bank result{*cost};
        const auto add = [&result](const game::Bank& bank, int count) {
            const auto addCurrency = [count](std::int16_t& currency, int value) {
                currency = static_cast<std::int16_t>(std::clamp(currency + value * count, 0, 9999));
            };

            addCurrency(result.gold, bank.gold);
            addCurrency(result.infernalMana, bank.infernalMana);
            addCurrency(result.lifeMana, bank.lifeMana);
            addCurrency(result.deathMana, bank.deathMana);
            addCurrency(result.runicMana, bank.runicMana);
            addCurrency(result.groveMana, bank.groveMana);
        };

        if (before) {
            add(before->*field, beforeCount);
        }

        if (after) {
            add(after->*field, afterCount);
        }

        return bankToText(result);
    }

    static std::string growthToText(int first, int second)
    {
        if (first == second) {
            return first ? fmt::format("{:+d}", first) : std::string{};
        }

        const auto toText = [](int value) {
            return value ? fmt::format("{:+d}", value) : std::string{"0"};
        };
        return toText(first) + " / " + toText(second);
    }

    std::string toText(game::Bank game::CDynUpgrade::* field) const
    {
        return growthToText(before ? (before->*field).gold : 0, after ? (after->*field).gold : 0);
    }

    /** The same as applyDynUpgradeToAttackDataHooked does. */
    int applyDamage(int value, float ratio) const
    {
        return value + (before ? std::lround(before->damage * beforeCount * ratio) : 0)
               + (after ? std::lround(after->damage * afterCount * ratio) : 0);
    }

    /** Growth of damage for a single level, rounded in the same way as in applyDamage. */
    std::string damageToText(float ratio) const
    {
        return growthToText(before ? std::lround(before->damage * ratio) : 0,
                            after ? std::lround(after->damage * ratio) : 0);
    }

    /** Growth of critical damage for a single level, computeDamageHooked drops its fraction. */
    std::string critDamageToText(int multiplier, int critDamage) const
    {
        return growthToText(before ? before->damage * multiplier * critDamage / 100 : 0,
                            after ? after->damage * multiplier * critDamage / 100 : 0);
    }

    /** Returns growth before and after threshold level or empty string if there is no growth. */
    std::string toText(int game::CDynUpgrade::* field) const
    {
        const int first = before ? before->*field : 0;
        const int second = after ? after->*field : 0;
        return growthToText(first, second);
    }
};

/** Damage and values that depend on it, computed in the same way as in battle. */
static void addAttackDamage(CardBuilder& builder,
                            const game::IAttack* attack,
                            game::AttackClassId classId,
                            const UnitGrowth& growth,
                            const game::IUsUnit* unit)
{
    const auto& settings = gameSettings();
    const int baseDamage = attack->vftable->getQtyDamage(attack);
    if (baseDamage <= 0) {
        return;
    }

    if (classId == game::AttackClassId::Shatter) {
        const float ratio = static_cast<float>(settings.shatterDamageUpgradeRatio) / 100;
        const int damage = (std::min)(growth.applyDamage(baseDamage, ratio),
                                      settings.shatterDamageMax);
        builder.stat(Text::ShatterDamage, std::to_string(damage), growth.damageToText(ratio));
        builder.field(Text::ShatterMax,
                      fmt::format("{:d} {:s}, {:d} {:s}", settings.shatterDamageMax,
                                  getReferenceText(Text::PerHit), settings.shatteredArmorMax,
                                  getReferenceText(Text::InTotal)));
        return;
    }

    int damage = (std::min)(growth.applyDamage(baseDamage, 1.0f), settings.unitMaxDamage);
    if (!isNormalDamageAttack(classId)) {
        builder.stat(Text::Damage, std::to_string(damage), growth.damageToText(1.0f));
        return;
    }

    const auto custom = getCustomAttackData(attack);
    const int multiplier = custom.damageSplit ? settings.splitDamageMultiplier : 1;
    damage *= multiplier;
    builder.stat(Text::Damage, std::to_string(damage),
                 growth.damageToText(static_cast<float>(multiplier)));
    if (custom.damageSplit) {
        builder.text(getReferenceText(Text::SplitDamage));
    }

    int drain = attack->vftable->getDrain(attack, damage);
    if (classId == game::AttackClassId::Drain) {
        drain += damage * settings.drainAttackHeal / 100;
    } else if (classId == game::AttackClassId::DrainOverflow) {
        drain += damage * settings.drainOverflowHeal / 100;
    }

    builder.optionalField(Text::Drain, drain);

    // Leader ability affects all attacks of the unit
    if (attack->vftable->getCritHit(attack) || (unit && hasCriticalHitLeaderAbility(unit))) {
        builder.stat(Text::CritDamage, std::to_string(damage * custom.critDamage / 100),
                     growth.critDamageToText(multiplier, custom.critDamage));
        builder.addValue(fmt::format("[{:d}%]", custom.critDamage));
        builder.field(Text::CritChance, fmt::format("{:d}%", custom.critPower));
    }
}

/**
 * Returns units the attack of the specified class can summon or transform its target into.
 * Scripts can change this list in battle.
 */
static std::vector<game::CMidgardID> getAttackUnits(const game::IAttack* attack,
                                                    game::AttackClassId classId)
{
    using namespace game;

    std::vector<CMidgardID> result;
    const auto attackClass = attack ? attack->vftable->getAttackClass(attack) : nullptr;
    if (!attackClass || attackClass->id != classId) {
        return result;
    }

    const auto& fn = gameFunctions();
    const auto transf = getGlobal()->transf;
    if (!fn.fillAttackTransformIdList || !transf) {
        return result;
    }

    const auto& listApi = IdListApi::get();
    IdList units{};
    listApi.constructor(&units);
    for (const bool small : {true, false}) {
        fn.fillAttackTransformIdList(transf, &units, &attack->id, small);
    }

    for (const auto& id : units) {
        if (findUnit(id) && std::find(result.begin(), result.end(), id) == result.end()) {
            result.push_back(id);
        }
    }

    listApi.destructor(&units);
    return result;
}

static void addAttackUnits(CardBuilder& builder,
                           Text caption,
                           const game::IAttack* attack,
                           game::AttackClassId classId)
{
    const auto units = getAttackUnits(attack, classId);
    if (units.empty()) {
        return;
    }

    builder.space();
    builder.title(getReferenceText(caption));
    for (const auto& id : units) {
        builder.picture("", id);
    }
}

static void addAttack(CardBuilder& builder,
                      Text caption,
                      const game::IAttack* attack,
                      const UnitGrowth& growth = {},
                      const game::IUsUnit* unit = nullptr,
                      bool secondAttack = false,
                      int depth = 0)
{
    using game::CDynUpgrade;

    if (!attack) {
        return;
    }

    const auto vftable = attack->vftable;
    const auto name = stripSpecifiers(vftable->getName(attack));
    const auto attackClass = vftable->getAttackClass(attack);

    builder.space();
    builder.title(fmt::format("{:s}: {:s}", getReferenceText(caption), name));
    if (stripSpecifiers(vftable->getDescription(attack)) != name) {
        builder.text(vftable->getDescription(attack));
    }

    builder.field(Text::Category, attackClass ? getAttackClassText(attackClass->id) : "");
    builder.field(Text::Source, getAttackSourceText(vftable->getAttackSource(attack)));

    int power{};
    vftable->getPower(attack, &power);
    // The game upgrades only those values that are not zero, except initiative
    const bool alwaysHits = attackClass
                            && (!attackHasPower(attackClass->id)
                                || (attackClass->id == game::AttackClassId::Shatter
                                    && !gameSettings().allowShatterAttackToMiss));
    if (alwaysHits) {
        builder.field(Text::Accuracy, "100%");
    } else if (power > 0) {
        builder.stat(Text::Accuracy,
                     fmt::format("{:d}%",
                                 (std::min)(growth.apply(power, &CDynUpgrade::power), 100)),
                     growth.toText(&CDynUpgrade::power));
    }

    if (attackClass) {
        addAttackDamage(builder, attack, attackClass->id, growth, unit);
    }

    if (const int heal = vftable->getQtyHeal(attack); heal > 0) {
        builder.stat(Text::Heal, std::to_string(growth.apply(heal, &CDynUpgrade::heal)),
                     growth.toText(&CDynUpgrade::heal));
    }

    // Unit has initiative and targets of its first attack
    if (!secondAttack) {
        builder.stat(Text::Initiative,
                     std::to_string(
                         growth.apply(vftable->getInitiative(attack), &CDynUpgrade::initiative)),
                     growth.toText(&CDynUpgrade::initiative));
        builder.field(Text::Targets, getReachText(vftable->getAttackReach(attack)));
    }

    if (vftable->getInfinite(attack)) {
        builder.text(getReferenceText(Text::Infinite));
    }

    builder.text(fmt::format("ID: {:s}", idToText(attack->id)).c_str());

    if (const auto wards = vftable->getWards(attack)) {
        builder.links(Text::Wards, {wards->bgn, wards->end});
    }

    addAttackUnits(builder, Text::Summons, attack, game::AttackClassId::Summon);
    addAttackUnits(builder, Text::TransformsInto, attack, game::AttackClassId::TransformOther);

    const auto altAttackId = vftable->getAltAttackId(attack);
    if (altAttackId && !isEmpty(*altAttackId) && depth == 0) {
        const auto altAttack = getAttackImpl(altAttackId);
        addAttack(builder, Text::AttackAlternative, altAttack, growth, unit, secondAttack,
                  depth + 1);
    }
}

static void addImmunities(CardBuilder& builder, const game::IUsSoldier* soldier)
{
    using namespace game;

    std::string immunities;
    std::string resistances;
    const auto add = [&](const LImmuneCat* category, const std::string& name) {
        if (!category || category->id == ImmuneId::Notimmune || name.empty()) {
            return;
        }

        auto& result = category->id == ImmuneId::Always ? immunities : resistances;
        result += (result.empty() ? "" : ", ") + name;
    };

    const auto& sources = AttackSourceCategories::get();
    for (const auto source : {sources.weapon, sources.mind, sources.life, sources.death,
                              sources.fire, sources.water, sources.air, sources.earth}) {
        add(soldier->vftable->getImmuneByAttackSource(soldier, source),
            getAttackSourceText(source->id));
    }

    for (const auto& custom : getCustomAttacks().sources) {
        add(soldier->vftable->getImmuneByAttackSource(soldier, &custom.source),
            getAttackSourceText(custom.source.id));
    }

    const auto& classes = AttackClassCategories::get();
    for (const auto attackClass :
         {classes.paralyze,      classes.petrify,        classes.damage,
          classes.drain,         classes.heal,           classes.fear,
          classes.boostDamage,   classes.lowerDamage,    classes.lowerInitiative,
          classes.poison,        classes.frostbite,      classes.revive,
          classes.drainOverflow, classes.cure,           classes.summon,
          classes.drainLevel,    classes.giveAttack,     classes.doppelganger,
          classes.transformSelf, classes.transformOther, classes.blister,
          classes.bestowWards,   classes.shatter}) {
        add(soldier->vftable->getImmuneByAttackClass(soldier, attackClass),
            getAttackClassText(attackClass->id));
    }

    builder.listField(Text::Immunity, immunities);
    builder.listField(Text::Resistance, resistances);
}

/** Returns experience needed to get the unit with specified level from the first unit in branch. */
static int getRequiredXp(const game::CMidgardID& id, int level)
{
    using namespace game;

    // Protects from the loops in database
    static constexpr int maxUpgrades{20};
    const auto& fn = gameFunctions();

    int result = 0;
    CMidgardID unitId{id};
    for (int i = 0; i < maxUpgrades; ++i) {
        const auto unit = findUnit(unitId);
        const auto soldier = getSoldier(unit);
        if (!soldier) {
            break;
        }

        const int xpNext = soldier->vftable->getXpNext(soldier);
        if (i > 0) {
            result += xpNext;
        } else {
            for (int current = soldier->vftable->getLevel(soldier); current < level; ++current) {
                UnitGrowth growth;
                fn.computeUnitDynUpgrade(&unitId, current, &growth.before, &growth.after,
                                         &growth.beforeCount, &growth.afterCount);
                result += growth.apply(xpNext, &CDynUpgrade::xpNext);
            }
        }

        const auto racial = fn.castUnitImplToRacialSoldier(unit);
        if (!racial) {
            break;
        }

        unitId = getId(racial->vftable->getPrevUnitImplId(racial));
    }

    return result;
}

static void fillUnit(CardBuilder& builder,
                     ReferenceCard& card,
                     const game::CMidgardID& id,
                     int level)
{
    using namespace game;

    const auto unit = findUnit(id);
    const auto soldier = getSoldier(unit);
    if (!soldier) {
        return;
    }

    const auto& fn = gameFunctions();
    const auto vftable = soldier->vftable;

    const int maxLevel = *gameRestrictions().unitMaxLevel;
    card.baseLevel = vftable->getLevel(soldier);
    card.level = (std::max)(card.baseLevel, (std::min)(level, maxLevel));

    UnitGrowth growth;
    fn.computeUnitDynUpgrade(&id, card.level, &growth.before, &growth.after, &growth.beforeCount,
                             &growth.afterCount);

    auto category = getUnitCategoryName(unit->category.id);
    if (!vftable->getSizeSmall(soldier)) {
        category += fmt::format(", {:s}", getReferenceText(Text::Large));
    }

    card.compactHeader = true;
    builder.field(Text::LevelThreshold,
                  fmt::format("{:d} ({:d})", card.level, vftable->getDynUpgLvl(soldier)));
    builder.optionalField(Text::XpRequired, getRequiredXp(id, card.level));
    builder.stat(Text::XpNext,
                 std::to_string(growth.apply(vftable->getXpNext(soldier), &CDynUpgrade::xpNext)),
                 growth.toText(&CDynUpgrade::xpNext));
    builder.stat(Text::XpKilled,
                 std::to_string(
                     growth.apply(vftable->getXpKilled(soldier), &CDynUpgrade::xpKilled)),
                 growth.toText(&CDynUpgrade::xpKilled));
    builder.space();

    int armor{};
    vftable->getArmor(soldier, &armor);
    armor = (std::min)(growth.apply(armor, &CDynUpgrade::armor), gameSettings().unitMaxArmor);
    const int health = growth.apply(vftable->getHitPoints(soldier), &CDynUpgrade::hp);
    builder.stat(Text::Health, std::to_string(health), growth.toText(&CDynUpgrade::hp));
    if (armor > 0 && armor < 100) {
        // Health along with the damage absorbed by armor
        builder.addValue(fmt::format("[{:d}]", computeUnitEffectiveHp(health, armor)));
    }

    builder.stat(Text::Armor, std::to_string(armor), growth.toText(&CDynUpgrade::armor));
    if (const auto regen = vftable->getRegen(soldier)) {
        builder.stat(Text::Regeneration,
                     fmt::format("{:d}%",
                                 (std::min)(growth.apply(*regen, &CDynUpgrade::regen), 100)),
                     growth.toText(&CDynUpgrade::regen));
    }

    addImmunities(builder, soldier);
    addAttack(builder, Text::Attack, vftable->getAttackById(soldier), growth, unit);
    if (vftable->getAttackTwice(soldier)) {
        builder.text(getReferenceText(Text::AttackTwice));
    }

    addAttack(builder, Text::AttackSecond, vftable->getSecondAttackById(soldier), growth, unit,
              true);

    // Attacks are more important and must be visible without scrolling
    if (const auto leader = fn.castUnitImplToStackLeader(unit)) {
        builder.space();
        builder.stat(Text::Move,
                     std::to_string(
                         growth.apply(leader->vftable->getMovement(leader), &CDynUpgrade::move)),
                     growth.toText(&CDynUpgrade::move));
        builder.field(Text::Scout, leader->vftable->getScout(leader));
        // The game counts the leader too, players see only the number of units he can lead
        builder.field(Text::Leadership, (std::max)(leader->vftable->getLeadership(leader) - 1, 0));
        builder.stat(Text::Negotiate,
                     std::to_string(growth.apply(leader->vftable->getNegotiate(leader),
                                                 &CDynUpgrade::negotiate)),
                     growth.toText(&CDynUpgrade::negotiate));
        const char* ability = leader->vftable->getAbilityName(leader);
        builder.field(Text::Ability, ability ? ability : "");
    }

    builder.space();
    builder.stat(Text::CostEnroll,
                 growth.apply(vftable->getEnrollCost(soldier), &CDynUpgrade::enrollCost),
                 growth.toText(&CDynUpgrade::enrollCost));
    builder.stat(Text::CostTraining,
                 growth.apply(vftable->getTrainingCost(soldier), &CDynUpgrade::trainingCost),
                 growth.toText(&CDynUpgrade::trainingCost));
    builder.stat(Text::CostHeal,
                 growth.apply(vftable->getHealCost(soldier), &CDynUpgrade::healCost),
                 growth.toText(&CDynUpgrade::healCost));
    builder.stat(Text::CostRevive,
                 growth.apply(vftable->getReviveCost(soldier), &CDynUpgrade::reviveCost),
                 growth.toText(&CDynUpgrade::reviveCost));

    builder.space();
    if (const auto racial = fn.castUnitImplToRacialSoldier(unit)) {
        builder.pictures(Text::HiredIn, {getId(racial->vftable->getEnrollBuildingId(racial))});
        builder.pictures(Text::UpgradedIn, {getId(racial->vftable->getUpgradeBuildingId(racial))});
        builder.pictures(Text::UpgradedFrom, {getId(racial->vftable->getPrevUnitImplId(racial))});
    }

    const auto upgrades = getUnitUpgrades();
    if (const auto it = upgrades.find(id); it != upgrades.end()) {
        builder.pictures(Text::UpgradesTo, it->second);
    }

    builder.space();

    const auto modifiers = getNativeModifiers(id);
    builder.links(Text::Modifiers, {modifiers.begin(), modifiers.end()});

    builder.space();
    builder.text(vftable->getDescription(soldier));

    builder.space();
    builder.field(Text::Race, getRaceName(getRaceId(soldier).value));
    builder.field(Text::Category, category);
    builder.row("ID:", card.idText);
    card.lines.back().copyText = card.idText;
}

static void fillItem(CardBuilder& builder, const game::CMidgardID& id)
{
    using namespace game;

    const auto item = findItem(id);
    if (!item) {
        return;
    }

    const auto category = item->vftable->getCategory(item);
    if (category) {
        builder.field(Text::Category, getReferenceGroupName(ReferenceSection::Items,
                                                            static_cast<int>(category->id)));
    }

    builder.field(Text::Value, bankToText(item->data->value));
    builder.space();
    builder.text(getGlobalText(item->data->description));
    builder.space();

    // Items that summon have a unit too, but it is not the one that appears in battle
    const auto attackId = getAttackId(item);
    const auto attack = isEmpty(attackId) ? nullptr : getAttackImpl(&attackId);
    if (getAttackUnits(attack, AttackClassId::Summon).empty()) {
        builder.pictures(Text::Unit, {item->data->unitId});
    }

    if (!category) {
        return;
    }

    switch (category->id) {
    case ItemId::Armor:
    case ItemId::Jewel:
    case ItemId::Weapon:
    case ItemId::Banner:
    case ItemId::TravelItem: {
        const auto& rtti = RttiApi::rtti();
        const auto equipment = static_cast<const CItemEquipment*>(
            RttiApi::get().dynamicCast(item, 0, rtti.IItemType, rtti.CItemEquipmentType, 0));
        if (equipment) {
            builder.link(Text::Modifier, equipment->modEquipId);
        }
        break;
    }
    case ItemId::PotionBoost:
    case ItemId::PotionPermanent:
        builder.link(Text::Modifier, static_cast<const CItemPotionBoost*>(item)->modPotionId);
        break;
    case ItemId::Scroll:
    case ItemId::Wand:
        builder.link(Text::Spell, static_cast<const CItemSpell*>(item)->spellId);
        break;
    }

    addAttack(builder, Text::Attack, attack);
}

static game::Bank addBanks(const game::Bank& a, const game::Bank& b)
{
    const auto add = [](std::int16_t first, std::int16_t second) {
        return static_cast<std::int16_t>(first + second);
    };

    game::Bank result{a};
    result.gold = add(a.gold, b.gold);
    result.infernalMana = add(a.infernalMana, b.infernalMana);
    result.lifeMana = add(a.lifeMana, b.lifeMana);
    result.deathMana = add(a.deathMana, b.deathMana);
    result.runicMana = add(a.runicMana, b.runicMana);
    result.groveMana = add(a.groveMana, b.groveMana);
    return result;
}

/**
 * Adds research, casting and total costs. Lords have different research costs of the same spell.
 * Costs of a single lord are shown without its name.
 */
static void addSpellCosts(CardBuilder& builder,
                          const game::CMidgardID& spellId,
                          const game::Bank& castingCost,
                          const game::TLordTypeData* singleLord = nullptr)
{
    using namespace game;

    struct Research
    {
        std::string cost;
        Bank bank;
        std::string lords;
    };

    std::vector<Research> researches;
    forEachLord([&](const CMidgardID&, const TLordTypeData& data) {
        if (!data.spellList || (singleLord && singleLord != &data)) {
            return;
        }

        for (const auto& spellCost : data.spellList->data) {
            if (spellCost.first != spellId) {
                continue;
            }

            Bank bank{spellCost.second};
            if (data.lordCategory.id == LordId::Mage) {
                // The same as the game does, see SpellBookInterfApi::Api::GetResearchCost
                BankApi::get().divide(&bank, 2);
            }

            const auto cost = costToText(bank);
            const auto lordName = stripSpecifiers(getGlobalText(data.name));
            const auto same = std::find_if(researches.begin(), researches.end(),
                                           [&cost](const Research& item) {
                                               return item.cost == cost;
                                           });
            if (same == researches.end()) {
                researches.push_back({cost, bank, lordName});
            } else {
                same->lords += ", " + lordName;
            }
        }
    });

    if (researches.empty()) {
        // Spell can not be researched
        builder.emphasizedField(Text::CostCast, costToText(castingCost));
        return;
    }

    for (const auto& research : researches) {
        if (!singleLord) {
            builder.space();
            builder.title(research.lords);
        }

        builder.emphasizedField(Text::CostResearch, research.cost);
        builder.emphasizedField(Text::CostCast, costToText(castingCost));
        builder.emphasizedField(Text::CostTotal, costToText(addBanks(research.bank, castingCost)));
    }
}

static void fillSpell(CardBuilder& builder, const game::CMidgardID& id)
{
    using namespace game;

    const auto spell = findSpell(id);
    if (!spell) {
        return;
    }

    const auto data = spell->data;
    builder.field(Text::Level, data->level);
    builder.field(Text::Category, getReferenceGroupName(ReferenceSection::Spells,
                                                        static_cast<int>(data->spellCategory.id)));
    builder.field(Text::Value, bankToText(data->buyCost));
    addSpellCosts(builder, id, data->castingCost);
    builder.space();
    builder.text(getGlobalText(data->description));
    builder.text(getGlobalText(data->effectDescription));
    builder.space();
    builder.optionalField(Text::Damage, data->damageQty);
    if (data->damageQty && data->damageSource) {
        builder.field(Text::Source, getAttackSourceText(data->damageSource));
    }

    builder.optionalField(Text::Heal, data->healQty);
    builder.optionalField(Text::RestoreMove, data->restoreMovePoints ? *data->restoreMovePoints : 0);
    builder.field(Text::Area, data->area);
    builder.pictures(Text::Unit, {data->unitId});
    builder.link(Text::Modifier, data->modifierId);
    builder.links(Text::Wards, {data->wards.bgn, data->wards.end});
}

static void fillBuilding(CardBuilder& builder, const game::CMidgardID& id)
{
    using namespace game;

    const auto building = findBuilding(id);
    if (!building) {
        return;
    }

    const auto data = building->data;
    builder.field(Text::Category, getReferenceGroupName(ReferenceSection::Buildings,
                                                        static_cast<int>(data->category.id)));
    builder.optionalField(Text::Level, getBuildingLevel(building));
    builder.field(Text::CostBuild, bankToText(data->cost));
    builder.space();
    builder.text(getGlobalText(data->description));
    builder.space();
    builder.pictures(Text::Requires, {data->requiredId});

    std::vector<CMidgardID> unlocks;
    const auto& buildings = (*getGlobal()->buildings)->data;
    for (auto it = buildings.bgn; it != buildings.end; ++it) {
        if (it->second->data->requiredId == id) {
            unlocks.push_back(it->first);
        }
    }

    builder.pictures(Text::Unlocks, unlocks);

    std::vector<CMidgardID> units;
    forEachRacialSoldier([&](const CMidgardID& unitId, const IUsRacialSoldier* racial) {
        if (getId(racial->vftable->getEnrollBuildingId(racial)) == id
            || getId(racial->vftable->getUpgradeBuildingId(racial)) == id) {
            units.push_back(unitId);
        }
    });
    builder.pictures(Text::UnitsOfBuilding, units);
}

static void fillModifier(CardBuilder& builder, const game::CMidgardID& id)
{
    using namespace game;

    const auto modifier = findModifier(id);
    if (!modifier) {
        return;
    }

    builder.field(Text::Category,
                  getReferenceGroupName(ReferenceSection::Modifiers,
                                        static_cast<int>(modifier->data->group.id)));
    if (const auto custom = getCustomModifier(modifier)) {
        // Text after backslash can be a specifier, for example '\b' is a background color
        builder.field(Text::Script, getScriptName(modifier));
        builder.space();
        builder.text(getModifierName(modifier));
    }

    std::vector<CMidgardID> units;
    for (const auto& unit : getUnits()) {
        const auto native = getNativeModifiers(unit.first);
        if (std::find(native.begin(), native.end(), id) != native.end()) {
            units.push_back(unit.first);
        }
    }

    builder.space();
    // Some modifiers belong to every unit, each line of the card needs its own image
    static constexpr std::size_t maxUnits{100};
    const auto total = units.size();
    units.resize((std::min)(total, maxUnits));
    builder.links(Text::UsedByUnits, units);
    if (total > units.size()) {
        builder.text(fmt::format("... (+{:d})", total - units.size()).c_str());
    }
}

static ReferenceCell createPerkCell(const game::LeaderUpgData& perk)
{
    const std::string rawName{getGlobalText(perk.name)};
    const auto idText = idToText(perk.modifierId);
    auto name = stripSpecifiers(rawName.c_str());
    if (name.empty()) {
        name = idText;
    }

    // Names of abilities are colored by their kinds in the database
    const auto color = getTextColor(rawName, valueColor);

    ReferenceCell cell{};
    cell.text = fmt::format("{:s}{:s} {:s}[{:d}]", color, name, labelColor, perk.priority);
    cell.copyText = name;
    cell.details = fmt::format("{:s}{:s}\\n{:s}{:s}\\n{:s}ID: {:s}", color, name, valueColor,
                               stripSpecifiers(getGlobalText(perk.description)), labelColor,
                               idText);
    cell.link = findModifier(perk.modifierId) ? perk.modifierId : game::emptyId;
    return cell;
}

static void fillLord(CardBuilder& builder, ReferenceCard& card, const game::CMidgardID& id)
{
    using namespace game;

    const auto lord = findLord(id);
    if (!lord) {
        return;
    }

    const auto data = lord->data;
    card.name = stripSpecifiers(getGlobalText(data->name));
    builder.field(Text::Race, getRaceName(data->raceId.value));

    if (data->spellList) {
        int count = 0;
        int maxLevel = 0;
        for (const auto& spellCost : data->spellList->data) {
            if (const auto spell = findSpell(spellCost.first)) {
                ++count;
                maxLevel = (std::max)(maxLevel, spell->data->level);
            }
        }

        if (count) {
            builder.field(Text::SpellCount, fmt::format("{:d} (1 - {:d} {:s})", count, maxLevel,
                                                        getReferenceText(Text::LevelShort)));
        }
    }

    builder.space();
    builder.text(getGlobalText(data->description));

    // Buildings that other lords of the race can not build
    if (data->buildList) {
        std::vector<CMidgardID> buildings;
        for (const auto& buildingId : data->buildList->data) {
            bool shared = false;
            forEachLord([&](const CMidgardID& otherLordId, const TLordTypeData& other) {
                if (shared || otherLordId == id || other.raceId != data->raceId
                    || !other.buildList) {
                    return;
                }

                const auto& list = other.buildList->data;
                shared = std::any_of(list.begin(), list.end(), [&](const CMidgardID& otherId) {
                    return otherId == buildingId;
                });
            });
            if (!shared) {
                buildings.push_back(buildingId);
            }
        }

        builder.space();
        builder.pictures(Text::OwnBuildings, buildings);
    }

    if (data->leaderUpg) {
        std::vector<const LeaderUpgData*> perks;
        for (const auto& perk : data->leaderUpg->upgrades) {
            perks.push_back(&perk);
        }

        std::stable_sort(perks.begin(), perks.end(), [](const auto* a, const auto* b) {
            return a->leaderLevel < b->leaderLevel;
        });

        // Lords of the original game do not have abilities
        if (!perks.empty()) {
            builder.space();
            builder.title(getReferenceText(Text::Perks));
            builder.text((labelColor + std::string{getReferenceText(Text::PerkFormat)}).c_str());
        }

        for (auto it = perks.begin(); it != perks.end();) {
            const int level = (*it)->leaderLevel;
            std::vector<ReferenceCell> cells;
            for (; it != perks.end() && (*it)->leaderLevel == level; ++it) {
                cells.push_back(createPerkCell(**it));
            }

            builder.space();
            builder.title(fmt::format("{:s} {:d}", getReferenceText(Text::Level), level));
            builder.cells(std::move(cells));
        }
    }
}

static void fillEvolution(CardBuilder& builder, ReferenceCard& card, const game::CMidgardID& id)
{
    using namespace game;

    card.name = stripSpecifiers(getObjectName(id));

    const auto upgrades = getUnitUpgrades();
    std::vector<ReferenceTreeNode> nodes{{id, card.name, {}, -1}};
    // Units are added while nodes are iterated, the same unit is never added twice
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        const auto it = upgrades.find(nodes[i].id);
        if (it == upgrades.end()) {
            continue;
        }

        for (const auto& unitId : it->second) {
            if (std::any_of(nodes.begin(), nodes.end(), [&unitId](const ReferenceTreeNode& node) {
                    return node.id == unitId;
                })) {
                continue;
            }

            const auto racial = gameFunctions().castUnitImplToRacialSoldier(findUnit(unitId));
            const auto building = findBuilding(
                getId(racial->vftable->getUpgradeBuildingId(racial)));
            nodes.push_back({unitId, stripSpecifiers(getObjectName(unitId)),
                             building ? stripSpecifiers(getGlobalText(building->data->name)) : "",
                             static_cast<int>(i)});
        }
    }

    builder.tree(std::move(nodes));
}

static void fillSpellBook(CardBuilder& builder,
                          ReferenceCard& card,
                          const game::CMidgardID& id,
                          game::LordId lord)
{
    using namespace game;

    const auto& idApi = CMidgardIDApi::get();
    const int categoryIndex = idApi.getCategoryIndex(&id);
    const int level = categoryIndex >> spellBookLevelShift;
    CMidgardID raceId{};
    idApi.fromParts(&raceId, idApi.getCategory(&id),
                    categoryIndex & ((1 << spellBookLevelShift) - 1), idApi.getType(&id),
                    idApi.getTypeIndex(&id));

    card.name = fmt::format("{:s}, {:s} {:d}", getRaceName(raceId.value),
                            getReferenceText(Text::LevelShort), level);
    card.idText = idToText(raceId);

    // Lords have different spells and research costs
    const TLordTypeData* lordData = nullptr;
    for (const auto category : {LordId::Warrior, LordId::Mage, LordId::Diplomat}) {
        const TLordTypeData* found = nullptr;
        forEachLord([&](const CMidgardID&, const TLordTypeData& data) {
            if (!found && data.raceId == raceId && data.lordCategory.id == category
                && data.spellList) {
                found = &data;
            }
        });
        if (!found) {
            continue;
        }

        card.lords.push_back({category, getLordCategoryName(category)});
        if (!lordData || category == lord) {
            lordData = found;
            card.lord = category;
        }
    }

    if (!lordData) {
        return;
    }

    std::set<CMidgardID> spells;
    for (const auto& spellCost : lordData->spellList->data) {
        const auto spell = findSpell(spellCost.first);
        if (spell && spell->data->level == level) {
            spells.insert(spellCost.first);
        }
    }

    if (spells.empty()) {
        builder.space();
        builder.text(getReferenceText(Text::Nothing));
    }

    for (const auto& spellId : spells) {
        const auto data = findSpell(spellId)->data;

        builder.space();
        const auto firstLine = builder.getLinesCount();
        builder.title(stripSpecifiers(getGlobalText(data->name)), spellId);
        builder.text(getGlobalText(data->description));
        addSpellCosts(builder, spellId, data->castingCost, lordData);
        builder.addIcon(firstLine, spellId);
    }
}

const char* getResourceName(ResourceIcon icon)
{
    switch (icon) {
    case ResourceIcon::Gold:
        return getReferenceText(Text::Gold);
    case ResourceIcon::InfernalMana:
        return getReferenceText(Text::ManaInfernal);
    case ResourceIcon::LifeMana:
        return getReferenceText(Text::ManaLife);
    case ResourceIcon::DeathMana:
        return getReferenceText(Text::ManaDeath);
    case ResourceIcon::RunicMana:
        return getReferenceText(Text::ManaRunic);
    case ResourceIcon::GroveMana:
        return getReferenceText(Text::ManaGrove);
    }

    return "";
}

const char* getResourceImageName(ResourceIcon icon)
{
    switch (icon) {
    case ResourceIcon::Gold:
        return "DLG_CAST_SPELL_GOLD";
    case ResourceIcon::InfernalMana:
        return "DLG_CAST_SPELL_REDM_P";
    case ResourceIcon::LifeMana:
        return "DLG_CAST_SPELL_BLUEM_P";
    case ResourceIcon::DeathMana:
        return "DLG_CAST_SPELL_BLACKM_P";
    case ResourceIcon::RunicMana:
        return "DLG_CAST_SPELL_WHITEM_P";
    case ResourceIcon::GroveMana:
        return "_GREEN_MANA__GREEN_MANA";
    }

    return "";
}

ReferenceCard getReferenceCard(ReferenceSection section,
                               const game::CMidgardID& id,
                               int level,
                               game::LordId lord)
{
    ReferenceCard card;
    card.idText = idToText(id);
    card.name = stripSpecifiers(getObjectName(id));

    CardBuilder builder{card};
    switch (section) {
    case ReferenceSection::Units:
        fillUnit(builder, card, id, level);
        break;
    case ReferenceSection::Items:
        fillItem(builder, id);
        break;
    case ReferenceSection::Spells:
        fillSpell(builder, id);
        break;
    case ReferenceSection::Buildings:
        fillBuilding(builder, id);
        break;
    case ReferenceSection::Modifiers:
        fillModifier(builder, id);
        break;
    case ReferenceSection::Lords:
        fillLord(builder, card, id);
        break;
    case ReferenceSection::Evolution:
        fillEvolution(builder, card, id);
        break;
    case ReferenceSection::SpellBook:
        fillSpellBook(builder, card, id, lord);
        break;
    }

    if (!card.lines.empty() && card.lines.back().separator) {
        card.lines.pop_back();
    }

    return card;
}

/** Lords do not have their own faces, players choose them. Returns one of the faces of the race. */
static std::string getLordImageName(const game::CMidgardID& id)
{
    using namespace game;

    const auto lord = findLord(id);
    const auto race = lord ? findRace(lord->data->raceId) : nullptr;
    if (!race) {
        return {};
    }

    const char* raceName = nullptr;
    switch (race->data->raceType.id) {
    case RaceId::Human:
        raceName = "HU";
        break;
    case RaceId::Undead:
        raceName = "UN";
        break;
    case RaceId::Heretic:
        raceName = "HE";
        break;
    case RaceId::Dwarf:
        raceName = "DW";
        break;
    case RaceId::Elf:
        raceName = "EL";
        break;
    default:
        return {};
    }

    return fmt::format("LORD{:s}S{:02d}", raceName,
                       static_cast<int>(lord->data->lordCategory.id) + 1);
}

game::IMqImage2* createReferenceImage(ReferenceSection section, const game::CMidgardID& id)
{
    using namespace game;

    if (section == ReferenceSection::Units || section == ReferenceSection::Evolution) {
        CMidgardID unitId{id};
        auto face = gameFunctions().createUnitFaceImage(&unitId, false);
        if (!face) {
            return nullptr;
        }

        face->vftable->setPercentHp(face, 100);
        face->vftable->setUnknown68(face, 0);
        face->vftable->setLeftSide(face, true);
        return reinterpret_cast<IMqImage2*>(face);
    }

    const auto& imagesApi = GameImagesApi::get();
    if (section == ReferenceSection::Buildings) {
        return imagesApi.getBuildingIcon ? imagesApi.getBuildingIcon(&id) : nullptr;
    }

    GameImagesPtr imagesPtr{};
    imagesApi.getGameImages(&imagesPtr);
    if (!imagesPtr.data || !*imagesPtr.data) {
        return nullptr;
    }

    const auto images = *imagesPtr.data;

    GameImageDataWrapper* storage = nullptr;
    switch (section) {
    case ReferenceSection::Items:
        storage = images->iconItem;
        break;
    case ReferenceSection::Spells:
        storage = images->iconSpel;
        break;
    case ReferenceSection::Lords:
        storage = images->lords;
        break;
    }

    IMqImage2* result = nullptr;
    // Storage has no data when its file does not have an index
    if (storage && storage->data) {
        auto name = section == ReferenceSection::Lords ? getLordImageName(id) : idToText(id);
        std::transform(name.begin(), name.end(), name.begin(),
                       [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
        if (!name.empty()) {
            result = imagesApi.getImage(storage, name.c_str(), 0, false, images->log);
        }
    }

    imagesApi.createOrFreeGameImages(&imagesPtr, nullptr);
    return result;
}

} // namespace hooks
