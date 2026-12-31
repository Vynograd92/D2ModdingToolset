package.path = ".\\Scripts\\?.lua;.\\Scripts\\battleAI\\?.lua;.\\Scripts\\battleAI\\aIBattleLogic\\?.lua;.\\Scripts\\battleAI\\aIBattleStats\\?.lua;.\\Scripts\\battleAI\\unitRaiting\\?.lua;.\\Scripts\\exp\\?.lua;.\\Scripts\\modifiers\\?.lua;.\\Scripts\\modifiers\\drawing\\?.lua;.\\Scripts\\modifiers\\items\\?.lua;.\\Scripts\\modifiers\\leaderMods\\?.lua;.\\Scripts\\modifiers\\perks\\?.lua;.\\Scripts\\modifiers\\smns\\?.lua;.\\Scripts\\modifiers\\smns\\items\\?.lua;.\\Scripts\\modifiers\\smns\\perks\\?.lua;.\\Scripts\\modifiers\\smns\\spells\\?.lua;.\\Scripts\\modifiers\\smns\\units\\?.lua;.\\Scripts\\modifiers\\spells\\?.lua;.\\Scripts\\modifiers\\units\\?.lua;.\\Scripts\\modifiers\\units\\bloodsorcerer\\?.lua;.\\Scripts\\modifiers\\units\\multiplicative_stats\\?.lua;.\\Scripts\\modifiers\\units\\torhoth\\?.lua;.\\Scripts\\modules\\?.lua;.\\Scripts\\modules\\smns\\?.lua;.\\Scripts\\unitEncyclopediaTemplate\\?.lua;.\\Scripts\\workshop\\?.lua;.\\Scripts\\workshop\\classes\\?.lua;.\\Templates\\custom_modifier_?.lua"

-- Called when a unit is about to take its turn.
function OnBeforeBattleTurn(battle, unit)
end

-- Called when a unit has finished its turn and before the next unit takes theirs. 
function OnAfterBattleTurn(battle, unit, unitNext)
end

-- Called when a new battle round is about to start.
function OnBeforeBattleRound(battle)
end

-- Called when a unit dies, at the moment BattleStatus.Dead is applied.
function OnUnitDeath(battle, unit)
end

-- Called when the battle ends, after experience calculation.
function OnBattleEnd(winnerGroup)
end

-- Called when a unit is resurrected, at the moment BattleStatus.Dead is removed.
function OnResurrection(battle, unit)
end

-- Called when an attack lands on a target.
function OnAttackHit(battle, params)
end
