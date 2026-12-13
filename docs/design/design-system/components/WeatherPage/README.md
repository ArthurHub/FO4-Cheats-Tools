World » Weather: the weather now and how a set weather is held, then every weather of the load order by kind, each with Set.

- **Weather**, a plain section of three rows:
  - **Now:** the weather the game shows, read-only; its plugin is in the help line.
  - **Hold the weather:** a switch, an override. While it is on, the weather set last stays: the game does not change it. Amber while on and listed on the front page; turning it off releases the weather to the game.
  - **Blend in:** a switch for how Set changes the weather: on, a transition, as the game changes weather; off, at once.
- **The weathers** fold by kind, each with its count (`SectionHeader`): Clear, Rain, Fog, Storm, Cloudy, Other. No filter: the kinds are the sections, as the perks fold by SPECIAL. A row per weather with **Set** and the star, the weather showing tagged **Now**. The area list's search finds a weather by its editor ID. One button per row: holding and blending are the switches above, not more buttons.
- A weather's kind is the first that fits: a Storm where its editor ID says "storm" (the radstorms, NAC's thunderstorm), as no data marks one; a Fog where its day fog ends within 15,000 units, as no flag marks one (CommonwealthFoggy is flagged cloudy); then the game's classification, rainy as Rain, cloudy, pleasant as Clear; and Other for none, as the snow flag of the Glowing Sea's weathers.
- Weathers have no names in the game data, so rows show their editor IDs, which Fallout 4 VR keeps (checked in the game).
