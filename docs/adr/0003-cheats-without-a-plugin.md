# Cheats without a plugin

The mod is a DLL with no game plugin, so no cheat is a perk, as Cheat Terminal's are: a cheat is on while the DLL holds it on, nothing is added to the save, and a load starts with it off. It takes no load-order slot and leaves the save clean, at the cost of building each cheat the way the engine allows, and checking each address it uses in the game with devbench, rather than adding a perk or running a console command.

## Considered options

- **Perks from a plugin of the mod's own**, as Cheat Terminal does: simplest per cheat, but a plugin, a load-order slot and forms in the save.
- **Console commands**: no address to find, but only the cheats the console has, and their output in the console.

## Routes

| Route | Used by |
| --- | --- |
| A flag the game has, shown whoever set it | God mode, immortality, no clip |
| A game setting held while on, put back when off and at a load | Infinite carry weight, no fall damage, no time on fast travel; in VR no recoil, and god mode and immortality in Survival |
| One hook on `BGSEntryPoint::HandleEntryPoint` (`game/EntryPointHook`), which writes over or multiplies an entry point's result while a cheat is on, and costs one flag test while none is; installed at the first use (below) | The combat, VATS, stealth and lockpicking cheats |
| The held weapon's data, changed on each equip and load, put back before a save | Rapid fire, automatic, no recoil on flat |
| Logic of the DLL's own, each frame or on a game event | Infinite ammo, AP, items and fusion core; instant terminals |
| Vanilla globals or keywords held while on, put back when off, at a load and before a save | No survival needs, always legendary drops, power armor never breaks |

A Cheat Terminal feature that runs a script runs through vanilla forms and vanilla scripts, never Cheat Terminal's own. Where Papyrus only wraps an engine function (a native), the DLL calls the engine function through FO4-CommonLib instead, added there at its VR address.

## The entry-point hook's install

A hook written during play can tear: a thread that has run the function's first instruction as its first 5 bytes change runs a broken one. So the hook goes in as a hot patch the first time a hook cheat turns on: the long jump to the detour into the `int3` padding before the function, then one atomic 2-byte store of a short jump back to it over the start. That needs 5 bytes of padding within a short jump's reach. VR 1.2.72 and flat 1.10.163 have 16 right before the function; flat 1.10.984 and 1.11.240 have 9 at its start minus 0x69, filler between two earlier functions that no code runs. Where another plugin's jump or bytes leave no safe write, the hook goes in at game load, when no other thread runs the function, and costs one atomic load and one more call per entry point while no cheat is on, panel opened or not.
