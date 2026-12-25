World » Objects: everything of the load order that can stand in the world, placed where the player points, its box shown there first. For a modder trying a piece of furniture, a workbench, a container or a light of their mod without building it.

- **At the top**, scrolling with the list, under the folding filters heading (`SectionHeader`), "Fallout4.esm · Furniture": **From** (`SourcePicker`), All plugins, then each plugin with objects in load order; and **Type**: All, Furniture (at first), Containers, Activators (terminals too), Doors, Lights, Flora, Movable statics, Statics. Each option has its count.
- **Statics** are tens of thousands, so they are listed for one plugin or a search alone. Statics with All plugins says so: "Choose a plugin in From, or search". With Type All and All plugins they are left out the same way.
- **Left out:** the editor's markers, and what has no model, as a trigger; a light is listed without one.
- **Rows**: the editor ID, which tells a mod's objects apart, the name the player sees muted beside **Place**, and the star. The help line has the name, the form ID and the plugin. With Type All, in folding sections by type.
- **Search**: by the words of an editor ID or a name, or a form ID.
- **Place** has the player point (`TargetBar`'s Pointing), with a preview:
  - The object's box, by its record's bounds, stands where the ray meets the world, on the ground there as an actor would, with an arrow out of its front, in `accent`: the way its sitter looks for a seat, the side one uses for any other. Its front is toward the player at first.
  - The hand's thumbstick turns it, the further the faster, and is kept from the game meanwhile; on flat the mouse's wheel does, 15 degrees a notch.
  - The trigger, or a click, places it as the box stood; B, or a right click, stops. Beside it: "The trigger places it, the stick turns it, B stops".
  - Nothing is in the world until the press.
- A placed object is in the player's save from then on, as a spawned NPC is. It is on the front page's Spawned this session, with Remove.
