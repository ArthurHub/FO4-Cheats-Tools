# One action model

Every operation of the mod is an action, registered once with an id, its parameters, its [class](0002-operation-classes.md) and a result that says what it did. The panel's rows, favorites, Rerun, devbench and other mods' tools all run the same action, so a feature is built once and every way in gets it, and a test in a running game can be driven by a script and checked from each result.

## Consequences

- A favorite is one action with its parameters. There are no saved lists of actions: a test's whole setup is kept as a named save (a checkpoint).
- An action on a target (kill, freeze AI, inspect) does not keep its target: run from Favorites or by Rerun it acts on what is picked now, and is disabled while nothing is picked.
- Other mods register their own actions in the same registry ([extension API](../tickets/integrations/spec.md)).
