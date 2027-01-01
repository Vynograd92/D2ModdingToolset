--[[
Texts of the game reference window (F1), see gameReference.md for the full description:
https://github.com/bartonsun/D2ModdingToolset

The file is ready to use: put it in the Scripts folder of the game.
Change only texts in quotes, names on the left side must stay the same.

'ru' texts are used when names of units in the game are in Russian,
'en' texts are used in all other cases: to translate the window to another language, edit them.

- Save the file in UTF-8 without BOM.
- Texts can be taken from TApp.dbf: write their ids in the ids table, they are preferred for all languages.
- The window shows built-in English text if a line or the whole file is absent.
- costResearchAndCast, foundItems, lifeTime, order*, tile* and replay* are used in other windows of the game.
  Title of the game is shown if foundItems is absent.
- Restart the game to see the changes.

The file does not affect game mechanics and is not checked in network games.
--]]

gameReferenceTexts = {
	-- Ids of texts from TApp.dbf, for example replay = "X005TA0200".
	-- The text below is used if the id is empty or is absent in TApp.dbf.
	ids = {
		-- Tabs
		units = "",
		items = "",
		spells = "",
		buildings = "",
		modifiers = "",
		lords = "",
		evolution = "",
		spellBook = "",

		-- Search, filters and footer
		search = "",
		all = "",
		race = "",
		category = "",
		level = "",
		sortByName = "",
		sortById = "",
		sortByLevel = "",
		shown = "",
		hint = "",
		copied = "",
		back = "",
		nothing = "",
		noName = "",

		-- Unit
		health = "",
		armor = "",
		regeneration = "",
		xpNext = "",
		xpKilled = "",
		large = "",

		-- Leader
		move = "",
		scout = "",
		leadership = "",
		negotiate = "",

		-- Attack
		attack = "",
		attackSecond = "",
		attackAlternative = "",
		attackTwice = "",
		source = "",
		accuracy = "",
		damage = "",
		heal = "",
		initiative = "",
		targets = "",
		infinite = "",
		critDamage = "",
		critChance = "",
		shatterDamage = "",
		shatterMax = "",
		perHit = "",
		inTotal = "",
		drain = "",
		splitDamage = "",

		-- Protection
		wards = "",
		immunity = "",
		resistance = "",
		noProtection = "",

		-- Costs
		costEnroll = "",
		costRevive = "",
		costHeal = "",
		costTraining = "",
		costBuild = "",
		costCast = "",
		costResearch = "",
		costTotal = "",
		-- Spell book of the capital
		costResearchAndCast = "",
		-- Title of the window with received items when there are several of them
		foundItems = "",
		value = "",

		-- Links to other objects
		hiredIn = "",
		upgradedIn = "",
		upgradedFrom = "",
		upgradesTo = "",
		requires = "",
		unlocks = "",
		unitsOfBuilding = "",
		unit = "",
		spell = "",
		modifier = "",

		-- Spell
		area = "",
		restoreMove = "",

		-- Resources, used where icons can not be shown
		gold = "",
		manaInfernal = "",
		manaLife = "",
		manaDeath = "",
		manaRunic = "",
		manaGrove = "",

		-- Other
		script = "",
		levelShort = "",
		baseLevel = "",

		-- Lord
		perks = "",
		perkFormat = "",
		spellCount = "",
		ownBuildings = "",

		-- Unit, additional
		levelThreshold = "",
		xpRequired = "",
		ability = "",
		usedByUnits = "",

		-- Units created by attacks
		summons = "",
		transformsInto = "",

		-- Types of items
		itemArmor = "",
		itemJewel = "",
		itemWeapon = "",
		itemBanner = "",
		itemPotionBoost = "",
		itemPotionHeal = "",
		itemPotionRevive = "",
		itemPotionPermanent = "",
		itemScroll = "",
		itemWand = "",
		itemValuable = "",
		itemOrb = "",
		itemTalisman = "",
		itemTravelItem = "",
		itemSpecial = "",

		-- Types of spells
		spellAttack = "",
		spellLower = "",
		spellHeal = "",
		spellBoost = "",
		spellSummon = "",
		spellFog = "",
		spellUnfog = "",
		spellRestoreMove = "",
		spellInvisibility = "",
		spellRemoveRod = "",
		spellChangeTerrain = "",
		spellGiveWards = "",

		-- Types of buildings
		buildingGuild = "",
		buildingHeal = "",
		buildingMagic = "",
		buildingUnit = "",

		-- Types of units
		unitSoldier = "",
		unitNoble = "",
		unitLeader = "",
		unitSummon = "",
		unitIllusion = "",
		unitGuardian = "",

		-- Types of lords
		lordMage = "",
		lordWarrior = "",
		lordDiplomat = "",

		-- Descriptions of stacks and summoned units
		lifeTime = "",
		order = "",
		orderNormal = "",
		orderStand = "",
		orderGuard = "",
		orderAttackStack = "",
		orderDefendStack = "",
		orderSecureCity = "",
		orderRoam = "",
		orderMoveToLocation = "",
		orderDefendLocation = "",
		orderBezerk = "",
		orderAssist = "",
		orderSteal = "",
		orderDefendCity = "",

		-- Tile under the cursor on the strategic map
		tilePlain = "",
		tileForest = "",
		tileWater = "",
		tileMountain = "",
		tileNeutral = "",

		-- Replay of turns
		replay = "",
		replayEmpty = "",
		replayBattle = "",
		replayNewStack = "",
		replayItems = "",
		replayRuin = "",
		replayCapture = "",
		replayMerchant = "",
		replayMageTower = "",
		replayMercenaries = "",
		replayTrainer = "",
		replayResourceMarket = "",
	},

	ru = {
		-- Tabs
		units = "Юниты",
		items = "Предметы",
		spells = "Магия",
		buildings = "Здания",
		modifiers = "Модификаторы",
		lords = "Лорды",
		evolution = "Эволюция",
		spellBook = "Книга заклинаний",

		-- Search, filters and footer
		search = "Поиск",
		all = "Все",
		race = "Раса",
		category = "Тип",
		level = "Уровень",
		sortByName = "По имени",
		sortById = "По ID",
		sortByLevel = "По уровню",
		shown = "Показано",
		hint = "Правая кнопка - копировать, Ctrl+C - ID",
		copied = "Скопировано",
		back = "Назад",
		nothing = "Ничего не найдено",
		noName = "без имени",

		-- Unit
		health = "Здоровье",
		armor = "Броня",
		regeneration = "Регенерация",
		xpNext = "Опыт до уровня",
		xpKilled = "Опыт за убийство",
		large = "большой",

		-- Leader
		move = "Очки хода",
		scout = "Обзор",
		leadership = "Лидерство",
		negotiate = "Неподкупность",

		-- Attack
		attack = "Атака",
		attackSecond = "Вторая атака",
		attackAlternative = "Запасная атака",
		attackTwice = "Атакует дважды",
		source = "Источник",
		accuracy = "Точность",
		damage = "Урон",
		heal = "Лечение",
		initiative = "Инициатива",
		targets = "Цели",
		infinite = "Длительный эффект",
		critDamage = "Крит. урон",
		critChance = "Шанс крита",
		shatterDamage = "Урон броне",
		shatterMax = "Предел",
		perHit = "за удар",
		inTotal = "всего",
		drain = "Вампиризм",
		splitDamage = "Урон делится между целями",

		-- Protection
		wards = "Защищает от",
		immunity = "Иммунитет",
		resistance = "Защита",
		noProtection = "нет",

		-- Costs
		costEnroll = "Найм",
		costRevive = "Воскрешение",
		costHeal = "Лечение 1 HP",
		costTraining = "Обучение",
		costBuild = "Строительство",
		costCast = "Применение",
		costResearch = "Изучение",
		costTotal = "Всего",
		-- Spell book of the capital
		costResearchAndCast = "Исследование + использование",
		-- Title of the window with received items when there are several of them
		foundItems = "Вы нашли предметы:",
		value = "Цена",

		-- Links to other objects
		hiredIn = "Обитает",
		upgradedIn = "Обучается в",
		upgradedFrom = "Обучается из",
		upgradesTo = "Улучшается в",
		requires = "Требует",
		unlocks = "Открывает",
		unitsOfBuilding = "Юниты",
		unit = "Юнит",
		spell = "Заклинание",
		modifier = "Модификатор",

		-- Spell
		area = "Область",
		restoreMove = "Возвращает очков хода",

		-- Resources, used where icons can not be shown
		gold = "золота",
		manaInfernal = "маны Ада",
		manaLife = "маны Жизни",
		manaDeath = "маны Смерти",
		manaRunic = "маны Рун",
		manaGrove = "маны Рощи",

		-- Other
		script = "Скрипт",
		levelShort = "ур.",
		baseLevel = "базовый",

		-- Lord
		perks = "Умения лидеров",
		perkFormat = "название [приоритет для ИИ]",
		spellCount = "Заклинания",
		ownBuildings = "Только у этого лорда",

		-- Unit, additional
		levelThreshold = "Уровень / порог",
		xpRequired = "Требуемый опыт",
		ability = "Способность",
		usedByUnits = "Есть у юнитов",

		-- Units created by attacks
		summons = "Призывает",
		transformsInto = "Превращает в",

		-- Types of items
		itemArmor = "Броня",
		itemJewel = "Артефакт",
		itemWeapon = "Оружие",
		itemBanner = "Знамя",
		itemPotionBoost = "Эликсир",
		itemPotionHeal = "Лечение",
		itemPotionRevive = "Воскрешение",
		itemPotionPermanent = "Вечный эликсир",
		itemScroll = "Свиток",
		itemWand = "Посох",
		itemValuable = "Ценность",
		itemOrb = "Сфера",
		itemTalisman = "Талисман",
		itemTravelItem = "Сапоги",
		itemSpecial = "Особый",

		-- Types of spells
		spellAttack = "Атака",
		spellLower = "Ослабление",
		spellHeal = "Лечение",
		spellBoost = "Усиление",
		spellSummon = "Вызов",
		spellFog = "Туман",
		spellUnfog = "Обзор",
		spellRestoreMove = "Очки хода",
		spellInvisibility = "Невидимость",
		spellRemoveRod = "Снятие жезла",
		spellChangeTerrain = "Смена земли",
		spellGiveWards = "Защита",

		-- Types of buildings
		buildingGuild = "Гильдия",
		buildingHeal = "Храм",
		buildingMagic = "Башня магии",
		buildingUnit = "Отряды",

		-- Types of units
		unitSoldier = "Солдат",
		unitNoble = "Вор",
		unitLeader = "Лидер",
		unitSummon = "Вызываемый",
		unitIllusion = "Иллюзия",
		unitGuardian = "Страж",

		-- Types of lords
		lordMage = "Король-чародей",
		lordWarrior = "Полководец",
		lordDiplomat = "Правитель",

		-- Descriptions of stacks and summoned units
		lifeTime = "Срок жизни",
		order = "Приказ",
		orderNormal = "Обычный",
		orderStand = "Стоять",
		orderGuard = "Охранять",
		orderAttackStack = "Атаковать отряд",
		orderDefendStack = "Защищать отряд",
		orderSecureCity = "Захватить город",
		orderRoam = "Бродить",
		orderMoveToLocation = "Идти к месту",
		orderDefendLocation = "Защищать место",
		orderBezerk = "Берсерк",
		orderAssist = "Помогать",
		orderSteal = "Красть",
		orderDefendCity = "Защищать город",

		-- Tile under the cursor on the strategic map
		tilePlain = "Равнина",
		tileForest = "Лес",
		tileWater = "Вода",
		tileMountain = "Горы",
		tileNeutral = "Нейтральная земля",

		-- Replay of turns
		replay = "Повтор хода",
		replayEmpty = "Повторять нечего",
		replayBattle = "Бой",
		replayNewStack = "Новый отряд",
		replayItems = "Подобраны предметы",
		replayRuin = "Руины разграблены",
		replayCapture = "Город захвачен",
		replayMerchant = "Лавка",
		replayMageTower = "Башня магии",
		replayMercenaries = "Лагерь наёмников",
		replayTrainer = "Тренер",
		replayResourceMarket = "Рынок ресурсов",
	},

	en = {
		-- Tabs
		units = "Units",
		items = "Items",
		spells = "Spells",
		buildings = "Buildings",
		modifiers = "Modifiers",
		lords = "Lords",
		evolution = "Evolution",
		spellBook = "Spell book",

		-- Search, filters and footer
		search = "Search",
		all = "All",
		race = "Race",
		category = "Category",
		level = "Level",
		sortByName = "By name",
		sortById = "By id",
		sortByLevel = "By level",
		shown = "Shown",
		hint = "Right click - copy, Ctrl+C - copy ID",
		copied = "Copied",
		back = "Back",
		nothing = "Nothing found",
		noName = "no name",

		-- Unit
		health = "Hit points",
		armor = "Armor",
		regeneration = "Regeneration",
		xpNext = "XP to level",
		xpKilled = "XP for kill",
		large = "large",

		-- Leader
		move = "Movement",
		scout = "Scouting",
		leadership = "Leadership",
		negotiate = "Negotiation",

		-- Attack
		attack = "Attack",
		attackSecond = "Second attack",
		attackAlternative = "Alternative attack",
		attackTwice = "Attacks twice",
		source = "Source",
		accuracy = "Accuracy",
		damage = "Damage",
		heal = "Heal",
		initiative = "Initiative",
		targets = "Targets",
		infinite = "Long lasting effect",
		critDamage = "Critical hit",
		critChance = "Critical chance",
		shatterDamage = "Armor damage",
		shatterMax = "Maximum",
		perHit = "per hit",
		inTotal = "in total",
		drain = "Life drain",
		splitDamage = "Damage is split between targets",

		-- Protection
		wards = "Wards",
		immunity = "Immunity",
		resistance = "Resistance",
		noProtection = "none",

		-- Costs
		costEnroll = "Hiring",
		costRevive = "Revival",
		costHeal = "Healing",
		costTraining = "Training",
		costBuild = "Building cost",
		costCast = "Casting",
		costResearch = "Research",
		costTotal = "Total",
		-- Spell book of the capital
		costResearchAndCast = "Research + casting",
		-- Title of the window with received items when there are several of them
		foundItems = "You have found items:",
		value = "Price",

		-- Links to other objects
		hiredIn = "Hired in",
		upgradedIn = "Upgraded in",
		upgradedFrom = "Upgraded from",
		upgradesTo = "Upgrades to",
		requires = "Requires",
		unlocks = "Unlocks",
		unitsOfBuilding = "Units",
		unit = "Unit",
		spell = "Spell",
		modifier = "Modifier",

		-- Spell
		area = "Area",
		restoreMove = "Restores movement",

		-- Resources, used where icons can not be shown
		gold = "gold",
		manaInfernal = "infernal mana",
		manaLife = "life mana",
		manaDeath = "death mana",
		manaRunic = "runic mana",
		manaGrove = "grove mana",

		-- Other
		script = "Script",
		levelShort = "lvl",
		baseLevel = "base",

		-- Lord
		perks = "Leader abilities",
		perkFormat = "name [priority for AI]",
		spellCount = "Spells",
		ownBuildings = "Only for this lord",

		-- Unit, additional
		levelThreshold = "Level / threshold",
		xpRequired = "XP required",
		ability = "Ability",
		usedByUnits = "Native for units",

		-- Units created by attacks
		summons = "Summons",
		transformsInto = "Transforms into",

		-- Types of items
		itemArmor = "Armor",
		itemJewel = "Artifact",
		itemWeapon = "Weapon",
		itemBanner = "Banner",
		itemPotionBoost = "Boost potion",
		itemPotionHeal = "Healing potion",
		itemPotionRevive = "Revive potion",
		itemPotionPermanent = "Permanent potion",
		itemScroll = "Scroll",
		itemWand = "Staff",
		itemValuable = "Valuable",
		itemOrb = "Orb",
		itemTalisman = "Talisman",
		itemTravelItem = "Travel item",
		itemSpecial = "Special",

		-- Types of spells
		spellAttack = "Attack",
		spellLower = "Curse",
		spellHeal = "Heal",
		spellBoost = "Boost",
		spellSummon = "Summon",
		spellFog = "Fog",
		spellUnfog = "Reveal",
		spellRestoreMove = "Movement",
		spellInvisibility = "Invisibility",
		spellRemoveRod = "Remove rod",
		spellChangeTerrain = "Terrain",
		spellGiveWards = "Wards",

		-- Types of buildings
		buildingGuild = "Guild",
		buildingHeal = "Temple",
		buildingMagic = "Magic tower",
		buildingUnit = "Units",

		-- Types of units
		unitSoldier = "Soldier",
		unitNoble = "Thief",
		unitLeader = "Leader",
		unitSummon = "Summon",
		unitIllusion = "Illusion",
		unitGuardian = "Guardian",

		-- Types of lords
		lordMage = "Mage",
		lordWarrior = "Warrior",
		lordDiplomat = "Guildmaster",

		-- Descriptions of stacks and summoned units
		lifeTime = "Life time",
		order = "Order",
		orderNormal = "Normal",
		orderStand = "Stand",
		orderGuard = "Guard",
		orderAttackStack = "Attack stack",
		orderDefendStack = "Defend stack",
		orderSecureCity = "Secure city",
		orderRoam = "Roam",
		orderMoveToLocation = "Move to location",
		orderDefendLocation = "Defend location",
		orderBezerk = "Berserk",
		orderAssist = "Assist",
		orderSteal = "Steal",
		orderDefendCity = "Defend city",

		-- Tile under the cursor on the strategic map
		tilePlain = "Plain",
		tileForest = "Forest",
		tileWater = "Water",
		tileMountain = "Mountains",
		tileNeutral = "Neutral land",

		-- Replay of turns
		replay = "Turn replay",
		replayEmpty = "There is nothing to replay",
		replayBattle = "Battle",
		replayNewStack = "New stack",
		replayItems = "Items are picked up",
		replayRuin = "Ruin is looted",
		replayCapture = "City is captured",
		replayMerchant = "Merchant",
		replayMageTower = "Mage tower",
		replayMercenaries = "Mercenary camp",
		replayTrainer = "Trainer",
		replayResourceMarket = "Resource market",
	},
}
