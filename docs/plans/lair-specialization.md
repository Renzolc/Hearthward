# Lair and camp specialization (design proposal, not built yet)

Status: proposal for Alex, 2026-12-02. It replaces the two fixed Destruction and Illusion lairs (not built). Nothing
here is implemented. 0.17.0 and 0.18.0 (batches 1 and 2) are built and deployed; batch 3 is on hold, see the end.

Alex's brief, 21:29 to 21:34 EST: "unlock a lair and build it into specific types thru progression. Each lair is
saved and unique, same thing with camps. That way you can build multiple lairs and there's a progression system.
That way if you wanted to make like a permanent base you could or you could have temporary bases. The more permanent
ones would be huge big bases and stuff like that."

## 1. What changes, in one paragraph

Today Hearthward has seven fixed sites. There are four lairs (Restoration, Alteration, Conjuration, Dwemer), one
standing at a time, and three camp kinds (War, Roost, Caravan), plus the Hunter's Camp. Each fixed site has one
ledger keyed by its name. The new model is a list of **site instances** that you own. Each one starts as a
**generic** lair or camp. You **specialize** it into a **type** (a school or a camp style) through progression,
then grow it through ranks and tiers. Each instance is either a **temporary base**, which is compact and packs into
a kit, or a **permanent base**, which is anchored in the world and can grow into a large compound in stages. Every
instance has its own name, rank, buffs, upkeep, ledger, quests, cosmetics, trophies, companion and raids. The seven
current sites become seven instances of their types, so nothing is lost.

## 2. Progression

### 2.1 Unlocks
- **Generic lair:** the existing "Raise Lair" power, from the first lair tome or quest as today. Raising it at a new
  spot creates a new generic lair instance, called "Unnamed lair" until you name it at its board. A generic lair has
  the shared base layout (floor, hearth, bed, storage), a plain dome, and rank 0 with no school buffs.
- **Generic camp:** the Field Manual bundle (the Hunter's Camp recipe at a tanning rack) gives a generic camp kit.
  Pitching it creates a generic camp instance with a bedroll, fire and chest.
- **Site slots** (how many instances you own at once). These are account-wide **Hearth Renown** milestones. Renown
  is the sum of all your instances' points, so every site you grow helps you unlock the next.

  | Renown | Lair slots | Camp slots | Permanent bases (of those) |
  |---|---|---|---|
  | 0 | 1 | 1 | 0 |
  | 150 | 2 | 2 | 1 |
  | 400 | 3 | 3 | 1 |
  | 800 | 4 | 4 | 2 |
  | 1400 | 5 | 5 | 3 |

  INI caps: `iMaxLairs` (5), `iMaxCamps` (5), `iMaxPermanent` (3). Only **one temporary lair stands at a time**, as
  today, because of the dome, the terrain edit and the navmesh budget. Permanent bases can all stand at once, but
  only the one you are near is loaded in full (see 5.4).

### 2.2 Specialization (choosing a type)
A generic instance at rank I can be specialized at its board ("Dedicate this lair..."). The choice is permanent for
that instance. You can still own several instances of the same type, and each one is unique. Each type needs an
unlock:

| Type | Mode | Unlock (any one) | Theme |
|---|---|---|---|
| Restoration: Sanctuary | lair | Restoration 30, or the Fevered Pilgrim quest | the current Sanctuary of Mara's Mercy |
| Alteration: Bastion | lair | Alteration 30, or a Transmute Mineral Ore tome | the current Bastion of Stone |
| Conjuration: Pocket Lair | lair | Conjuration 50 (the current tome) | the current Daedric Pocket Lair |
| Destruction: Elemental Forgecamp | lair | Destruction 30 plus a Fire, Frost and Shock Salts offering | new: three elemental braziers, a forge that tempers with fire or frost, an elemental ward dome; buffs to Destruction cost and elemental resistance |
| Illusion: Hidden Camp | lair | Illusion 30, or the Sneak 40 alternative | new: a veiled dome, and enemies outside 20 m can't spot the site or you while you are inside it (stealth detection reduced); buffs to Illusion, Sneak and Muffle |
| Dwemer: Field Station | lair | Dawnguard or a Dwemer ruin cleared (the current rule) | the current Dwemer Field Station |
| War Camp | camp | 25 bandit/Forsworn kills (the current recipe) | the current War Camp |
| Night Roost | camp | Vampire, or Alchemy 30 (the current recipe) | the current Night Roost |
| Nomad's Caravan | camp | Speech 25 and a horse (the current recipe) | the current Nomad's Caravan |
| Hunter's Camp | camp | the Field Manual (the current camp) | kept as is, plus a new instance wrapper |

All five magic schools then have a lair type. Destruction and Illusion each get a full data block, the same as the
other four: 12 upgrades in tiers I-V, 5 quests plus the follow-up, uniques and a trophy, a study station
(Destruction: "Ember Codex"; Illusion: "Mirror of Veils"), a companion, raids, dreams and companion lines.

### 2.3 Ranks, tiers and rewards
- Per instance, the same as today: points from offerings and kills, ranks I-V at 10/35/80/150/260, 12 upgrades, the
  rank rested buff, quests, and provisions.
- **Mode tiers.** Temporary bases stop at tier III upgrades plus the rank V capstone. Permanent bases unlock the
  **compound stages** in 4.2. These are the big Hearthfire-style builds, and they cost materials as well as rank.
- **Account rewards from Renown:** new slots (the table above), cosmetic sets (banners, dome colours), new trophy
  display types, and at 1400 Renown the "Warden of Hearths" title with a +10% Speech bonus for selling at your own
  bases only (rested-only, one effect).

## 3. Instances: identity, state, ledger, save

### 3.1 Naming and identity
- Each instance has a stable id (`uint32`, counting up and never reused), a type, a mode, a name, and a home anchor
  (worldspace and position). Permanent bases are also tied to a cell. The name is set at the board with "Name this
  site", using the vanilla text entry through the existing SKSE Menu Framework page, and defaults to the type plus
  the hold name, e.g. "Bastion of Stone (the Reach)".
- The Site Ledgers page gets one card per instance, grouped by type, with a filter. It shows the instance's name,
  type, mode, rank and comfort, whether it is standing, its buffs, quests, upgrades, trophies and last raid.

### 3.2 Per-instance state
Every field that `State` in `src/Sites.cpp` holds today moves into the instance:
- points, upgrade mask, the six quests, the trail, provision days, stations, comfort and upkeep days;
- bounty, cosmetics, raid state, trophies, dreams, companion and visitor.

New fields: id, type, mode, name, anchor, compound stage mask, kit contents (temporary bases), and the last place it
was pitched.

### 3.3 Quests per instance
Each instance runs its own copy of its type's quest line. The journal mirror needs one QUST per running entry.
Without writing records at run time, there is a pool of 8 journal QUSTs per type slot, reused (an instance borrows
one while one of its entries is running). The ledger page always shows every instance's entries. The journal shows
the entries of the instance you last visited. Duplicate unique foes are allowed, each with its own trail.

### 3.4 Co-save HWS2 (the HWS1 v4 schema)
A new record, `HWS2`:
- a header: version, instance count, next id, Renown, unlocked types and slots;
- one block per instance: id, type key (string), mode, name (len + bytes), anchor (ws FormID, x/y/z, heading), then
  the full per-instance state (the v3 site layout plus the new fields), compound stages, and the kit;
- a globals block: trophy credits, and the journal QUST loan table.

HWS1 (v1-v3) is still read (see 3.5). Saves write only HWS2.

### 3.5 Migration of the fixed sites and old saves
- When a save with HWS1 loads, each fixed site that has any progress (points, mask or stages) becomes one instance of
  its type. It keeps the same name (its title), all of its state, and mode "temporary". The War, Roost and Caravan
  camps become camp instances. The Hunter's Camp becomes an instance whose progress stays in `HWK1/HWK2`, under an
  instance id.
- Each migrated instance takes a slot even above the cap, so nobody loses a site. The slot table only limits new ones.
- The lair options (`HWO1`), ground edits (`HWG1`/`HWE1`/`HWOR`) and camp records (`HWC1`) are per lair index or
  camp kind today. They get an instance-id key. Old records attach to the migrated instance of that index or kind.
- The fixed ESP records stay: boards, stations, rank spells and quests. Each migrated instance points at its type's
  record block, so no FormID changes and no "missing record" warnings.

## 4. Two modes: temporary and permanent

### 4.1 Temporary bases (compact)
- Summon and dismiss as today. A lair is raised by the power, and its dome, terrain blend and runtime navmesh are
  rebuilt where it stands. A camp is pitched from its kit.
- **The kit keeps what you built.** Upgrades are part of the instance, not the spot. Packing up and re-pitching
  elsewhere keeps all 12 upgrades, the cosmetics and the trophies. Storage goes with it, as the camp chest and Lair
  Storage do today.
- **Wear instead of loss:** each re-pitch to a new spot more than 2 km away costs 10 comfort. Upgrades are never
  lost, and nothing the player built is destroyed. This is a soft cost, and the tend actions or a night's sleep fix
  it.
- **Limits:** a footprint radius of 12 m for lairs and 9 m for camps (the current disks). At most 12 upgrades plus 2
  cosmetic slots plus 5 trophies. One standing temporary lair, and each camp instance stands on its own.
- **Navmesh:** rebuilt on raise from the type's layout, as 0.16.4 does (src/NavmeshBridge.cpp). Followers and
  raiders path up the stairs.

### 4.2 Permanent bases (anchored, can grow huge)
- **Founding:** at rank III of a temporary instance, "Found a permanent base here" at its board converts that
  instance in place. A new instance can't start permanent. Founding uses one permanent slot and needs a placement
  check (4.3).
- **Persistence:** the pieces become persistent refs in the cell, with the same new-inode-free approach as the site
  chests: persistent REFRs created at run time, saved by the engine. They stay when you leave. There is no dismiss.
  "Abandon" only exists as a confirmed board action, and it keeps the instance in the ledger as "abandoned".
- **Compound stages (Hearthfire-style)**, each built at the board for materials and gold plus a rank:

  | Stage | Rank | Adds | Radius |
  |---|---|---|---|
  | Hearth | III | the converted base, a low palisade | 15 m |
  | Hall | IV | a main hall (vanilla Hearthfire-style modular pieces, or the type's own pieces), workshop row | 25 m |
  | Wings | IV | two wings: barracks or quarters and a library or forge, depending on type | 35 m |
  | Walls | V | a full wall ring with a gate and 2 watchtowers (vanilla fort/Nordic/Dwemer/Daedric wall kits per type) | 45 m |
  | Keep | V + 800 Renown | a keep or tower with a roof terrace, banners, staff quarters (batch 3 hired staff live here) | 60 m |

- Type themes for the big pieces:
  - Sanctuary: temple and Imperial kit.
  - Bastion: Nordic stone.
  - Pocket Lair: Daedric ruins.
  - Forgecamp: Dwemer, plus braziers and forges.
  - Hidden Camp: Forsworn and Nordic, with veils.
  - Field Station: Dwemer.
  - War: Imperial or Stormcloak fort.
  - Roost: Nordic ruins.
  - Caravan: market stalls and wagons.

### 4.3 Placement rules (permanent, and large temporary)
Tools reuse the 0.16.x terrain and ground code (src/Ground.cpp, src/Terrain.cpp) plus the layout checks in
`tools/sites_layout.py`.
- **Flat area:** sample the land height on a 4 m grid over the stage's radius. Slope must be ≤ 12° (p90), and the
  height spread ≤ 3 m for Hearth/Hall, ≤ 6 m for Walls/Keep, where terraces take up the rest. If the check fails, the
  board offers the nearest passing spot within 150 m.
- **Cell borders:** the compound's disk must lie in one 4096-unit exterior cell, plus a 256-unit margin. Walls/Keep
  (60 m = 4200 units) may span at most 2x2 cells, and only on a grid aligned to the cell corner so that LOD and
  navmesh edges stay clean.
- **Roads and others:** reject within 20 m of a road navmesh/edge (vanilla road statics within the disk), within 40 m
  of a vanilla location's center marker, map markers, quest-alias refs, doors to interiors, water deeper than 0.5 m,
  and other Hearthward instances (60 m between bases).
- **Owned land:** no founding inside towns, cities, or cells with an owner faction.

### 4.4 Performance budget
- Per base: ≤ 250 refs for Walls, ≤ 400 for Keep (vanilla Hearthfire houses are ~300-500). Lights: ≤ 8 shadowed or
  ≤ 16 unshadowed in the loaded radius. Actors: ≤ 6 (companion, staff, visitor, pets). Raids are capped at 4
  attackers.
- Only the base you are within 300 m of runs ticks (raids, life, lights). Others are bookkeeping only, at once per
  game hour.
- **LOD / occlusion:** the big pieces use vanilla meshes, which already have object LOD. Run-time refs get no
  distant LOD, so the compound pops in at the uGrids edge. Mitigations:
  - (a) "Far Keep" option: a single large proxy static (the keep or towers) placed as a persistent ref, which stays
    loaded in the worldspace's persistent cell, so the silhouette shows at distance;
  - (b) a documented DynDOLOD pass for players who want full LOD (we ship no LOD files);
  - (c) roof and wall pieces get occlusion planes only if vanilla's kits have them; we add none.

### 4.5 Navmesh at scale
- Temporary: the 0.16.4 runtime navmesh per raise, as today.
- Permanent: built once per stage from the stage's layout with the same Recast port. The result is cached per
  instance in the co-save (compressed tiles), and re-applied on cell load instead of rebuilt. Walls/Keep are built as
  tiles (32 m) so a 60 m compound is 4-9 tiles. The build gates for each type and stage are the existing
  nifcheck/walkcheck/navcheck tools.
- **Interiors:** the Hall and Keep get a separate interior cell per type, as a load door on the hall. That needs one
  CELL per type in the ESP, which is shared by every instance of that type with per-instance furniture placed by the
  DLL on entry. Only one interior per type can be "dressed" at a time, which is fine because you can only be in one.
  Navmesh for those cells is pre-built in the ESP (static NAVM), with no run-time build.

## 5. How batch 1 and 2 features hook into instances
Every feature already reads per-site state through `g_s[i]`. The refactor replaces the index with an instance
pointer.

| Feature | Per instance | Notes |
|---|---|---|
| 1 study XP | station per type; rank and comfort of the instance | Destruction and Illusion get study stations |
| 2 bounties | War Camp instances (each has its board) | one contract per instance |
| 8 ledger page | one card per instance, grouped by type | filter: standing / all |
| 9 upkeep | comfort per instance; decay only on established instances | permanent bases decay at half rate |
| 15 day/night | the dome/lights of the standing lair; Night Roost type buff | Hidden Camp: veil thickens at night |
| 16 cosmetics | per instance | permanent bases get more slots per stage |
| 3 raids | per instance cooldown; themed by type | permanent Walls stage: attackers meet the gate first |
| 4 companion life | one companion per instance (type's companion base) | staff (batch 3) live at permanent bases |
| 7 trophies | 5 slots per instance; Keep stage adds 5 | one shared Trophy Wall spell |
| 12 dreams | per instance; type's dream set | permanent bases: a cache can also be a cellar door |

## 6. Rested buffs: still non-stacking
Yes. Today only one Hearthward after-sleep buff exists at a time (`Bundles::ClearSleepBuff`, the lair blessing
replaces a camp buff). Instances keep that rule: you are "rested at" exactly one instance, the last one you slept at,
and only that instance's rank, upgrade and quest spells are on. Several instances of the same type share that type's
SPEL records, so two Bastions can never stack, and switching instances just re-sets the magnitudes, as the Night
Roost and trophy wall already do. The trophy wall stays one shared spell.

## 7. Layout and navmesh reuse per type
- One layout per type and mode (the temporary layout = today's lair/camp layouts; the compound stages add layers).
  All instances of a type share the layout data. Per-instance differences are only the upgrade mask, cosmetics,
  trophies and stage.
- Destruction and Illusion each need a new temporary layout, plus stages. They reuse the shared raised platform at
  Sanctuary height with themed stairs (0.16.3), the dome, and the navmesh path. Gates are nifcheck, walkcheck and
  navcheck (12-14 checks per lair as for the four lairs).
- Navmesh: the temporary layout is built at raise time (no change). Compound stages are built per instance and
  cached (4.5).

## 8. Effort (rough) and plan
| Step | Content | Size |
|---|---|---|
| A | Instance core: the instance list, slots/Renown, specialization menu, naming, HWS2 save, HWS1 migration, ledger page cards | large (~1.5-2x the 0.17.0 batch) |
| B | Lair and camp records keyed by instance (options, ground, camps), multiple camp instances | medium |
| C | Destruction (Forgecamp) and Illusion (Hidden Camp) types: data blocks, layouts, platform/stairs, dome looks, the stealth field, gates | large (two lairs, like 0.10-0.16 for one lair each but with the tooling in place) |
| D | Permanent mode: founding, persistent refs, Hearth/Hall stages, placement check | large |
| E | Walls/Keep stages, tiled cached navmesh, interiors (one CELL per type), Far Keep proxy | very large |

Suggested order: A + B (0.19.0), C (0.20.0), D (0.21.0), E (0.22.0+). Each step ships under the same deploy rules
and gets its own in-game test pass.

## 9. Impact on batch 3
Batch 3 is #5 seasons, #6 rank V portal stones, #10 hired staff, #11 site recipes, #13 pets and mounts, #14 visitors.
- **Affected, hold:**
  - #6 portal stones link "fully upgraded sites", which become instances.
  - #10 staff belong at permanent bases (Keep quarters).
  - #13 pets and mounts (per-lair pet, camp horse) and #14 visitors are per site.
  - Built now against the seven fixed sites, all four would need rework and another save migration.
- **Unaffected, could go ahead:**
  - #5 seasons is global.
  - #11 site recipes are per type, so they work for any instance.
  - Both can ship before or with step A.

Recommendation: hold batch 3 and do step A first (the instance core and migration). Then build #6, #10, #13 and #14
on instances, with #5 and #11 alongside if Alex wants them sooner.
