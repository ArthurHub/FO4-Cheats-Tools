# Quest internals

Status: needs-triage

Two more sections of a quest's page (World » Quests » a quest), after its aliases: what its scripts hold, and what starts it.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Script variables | The variables and properties of the quest's scripts, by script, with their values now (a reference by its name, form ID and plugin), as the console's `sqv` prints them; read-only | FT |
| Started by | For a quest that starts on its event alone: the Story Manager event that starts it (a script event's keyword, a change of location, a kill, ...) and its node's conditions | FT |

## Notes

- **Why:** a quest's scripts keep its state in their variables: a counter, a flag a stage sets, the reference a script waits for. A stuck quest is often a variable that never changed. The console's `sqv` prints them into its output, long and unsorted, and needs the quest's editor ID typed on the VR keyboard. The aliases, the other half of that question, are on the page already.
- **Started by:** Start says "A quest that starts on its event alone does not start here" and stops there. Naming the event tells a modder what to do in the game to start it. Fusion Tools shows the Story Manager nodes that hold the quest, up their parents, with the node's event and flags.
- **What exists:** the quest page and its folding sections, the aliases' among them (`QuestPageView`); Developer » Console's capture of the console's output (`GameConsole`).
- **Cost:** medium. Script variables: the Papyrus VM's objects bound to the quest, read through CommonLibF4, or `sqv` run and its output parsed. Started by: a walk of the Story Manager's nodes, once a session, for the quests they hold.

## Open questions

- Script variables: read the VM's objects (`IVirtualMachine::FindBoundObject`, `BSScript::Object`'s variables and properties), structured, on the game thread under the VM's locks; or run `sqv` and parse the captured text, as Fusion Tools does (it writes the output to a file)? A struct's or an array's value: shown how far?
- Started by: where a quest node names its quest, and whether FO4-CommonLib's Story Manager layouts (`BGSStoryManagerEventNode`, `BGSStoryEventManager`) hold on VR.
- Send the event: Fusion Tools sends a script event to the Story Manager (`BGSStoryEventManager::AddEvent`, the keyword, the player's location and the player). Worth a button for a quest started by a script event? It starts whatever the event starts: a destructive action, after a question.
