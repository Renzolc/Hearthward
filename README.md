# Renzo-Hearthward

Summoned shelters and camps for Skyrim SE/AE (1.7.104, Address Library). Inspired by Tentapalooza.

**Status: 0.7.1 (Camping XP for sleeping in a lair or camp; camp bundles: Hunter's Camp, War Camp, Night Roost, Nomad's Caravan and the Menu Framework page).** Four lesser powers raise furnished, themed lairs. Each power is earned in play (below); `bGiveTestPowers=1` still hands out all four for testing.

**0.7.1: Campfire Camping experience.** Sleeping in a standing lair or any camp bundle calls Campfire's own `AdvanceCampingSkill()`, the same award as a Campfire tent (same progress, level-up and perk-point handling, including Survival Skills' shared perk pool). Once per game day, sharing Campfire's `_Camp_LastSleptDay` gate with tents; any day other than the last slept one counts, so it keeps working after a month rolls over. Any length of sleep counts, as with tents. `bCampingXP` in `[Survival]` and on the SKSE Menu Framework page; does nothing without Campfire.

**0.7.0 (passes 1-3): camp bundles and a settings page.**
- **Hunter's Camp bundle.** Crafted at any tanning rack (Leather 4, Leather Strips 6, Wolf Pelt 2, Firewood 4, Iron Ingot 1; Archery 25). Drop it from your inventory and the camp sets itself up in front of you on levelled, cleared ground: a hide lean-to (Campfire's, or a vanilla stockade lean-to without Campfire) with a fur bedroll on a bear pelt, Campfire's interactive fire with a cook pot hung over it and a stump seat, a tanning rack, a meat-drying frame with a pelt on it, firewood and a chopping block, an archery target, two follower bedrolls and the camp kit. Use the camp kit (a sack by the entrance) and choose Pack Up: every piece goes, the ground, grass and anything cleared come back, and the bundle returns to your pack. No barrier, no power.
- **Drying rack:** hang up to 10 pieces of raw meat (Survival Mode's raw-meat list plus the vanilla meats); after 8 game hours they are Hunter's Jerky (10 Health, 15 Stamina; a medium meal in Survival Mode). Packing up early gives the raw meat back.
- **Faster skinning:** with Simple Hunting Overhaul, skinning times are halved while you're in the camp (restored when you leave, pack up or load).
- **Hunter's Rest:** sleep 6+ hours in the camp for bows +10% damage and Stamina regen +15% for 24 game hours (one Hearthward after-sleep buff at a time).
- **War Camp bundle.** Crafted at any tanning rack (Leather 6, Linen Wrap 6, Iron Ingot 6, Steel Ingot 4, Firewood 6; Smithing 30 and the Steel Smithing perk). A large Imperial command tent (the snow version in snowy weather, or a Nord tent with `iWarTentStyle=1`) with a hay cot on a low plank frame, an anvil, grindstone and armour workbench, a weapon rack, the fire, a training dummy, two follower bedrolls and the camp kit.
  - **Weapon rack:** store anything in it; the first three weapons are laid out on the arms crate beside it (display copies you can't pick up). Packing up gives everything in the rack back, tempering and enchantments included.
  - **Training dummy:** melee hits give a little One-Handed or Two-Handed experience and shield bashes a little Block (`fDummyXP`, nothing above skill `iDummyMaxSkill` 50, at most `iDummyHitsPerHour` 40 rewarded hits per game hour).
  - **Tent:** inside it the cold is kept out like in a lair (same warmth backend and top-up). **Drilled:** sleep 6+ hours in the camp for +5% one- and two-handed damage and +10% block for 24 game hours.
  - If a tent or the Hunter's lean-to faces the wrong way, `fWarTentYaw` / `fHunterLeanToYaw` (or the Menu Framework page) turn it for the next set-up.
- **Night Roost bundle (vampires only).** Crafted at any tanning rack (Leather 4, Linen Wrap 6, Iron Ingot 2, Bone Meal 4, Vampire Dust 2, Firewood 4; Alchemy 30; the recipe only shows while you are a vampire). A closed leather tent (Campfire's; a vanilla Imperial tent without Campfire) with dark hangings at its mouth, a Dawnguard coffin, a blood chalice on a small altar, an alchemy table and a dim red light; no fire.
  - **Sun shelter:** inside the tent the sun can't hurt you (vanilla, Dawnguard and Better Vampires sun weakness and Better Vampires' burning); it all comes back the moment you step out (`bRoostSunShelter`).
  - **Blood chalice:** with a Vial of Blood, activate it to drink the vial; it feeds you the same way the vial does (vanilla or Better Vampires).
  - **Night's Repose:** sleep 6+ hours in the coffin for Magicka regen +25% at night (8 pm to 6 am) and Illusion +10% for 24 game hours. `fRoostTentYaw` turns the tent and everything in it.
- **Nomad's Caravan bundle.** Crafted at any tanning rack (Leather 6, Linen Wrap 8, Iron Ingot 4, Firewood 10, Wheat 5; Speech 25; the recipe only shows while you own a living horse). A vendor cart, a hide lean-to with a bedroll, a small fire with a cook pot, a lantern, a hitching post and a trunk that keeps its contents from camp to camp.
  - **Travel:** with your horse at the hitching post (within 40 m), use the post, pick a carriage stop or your map marker and confirm. It costs horse feed (1 wheat, carrot or apple per 6 cells, at least 1), packs the camp up and fast travels you there; the usual travel time passes.
  - **On arrival:** Survival Mode exhaustion for the hours on the road, or Road-Weary (Stamina regen -10%, carry weight -10 for 4 hours) without Survival. Each horse rests 24 game hours between trips.
  - Not in combat or near enemies, mounted, over-encumbered or in beast form. `bSummonHorseToPost=1` calls a nearby horse to the post; `bAnyFoodAsFeed=1` takes any raw vegetable or fruit.
- **Uninstalling with camps standing:** `bPrepareUninstall=1` and a load packs up every camp (cleared objects, grass and ground put back), gives back the weapon rack's and the caravan trunk's contents and any meat on the drying rack, lifts the Night Roost sun shelter, and removes camp buffs and Road-Weary. Wait a few seconds, save, then remove the mod.
- **"Hearthward" in SKSE Menu Framework:** Lairs, Camp Bundles and Status pages; Save to INI writes the values back into `Renzo-Hearthward.ini` (comments kept), Reload from INI reads it again. New `[Bundles]` INI section.

**0.6.1:** Sanctuary polish from in-game testing. The rugs lie flush (the dark round rugs by the bed are wholly on the raised dais, the entrance rug wholly on the entrance level; the layout check now refuses any rug or floor piece across a step edge). The entrance braziers have a visible fire and a warm light each. The hearth's embers are centred in the fire ring.

**0.6.0:**
- **Clearing, take three.** Everything pre-existing inside the whole dome perimeter (the larger of the dome radius and the footprint, + `fObjectClearMarginUnits`) is hidden while the lair stands and put back exactly on pack-up: fallen logs and trunks (any size), rocks, stumps, trees, bushes, plants and - new, `bClearLooseItems=1` - pre-placed loose world items (books, misc clutter, ingredients, potions, weapons, armour, soul gems, notes, carryable lights). Persistent-flagged trees/logs/stumps from mods are now cleared too (0.5.1 skipped them as "persistent", which is why the log stayed). Still left alone: actors, the player, doors, containers, quest objects and alias refs, the player's own drops (made at run time), player-owned and enable-parented refs, scripted furniture/activators, markers, and landscape-scale pieces judged by model path (mountains, cliffs, roads, glaciers, rock walls, waterfalls...) or non-woody size over `fMaxClearObjectUnits`.
- **Hard rule: a lair never touches its own refs.** Every ref a lair places (dome, floor, furniture, decor, shrine, lights, hearth, beds, the Lair Storage chest) goes into an explicit owned set (co-save `HWOR`), built before the clearing runs and excluded absolutely, across save/load and re-summons. A self-test runs after each clearing, on dismiss and on every load ("Clear self-test (...): ... 0 lair-owned refs in the cleared list - OK"); anything owned found in a cleared list is taken out and enabled again (logged as an error). Host unit test: `tests/run_tests.sh`. Clearing still runs once per raise, before any piece is placed.
- **Sanctuary of Mara's Mercy refurnished.** Kettle and cooking pot gone from the cooking table (a candle and a silver bowl instead). New, all vanilla statics: a Statue of Mara in the back-left corner flanked by two tall Imperial candelabras, the Temple of Mara offering bowl on the back step, a round rug at the foot of the entrance steps and two small rugs either side of the bed, two small braziers with low flames at the entrance, two flower planters on the front step, a low shelf with candles and a bowl, an end table with a candle by the herb planter (the herb planter is now always there), and two extra soft lights (entrance and front step). All placed by `tools/layouts.py` with its overlap, floor-level and reach checks; paths, bed, shrine, chests and stations stay usable.
- **The dome keeps the rain and snow out** (`bDomeBlocksWeather=1`). While you stand inside a standing dome the engine's precipitation particles are hidden; they come back the moment you step out, the lair goes, or the setting is off. Visual only: rain sound, cloudy sky, fog, lighting and the wet look stay. Nothing is written to the weather or the save.
- **Shrines unlocked by blessings** (`bGateShrinesByBlessing=1`). A deity's centre shrine appears at the lair builder only after you have received that deity's blessing at least once. Counts: an active "Blessing of <deity>" effect (vanilla altars and Wintersun shrines), a Wintersun "Follower of <deity>" spell, and Wintersun's Mara prayer record (`WSN_Effect_Global_MaraLastPrayed`). Seen once, remembered for good (co-save `HWB1`). One global per deity (`HW_Blessed_<deity>`) gates each shrine recipe. Blessings that expired before 0.6.0 cannot be seen: pray once more at that shrine. The lair's default shrine is unaffected.

**0.5.1:**
- **No more placement refusals.** With the ground levelled since 0.5.0 (confirmed in game), a lair always rises outdoors. The settlement check ("There's no room to raise a lair here") is off by default (`bBlockInSettlements=0`), and the steep/uneven-ground refusals ("too steep" / "too uneven", `fMaxEarthworkUnits`, `fMaxUnevenUnits`) only apply with the new `bRefuseUnevenGround=1` (default 0). Interiors are still refused, and so are the hostiles-nearby, Hearth Broken and re-summon cooldown rules.
- **Everything in the way is cleared.** On raise, every placed object whose bounds would intersect the lair (footprint + `fFootprintMarginMeters` + `fObjectClearMarginUnits`, between just under the floor and the dome top) is disabled: statics, movable statics, trees, flora, furniture and activators - fallen logs, rocks, stumps, bushes, fences, clutter. The test is the object's own rotated bounding box, so a long log lying across the edge counts. Left alone: actors, the player, doors, containers, items, anything made at run time (the player's drops, other lairs' pieces), persistent/quest/alias refs, enable-parented refs, the player's own refs, scripted furniture/activators, trigger volumes, markers, and anything bigger than `fMaxClearObjectUnits` (cliffs, mountains, roads). Each disabled ref and each skipped one is logged ("Clear: ..."). Exactly those refs are re-enabled on pack-up; refs whose cell isn't loaded then are kept in the co-save and re-enabled when it loads. `bClearObjects=0` goes back to the 0.3.2 flora/clutter rule (`bClearFlora`).
- **Uninstalling:** set `bPrepareUninstall=1`, load the save: the standing lair is packed up and the cleared objects, grass and ground are put back (no new lairs while it is on). Wait a few seconds, save, then remove the mod.

**0.5.0: the ground under a lair is levelled with SkyBuild's terrain code**
- Hearthward now includes **SkyBuild**'s terrain subsystem (by Sokco, Nexus 196275, GPL-3.0-or-later; `src/skybuild/`). Hearthward's own 0.3.x ground shaping and grass detour, which never took visible effect on this setup, are no longer used.
- **Raise:** the footprint (the floor outline's furthest point + 16 units) becomes a flat disk 6 units under the lowest floor surface, blended back to the original ground over `fTerrainRampUnits` (384). SkyBuild replaces each touched cell's landscape with its own native meshes (the cell's own landscape material and textures), builds matching havok collision (MOPP), lowers the LAND height grid to a recovery envelope so nothing falls through, and hides the original landscape and its collision. The level is queued and builds over a few frames (a few chunks per frame; collision one chunk per frame).
- **Grass:** cleared inside the footprint + margin through SkyBuild's persistent grass mask (its own `AddGroup` hook, works with grass caches, NGIO and Community Shaders' grass), and grass on the ramp follows the new surface. **Clutter:** trees, plants, rocks and clutter are still disabled and restored by Hearthward as before.
- **Pack-up** removes this lair's stroke from every edited cell. Loaded cells are rebuilt; cells left with no edits are given back to the game's own landscape, LAND heights and collision exactly. The grass mask is cleared again.
- **Save/load:** the edited cells (SkyBuild's TRRN record) and the grass mask (GCLR) are in Hearthward's co-save, with the lair's stroke and footprint (HWG1). Edited cells are rebuilt whenever they stream in, after a load, fast travel or a cell change. A lair raised by 0.4.x, or saved before its level finished, is levelled on the first load.
- **Not done: navmesh.** SkyBuild's navmesh rebuild (about 18k lines, Recast) is not ported; NPCs and followers path over the original navmesh, which is close to the levelled ground for the slopes `fMaxEarthworkUnits` allows.
- Limits: up to 64 edited cells at once (SkyBuild's limit; a lair touches 1 to 4); one level or restore runs at a time (they queue). Uninstalling with a lair standing leaves the game's own ground (nothing is written to the plugin).
- **License:** because SkyBuild's code is included, Renzo-Hearthward as a whole is now **GPL-3.0-or-later** (`LICENSE`, `COPYRIGHT.md`). Hearthward's own files stay available under MIT as well (`LICENSE-MIT`). The archive carries the licenses and `SOURCE.txt` in `SKSE/Plugins/Renzo-Hearthward-licenses/`.

**0.4.0: earning the powers** (plan: `docs/plans/power-unlocks.md`)

| Lair | How you learn its power |
|---|---|
| Sanctuary of Mara's Mercy | Finish **The Book of Love** (Temple of Mara, Riften): T02 stage 200 |
| Bastion of Stone | Finish Tolfdir's **Alteration Ritual Spell** (College of Winterhold): MGRitual05 stage 200 |
| Dwemer Field Station | Finish **Lost to the Ages** (Dawnguard), any ending: DLC1LD stage 255 |
| Daedric Pocket Lair | Read **Spell Tome: Daedric Pocket Lair**: about a 3% drop from slain necromancers; court wizards (Farengar, Sybille Stentor, Wylandriah, Madena, Wuunferth, Calcelmo) and Phinis Gestor stock it from their next restock once your Conjuration is 50 |

- The quests are read at run time (Dawnguard is looked up, not a master), on every load and whenever one of them changes stage, so quests finished before updating unlock on the first load. Unlocking shows "You can now raise the ... (Lesser power learned)".
- **Existing saves:** once per save, powers held without having earned them (the free test powers of earlier builds) are taken back (`bRelockUnearnedPowers=1`). A lair that is standing keeps its power until you pack it up with it; the Lair Storage chest is never touched. Set `bRelockUnearnedPowers=0` to keep them.
- The tome (900 gold) is a vanilla-style Conjuration spell tome. The vendor list is added to the merchant chests by the DLL (no container overrides); its chance-none global stays at 100 until your base Conjuration is 50 and goes back to 100 once you know the power. The drop never repeats while you carry a tome or know the power.
- INI `[Unlocks]`: `bRelockUnearnedPowers`, `fTomeDropChance`, `fTomeVendorSkill`, `bUnlockDwemerWithoutDawnguard`, `bForceUnlock<Lair>`.
- No new dialogue, quests or quest markers; nothing for DBVO to voice. The esp still has Skyrim.esm as its only master.


**0.3.3:**
- **The hearth is Campfire's interactive campfire.** With Campfire (Campfire.esm) loaded, each lair's hearth (the Restoration and Conjuration campfire, the Alteration fire pit, the Dwemer brazier bowl) is Campfire's own `_Camp_Campfire`, the furniture a player-built campfire is, placed from its base object so Campfire's `CampCampfire` script sets it up exactly as for a fire you build: add fuel, light it, the Campfire menu, sitting and the cooking-pot spot. It starts unlit like any new Campfire fire. The cooking spit stays. The fire is keyframed like every other piece, its age-out is switched off, and if it ever disappears while the lair stands a new one is put back. Pack-up calls Campfire's own take-down (which removes its fuel, light, embers, steam, sit spots and markers), then makes sure the fire is gone. Campfire.esm is looked up at run time and is **not** a master; without it the old static hearth and flames are used.

**0.3.2 (fixes after the in-game test of 0.3.1):**
- **Grass is removed when it loads, not edited afterwards.** 0.3.1's log showed the edits and refreshes ran (70 groups, 318 blades) but the grass stayed: with Grass Cache files, NGIO and Community Shaders' Grass Optimizations, what is drawn is built from a group's data when it is created, so later edits never show. The AddGroup detour now drops every blade inside the floor and the inner half of the blend ring from the instance data before the group is created, and raising or packing up a lair unloads and reloads the grass of the cells it touches through the game's own grass task (cache or generation). Cells that stream in later are filtered too; pack-up reloads them unfiltered. Log: "Grass: filter on ...", then "Grass: N groups created since the reload, M with blades cut, K blades removed".
- **Trees, plants, rocks, boulders, bushes and clutter are cleared.** 0.3.1 searched around the freshly placed dome and found nothing ("flora 0"). The loaded cells' own reference lists are walked now: trees, flora, and statics whose model is a rock, boulder, plant, bush, stump, log or clutter, within the footprint plus margin, are disabled. Persistent, quest, owned, scripted and enable-parented refs are left alone, and so is anything far bigger than the footprint (cliffs, mountains; logged). The list is kept in the co-save and everything is re-enabled on pack-up, or when a save without a standing lair loads. Log: "Clear: disabled N refs" / "Clear: restored N refs".
- **The visible ground follows the shaping.** 0.3.1 matched the landscape mesh in world space and found 0 of 289 vertices on this setup, so only heights and collision were shaped. The mesh is now matched by its own 17x17 grid and a constant height offset.

**0.3.1 (fixes after the first in-game test of 0.3.0):**
- **Ground actually shapes now.** LAND heights in memory are relative to a per-cell base (the float at LoadedLandData+0x49C0 that the engine's own height lookup adds). 0.3.0 compared the raw values with `GetLandHeight`, decided every quad disagreed and left all of them alone ("shaped 0 quads"). Heights are now read and written as base + value; when the stored base and `GetLandHeight` disagree, the offset `GetLandHeight` implies is used if it is consistent across the quad. Quads that still cannot be read are logged once, not every second.
- **Grass actually disappears now.** Re-registering a group gave it a new index, while Community Shaders kept drawing its copy of the old one. Groups are now edited in place at the same index (blades under the floor sunk out of sight, ring blades moved onto the new ground) and the shape is asked to add that same group again; a detour on the native `AddGroup` (1.7.104 ID 76323, prologue byte-checked before patching) answers that call with the existing index, so Community Shaders recaptures the edited group where it already is. Pack-up copies the original instances back the same way.
- **Builders are Hearthfire carpenter's workbenches.** Mara's Ledger, Runecarver's Table, Summoning Table and Engineer's Schematic Table use the Hearthfire workbench mesh (`_BYOH\Furniture\CraftingWorkbench01.nif`) and its furniture data, stand on the floor (no table), are keyframed like every other piece and carry only Hearthward's builder keyword, so they open the 49 Hearthward recipes and nothing else. 0.3.0 had copied the alchemy/enchanting stations' keywords (`isAlchemy`, `WICraftingAlchemy`...), which opened the alchemy menu, and set a tabletop mesh on a table, which floated.
- **Vivid dome colours.** The sphere's own texture is pure blue, so 0.3.0's tint multiplied out to the same blue. The dome now uses Hearthward's own procedural near-white field texture (`textures\Renzo\Hearthward\DomeField.dds`, generated by `tools/art/dome_texture.py`) and hides the sphere's blue inner shell on our dome only: Restoration gold, Alteration icy cyan, Conjuration violet, Dwemer bronze-orange (`docs/plans/dome-tints.png`).
- Raise a lair again after updating: lairs standing from 0.3.0 keep their old builder position until packed up.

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
- the ground levelled (0.5.0, SkyBuild terrain port), flora cleared and grass removed **only under the footprint**, all restored on pack-up;
- SMI **Kindled Haven** warmth;
- a sleep blessing for 6 hours inside (24 game hours).

**Placement:**
- You arrive at the entrance; the lair is built in front of you.
- The floor edge sits at the median ground height and the ground is levelled to it (0.5.0: SkyBuild's native terrain, render and collision).
- Lairs always rise outdoors (0.5.1). With `bRefuseUnevenGround=1`, a lair refuses where more than `fMaxEarthworkUnits` of earth would move (or, with `bShapeTerrain=0`, where `fMaxUnevenUnits` is exceeded); with `bBlockInSettlements=1`, inside cities, towns and homes.

A standing lair costs a small Magicka upkeep while you're away.

No Papyrus scripts, no MCM, no new hotkeys. Settings: `SKSE/Plugins/Renzo-Hearthward.ini`. Log: `Documents/My Games/Skyrim Special Edition/SKSE/Renzo-Hearthward.log`.

## Credits and license
- **SkyBuild** by Sokco (Nexus 196275, https://github.com/Sokco/SkyBuild): the terrain levelling, collision, grass clearing and load recovery are SkyBuild's code, ported in `src/skybuild/` (GPL-3.0-or-later). Thank you, Sokco.
- MC33++ (MIT, David E. Vega M.), MinHook (BSD-2-Clause, Tsuda Kageyu), CommonLibSSE-NG. See `THIRD_PARTY_NOTICES.md` and `CREDITS.md`.
- Renzo-Hearthward (C) 2026 Renzo, GPL-3.0-or-later (`COPYRIGHT.md`). Source: https://github.com/Renzolc/Renzo-Hearthward

## Requirements
SKSE 2.2+, Address Library for SKSE Plugins, Dawnguard and Dragonborn (both are in every SE/AE install). Tentapalooza's assets for the dome's `Ruse\\necrosphere.nif` (without it the dome is invisible; the barrier still works). Optional: Survival Mode Improved (warmth) and Wintersun (32 more centre-shrine deities).

## Build
1. `./build.sh` (Linux: clang-cl + lld-link + xwin sysroot + the vcpkg packages in `vcpkg.json`). In the source download, `external/CommonLibSSE-NG` is the exact CommonLibSSE-NG source used and is picked up automatically.
2. `python3 tools/iddb_check.py build/Renzo-Hearthward.dll <versionlib-1-7-104-0.bin> <CommonLibSSE-NG>` (strict 1.7.104 Address Library check).
3. Layouts live in `tools/layouts.py`. It checks overlaps, floor levels and reachability, and writes:
   - `src/Layouts.h`;
   - `esp/generated.json`;
   - `tools/sizes.json`;
   - with `--plans`, the plans in `docs/plans/`.
4. `python3 esp/build_esp.py esp/Renzo-Hearthward.esp`.
5. `python3 tools/verify_ids.py <Data>` checks every layout form against the real masters.
6. `tools/package.sh` makes the Vortex archive in `dist/`, with `LICENSE.txt`, `README.txt` and the complete source (`Source/`, from `tools/source_tree.sh`) at its root.

See `docs/test-plan.md` for the in-game checklist.
