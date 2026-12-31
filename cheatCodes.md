# Cheat code `cryogen` and `showvariables` in network and hotseat games

Both features are disabled by default and are enabled in [settings.lua](Scripts/settings.lua):
```lua
settings = {
	-- Allow 'cryogen' cheat code in single player
	cryogenCheatCode = true,
	-- Allow 'showvariables' in the chat of a network or hotseat game
	showVariablesInNetworkGame = true,
}
```
Restart the game after changing the settings. When a setting is disabled, the text is handled as it was in the original game.

### cryogen
Named after the nickname of its author and the song "Cryogen" by Muse: codes of the original game are names of songs too.

Open the chat on the strategic map, type `cryogen` and send it. The game answers the same way as for its own codes. Case does not matter.

| Effect | Details |
|---|---|
| Resources | Maximum of gold and all kinds of mana. Type the code again to refill them |
| Map | Fog of war is removed, again at the start of each own turn |
| Ruins | Shown as explored |
| Spies | Cities and stacks of all players are visible |
| Movement | Movement points of own stacks are restored after each action: moving, battle, placing a rod |
| Rods | Placing a rod is free |
| Buildings and spells | Any number per turn, for the usual price |

- Works only in single player. In network and hotseat games the text is sent as an ordinary message. Does not work in battle.
- Only the player who typed the code gets the effects, AI players do not.
- Works until the end of the scenario. It has to be typed again after loading a game or returning to the menu. The map stays revealed in games saved after the code was used, because the fog is stored in the save.

### showvariables
The original code writes scenario variables to the chat in single player. This feature adds the same for network and hotseat games.

Open the chat on the strategic map, type `showvariables` and send it. Lines `NAME = value` are added to the chat window and can be scrolled as usual.

- Select a line and press Ctrl + C to copy it. Ctrl + Shift + C copies the whole chat window.
- Only the player who typed it sees the variables. Nothing is sent, other players are not notified.
- Variables disappear when the chat window is closed, messages of players are kept.
- `showvariables: 0` means that the scenario has no variables.
- Does not affect single player, the original code works there.
- Players can see hidden variables of the scenario this way. Keep the setting disabled if this is not desired.

### Lua
Scripts read variables with [scenario.variables](luaApi.md#variables-1), limits of the scenario with [scenario.buildingMaxLevel](luaApi.md#buildingmaxlevel) and the properties next to it.
