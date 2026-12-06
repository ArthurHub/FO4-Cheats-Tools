Developer » Damage (milestone 12): the damage readout, and the last hits, dealt and taken.

- **Damage readout**, a switch (`CheatRow`): while on, a hit you deal shows its damage and the limb where it lands, for 2 seconds ("34", "head"), with CommonFramework's debug draw, in VR. Every hit, dealt and taken, goes under Last hits. Temporary: listed on the front page with Turn off, turned off by Reset and a load, kept on by a checkpoint loaded from the panel; it has the favorite star.
- **Last hits:** a read-only table (`InspectList`'s `prop-row` lines), newest first, the last 20 of the session: who was hit and where ("Raider Waster, head", "You, left arm"), then the damage to health of the total, what was resisted and the share blocked where any ("34 of 41 · 7 resisted · 25% blocked"). A hit that carries no hit data says "no hit data". A load empties it.
- **Flat Fallout 4:** the readout lists its hits; nothing shows where they land, and the help line says so.
- Milestone 19 narrows the readout to the hits on the target, here.
