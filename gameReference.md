# Game reference

A window with all units, items, spells, lords, buildings and modifiers of the current game or mod.
It is opened with a hotkey, **F1** for example, and is modelled on the d2info program. Everything is read from the loaded game database, so it always matches the installed mod.

- Works in the main menu, on the strategic map, in cities, in battle and during turns of other players, including network games.
- Only reads data: it does not change the game, saves or network traffic.
- Closes by itself when the game shows something new: start of a turn, a message, a question. Press the hotkey again to return to the same place.

### Installation
1. Install the toolset as described in [README](README.md#installation).
2. Copy [gameReferenceTexts.lua](Examples/Scripts/gameReferenceTexts.lua) to the `Scripts` folder of the game. It contains Russian and English texts and can be used as is. The same file is included in [Scripts](Scripts), so it is already there if the whole folder was copied.
3. Set `hotkeys.gameReference` as below, start the game and press the key.

The window also works without this file, all its labels are in English in this case.

### Hotkey
Set `hotkeys.gameReference` in [userSettings.lua](Scripts/userSettings.lua). The window is disabled if the setting is absent or the key is empty.
```lua
settings = {
	hotkeys = {
		gameReference = {
			key = "F1",
			ctrl = false,
			shift = false,
			alt = false,
		},
	},
}
```
- The window can also be opened by the optional `BTN_REFERENCE` button of the map dialogs, see [Interf.dlg](Examples/Interf.dlg).
  Example for `DLG_ISO_LAND`, the image is a placeholder:
  ```
  BUTTON	BTN_REFERENCE,0,131,32,160,DLG_ISO_LAND_TOGGLE_N,DLG_ISO_LAND_TOGGLE_H,DLG_ISO_LAND_TOGGLE_C,DLG_ISO_LAND_TOGGLE_D,"Game reference",0
  ```
- Use keys that are not used for typing, `F1` - `F11` for example. `F12` makes a screenshot.
- Empty key disables the window: `key = ""`.

### Tabs
| Tab | Contents |
|---|---|
| Units | Stats, attacks, costs, upgrades, native modifiers and description of a unit at any level |
| Items | Type, price, description, modifier, spell or attack of an item |
| Spells | Level, type, effect, costs of research and casting for each lord |
| Spell book | Spells of a race by level with costs for the selected lord. Mages pay half of the research cost, as in the game |
| Lords | Description, buildings available only to this lord, leader abilities by level |
| Evolution | Tree of unit upgrades |
| Buildings | Cost, requirements, unlocked buildings and units |
| Modifiers | Type, script, description and units that have the modifier. Only the first 100 units are listed |

Data that is absent in the game or mod is not shown.

### Controls
| Action | Result |
|---|---|
| Typing | Search by name or id in the current tab |
| `Ctrl+V` | Paste text to the search |
| `Backspace` | Erase the last character of the search. Return to the previous object if the search is empty |
| `Esc` | Close the list of filter values, then clear the search, then close the window |
| `Tab`, `Shift+Tab` | Next or previous tab |
| `Up`, `Down` | Previous or next object |
| `PageUp`, `PageDown`, `Home`, `End` | Scroll the list |
| `Left`, `Right` | Change level of the unit by 1, by 5 with `Shift` |
| Mouse wheel | Scroll the page under the cursor. Changes level of the unit when the cursor is over it |
| Left click | Open an object: portraits, icons and red names are links |
| Right click | Copy the text under the cursor |
| `Ctrl+C` | Copy id of the object |
| `Ctrl+Shift+C` | Copy name of the object |

Race or type, level and sort order are changed by clicking the line under the search.
Click the level of the unit to type it.

### How to read a unit
| Example | Meaning |
|---|---|
| `Level / threshold: 3 (20)` | Current level and the level after which stats grow at a different rate |
| `100 (+10 / +5)` | Value at the current level, growth per level before and after the threshold. A single number means that the growth is the same |
| `200 [250]` | Hit points and effective hit points with armor taken into account |
| `Immunity`, `Resistance` | Attack sources and types the unit is always immune to, and those it is protected from only once per battle |
| `XP required` | Total experience needed to reach this level from the first unit of the branch |
| `Critical hit: 5 [5%]` | Additional damage of the critical hit and its percentage, fractions are dropped as in battle |

Limits and ratios from [settings.lua](Scripts/settings.lua), such as maximum damage and armor, are applied.

**Summons** and **Transforms into** show units from `Gtransf.dbf`. Scripts such as [summon.lua](Scripts/summon.lua) can choose other units in battle, this is not shown. Transform-self attacks do not have this list.

### Texts and translation
All labels are stored in `Scripts/gameReferenceTexts.lua`:
```lua
gameReferenceTexts = {
	ru = {
		units = "Юниты",
	},

	en = {
		units = "Units",
	},
}
```
- `ru` texts are used when names of units in the game are in Russian, `en` texts are used in all other cases. To translate the window to another language, edit the `en` texts.
- Save the file in UTF-8 without BOM. Characters must be supported by the code page of the game: 1251 for Russian, code page of the system for other languages.
- Texts can be taken from `TApp.dbf`: write their ids in the `ids` table, for example `units = "X005TA0200"`. They are used for all languages. If the id is empty or is absent in `TApp.dbf`, the text from the file is used.
- Built-in English text is used if a line is absent or empty, it is not possible to hide a field this way. The only exception is `foundItems`.
- A few texts are used in other windows of the game, see **Other windows of the game** in the list below.
- Keep texts short, long ones do not fit the window.
- Restart the game to see the changes.
- Names and descriptions of units, items and other objects are taken from the game, not from this file.
- The file must contain only this table: Lua functions and game API are not available in it.

`userSettings.lua` and `gameReferenceTexts.lua` are not checked in network games, players can have different ones.

<details>
<summary>All texts</summary>

**Tabs**

| Name | English text |
|---|---|
| `units` | Units |
| `items` | Items |
| `spells` | Spells |
| `buildings` | Buildings |
| `modifiers` | Modifiers |
| `lords` | Lords |
| `evolution` | Evolution |
| `spellBook` | Spell book |

**Search, filters and footer**

| Name | English text |
|---|---|
| `search` | Search |
| `all` | All |
| `race` | Race |
| `category` | Category |
| `level` | Level |
| `sortByName` | By name |
| `sortById` | By id |
| `sortByLevel` | By level |
| `shown` | Shown |
| `hint` | Right click - copy, Ctrl+C - copy ID |
| `copied` | Copied |
| `back` | Back |
| `nothing` | Nothing found |
| `noName` | no name |

**Unit**

| Name | English text |
|---|---|
| `health` | Hit points |
| `armor` | Armor |
| `regeneration` | Regeneration |
| `xpNext` | XP to level |
| `xpKilled` | XP for kill |
| `large` | large |

**Leader**

| Name | English text |
|---|---|
| `move` | Movement |
| `scout` | Scouting |
| `leadership` | Leadership |
| `negotiate` | Negotiation |

**Attack**

| Name | English text |
|---|---|
| `attack` | Attack |
| `attackSecond` | Second attack |
| `attackAlternative` | Alternative attack |
| `attackTwice` | Attacks twice |
| `source` | Source |
| `accuracy` | Accuracy |
| `damage` | Damage |
| `heal` | Heal |
| `initiative` | Initiative |
| `targets` | Targets |
| `infinite` | Long lasting effect |
| `critDamage` | Critical hit |
| `critChance` | Critical chance |
| `shatterDamage` | Armor damage |
| `shatterMax` | Maximum |
| `perHit` | per hit |
| `inTotal` | in total |
| `drain` | Life drain |
| `splitDamage` | Damage is split between targets |

**Protection**

| Name | English text |
|---|---|
| `wards` | Wards |
| `immunity` | Immunity |
| `resistance` | Resistance |
| `noProtection` | none |

**Costs**

| Name | English text |
|---|---|
| `costEnroll` | Hiring |
| `costRevive` | Revival |
| `costHeal` | Healing |
| `costTraining` | Training |
| `costBuild` | Building cost |
| `costCast` | Casting |
| `costResearch` | Research |
| `costTotal` | Total |
| `value` | Price |

**Links to other objects**

| Name | English text |
|---|---|
| `hiredIn` | Hired in |
| `upgradedIn` | Upgraded in |
| `upgradedFrom` | Upgraded from |
| `upgradesTo` | Upgrades to |
| `requires` | Requires |
| `unlocks` | Unlocks |
| `unitsOfBuilding` | Units |
| `unit` | Unit |
| `spell` | Spell |
| `modifier` | Modifier |

**Spell**

| Name | English text |
|---|---|
| `area` | Area |
| `restoreMove` | Restores movement |

**Other windows of the game**

| Name | Text |
|---|---|
| `costResearchAndCast` | Research + casting. Total cost in the spell book of the capital, used if `spellCostIcons` is enabled in `userSettings.lua` |
| `foundItems` | You have found items: Title of the window with received items when there are several of them, used if `showItemsTogether` is enabled in `userSettings.lua`. There is no built-in text, the title of the game is shown if the line is absent or empty |

**Resources, used where icons can not be shown**

| Name | English text |
|---|---|
| `gold` | gold |
| `manaInfernal` | infernal mana |
| `manaLife` | life mana |
| `manaDeath` | death mana |
| `manaRunic` | runic mana |
| `manaGrove` | grove mana |

**Other**

| Name | English text |
|---|---|
| `script` | Script |
| `levelShort` | lvl |
| `baseLevel` | base |

**Lord**

| Name | English text |
|---|---|
| `perks` | Leader abilities |
| `perkFormat` | name [priority for AI] |
| `spellCount` | Spells |
| `ownBuildings` | Only for this lord |

**Unit, additional**

| Name | English text |
|---|---|
| `levelThreshold` | Level / threshold |
| `xpRequired` | XP required |
| `ability` | Ability |
| `usedByUnits` | Native for units |

**Units created by attacks**

| Name | English text |
|---|---|
| `summons` | Summons |
| `transformsInto` | Transforms into |

**Types of items**

| Name | English text |
|---|---|
| `itemArmor` | Armor |
| `itemJewel` | Artifact |
| `itemWeapon` | Weapon |
| `itemBanner` | Banner |
| `itemPotionBoost` | Boost potion |
| `itemPotionHeal` | Healing potion |
| `itemPotionRevive` | Revive potion |
| `itemPotionPermanent` | Permanent potion |
| `itemScroll` | Scroll |
| `itemWand` | Staff |
| `itemValuable` | Valuable |
| `itemOrb` | Orb |
| `itemTalisman` | Talisman |
| `itemTravelItem` | Travel item |
| `itemSpecial` | Special |

**Types of spells**

| Name | English text |
|---|---|
| `spellAttack` | Attack |
| `spellLower` | Curse |
| `spellHeal` | Heal |
| `spellBoost` | Boost |
| `spellSummon` | Summon |
| `spellFog` | Fog |
| `spellUnfog` | Reveal |
| `spellRestoreMove` | Movement |
| `spellInvisibility` | Invisibility |
| `spellRemoveRod` | Remove rod |
| `spellChangeTerrain` | Terrain |
| `spellGiveWards` | Wards |

**Types of buildings**

| Name | English text |
|---|---|
| `buildingGuild` | Guild |
| `buildingHeal` | Temple |
| `buildingMagic` | Magic tower |
| `buildingUnit` | Units |

**Types of units**

| Name | English text |
|---|---|
| `unitSoldier` | Soldier |
| `unitNoble` | Thief |
| `unitLeader` | Leader |
| `unitSummon` | Summon |
| `unitIllusion` | Illusion |
| `unitGuardian` | Guardian |

**Types of lords**

| Name | English text |
|---|---|
| `lordMage` | Mage |
| `lordWarrior` | Warrior |
| `lordDiplomat` | Guildmaster |
</details>

### Troubleshooting
| Problem | Solution |
|---|---|
| F1 does nothing | Check `hotkeys.gameReference`. The window is not available until the game data is loaded |
| Labels are in English, names are in Russian | Copy `gameReferenceTexts.lua` to the `Scripts` folder of the game |
| Title of the window with several items is in singular | Update `gameReferenceTexts.lua`, `foundItems` is absent in old versions |
| Unreadable characters | Save the file in UTF-8 without BOM |
| Error message about the script | Check quotes and commas in the line specified in the message |
