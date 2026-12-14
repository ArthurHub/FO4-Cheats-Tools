# The entry-point hook installed at first use

Type: task
Status: done

`PlayerModule::onGameDataLoaded` installs the detour on `BGSEntryPoint::HandleEntryPoint` at game load (`game/EntryPointHook.cpp` `install`). Every perk entry point the game evaluates goes through it from then on, panel opened or not, and the function's first bytes are the mod's branch, so another plugin that checks them before it hooks refuses.

## Why not just install it later

The detour writes a 5-byte branch over the function's start: `48 8B C4` (`mov rax, rsp`, 3 bytes), then `48 89 50 10`. The game may call the function from threads other than the main one (detection and combat run in the AI's jobs). A thread that has run the first instruction and is about to run the second as the 5 bytes change runs a torn instruction and crashes. At game load no such thread runs; during play one may.

## Fix: hot patch at first use

`HandleEntryPoint` has 16 bytes of `int3` padding before it in VR (read in the game with devbench's `memory` at `base+0x54B7D0`: 16 × `CC`, then the branch the mod wrote at `0x54B7E0`).

1. Write the long branch (`E9` and the 32-bit offset to the detour, 5 bytes) into the padding, at the start minus 5. No thread runs there.
2. Replace the function's first 2 bytes with a short jump back to it (`EB F9`), with one aligned 2-byte atomic store, then flush the instruction cache. A thread sees `48 8B C4` or `EB F9 C4`; the bytes from the third on never change, so a thread past the first instruction is not touched.
3. The thunk copies only `mov rax, rsp` and jumps back to the start plus 3. It stays the original the detour calls, as now.

Installed the first time a hook cheat turns on, or devbench's `cheats` sets a result or starts a watch. The trampoline space stays allocated at load (F4SE allocates it only then).

- The cheats' rows ask whether the hook can go in (the site's bytes, the padding, the engine's table, room in the trampoline), checked without writing, in place of `installed()`. A turn on installs, and an install that fails refuses with its reason (`player.hook.unavailable`).
- FO4-CommonLib's hook site gains the padding: the 5 bytes before the start expected as `CC` (a framework commit, then the submodule bump).

## To verify first

- The padding before `HandleEntryPoint` in flat 1.10.163, 1.10.984 and 1.11.240, in the decrypted exes of `D:\Modding\` with capstone, as the hook site's bytes were. A runtime without 7 bytes of `CC` there keeps the install at game load.
- In the VR game: a hook cheat (No spread) turned on and off during a fight, the AI's threads calling the function, for a few minutes, no crash.

## Found

The hot patch needs 5 bytes of `CC` before the start, not 7: `EB F9` jumps from the start plus 2 back 7 bytes, to the start minus 5, where the 5-byte long jump ends at the start. The 16 bytes before `HandleEntryPoint` in each exe (capstone, the decrypted exes of `D:\Modding\`):

| Exe | Start | 16 bytes before | 5 `CC` |
| --- | --- | --- | --- |
| VR 1.2.72 | `0x14054B7E0` | 16 × `CC` | yes |
| Flat 1.10.163 | `0x140560D00` | 16 × `CC` | yes |
| Flat 1.10.984 | `0x1405C4B70` | `01 48 8B C3 48 8B 5C 24 30 48 83 C4 20 5F C3 CC`: the previous function's `ret`, then 1 `CC` | no |
| Flat 1.11.240 | `0x140618860` | the same as 1.10.984 | no |

Each start is 16-byte aligned, so the 2-byte store never splits across a cache line, and each starts with the same 4 instructions. 1.10.984 and 1.11.240 have a 9-byte `CC` run at the start minus `0x69`, within a short jump's reach, which a hot patch could use instead; not done, the decision being the padding before the function.

## Done

Per runtime, by the bytes: where the site has its padding (VR, flat 1.10.163) the hook goes in as the hot patch at its first use; where it has not (flat 1.10.984 and 1.11.240) it goes in at game load as before, stated in [ADR 0003](../../../adr/0003-cheats-without-a-plugin.md). FO4-CommonLib's `PatchSite` has `padding` and `HasPadding()`; the jumps' bytes and the atomic store's alignment are plain std (`hooks/HotPatch`), unit tested. devbench's `cheats` answers `hotPatch` and `whyNot` beside `installed`.

Tried in the VR game (`CT-idle-test`, qasmoke): after a fresh launch and load, no install line in the log, `cheats` `installed: false`, and `base+0x54B7D0` 16 × `CC` then `48 8B C4 48 89 50 10`. With god mode on and raiders and super mutants fighting each other and the player, the first turn on installed it: `E9` and its offset at the start minus 5, `EB F9 C4` at the start, Perfect stealth's result 1 on the player's Set Undetectable calls. Four fresh launches, each first install during such a fight (three from a cheat's row, one from devbench's `cheats` watch), and the hook cheats turned on and off for about 4 minutes in the first and a minute in each other: no crash. After a load the cheat is off and the hook passes the game's result through.

## Not done

- Suspending every other thread around the write (MinHook's way): a suspended thread can hold the heap's lock the install needs, and its instruction pointer has to be moved off the patched bytes.
- Installing at the panel's first open: the same race as any install during play.

## Decision

The hot patch, if the padding is there in every supported flat exe. If one lacks it, the install stays at game load with the pass-through accepted (one atomic load and one call per entry point while no cheat is on), stated in [ADR 0003](../../../adr/0003-cheats-without-a-plugin.md).

## Check

A session with the panel never opened: devbench's `cheats` answers `installed: false` and the log has no install line. No spread on: it works, and `cheats` answers `installed: true`.
