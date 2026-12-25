# The target's scripts

Status: ready-for-agent

Target » Inspect: the scripts attached to the picked reference, with their variables and properties as they are now, as a quest's page shows its own.

## Done when

The scripts of a picked reference that has some (a workshop's workbench, a settler, a companion) show with their state, variables and properties, and a value the game changes shows changed while the page is open.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Scripts | A folding section for each script on the reference: its state, then its variables and properties, read-only | New |

## Notes

- **Why:** "why does my activator do nothing": the script is not attached, is in another state, or has an empty property. The save or a log shows it only afterwards.
- **What exists:** the framework's `readAttachedScripts` (`core/game/Scripts.h`) takes any form. A quest's page draws its answer (`scriptLines` in `areas/world/QuestScripts`, the folding sections and the read each half a second in `QuestPageView`). Both pages then share the lines and the sections, so `QuestScripts`' script half moves out of the World area.
- **Cost:** a script of hundreds of variables is not cheap to read: only while the page is drawn, each half a second, as on a quest's page.

## Decided

- **Read-only.** A script's variable written behind its back breaks the script in ways its author cannot follow.
- **On Inspect, folded**, after its own sections, not a page of its own.
- **A reference with no script says so in one line**, as an unattached script is what the player is looking for.
- **Not here:** the scripts of a quest's alias that holds the reference, which are on the quest's page when its scripts are the quest's.

## To verify first

- In the game, on VR and flat: that a reference's handle finds the scripts its base record gives it, not only those placed on the reference.
- Whether the snapshot, which writes what Inspect has of the target, takes the scripts too without the file getting long; else they are left out of it.
