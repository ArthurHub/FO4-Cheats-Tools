# The entry-point hook installed at first use

Type: task
Status: ready-for-agent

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

## Not done

- Suspending every other thread around the write (MinHook's way): a suspended thread can hold the heap's lock the install needs, and its instruction pointer has to be moved off the patched bytes.
- Installing at the panel's first open: the same race as any install during play.

## Decision

The hot patch, if the padding is there in every supported flat exe. If one lacks it, the install stays at game load with the pass-through accepted (one atomic load and one call per entry point while no cheat is on), stated in [ADR 0003](../../../adr/0003-cheats-without-a-plugin.md).

## Check

A session with the panel never opened: devbench's `cheats` answers `installed: false` and the log has no install line. No spread on: it works, and `cheats` answers `installed: true`.
