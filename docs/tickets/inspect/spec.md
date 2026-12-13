# Inspect

Status: needs-triage
Blocked by: [target](../target/spec.md)

Target » Inspect: the picked reference and its base record, read-only, under the target bar ([InspectList](../../design/design-system/components/InspectList/README.md)). A **base record** is the definition of a thing (the Combat Rifle); a **reference** is one instance in the world (that Combat Rifle on that table).

## Done when

A picked reference and its base record are inspected: form IDs, plugin, cell, position, rotation, keywords, flags, lock and owner.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Inspect a reference | Name, reference and base form IDs, the plugin that defines it, cell, position, rotation, type, keywords, flags, enabled, destroyed, locked, owner | New |
| Inspect a base record | Form ID, plugin, name, type, key stats, keywords, model | New, EE |

## Notes

- An actor's values, factions, perks, inventory and AI are [changing-actors](../changing-actors/spec.md)'s.
- Which plugins change a reference and which records point to a base record are [load-order-browsers](../load-order-browsers/spec.md)'.
