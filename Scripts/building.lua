function canAfford(player, building)
	return not (player.bank < building.cost)
end

--[[
	Called when AI player decides what to build in its capital.
	Executed on host-side, can be called several times per turn.

	Args:
		player     : player view
		buildings  : array of building views that can be built now: allowed for the lord,
		             with required building present, without built sibling.
		             Player may not have enough resources for them.
		gameChoice : building view that the game has chosen, or nil if it did not choose anything

	Returns:
		Id of the building from 'buildings' or nil to keep the choice of the game.
		If player can not afford the building, nothing is built until there are enough resources.

	Useful information:
		player.buildings          : buildings that are already built
		player.possibleBuildings  : everything that is not built yet, but can be built sooner or later
		building.units            : units that need the building for upgrade or hire
		building.requiredBuilding : what should be built first
		player.bank               : resources of the player, building.cost is the price
		canAfford(player, building) : true if there are enough resources
		                              Do not use 'building.cost <= player.bank', it is true
		                              when at least one of the resources is enough.

	Note:
		Choose the same building until it is built. If each call returns a random one,
		AI will mostly build the cheapest: expensive buildings are skipped until resources are saved.
		The game gives temple, magic tower and guild to AI for free.
--]]
function chooseAiBuilding(player, buildings, gameChoice)
	return nil

	-- Example: units buildings differ from game to game and from player to player
	--[[
	if gameChoice ~= nil and gameChoice.type ~= Building.Unit then
		return nil
	end

	local units = {}
	for _, building in ipairs(buildings) do
		if building.type == Building.Unit then
			table.insert(units, building)
		end
	end

	if #units == 0 then
		return nil
	end

	-- Does not change until something is built
	local n = getScenario().seed + player.id.value + #player.buildings * 7
	return units[n % #units + 1].id
	--]]
end
