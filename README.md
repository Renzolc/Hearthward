# Renzo-Hearthward

Summoned shelters and camps for Skyrim SE/AE (1.7.104, Address Library). Inspired by Tentapalooza.

**Status: 0.3.0, shaped ground and the lair builder.** Four lesser powers raise furnished, themed lairs. All four are granted while testing (`bGiveTestPowers=1`); quest unlocks come later.

**0.3.0:**
- **Ground shaping** (technique learned from SkyBuild, Nexus 196275; no SkyBuild code is used). The ground under the floor is cut and filled to sit just under it and blended back over a ring around it (`fTerrainRampUnits`). The LAND height grid, the rendered landscape quads and the havok heightfield are all edited in memory, each only after Hearthward has checked that its reading of that copy matches the others. Grass is re-registered without the blades under the floor and with the blades on the ring moved onto the new ground, so Community Shaders' grass copy follows.
- **Full restore on pack-up:** pieces, flora, grass, heights, normals, render vertices and collision are put back. Nothing is written to the plugin or to the save. A cell that unloads, a crash, a reload or an uninstall all bring back the game's own ground. The co-save keeps only the shape of the standing lair, so the ground is shaped again when its cells load.
- **Locked:** every piece is a static copy or furniture, and each one's collision is switched to keyframed once it has 3D. Nothing can be pushed, knocked over or picked up (`bLockObjects`).
- **Force-field dome back:** Tentapalooza's `Ruse\necrosphere.nif` sphere, referenced by path. It is sized to each floor with its equator on the floor edge, and tinted per lair: Restoration gold/white, Alteration pale blue, Conjuration violet, Dwemer bronze.
- **Furniture rules:**
  - Every lair has storage, a bed, a hearth with cooking, and a centre shrine.
  - Mage lairs get alchemy or enchanting only: Restoration alchemy, Alteration enchanting and alchemy, Conjuration enchanting.
  - The Dwemer lair has the workbench, grindstone and smelter.
- **Centre shrine:** a real Divine or Wintersun shrine, on the centre pedestal or standing on the floor in its place. It defaults to your Wintersun deity when it can be read, else the lair's own (Mara, Kynareth, Azura, Zenithar). The choice is kept per lair. The gold prompt is handled by Renzo-Firmament Disable Shrine Cost.
- **Lair builder:** a Hearthfire-style crafting station in every lair, disguised as a theme object (Mara's Ledger, Runecarver's Table, Summoning Table, Engineer's Schematic Table). Its free recipes switch the crafting stations, extra furnishings and decor, extra lights, follower beds (0 to 3) and the centre shrine (9 Divines, plus 32 Wintersun deities when Wintersun is installed). Choices are kept per lair in the co-save.

| Lair | Floor | Core | Builder options |
|---|---|---|---|
| Sanctuary of Mara's Mercy (Restoration) | Snow Elf waygate dais | Canopy bed and nightstands, centre shrine (Mara), Lair Storage, campfire with spit, cooking table (kettle, pot), Mara's Ledger | Alchemy lab; planter and gold candles; 3 extra lights; 3 follower beds |
| Bastion of Stone (Alteration) | Nordic platform, square | Bed on furs, centre shrine (Kynareth) on a pelt, Lair Storage, fire pit with spit, cooking table, Runecarver's Table | Enchanter and alchemy lab; rune obelisks and standing stones, barrel, firewood, candles; 2 lights; 3 follower beds |
| Daedric Pocket Lair (Conjuration) | Apocrypha slab, round | Dunmer double bed and nightstand, centre shrine (Azura), Lair Storage, hearth with spit, cooking table, Summoning Table | Enchanter; sigil stone, candelabra, skull, urn; 2 lights; 3 follower beds |
| Dwemer Field Station (Dwemer) | Dwemer platform, rectangle | Dwemer double bed, centre shrine (Zenithar), Lair Storage, bowl hearth with spit, cooking table, Engineer's Schematic Table | Workbench, grindstone, smelter; shelf, lantern, incense; 2 lights; 3 follower beds |

**0.2.1:** The Conjuration lair's Shrine of Azura uses Wintersun's visible statue idol (`WSN_Altar_Daedra_Azura_Activator_Idol`) instead of the bare ruins-altar activator, which only showed an empty stone frame. The wooden Dunmer shelf in that lair, the Restoration linen wardrobe, and the Dwemer shelves are turned so their fronts face the walkable floor (they had been placed with bed-style `in_yaw`, which put the back panel toward the room).

**Every lair also has:**
- the shared, persistent **Lair Storage** chest, which takes each lair's own chest model;
- the **True Barrier**: hostiles are held 3 m outside the dome, projectiles are stopped, and the Sanctuary Pact applies;
- flora cleared and grass removed **only under the footprint**, all restored on pack-up;
- SMI **Kindled Haven** warmth;
- a sleep blessing for 6 hours inside (24 game hours).

**Placement:**
- You arrive at the entrance; the lair is built in front of you.
- The floor edge sits at the median ground height and the ground is shaped to it.
- If more than `fMaxEarthworkUnits` of earth would have to move, the lair refuses to rise. With `bShapeTerrain=0`, the 0.2 rule (`fMaxUnevenUnits`) applies instead.

A standing lair costs a small Magicka upkeep while you're away.

No Papyrus scripts, no MCM, no new hotkeys. Settings: `SKSE/Plugins/Renzo-Hearthward.ini`. Log: `Documents/My Games/Skyrim Special Edition/SKSE/Renzo-Hearthward.log`.

## Requirements
SKSE 2.2+, Address Library for SKSE Plugins, Dawnguard and Dragonborn (both are in every SE/AE install). Tentapalooza's assets for the dome's `Ruse\\necrosphere.nif` (without it the dome is invisible; the barrier still works). Optional: Survival Mode Improved (warmth) and Wintersun (32 more centre-shrine deities).

## Build
1. `./build.sh` (Linux: clang-cl + lld-link + xwin sysroot + prebuilt vcpkg deps).
2. `python3 tools/iddb_check.py build/Renzo-Hearthward.dll <versionlib-1-7-104-0.bin> <CommonLibSSE-NG>` (strict 1.7.104 Address Library check).
3. Layouts live in `tools/layouts.py`. It checks overlaps, floor levels and reachability, and writes:
   - `src/Layouts.h`;
   - `esp/generated.json`;
   - `tools/sizes.json`;
   - with `--plans`, the plans in `docs/plans/`.
4. `python3 esp/build_esp.py esp/Renzo-Hearthward.esp`.
5. `python3 tools/verify_ids.py <Data>` checks every layout form against the real masters.
6. `tools/package.sh` makes the Vortex archive in `dist/`.

See `docs/test-plan.md` for the in-game checklist.
