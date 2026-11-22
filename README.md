# Renzo-Hearthward

Summoned shelters and camps for Skyrim SE/AE (1.7.104, Address Library). Inspired by Tentapalooza.

**Status: 0.1.0, first-wave lairs.** Four lesser powers raise furnished, themed lairs. All four are granted while testing (`bGiveTestPowers=1`); quest unlocks come later.

| Lair | Stations and decor | Sleep buff (6 h in its bed, 24 game h) |
|---|---|---|
| Sanctuary of Mara's Mercy (Restoration) | Alchemy lab, Mara shrine, candle ring, planters | Mara's Mercy |
| Bastion of Stone (Alteration) | Enchanter, rune stones, blue crystals, stone wall arc | Stoneward Repose |
| Daedric Pocket Lair (Conjuration) | Enchanter and alchemy lab, necromantic altar with a floating sigil stone, braziers | Oblivion's Pact |
| Dwemer Field Station (Dwemer) | Armor workbench and smelter, raised Dwemer floor, lanterns, steam boiler | Tonal Attunement |

**Every lair also gets:**
- a double bed;
- the shared, persistent **Lair Storage** chest;
- the **Everburning Hearth** (a vanilla cooking spit with `CraftingCookpot`, so every recipe mod shows);
- the **Hearth Automaton**, which opens the normal cooking menu (you still cook by hand);
- a tanning rack, a grindstone, firewood and water;
- the **True Barrier** (hostiles held 3 m outside the dome, projectiles stopped, and the Sanctuary Pact);
- grass and flora cleared **only under the footprint**;
- SMI **Kindled Haven** warmth.

Each lair's dome is fitted to its layout (7 m each for the first wave), and an ini `[Lair:<Id>]` section can override it. A standing lair costs a small Magicka upkeep while you're away.

**Meshes:**
- Everything is a vanilla, Dawnguard or Dragonborn form, placed by reference; no meshes are shipped.
- The dome uses `ruse\necrosphere.nif` from Tentapalooza if it's installed. Without Tentapalooza it's invisible, and the barrier works anyway.

No Papyrus scripts, no MCM, no new hotkeys. Settings: `SKSE/Plugins/Renzo-Hearthward.ini`. Log: `Documents/My Games/Skyrim Special Edition/SKSE/Renzo-Hearthward.log`.

## Requirements
SKSE 2.2+, Address Library for SKSE Plugins, Dawnguard and Dragonborn (both are in every SE/AE install). Optional: Survival Mode Improved (warmth) and Tentapalooza (the dome visual).

## Build
`./build.sh` (Linux: clang-cl + lld-link + xwin sysroot + prebuilt vcpkg deps), then
`python3 tools/iddb_check.py build/Renzo-Hearthward.dll <versionlib-1-7-104-0.bin> <CommonLibSSE-NG>` (strict 1.7.104 Address Library check)
and `python3 esp/build_esp.py esp/Renzo-Hearthward.esp`. Layouts live in `tools/layouts.py`, which generates `src/Layouts.h` and the plans in `docs/plans/`. `tools/package.sh` makes the Vortex archive in `dist/`.

See `docs/first-wave-test-plan.md` for the in-game checklist (the M0 plan is kept in `docs/M0-test-plan.md`).
