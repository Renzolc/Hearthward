# Hearthward 0.1.0: first-wave lairs, in-game test plan

Setup: load a save outdoors in the wilderness, not in a town. The Powers menu should list all four lairs:
- Sanctuary of Mara's Mercy
- Bastion of Stone
- Daedric Pocket Lair
- Dwemer Field Station

The retired "Test Lair (M0)" power is removed automatically. If an old test dome was standing in your save, it's removed on load and its plants come back.

Top-down plans of all four layouts are in `docs/plans/`. In each plan you stand at the green triangle, facing up.

## For each lair
1. **Summon.** Face an open, fairly flat spot and use the power.
   - The lair forms around you: the hearth is in front, the bed behind, and the stations on both sides.
   - You get "Kindled Haven: warmth surrounds you" and SMI shows Warm.
2. **Grass and plants.** Only the ground under the shelter should be cleared, about 6.5 m from the centre.
   - Trees, bushes and grass just outside the dome stay.
   - Screenshot: a top-down or high third-person view of the cleared floor next to untouched grass.
3. **Barrier.** Hostiles stop about 10 m from the centre (3 m outside the dome) and their arrows and spells die at the dome. If you hit a hostile from inside, the ward breaks (Hearth Broken, 3 minutes).
4. **Hearth and Automaton.** Activate the little Dwemer spider ("Cook").
   - You should get a beep line and the normal cooking menu, with Campfire, CACO and Gourmet recipes listed.
   - You can also use the spit directly.
5. **Stations.** Try each station:
   - tanning rack and grindstone (all four lairs);
   - Restoration: alchemy;
   - Alteration: enchanting;
   - Conjuration: enchanting and alchemy;
   - Dwemer: armor workbench and smelter (scaled down).
   - Note any station that faces the wrong way or that you can't get into.
6. **Lair Storage.**
   - Put something in the chest, dismiss the lair (use the power again), then summon a different lair. The same chest comes back with your items.
   - Save, reload and check again.
7. **Sleep buff.** Sleep 6 or more hours in the lair's bed. You should get:
   - Restoration: Mara's Mercy (Health regen +25%, Restoration +10%, Resist Disease +25%)
   - Alteration: Stoneward Repose (+40 armor, Alteration -10% cost)
   - Conjuration: Oblivion's Pact (Conjuration +25% power, -10% cost)
   - Dwemer: Tonal Attunement (Smithing +10%, Stamina regen +20%)

   Each buff lasts 24 game hours, and a new one replaces the old. Sleeping less than 6 hours shows how long you slept.
8. **Dismiss and save safety.**
   - Dismiss removes every piece, puts the plants and grass back, and stows the chest.
   - Save while a lair stands, reload, then dismiss: everything should still clean up.
9. **Upkeep.** Walk more than 7 m away and wait a few hours. You lose about 2% of max Magicka per game hour, never below 25%. Inside the lair, upkeep stops.

## Screenshot-worthy
- Restoration: candle ring, Mara shrine, planters and the bed under the necro dome at dusk.
- Alteration: blue crystals and rune stones behind the stone wall arc, and the enchanter glowing.
- Conjuration: the sigil stone floating above the necromantic altar, with braziers lit.
- Dwemer: lanterns, the boiler venting steam, the gear assembly, and the smelter on the raised Dwemer floor.

## If something looks wrong
Send `Documents/My Games/Skyrim Special Edition/SKSE/Renzo-Hearthward.log`. Each summon logs:
- the centre and heading;
- how many pieces were placed and how many are missing;
- the chest's new cell.

Pieces sit on the land height under each piece, so steep slopes can leave gaps. Summon on flat ground for the first test.
