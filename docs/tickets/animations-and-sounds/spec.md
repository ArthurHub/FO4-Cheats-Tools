# Animations and sounds

Status: ready-for-agent

Any idle animation of the load order played on the target, and any sound heard, to check one without the scene or the item that plays it.

## Done when

An idle found by its editor ID plays on a picked NPC and is stopped by a press; a sound found by its editor ID is heard, and a looping one stops by a press, at Reset and at a load.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Idles | Target » Animations: the idles of the load order, by plugin, with Play on the target and Stop | New |
| Sounds | Developer » Sounds: the sound descriptors of the load order, by plugin, with Play and Stop | New |

## Notes

- **Why:** a mod's author checks that an animation or a sound is in the game, plays and is loud enough. Fewer players need it than the other tickets, so it comes last.
- **What exists in FO4-CommonLib:** `AIProcess::PlayIdle` over `SetupSpecialIdle`, tested on VR; `AIProcess::StopCurrentIdle`; `BSAudioManager::GetSoundHandle` by descriptor, tested on VR; `Actor::PlaySoundByEditorName`, tested on VR.
- **An idle that does not fit** (another race's, or whose conditions are false) is refused by the game; the result says so, and the idle's conditions open from its row, as a package's do.
- **One sound at a time:** Play stops the one before. Its handle is let go at Reset and at a load.
- **Found by editor ID:** few of these records have a name. The indexes are read by a `common::BackgroundRead` at the page's first showing.

## Decided

- **The target only for idles, not the player:** in VR the headset and the controllers move the player's body.
- **A sound is heard at the player**, as it is; from the target as a choice above the list, to hear it at a distance.

## To verify first

- In the game, on VR and flat: whether the editor-ID map (`readEditorIds`) has the idles and the sound descriptors. Without their editor IDs a list of form IDs is of no use, and they need another source: the plugin files, as the cells' index reads them.
