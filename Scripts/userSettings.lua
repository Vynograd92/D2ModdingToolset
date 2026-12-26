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

	-- Maximum number of items the player is allowed to transfer
	-- between campaign scenarios [0 : INT_MAX]
	carryOverItemsMax = 5,

	-- Everything about saved games
	saveGame = {

		-- Rotating autosaves. Created in the save folder:
		--   AutoSave_Single_<Event>_<Slot>.sg
		--   AutoSave_Hotseat_<Event>_<Slot>.sg
		--   AutoSave_Network_<Event>_<Host>_<Player>_<Slot>.sg
		-- or, for network games when the folders below are enabled:
		--   <Opponent>/<Event>_<Slot>.sg
		-- Event is TurnStart, TurnEnd or Battle, sagas use .csg extension.
		--
		-- In network games these settings work only for the host:
		-- only turns and battles of the host are saved.
		autoSave = {
			-- Number of files kept for each event, the oldest one is overwritten [0 : 999]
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

		-- Subfolders of the save folder in the load game menus.
		-- Folders are always above the files, double click opens them.
		folders = {
			-- true:  show folders, create autosaves of network games
			--        in folders named after the opponents
			-- false: original behavior
			enabled = false,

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
			-- 0 disables this
			maxAgeMonths = 0,

			-- Number of the latest quick saves to keep regardless of their age [0 : 500]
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
