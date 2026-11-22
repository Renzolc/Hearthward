# Hearthward 0.2.0: in-game test plan

Setup: load a save outdoors in the wilderness, not in a town. The Powers menu lists the four lairs. The plans are in `docs/plans/`:
- `<Lair>.png` is the top-down plan. You stand at the green triangle, facing up. The coloured line is the dome rim, red is where hostiles are held, and cyan is the area you can walk to.
- `<Lair>-3q.png` is a 3/4 view with the dome.

## For each lair
1. **Summon.** Face open, fairly flat ground and use the power. The lair is built in front of you, and you stand at its entrance.
   - The stone floor is level, with no gap under its edge. On a slope the downhill edge shows a bit of the platform wall and the uphill edge sinks into the ground.
   - On very uneven ground you get "The ground here is too uneven…" and nothing is placed.
2. **Dome.** The dome rim sits on the floor edge: no gap under it, and it isn't sunk into the ground. Colours:
   - Restoration: warm gold
   - Alteration: pale blue
   - Conjuration: violet
   - Dwemer: bronze

   The dome follows the floor shape: a hexagon, a square, a circle and a long rectangle.
3. **Layout.** Walk in from the entrance and check:
   - you can reach every station, bed, shrine and the chest;
   - nothing floats, sinks or sits inside another piece.
4. **Shrines.** Activate each one. You should get the normal shrine blessing, with Wintersun's worship prompt where it applies.

   | Lair | Shrines |
   |---|---|
   | Restoration | Mara, Arkay, Stendarr |
   | Alteration | Kynareth, Julianos, Magnus |
   | Conjuration | Azura, Mannimarco |
   | Dwemer | Zenithar, Julianos |
5. **Stations.**
   - Cooking spit, tanning rack and grindstone (all lairs).
   - Alchemy: Restoration, Alteration, Conjuration.
   - Enchanting: Alteration.
6. **Lair Storage.** Put something in the chest, dismiss, then summon another lair. It's the same chest, in that lair's style, with your items. Save, reload and check again.
7. **Sleep blessing (fixed in 0.2.0).** Sleep 6 or more hours anywhere inside the dome. You wake with the lair's blessing, and the log shows:
   - `Sleep start at <h> … -> counts for the blessing`;
   - `Sleep stop at <h>: slept <n> h (need 6.0) …`;
   - `Blessing applied: <name> … has it true, expires at <h>`.

   Sleeping less than 6 hours shows how long you slept. One blessing at a time, 24 game hours.
8. **Dismiss and save safety.** Dismiss removes every piece, puts plants and grass back and stows the chest. Save with a lair standing, reload (the chest keeps its lair model), then dismiss.
9. **Upkeep.** Walk away from the lair and wait a few hours: about 2% of max Magicka per game hour, never below 25%.

## Log lines to send if something looks wrong
`Documents/My Games/Skyrim Special Edition/SKSE/Renzo-Hearthward.log`:
- `Self-test: N/N layout pieces resolve … optional Wintersun shrines 3/3 - OK`
- `Summon <Lair>: centre … floor origin z … dome … rim z … (edge X above lowest ground, N probes) … placed N missing 0 optional skipped 0`
