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

#ifndef GAMEREFERENCEDATA_H
#define GAMEREFERENCEDATA_H

#include "categoryids.h"
#include "midgardid.h"
#include <string>
#include <vector>

namespace game {
struct IMqImage2;
} // namespace game

namespace hooks {

enum class ReferenceSection : int
{
    Units,
    Items,
    Spells,
    /** Spells that lords of the race can research, an entry for each level. */
    SpellBook,
    Lords,
    /** Units that can be upgraded, first ones in their branches. */
    Evolution,
    Buildings,
    Modifiers,
    Count,
};

struct ReferenceEntry
{
    game::CMidgardID id;
    std::string idText;
    /** Without color and font specifiers. */
    std::string name;
    /** Lower case name and id. */
    std::string searchText;
    /** Unit category name, empty in other sections. */
    std::string type;
    /** Race for units, category for other sections. */
    int group;
    int level;
};

/** Portrait of a unit or an icon that opens the object when clicked. */
struct ReferencePicture
{
    game::CMidgardID id;
    /** Relation to the object of the card, for example 'upgrades to'. */
    std::string caption;
    std::string name;
};

/** Characters shown as icons of resources in values and captions of pictures. */
enum class ResourceIcon : char
{
    Gold = 1,
    InfernalMana,
    LifeMana,
    DeathMana,
    RunicMana,
    GroveMana,
    Last = GroveMana,
};

static constexpr bool isResourceIcon(char ch)
{
    return ch >= static_cast<char>(ResourceIcon::Gold)
           && ch <= static_cast<char>(ResourceIcon::Last);
}

/** Returns true if icon of resource is followed by its value, so it belongs to that value. */
static constexpr bool isValueStart(char next)
{
    return next >= '0' && next <= '9';
}

/** Returns name of the resource, used where its icon can not be shown. */
const char* getResourceName(ResourceIcon icon);

/** Returns name of the image that shows the resource. */
const char* getResourceImageName(ResourceIcon icon);

/** Unit in the tree of upgrades. */
struct ReferenceTreeNode
{
    game::CMidgardID id;
    std::string name;
    /** Shown when mouse is over the unit. */
    std::string hint;
    /** Index of the previous unit, -1 for the root. Previous units are always first. */
    int parent;
};

/** Short text of a table, its details are shown when mouse is over it. */
struct ReferenceCell
{
    /** Text with game color specifiers. */
    std::string text;
    std::string copyText;
    /** Title and text of the tooltip. */
    std::string details;
    /** Object opened by click, empty if there is none. */
    game::CMidgardID link;
};

struct ReferenceLine
{
    /** Text with game color and font specifiers. */
    std::string text;
    /** Text of the second column, empty if the line has a single column. */
    std::string value;
    /** Text without specifiers, copied to the clipboard. */
    std::string copyText;
    /** Object opened by click, empty if there is none. */
    game::CMidgardID link{game::emptyId};
    int indent{};
    /** Position of the second column, 0 for the default one. */
    int valueColumn{};
    /** Label is bold, value is larger than usual. */
    bool emphasized{};
    /** Value is a list that can be long, it gets more space or a smaller font if needed. */
    bool list{};
    /** Horizontal line between blocks of the card, does not have a text. */
    bool separator{};
    /** Object with small icon that is placed on the left side of this line and the next ones. */
    game::CMidgardID icon{game::emptyId};
    /** Line has either pictures or text. */
    std::vector<ReferencePicture> pictures;
    /** Line does not have anything else if there is a tree. */
    std::vector<ReferenceTreeNode> tree;
    /** Line does not have anything else if there are cells, they are placed in columns. */
    std::vector<ReferenceCell> cells;
};

struct ReferenceLord
{
    game::LordId category;
    std::string name;
};

struct ReferenceCard
{
    std::string name;
    std::string idText;
    std::vector<ReferenceLine> lines;
    /** Header does not have an id, it is one of the lines. */
    bool compactHeader{};
    /** Level of the unit from the database, 0 in other sections. */
    int baseLevel{};
    /** Level the card is made for, is not less than base level. */
    int level{};
    /** Lords the card can be made for, empty if it does not depend on them. */
    std::vector<ReferenceLord> lords;
    /** One of the lords, used only if there are any. */
    game::LordId lord{};
};

/** Interface texts, language depends on names of units in the game. */
enum class ReferenceText : int
{
    Units,
    Items,
    Spells,
    SpellBook,
    Lords,
    Evolution,
    Buildings,
    Modifiers,
    Search,
    All,
    Race,
    Category,
    Level,
    SortByName,
    SortById,
    SortByLevel,
    Shown,
    Hint,
    Copied,
    Back,
    Nothing,
    NoName,
    Health,
    Armor,
    Regeneration,
    XpNext,
    XpKilled,
    Large,
    Move,
    Scout,
    Leadership,
    Negotiate,
    Attack,
    AttackSecond,
    AttackAlternative,
    AttackTwice,
    Source,
    Accuracy,
    Damage,
    Heal,
    Initiative,
    Targets,
    Infinite,
    CritDamage,
    CritChance,
    ShatterDamage,
    ShatterMax,
    PerHit,
    InTotal,
    Drain,
    SplitDamage,
    Wards,
    Immunity,
    Resistance,
    CostEnroll,
    CostRevive,
    CostHeal,
    CostTraining,
    CostBuild,
    CostCast,
    CostResearch,
    CostTotal,
    CostResearchAndCast,
    /** Empty if the text of the game should be used. */
    FoundItems,
    Value,
    HiredIn,
    UpgradedIn,
    UpgradedFrom,
    UpgradesTo,
    Requires,
    Unlocks,
    UnitsOfBuilding,
    Unit,
    Spell,
    Modifier,
    Area,
    RestoreMove,
    Gold,
    ManaInfernal,
    ManaLife,
    ManaDeath,
    ManaRunic,
    ManaGrove,
    Script,
    LevelShort,
    BaseLevel,
    Perks,
    PerkFormat,
    SpellCount,
    OwnBuildings,
    LevelThreshold,
    XpRequired,
    Ability,
    UsedByUnits,
    Summons,
    TransformsInto,
    NoProtection,
    /** Used in other windows of the game. */
    LifeTime,
    Order,
    OrderNormal,
    OrderStand,
    OrderGuard,
    OrderAttackStack,
    OrderDefendStack,
    OrderSecureCity,
    OrderRoam,
    OrderMoveToLocation,
    OrderDefendLocation,
    OrderBezerk,
    OrderAssist,
    OrderSteal,
    OrderDefendCity,
    TilePlain,
    TileForest,
    TileWater,
    TileMountain,
    TileNeutral,
    Replay,
    ReplayEmpty,
    ReplayBattle,
    ReplayNewStack,
    ReplayItems,
    ReplayRuin,
    ReplayCapture,
    ReplayMerchant,
    ReplayMageTower,
    ReplayMercenaries,
    ReplayTrainer,
    ReplayResourceMarket,
    Count,
};

const char* getReferenceText(ReferenceText text);

/** Code page of texts in the game. */
unsigned int getReferenceCodePage();

std::wstring referenceTextToWide(const std::string& text);
std::string referenceTextFromWide(const std::wstring& text);
std::string referenceTextToLower(const std::string& text);

/** Returns false if game data is not loaded yet. */
bool isReferenceDataReady();

/** Must be called before a scenario starts, see getUnits. */
void prepareReferenceData();

std::vector<ReferenceEntry> getReferenceEntries(ReferenceSection section);

/** Returns ReferenceSection::Count if there is no section with such objects. */
ReferenceSection getReferenceSection(const game::CMidgardID& id);

std::string getReferenceGroupName(ReferenceSection section, int group);

ReferenceCard getReferenceCard(ReferenceSection section,
                               const game::CMidgardID& id,
                               int level = 0,
                               game::LordId lord = game::LordId::Warrior);

/** Creates image of the object, caller owns it. Returns nullptr if there is no image. */
game::IMqImage2* createReferenceImage(ReferenceSection section, const game::CMidgardID& id);

/** Returns name of the race that owns the terrain or the text for neutral one. */
std::string getTerrainOwnerName(game::TerrainId terrainId);

} // namespace hooks

#endif // GAMEREFERENCEDATA_H
