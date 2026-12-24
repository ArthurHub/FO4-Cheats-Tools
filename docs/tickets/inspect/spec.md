# Inspect

Status: ready-for-agent
Blocked by: [target](../target/spec.md)

Target » Inspect: the picked reference and its base record, read-only, under the target bar ([InspectList](../../design/design-system/components/InspectList/README.md)). A **base record** is the definition of a thing (the Combat Rifle); a **reference** is one instance in the world (that Combat Rifle on that table).

## Done when

A picked reference and its base record are inspected: form IDs, the plugin that defines it and those that change it, cell, position, rotation, keywords, flags, lock and owner.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Inspect a reference | Name, reference and base form IDs, the plugin that defines it and those that change it, cell, position, rotation, type, keywords, flags, enabled, destroyed, locked, owner, linked references, enable parent | New |
| Inspect a base record | Form ID, plugin, name, type, key stats, keywords, model | New, EE |
| Missing textures | The textures of the picked reference's 3D that no loose file or archive holds, by path (the purple ones); needs what [missing-models](../missing-models/spec.md) checks a file with | New, FT |

## Notes

- **Why:** testing a mod asks the same things of a thing in the world: is it my mod's or vanilla's, which plugin put it here and which change it, why is it locked or owned (taking it is stealing), what keywords it has. Today each is a console command on a clicked reference (`GetPos`, `GetOwner`, `GetLocked`), which VR's console makes slow; the page answers them at a look.
- **Two sections**, as a thing has two layers: the reference, that Combat Rifle on that table, and the base record every one of them shares, the Combat Rifle.
- **Changed by:** the plugins after the defining one that change the reference, in load order, read from the form's own list of source files; no index of the load order is built.
- **Cost:** reads of what the reference and its base form hold: form IDs, files, cell, position, keywords, and the lock and owner extra data, whose VR layouts are checked in the game first.
- An actor's values, factions, perks, inventory and AI are [changing-actors](../changing-actors/spec.md)'s (Target » Actor).
