The help line: the foot of every page, Mods Config FO4 VR's help line (`DescriptionArea`), with an action's result before the help.

- `footer-height`, 72 px, under a `rule`, the width of the panel. No buttons: Turn off and the recent actions are on the front page. Nothing in it is pressable.
- Format, as Mods Config: "Name: help". The name and colon in `green`, the help in `green-muted`. Two lines at `t-body`; help that needs a third line is drawn at `t-detail`; past three lines it ends in an ellipsis.
- **What it shows**, first that applies:
  1. **The row under the ray**, a disabled row too: its name, then its result if it has one (below), then its help. The help holds what a row does not show: the default ("(Default: 20)"), a maximum ("185 of 245"), how many are in the inventory, the plugin, why the row is disabled ("Needs DLCCoast.esm, which is not loaded."), a perk's requirement and text.
  2. **The ray off the rows**: the last result, under its row's name, so what an action did stays readable after the ray moves on.
  3. **Nothing done yet**: what the line is for.
- Hold the row's help while the ray is anywhere over the rows, the gaps between them included, and switch only when the ray leaves the list or the open popup. Without that it flickers as the ray sweeps.
- **A result** is what an action did: "Added 25. 31 in the inventory." It comes first, after its mark, as Mods Config's `ButtonRow` has it:
  - **Done:** the info mark, then the result in `green`.
  - **Refused**, unsafe for the target: the hollow `amber` triangle, then the reason in `amber`: "Not killed: Preston Garvey is quest-critical."
  - **Failed:** the filled `red` triangle, and the whole line in `red`: "Not added: DLCCoast.esm is not loaded."
  - A result stays with its row until the row runs again or the page is left. The front page's Recent keeps those of its three.
- A value's change has no result: the row shows it.

The consumer provides the row under the ray with its help and result, and the last result of the session.
