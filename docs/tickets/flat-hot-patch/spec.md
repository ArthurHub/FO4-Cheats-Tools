# The entry-point hook hot patched on flat 1.10.984 and 1.11.240

Status: ready-for-agent
Blocked by: FO4-CommonLib's `Libxse-commonlib-sync` branch, until all its commits are pushed and this repo's submodules are on it

The perk entry-point hook (the framework's `core/game/PerkEntryPoints`, over `common::writeFunctionStartHook`) goes in at its first use as a hot patch on VR and flat 1.10.163: the long jump to the detour is written into the `int3` padding right before `BGSEntryPoint::HandleEntryPoint`, then the function's first 2 bytes become a short jump back to it (`EB F9`) in one atomic store ([ADR 0003](../../adr/0003-cheats-without-a-plugin.md)). Flat 1.10.984 and 1.11.240 have a single `CC` before the function, after the previous function's `ret`, so there the hook is installed at game load and every perk entry point the game evaluates passes through it, panel opened or not. Those two are the runtimes most flat players are on.

Both have another run of `CC` within a short jump's reach: 9 bytes at the start minus 0x69, the alignment filler between two earlier functions. The short jump from the start to it is `EB 95` (-107 from the start plus 2, within -128). Putting the long jump there gives those runtimes the hot patch too.

## Done when

On flat 1.10.984 or 1.11.240, a session with the panel never opened has the function's bytes untouched (`48 8B C4 48 89 50 10` at the start, the 9 `CC` at the start minus 0x69) and no install line in the log. The first hook cheat turned on, during a fight, hot patches it (`EB 95` at the start, `E9` and the detour's offset in the run) with no crash, and the cheat works.

## Fix

- **The padding has an offset per runtime.** FO4-CommonLib's `PatchSite` gains where its padding is, not only how many bytes (`FlatHookSites.h`; `HasPadding` checks there): right before the start on 1.10.163, at the start minus 0x69 on 1.10.984 and 1.11.240. VR's site (`VRHookSites.h`) stays right before the start. A framework commit for the bump.
- **The short jump takes its offset.** The framework's `common::shortJumpBack()` and `planFunctionStartHook` (`core/common/HookBytes.h`) know only the padding right before the start (`EB F9`) today; they take the padding's offset, the short jump refusing an offset out of a short jump's reach, unit tested with -5 and -0x69, and another plugin's hot patch there is recognized and chained onto the same way. `common::writeFunctionStartHook` writes the long jump at the padding's address, given by `PerkEntryPoints` from the site. A framework commit.
- **ADR 0003, the hook site's comment and the code's comments** say every supported runtime hot patches, and which padding each uses.

## The FO4-CommonLib change

Written, compiled for flat and VR on `master` (e7f6d8ed), not committed: [commonlib-padding.patch](commonlib-padding.patch), made against `Libxse-commonlib-sync` at 3682a5e, to go on top of that branch (`git apply --3way` in the submodule). `PatchSite::PaddingAddress()` answers where the padding is, right before the start on VR and 1.10.163, at the start minus 0x69 on 1.10.984 and 1.11.240. That branch has a `HookSites.h` with a `PatchSite` of its own, for every runtime and without padding: if `HandleEntryPointStart` has moved there, the change goes there. Delete the patch once it is in.

## To verify first

- **The run is dead code.** Checked on both exes: the run is outside every `.pdata` range, right after the previous function's last `jmp`, and no branch, rip-relative operand or address lands in it. The long jump's offset there is 4-aligned, so another hook chains onto it while the game runs. How: in the decrypted 1.10.984 and 1.11.240 exes (`D:\Modding\`, with capstone, as the padding was read): from the exe's `.pdata`, the 9 bytes lie between two functions' ranges, not inside one (an `int3` inside a function can be a breakpoint it means to run); no jump or call in the functions around it targets an address in it.
- **No other plugin uses it.** `HasPadding` refuses if the bytes are not `CC` when the hook goes in, so a plugin that wrote there turns the hook into "cannot go in", not a crash. Say so in the check's reason.

## Check

A flat game is needed, on 1.10.984 or 1.11.240, through devbench (`devbench-fo4`, REST on port 8930 if no MCP server is set up). No flat game was available when the VR hot patch landed.

- The panel never opened: devbench `cheats` answers `installed: false, hotPatch: true`, and the memory at the start minus 0x69 and the start reads as the game's own.
- A hook cheat (No spread, flat only, or Perfect stealth) turned on during a fight with several hostiles: the bytes as in Done when, the log's "hot patched" line, the cheat works. Repeat the first install during a fight over a few fresh launches, as on VR (four, about 200 calls a second from the AI's threads).
- 1.10.163 unchanged: the padding right before the start, if a 1.10.163 game can be run; otherwise its unit-tested offset of -5 and the unchanged site.
