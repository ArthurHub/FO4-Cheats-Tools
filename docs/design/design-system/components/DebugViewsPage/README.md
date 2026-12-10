Developer » Debug views (milestone 12): the references near you, drawn in the world with CommonFramework's debug draw, through walls. Two sections: which references, then what to draw of them. The damage readout is a page of its own (`DamagePage`).

- **Which references**, first, as a list page's filters are:
  - **Kinds**, a dropdown: All but statics (at first), Actors, Items, Doors and containers, Activators and furniture, Statics, All.
  - **Within**, a slider over 2, 5, 10, 25 and 50 m (10 m at first).
  - Both are settings kept in the config, so the next session has them. They are never amber: Reset does not touch them, and their help lines have the defaults.
  - Left out whatever the kinds: the player, a disabled or deleted reference, one with no 3D loaded, and the editor markers.
- **Draw**, three switches (`CheatRow`): **Reference bounds**, a box round each, its base's object bounds turned and scaled with it (a sphere where the base has none); **Reference axes**, its orientation at its origin, half its box's largest side long; **Reference names**, its name and form ID as a label above it ("Raider Waster · FF001B2F"), a nameless one its base's record type and form ID ("STAT 0001F3A2 · 0010C4D1"), fixed in the world and smaller with distance. The names say "Reference" so they read alone on the front page and in Favorites.
- **Colors:** bounds and names take a color per kind, which the switches' help lines name; the axes are red, green and blue.
- **How many:** the nearest 200 at most. When more are in range, the help line says so: "Drawing the nearest 200 of 412."
- **The overlay off:** the framework's debug overlay can be turned off in the config or by its controller binding, and the mod leaves it so. While it is off, the help line says so: "The debug overlay is off: its binding or bDebugDrawEnabled turns it on."
- The switches are temporary: on while the mod holds them, listed on the front page with Turn off, turned off by Reset and a load, kept on by a checkpoint loaded from the panel. Each has the favorite star; Kinds and Within have none.
- **Flat Fallout 4:** the debug draw is VR only, so every row is disabled, and the help line says why: "Not available on flat Fallout 4: the world views draw in VR only."
- Not here: the collision view (CollisionVisualizerF4VR), a Markers kind and the world views on flat are in the backlog; the skeleton is a view on the target (milestone 19).
