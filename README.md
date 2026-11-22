# Renzo-Hearthward

Summoned shelters and camps for Skyrim SE/AE (1.7.104, Address Library). Inspired by Tentapalooza.

**Status: 0.2.1, themed lairs.** Four lesser powers raise furnished, themed lairs. All four are granted while testing (`bGiveTestPowers=1`); quest unlocks come later.

**0.2.1:** The Conjuration lair's Shrine of Azura uses Wintersun's visible statue idol (`WSN_Altar_Daedra_Azura_Activator_Idol`) instead of the bare ruins-altar activator, which only showed an empty stone frame. The wooden Dunmer shelf in that lair, the Restoration linen wardrobe, and the Dwemer shelves are turned so their fronts face the walkable floor (they had been placed with bed-style `in_yaw`, which put the back panel toward the room).

Each lair is a small room built on a real stone floor (a vanilla or DLC platform, levelled on the ground), with its own footprint, layout, light colour, clutter and barrier dome:

| Lair | Floor and shape | Shrines | Theme pieces | Sleep blessing (6 h inside, 24 game h) |
|---|---|---|---|---|
| Sanctuary of Mara's Mercy (Restoration) | Pale Snow Elf waygate dais, hexagonal, stepped | Mara (centre), Arkay, Stendarr | Canopy bed on the dais, gold candles, linen wardrobe, herb planter and baskets, alchemy lab | Mara's Mercy |
| Bastion of Stone (Alteration) | Nordic platform, square, ringed by blue rune stones | Kynareth, Julianos, Magnus (Wintersun) | Central fire pit, bed on furs, horn candles, arcane enchanter and alchemy lab | Stoneward Repose |
| Daedric Pocket Lair (Conjuration) | Apocrypha slab, round | Azura, Mannimarco (both Wintersun) | Necromantic ritual altar with a floating sigil stone, Dunmer bed and furniture, skulls, dark candelabra, alchemy lab | Oblivion's Pact |
| Dwemer Field Station (Dwemer) | Dwemer platform, long rectangle | Zenithar, Julianos (on Dwemer pedestals) | Dwemer bed, shelves, table and chairs, a bronze-bowl hearth, incense burner, floor lanterns | Tonal Attunement |

**Every lair also has:**
- a sleeping nook (bed, nightstand or shelves, light);
- a hearth corner: the eternal hearth with the cooking spit (`CraftingCookpot`, so every recipe mod shows), firewood, a pot on a table and water;
- a work area: tanning rack and grindstone together;
- the shared, persistent **Lair Storage** chest, which takes each lair's own chest model;
- the **True Barrier**: hostiles are held 3 m outside the dome, projectiles are stopped, and the Sanctuary Pact applies;
- grass and flora cleared **only under the footprint**;
- SMI **Kindled Haven** warmth.

**Shrines:** the Divine shrines are the vanilla shrine activators, so Wintersun worship works on them as it does in the world. Magnus, Azura and Mannimarco are Wintersun's own shrine activators (Azura is the statue idol, not the bare altar), looked up at runtime from `Wintersun - Faiths of Skyrim.esp`. Without Wintersun those three are skipped (logged), and nothing else changes.

**Placement:**
- You arrive at the entrance; the lair is built in front of you.
- The floor is levelled so no part of it is below the ground, and its edge sinks into the terrain on slopes.
- If the ground is too uneven (the floor edge would stand more than `fMaxUnevenUnits` above the lowest ground), the lair refuses to rise.

**Dome:** Hearthward's own mesh and texture, shaped to each lair's floor outline, tinted per lair (warm gold, pale blue, violet, bronze). Its rim sits on the floor edge. Nothing from Tentapalooza is used or needed.

A standing lair costs a small Magicka upkeep while you're away.

No Papyrus scripts, no MCM, no new hotkeys. Settings: `SKSE/Plugins/Renzo-Hearthward.ini`. Log: `Documents/My Games/Skyrim Special Edition/SKSE/Renzo-Hearthward.log`.

## Requirements
SKSE 2.2+, Address Library for SKSE Plugins, Dawnguard and Dragonborn (both are in every SE/AE install). Optional: Survival Mode Improved (warmth) and Wintersun (three extra shrines).

## Build
1. `./build.sh` (Linux: clang-cl + lld-link + xwin sysroot + prebuilt vcpkg deps).
2. `python3 tools/iddb_check.py build/Renzo-Hearthward.dll <versionlib-1-7-104-0.bin> <CommonLibSSE-NG>` (strict 1.7.104 Address Library check).
3. Layouts live in `tools/layouts.py`. It checks overlaps, floor levels and reachability, and writes:
   - `src/Layouts.h`;
   - `esp/generated.json`;
   - `tools/sizes.json`;
   - with `--plans`, the plans in `docs/plans/`.
4. `tools/dome.py` writes the dome meshes and texture into `assets/`.
5. `python3 esp/build_esp.py esp/Renzo-Hearthward.esp`.
6. `python3 tools/verify_ids.py <Data>` checks every layout form against the real masters.
7. `tools/package.sh` makes the Vortex archive in `dist/`.

See `docs/test-plan.md` for the in-game checklist.
