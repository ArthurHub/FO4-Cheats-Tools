# World toggles: the landscape

Status: ready-for-agent

World » Toggles has the switches of what the game runs of the actors, and Clear the area. Left are the ones of the landscape.

## Done when

Grass and trees are switched off and on, each showing its state as the game has it.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| No grass | The grass is not drawn, as the console's `tg` | New |
| No trees | The trees are not drawn, as the console's `tt` | New |

## Notes

- Built as the actors' switches are (`areas/world/ToggleActions.cpp`), in a Landscape section of the page, which the design (`TogglesPage`) and the strings have already.
- The state is read where the commands keep it: the culled flag of `BGSGrassManager`'s grass node, and `BSTreeManager`'s byte for its trees. FO4-CommonLib gets both.
- Water is left out (its Off is an interior's normal state), and the sky, distant land and scripts are too.
