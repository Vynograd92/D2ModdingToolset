--[[ User settings for Disciples 2 Rise of the Elves v3.01 mss32 proxy dll

This file contains client-side settings that do not affect gameplay balance.
It is intended for visual, interface and convenience options.

This file is excluded from multiplayer file verification, so players can use
different user settings while remaining network compatible.

Most settings correspond to features. Refer to the documentation for more information:
https://github.com/bartonsun/D2ModdingToolset

If you got this file from the GitHub repository, settings have their default values specified.
If you omit any setting it will have its default value.


]]--

settings = {

	-- Show troops banners
	showBanners = true,

	-- Show resources panel
	showResources = true,

	-- Show percentage of land coverted
	showLandConverted = false,

	hideBuildingPopup = false,

	-- Show all received items (from a chest, ruin, etc.) in a single window, up to 25 at once.
	-- Items are shown one by one if disabled
	showItemsTogether = true,

	-- Show costs of spells with icons of mana in spell books of the capital and strategic map,
	-- add total of research and casting costs in the capital. Original texts are shown if disabled
	spellCostIcons = false,

	-- Maximum number of items the player is allowed to transfer
	-- between campaign scenarios [0 : INT_MAX]
	carryOverItemsMax = 5,

	-- Everything about saved games
	saveGame = {

		-- Rotating autosaves. Created in the save folder:
		--   Single/<Event>_<Slot>.sg
		--   Hotseat/<Event>_<Slot>.sg
		--   Network/<Opponent>/<DD-MM-YYYY>/<Event>_<Slot>.sg
		--   Campaign/<Campaign>/<Scenario>/<Event>_<Slot>.sg
		--   Campaign/<Saga>/<Scenario>/<Event>_<Slot>.csg
		-- Event is TurnStart, TurnEnd or Battle. Date is the day when the game was started,
		-- a restored game continues in the folder it was loaded from.
		-- When the folders below are disabled:
		--   AutoSave_Single_<Event>_<Slot>.sg
		--   AutoSave_Hotseat_<Event>_<Slot>.sg
		--   AutoSave_Network_<Event>_<Host>_<Player>_<Slot>.sg
		-- Sagas use .csg extension.
		--
		-- In network games these settings work only for the host:
		-- only turns and battles of the host are saved.
		autoSave = {
			-- Number of files kept for each event in each folder,
			-- the oldest one is overwritten [0 : 999]
			-- 0 disables rotating autosaves and brings the original autosave back
			slots = 20,

			-- Save when a player's turn begins
			turnStart = true,

			-- Save when a player ends the turn
			turnEnd = true,

			-- Save when a player's stack is about to move into a battle:
			-- it is still in place and has all its movement points.
			-- Other players are not notified about these saves
			beforeBattle = true,

			-- Keep the original autosave made by the end turn button too
			original = false,
		},

		-- Subfolders of the save folder in the load and save game menus.
		-- Folders are always above the files, double click opens them.
		-- Quick saves are created in the same folder as autosaves.
		-- The last used folders are stored in folders.ini of the save folder.
		folders = {
			-- true:  show folders and create saves in them
			-- false: original behavior
			enabled = true,

			-- true:  recently changed folders and files are on top
			-- false: sort by name
			sortByDate = true,
		},

		-- Cleans the save folder once per game launch, before the main menu is shown.
		-- Files are deleted permanently.
		-- maxAgeMonths deletes only files with names of the autosaves above
		-- and copies made by the wrapper: Archive/<Date>/~<Name>-<Date>-<Time>-<Turn>.sg
		-- quickSaves deletes only files named QuickSave<Number>.sg
		-- Other saves are never deleted. Rename an autosave or a quick save to keep it.
		cleanup = {
			-- Delete files not changed for this number of months, 30 days each [0 : 12]
			-- Empty folders inside Single, Hotseat, Network and Campaign are deleted too
			-- 0 disables this
			maxAgeMonths = 0,

			-- Number of the latest quick saves to keep in each folder
			-- regardless of their age [0 : 500]
			-- When the numbers reach 500, the remaining files are renumbered from 000:
			-- the wrapper overwrites a single file after number 999.
			-- 0 disables both
			quickSaves = 0,
		},
	},

	-- Custom item category order used by:
	-- BTN_SORT_L_CUSTOM
	-- BTN_SORT_R_CUSTOM
	--
	-- Categories are sorted from top to bottom in the exact order listed here.
	--
	-- You may specify only the categories you want to prioritize.
	-- Any categories omitted from this list will use the default internal order
	-- and will be placed after the custom categories.
	--
	-- This section may also be omitted completely.
	-- In that case, the built-in default sort order will be used.
	customSortOrder = {
		"PotionRevive",    -- Resurrection potions
		"PotionHeal",      -- Healing potions

		"Weapon",          -- Weapons and offensive artifacts
		"Armor",           -- Armor and defensive artifacts

		"Jewel",           -- Jewels and rings
		"Banner",          -- Banners and standards

		"PotionBoost",     -- Temporary stat boost potions
		"PotionPermanent", -- Permanent stat increase potions

		"Scroll",          -- Spell scrolls
		"Wand",            -- Magic wands

		"Talisman",        -- Talismans
		"Orb",             -- Orbs

		"Valuable",        -- Valuable trade items
		"Travelitem",      -- Travel and utility items
		"Special"          -- Special quest or unique items
	},

	-- Configurable hotkeys for the strategic map interface.
	-- Defaults:
	-- openSelectedObject = "I"  inventory
	-- quickSave = ctrl + "Q"
	hotkeys = {

		openSelectedObject = { -- inventory from selected stack or city
			key = "I",
			ctrl = false,
			shift = false,
			alt = false,
		},

		quickSave = { -- quick save, works in multiplayer game for host
			key = "Q",
			ctrl = true,
			shift = false,
			alt = false,
		},
		-- Special hotkey used with a strategic map click to build a movement path.
		-- Unlike other hotkeys, it uses only the specified key and does not support
		-- the ctrl, shift, or alt modifier fields.
		-- The generated movement path is drawn above all game objects.
		customPathLayer = {
			key = "SHIFT"
		},
		-- Game reference window, see gameReference.md for details.
		-- Works on the strategic map, in battle and during turns of other players.
		-- Use keys that are not used for typing, F1 - F11 for example. Empty key disables it.
		gameReference = {
			key = "F1",
			ctrl = false,
			shift = false,
			alt = false,
		},
		-- Show or hide objects on the strategic map, see strategicMap.hiddenObjects
		toggleMapObjects = {
			key = "H",
			ctrl = false,
			shift = false,
			alt = false,
		},
	},

	-- Additional information on the strategic map.
	strategicMap = {

		-- Show coordinates of the tile under the cursor when the grid is enabled
		gridCoordinates = true,

		-- Allow to view own stacks and cities during turns of other players.
		-- Use the openSelectedObject hotkey or double click, nothing can be changed there.
		-- Key A shows own capital: buildings, magic tower and garrison.
		-- Does not work in hotseat
		inventoryOnOtherTurns = true,

		-- Show coordinates of objects next to their names in description windows (right click)
		objectCoordinates = false,

		-- Mark the capital button if a building was constructed this turn
		buildingIndicator = true,

		-- Mark the spell book button if a spell was learned this turn
		spellIndicator = true,

		-- Objects hidden by the toggleMapObjects hotkey
		-- or by the optional TOG_OBJECTS toggle button of DLG_ISO_LAND
		hiddenObjects = {
			mountains = true,
			landmarks = true,
			forests = true,
			-- Capitals and villages
			cities = true,
			-- Sites, ruins, crystals, rods and tombs
			objects = true,
		},

		-- Highlight explored impassable tiles while objects are hidden.
		-- Color components are all in range [0 : 255]
		blockedTiles = {
			show = true,

			-- Mountains and landmarks
			terrainColor = {
				red = 125,
				green = 28,
				blue = 20,
			},

			-- Capitals and villages
			cityColor = {
				red = 32,
				green = 62,
				blue = 125,
			},

			-- Sites, ruins, crystals, rods and tombs
			objectColor = {
				red = 145,
				green = 112,
				blue = 26,
			},
		},
	},

	-- Strategic map movement cost display settings.
	movementCost = {

		-- Show stacks movement cost
		show = true,

		-- Show remaining movement points after an action on the first red flag
		showMovementAfterAction = true,

		previewWhileWaiting = true,

		-- Color components are all in range [0 : 255]
		textColor = {
			red = 200,
			green = 200,
			blue = 200,
		},

		outlineColor = {
			red = 0,
			green = 0,
			blue = 0,
		},
	},

	lobby = {

		-- Lobby server public IP and port
		server = {
			ip = "104.248.139.25",
			port = 61111,
		},

		client = {
			-- Lobby client port (0 means auto-assign by OS)
			port = 0,
		},
	},

	unitEncyclopedia = {

		-- Additional display of some stats bonuses, regeneration, xp reward for killing, etc.
		detailedUnitDescription = true,

		-- Additional display of some stats bonuses, drain, critical hit, custom attack ratios, etc.
		detailedAttackDescription = true,

		-- Additional display of dynamic upgrade values (only for unit type encyclopedia to avoid clutter)
		-- Enable detailedUnitDescription and/or detailedAttackDescription to show upgrade values for corresponding stats
		displayDynamicUpgradeValues = false,

		-- Additional display of bonus hit points
		-- Requires detailedUnitDescription
		displayBonusHp = false,

		-- Additional display of experience points reduction
		-- Requires detailedUnitDescription
		displayBonusXp = false,

		-- Display infinite effect indicator along with attack name (alternative to effect duration)
		-- Requires detailedUnitDescription
		displayInfiniteAttackIndicator = false,

		-- Display Critical Hit text in Attack section instead of Damage and Power sections
		-- Requires detailedAttackDescription
		displayCriticalHitTextInAttackName = false,

		-- Allows to update encyclopedia content on the fly by pressing specified keys.
		-- Used in combination with isShift/Ctrl/AltKeyPressed from unitEncyclopedia.lua
		updateOnShiftKeyPress = false,
		updateOnCtrlKeyPress = false,
		updateOnAltKeyPress = false,
	},
}
