Developer » Sounds and Target » Animations: every sound and every idle animation of the load order, to hear or see one without the item or the scene that plays it. One view for both; the animations are under the target bar (`TargetBar`), as they play on the picked actor, never on the player, whose body the headset and the controllers move.

- **At the top**, scrolling with the list, under the folding filters heading (`SectionHeader`): **From** (`SourcePicker`); for the sounds **Heard from**: You (at first) or The target, to hear one at a distance; then **Stop the sound** or **Stop the animation**, with the one that plays, or the animation played last on the target, muted. Stop is off while no sound plays; an animation's runs always, as the game does not tell whether one plays.
- **Rows** are named by the editor ID, each with **Play**; a sound that plays has "playing" muted, the animation played last "played last". An animation with conditions has **Conditions** before it, which opens their page (`ConditionsPage`), asked of the target.
- The help line has the form ID and plugin; for a sound that it loops, for an animation the file or the event it plays, or that it is a group, which plays the first of its own whose conditions hold.
- One sound plays at a time: Play stops the one before. While one plays it is on (`CheatRow`): on the front page's On now with Turn off, stopped by Reset and a load. An animation is over by itself or by Stop.
- An animation the game refuses, as its conditions are false or it is another race's, says so in its row's result.
- With nothing picked the animations' rows are dimmed and the help line says to pick an actor.
- **Search**: by the words of an editor ID, or a form ID, in every plugin as the page opens from it.
