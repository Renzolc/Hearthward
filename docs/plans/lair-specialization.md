# Lair and camp specialization (design proposal, not built yet)

> **0.27.0:** superseded by `camp-to-base.md`. Prebuilt lairs and dedicated-camp layouts are retired in milestone 3, styles become piece sets, and bases grow piece by piece. This file still describes how 0.19.0-0.26.x work.

Status: proposal for the user, 2026-12-02, revision 2. It replaces the two fixed Destruction and Illusion lairs (not
built). Nothing here is implemented. 0.17.0 and 0.18.0 (batches 1 and 2) are built and deployed. #5 seasons and #11
site recipes ship as 0.18.1. #6, #10, #13 and #14 are held until the user approves this design, see the end.

The user's brief, 21:29 to 21:34 EST: "unlock a lair and build it into specific types thru progression. Each lair is
saved and unique, same thing with camps. That way you can build multiple lairs and there's a progression system.
That way if you wanted to make like a permanent base you could or you could have temporary bases. The more permanent
ones would be huge big bases and stuff like that."

Later points from the user, covered in this revision:
- every site starts as a basic, neutral camp, and quests and rewards unlock the type choices;
- the magic upgrade path turns a camp into a lair (a lair is a later tier of a camp);
- all furniture, stations and decor are crafted Hearthfire-style at a builder workbench from gathered materials;
- permanent bases work as player homes, where a spouse, children and followers can live;
- temporary bases hold no residents.

See 2.1-2.4, 4.6 and 4.7.

## 1. What changes, in one paragraph

Today Hearthward has seven fixed sites. There are four lairs (Restoration, Alteration, Conjuration, Dwemer), one
standing at a time, and three camp kinds (War, Roost, Caravan), plus the Hunter's Camp. Each fixed site has one
ledger keyed by its name. The new model is a list of **site instances** that you own.
- **Every site starts as a basic, neutral camp:** a bedroll, a fire and a chest, with no buff and no ability.
- **Quests and rewards unlock the type choices.** Through progression you **specialize** the camp into a camp style
  (War, Roost, Caravan, Hunter) or, along the **magic path**, into a **lair** of a school. **A lair is a later tier
  of a camp**, not a separate thing.
- **Everything in a site is crafted Hearthfire-style** at its **builder workbench** from gathered materials (school
  reagents for the lair tiers).
- Each instance is either a **temporary base** (compact, packs into a kit, holds no residents) or a **permanent
  base**. A permanent base is anchored in the world, works as a **player home** (spouse, children, followers can
  live there) and can grow into a **large compound** in stages.
- Every instance has its own name, rank, buffs, upkeep, ledger, quests, crafted pieces, cosmetics, trophies,
  companion and raids.
- The seven current sites become seven instances at their current tier, so nothing is lost.

## 2. Progression

### 2.1 Tiers: neutral camp, specialized camp, lair

| Tier | What it is | Buffs / ability | How you get there |
|---|---|---|---|
| 0 Neutral camp | bedroll, fire, chest, the builder workbench | none (only the vanilla Well Rested) | pitch a Camp Kit (crafted at a tanning rack from leather, linen and firewood) |
| 1 Specialized camp | a camp style: War, Roost, Caravan, Hunter, or **Arcane** (the start of the magic path) | the style's sleep buff and rank I-V ledger | dedicate it at the workbench once the style's unlock quest is done (2.2) |
| 2 Lair (magic path) | an Arcane camp raised into a school lair: the raised platform, the dome, the school's stations | the school's rested buffs, rank I-V, lair ability (Sanctuary Pact, Hidden veil...) | at Arcane rank III, finish the school's **attunement quest** and craft the **lair heart** at the workbench from school reagents |
| 3 Permanent base | any tier 1 or 2 instance founded in place (4.2) | the same buffs; compound stages | rank III, a permanent slot and the placement check |

- Camps stay camps: the War, Roost, Caravan and Hunter styles never become lairs, they grow as camps and can become
  permanent bases.
- Lairs: Restoration (Sanctuary), Alteration (Bastion), Conjuration (Pocket Lair), **Destruction (Elemental
  Forgecamp)**, **Illusion (Hidden Camp)**, and the Dwemer Field Station (a tool-and-lore school: Smithing and
  Enchanting).
- The current "Raise Lair" powers become the summon for a lair-tier instance you own. They no longer create lairs out
  of nothing.

### 2.2 Unlocking the type choices (quests and rewards)
A type can only be chosen after its **unlock quest** is done once (account-wide). Each quest's reward is the
type's first **blueprint set** of workbench recipes (2.4).

| Type | Tier | Unlock quest (reward: blueprints) |
|---|---|---|
| War Camp | camp | "Muster": 25 bandit or Forsworn kills, then a war standard (the current recipe's condition, now a quest) |
| Night Roost | camp | "Blood Tithe": a vampire, or Alchemy 30 and a vampire dust offering |
| Nomad's Caravan | camp | "The Long Road": Speech 25, a horse, and three inns visited |
| Hunter's Camp | camp | the Field Manual (kept as is) |
| Arcane camp | camp (magic path) | "First Ward": cast 50 spells of any school while camping, then a soul gem offering |
| Restoration lair | lair | Arcane rank III + "Mara's Vigil" (the Fevered Pilgrim line) |
| Alteration lair | lair | Arcane rank III + "Stone Answers" (Alteration 30, a Transmute tome) |
| Conjuration lair | lair | Arcane rank III + "Sigil Oath" (Conjuration 50, the current tome) |
| Destruction lair | lair | Arcane rank III + "Three Flames" (Destruction 30, offer Fire, Frost and Shock Salts) |
| Illusion lair | lair | Arcane rank III + "Unseen" (Illusion 30 or Sneak 40, a night spent undetected in a bandit camp) |
| Dwemer lair | lair | Arcane rank III + "Tonal Key" (a Dwemer ruin cleared; the current Dawnguard rule) |

Destruction and Illusion each get a full data block, the same as the other lairs:
- 12 upgrades in tiers I-V, 5 quests plus the follow-up, a unique foe and a trophy;
- a study station (Destruction: "Ember Codex"; Illusion: "Mirror of Veils"), a companion, raids, dreams, lines;
- the Forgecamp: elemental braziers, a forge that tempers with fire or frost, an elemental ward dome;
- the Hidden Camp: a veiled dome, and enemies outside 20 m can't spot the site or you while you are inside it.

### 2.3 Site slots, ranks and rewards
- **Site slots** (how many instances you own) come from account-wide **Hearth Renown**: the sum of all your
  instances' points, so every site you grow helps you unlock the next.

  | Renown | Site slots (any tier) | Of which lairs | Permanent bases |
  |---|---|---|---|
  | 0 | 1 | 0 | 0 |
  | 100 | 2 | 1 | 0 |
  | 300 | 3 | 2 | 1 |
  | 700 | 5 | 3 | 2 |
  | 1300 | 7 | 5 | 3 |

  INI caps: `iMaxSites` (7), `iMaxLairs` (5), `iMaxPermanent` (3). Only **one temporary lair stands at a time**, as
  today, because of the dome, the terrain edit and the navmesh budget. Camps and permanent bases can all stand at
  once, but only the one you are near is loaded in full (4.4).
- **Per instance** it works as today: points from offerings and kills, ranks I-V at 10/35/80/150/260, upgrades,
  quests and provisions. Now every upgrade is a workbench recipe (2.4).
- **Mode tiers:** temporary bases stop at tier III upgrades plus the rank V capstone. Permanent bases unlock the
  **compound stages** (4.2).
- **Account rewards from Renown:** slots, the unlock quests' blueprint sets, cosmetic sets (banners, dome colours,
  trophy displays), and at 1300 Renown the "Warden of Hearths" title with a +10% Speech bonus for selling at your own
  bases (rested-only, one effect).

### 2.4 Crafting: the builder workbench (Hearthfire-style)
**Every** piece of a site is crafted, not bought from the board menu: furniture, stations, decor, upgrades, compound
stages and cosmetics. Today's lairs already have a Hearthfire-style builder (FURN 0x870-0x873, keyword
HW_LairBuilderKeyword, COBJ 0xB00-, tokens 0xA00-). The new design makes that the one way to build, for every
instance.
- **The bench:** each instance gets a builder workbench (a drafting table at tier 0; it takes the type's look once
  specialized). It uses one keyword, HW_SiteBuilderKeyword, and Hearthfire-style categories as recipe "tabs"
  (separate keywords): Structure, Furniture, Stations, Decor, Defence, Compound (permanent only).
- **Recipe structure:** COBJ records with:
  - components: gathered materials (logs from a woodcutter's axe or Campfire collectable wood, stone and clay from
    ore veins, iron fittings and nails, hides, linen and the type's school reagents);
  - conditions: the instance's type, tier, rank and stage, which the DLL mirrors into GLOBs for the bench you are
    using (the current builder already does this with 0x881-0x886);
  - output: a token MISC, which the DLL consumes and turns into the placed piece in the instance's layout slot.
- **School reagents for lair tiers:**

  | School | Reagents |
  |---|---|
  | Restoration | silver, salt piles, Mara amulets, healing potions |
  | Alteration | corundum, iron ore, filled petty soul gems |
  | Conjuration | void salts, daedra hearts, black soul gems for the capstone |
  | Destruction | fire, frost and shock salts |
  | Illusion | nightshade, deathbell, crystals |
  | Dwemer | Dwemer scrap, gears, oil |

  The lair heart itself (tier 1 to 2) costs 5 of the school's key reagent, a grand soul gem and 500 gold.
- **Ties to ranks:** each recipe has a minimum rank (I-V), as the 12 upgrades do today. Rank gates what the bench
  shows, and building a piece adds a few points (as offerings do).
- **Ties to upkeep:** crafted pieces need upkeep. Every 5 pieces raise the site's daily comfort decay by 0.5, and
  "Leave supplies" at the bench (firewood, food and 1 of the type's materials) restores it. Below comfort 50, the
  crafted stations work at half output (provisions wait, as in 0.17.0). Nothing breaks or is removed.
- **Ties to customization:** cosmetic recipes (banners, rugs, dome colours, trophy displays, wall and roof variants)
  are cheap and can be re-crafted to swap styles. Swapping refunds 50% of the old style's materials.
- **Temporary bases:** pieces go into the kit when you pack up (4.1). The bench shows a "kit space" counter.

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
  its type. It keeps the same name (its title), all of its state, and mode "temporary".
  - Each fixed lair becomes a **tier 2 (lair) instance** of its school, with the Arcane tier and that school's unlock
    quest marked done.
  - The War, Roost and Caravan camps become tier 1 camp instances, with their unlock quests marked done.
  - Upgrades you already own count as crafted (no materials are charged again).
  - A new game starts with no instances and a Camp Kit recipe; a migrated save also gets the kit recipe. The Hunter's Camp becomes an instance whose progress stays in `HWK1/HWK2`, under an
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
- **No residents:** a temporary base can't hold a spouse, children or a sent follower (4.6). The residents menu is
  hidden. Packing up (or dismissing a lair) **ejects** anyone placed there: their Hearthward alias is cleared, and they
  walk back to their previous home. Your active followers keep following as normal.

### 4.2 Permanent bases (anchored, can grow huge)
- **Founding:** at rank III of a temporary instance, "Found a permanent base here" at its board converts that
  instance in place. A new instance can't start permanent. Founding uses one permanent slot and needs a placement
  check (4.3).
- **Persistence:** the pieces become persistent refs in the cell (like the site
  chests: persistent REFRs created at run time and saved by the engine). They stay when you leave. There is no dismiss.
  "Abandon" only exists as a confirmed board action, and it keeps the instance in the ledger as "abandoned".
- **Compound stages (Hearthfire-style)**, each crafted at the builder workbench (2.4) from materials and gold, plus
  a rank:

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
  ≤ 16 unshadowed in the loaded radius. Actors: ≤ 6 Hearthward actors (companion, staff, visitor,
  pets), plus residents (4.6): a spouse, up to 6 children (the HearthfireMultiKid limit), and at most 3 sent
  followers. Raids are capped at 4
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

### 4.6 Permanent bases as player homes (residents)
A permanent base at the Hearth stage or above, with a crafted **bed** (and for children, a **child bed**), works as a
player home. Each permanent instance gets one pre-allocated **LCTN** record from a pool of 3 in the ESP (matching
`iMaxPermanent`). The location has `LocTypePlayerHouse` and `LocTypeDwelling`, and the base's persistent refs are tied
to it. Then vanilla checks ("is this a player house?"), steward and housecarl AI, and the child "home" packages all
see it as a home. A temporary base never gets a location.

How residents are moved: we **don't edit the vanilla marriage or adoption quests** (RelationshipMarriage,
RelationshipMarriageFIN, BYOHRelationshipAdoption). Mods change those quests and their aliases, and RDO,
HearthfireMultiKid and Hearthfire Extended (all installed) do. Instead:
- one Hearthward quest, `HW_Residents`, has ref aliases per permanent slot: Spouse, Child 1-6, Follower 1-3;
- each alias carries packages: sandbox in the base's location, sleep in the crafted bed or child bed, eat at the
  hearth, and for the spouse, the vanilla "home" daily income line through its normal topic;
- alias packages win over the actor's own packages while the alias is filled, and clearing the alias restores the
  actor's normal AI exactly. This is how vanilla Hearthfire stewards and Hearthfire Extended move people.

| Resident | How they move in | Conditions | Moving out |
|---|---|---|---|
| **Spouse** | at the workbench's **Residents** tab: "Ask my spouse to live here". It uses the vanilla spouse from `RelationshipMarriageFIN` (the LoveInterest alias, read at run time, not edited). The spouse keeps the vanilla shop/income and "home-cooked meal" lines because those come from their own faction and topics. | married (RelationshipMarriage stage done); base has a double bed | "Send home": clears the alias, so the spouse goes back to the vanilla home chosen at the wedding |
| **Children** | the vanilla adoption flow is unchanged (adopt at Honorhall or a Hearthfire house). Then "Bring the children here" moves them via the Child aliases. **Adopting directly at a Hearthward base** is an option: we register the base's location with Hearthfire Extended's home list if it is present (its documented home-registration hook, looked up at run time). Without it, a children's move is the only way, which avoids editing BYOHRelationshipAdoption. | a crafted child bed per child (Hearthfire child bed meshes), and the base flagged "eligible home" (Hearth stage + bed + child bed + a chest) | "Send home" returns them to their adoption home |
| **Followers** | "Send a follower to live here": works on any follower standing near you. It dismisses them through the vanilla dismiss path (DialogueFollower SetFollower/Dismiss, or the framework's own when it is detected, 4.7), then fills a Follower alias. | permanent base; one bed per follower | "Invite to follow" at the base, or the follower's own dialogue, recruits them normally; the alias is cleared on recruit |

- A spouse, children and followers at a Hearthward base count as "at home" for vanilla gifts and child events
  (playing, chores, the "I made this for you" gifts). Those come from the actor's own packages and dialogue, which
  still run inside the sandbox.
- Raids (3) skip bases with children inside the Walls, or only spawn outside the gate. Residents are protected: the
  alias sets them to "protected", never "essential", so mods that kill protected NPCs on purpose still can.
- Upkeep: each resident adds 0.25 daily comfort decay, and a fed hearth (the "Leave supplies" action) covers it.

### 4.7 Compatibility with the installed marriage, children and follower mods
These are read from the user's plugins.txt (read-only) on 2026-12-02. Every link is a soft dependency: runtime
`LookupForm` / `GetModIndex`, with no masters added, so the ESL flag stays the only flag.

| Mod | What it touches | Plan |
|---|---|---|
| Relationship Dialogue Overhaul (+ USSEP / CRF patches) | spouse, follower and housecarl dialogue; marriage topics | no conflict: we add no dialogue and edit no RelationshipMarriage* record. RDO's spouse lines keep working because the spouse is the same actor in a different package. |
| SkyrimNet (+ Kinship, Relationships) | AI dialogue, kinship and relationship tracking | no record conflict. Kinship can read the location's `LocTypePlayerHouse`, so the spouse and children count as "at home". We publish the base name in the location's FULL. |
| Horde (follower handling) | follower recruit/dismiss | if detected, "Send a follower to live here" calls its dismiss (looked up at run time) before filling our alias. Otherwise the vanilla DialogueFollower dismiss. Never both. |
| Quick Follower Commands, Dynamic Follower Banter, Interesting Follower Requirements, FFT, MKF Followers and Horses, Backpacks for Followers | follower commands, banter, requirements | no conflict: they act on followers while following. Residents aren't following. MKF horses stay where the follower was dismissed. |
| SeranaDialogAddon, Inigo, FloatingSwordFollower, Ella_follower, FDE Brelyna/Inigo | custom followers with their own quests | custom followers that use their own follow quest can't be safely dismissed by us. The Residents tab shows them only if they are in `CurrentFollowerFaction` and are not in an ignore list (Inigo and Serana by default: they use their own "wait at home" topics, and the doc tells players to use those). |
| Housecarls Pre-Thaneship | housecarls as early followers | normal followers here. A housecarl sent to live at a base works like any follower. |
| HearthfireMultiKid (+ LastName) | adoption limit raised to 6, last names | our Child aliases are sized to 6. We read the child list from BYOHRelationshipAdoption's aliases at run time (no edit). |
| Hearthfire Extended | more adoptable homes, steward options | the preferred hook for "adopt at a Hearthward base" (register our location at run time if it exposes the API; if not, use the "bring the children here" path). No record overlap. |
| RSChildren (+ AI overhaul, CRF, Populated Cities, Abandoned Abodes patches) | child appearance and AI | appearance is unaffected. RSChildren's AI packages are overridden only while the child is in our alias, then restored. |
| Children of the North Wind, CheekyKids | child NPC looks | no conflict |
| Dracos Hearthfire Homes - Lakeview, other house mods | house cells | no conflict: our LCTNs are new records. |
| Afterlife | the death flow | residents are protected, not essential, so Afterlife behaves as it does for other NPCs. |

Test plan for residents (step D): marry with RDO active; move the spouse in and out; check the RDO and SkyrimNet
lines; adopt with HearthfireMultiKid (2+ kids); move them; dismiss/recruit through Horde; check a custom follower stays
hidden; pack up a temporary base with a follower nearby (nobody moved).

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
| builder workbench | per instance; recipes gated by type, tier, rank and stage | replaces the board's upgrade buttons; the board keeps Tend, Customize (now: swap crafted styles), Trophy wall |
| residents | permanent instances only (4.6) | temporary: none; pack-up ejects |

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
| A | Instance core: the instance list, the neutral camp and Camp Kit, slots/Renown, unlock quests and tiers, naming, HWS2 save, HWS1 migration, ledger page cards | large (~1.5-2x the 0.17.0 batch) |
| A2 | Builder workbench for every instance: tabs, COBJ conditions (type/tier/rank/stage GLOBs), material and reagent costs, upkeep and customization ties, the lair heart | medium-large |
| B | Lair and camp records keyed by instance (options, ground, camps), multiple camp instances | medium |
| C | Destruction (Forgecamp) and Illusion (Hidden Camp) types: data blocks, layouts, platform/stairs, dome looks, the stealth field, gates | large (two lairs, like 0.10-0.16 for one lair each but with the tooling in place) |
| D | Permanent mode: founding, persistent refs, Hearth/Hall stages, placement check, LCTN pool, HW_Residents (spouse, children, followers), compatibility pass | large |
| E | Walls/Keep stages, tiled cached navmesh, interiors (one CELL per type), Far Keep proxy | very large |

Suggested order: A + A2 + B (0.19.0), C (0.20.0), D (0.21.0), E (0.22.0+). Each step ships under the same deploy rules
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
on instances, with #5 and #11 alongside if the user wants them sooner.

## 10. As built in 0.19.0 (the core)
What 0.19.0 ships, and where it differs from the plan above (the rest follows in 0.20.0-0.22.0):
- **Instances.** Every camp and lair you own is an instance with an id, a type (neutral, Hunter, War, Roost,
  Caravan, and the four existing lairs), a tier (0 neutral, 1 camp, 2 lair), a name and its own ledger State. The
  active instance of a type keeps its State in the fixed site slot, so all the ledger code is unchanged; the others
  keep theirs stashed and are swapped in when you pick them as you set up a camp or raise a lair (only while that
  type's site is down). The journal follows the swapped-in State: one QUST per type entry (no pool yet, 3.3).
- **Hunter's Camp:** a single instance. Its ledger stays in Bundles (`HWK1`), so a second Hunter's Camp is not offered.
- **Unlock quests (2.2):** four journal quests (stage 10 shown, 100 done). They reuse the old bundle recipe
  conditions instead of the new objectives in the table: Hunter "The Hunter's Way" Archery 25; War "Muster" Smithing 30
  and Steel Smithing; Roost "Blood Tithe" a vampire with Alchemy 30; Caravan "The Long Road" Speech 25 and a horse you
  own. The richer objectives (kills, offerings, inns) can replace these later without a save change.
- **Arcane path:** not in 0.19.0. Lairs are still raised with their powers (and those are still earned as before);
  raising one now needs a lair slot, and a second lair of a school can be founded from the choice when a slot is free.
  The Arcane camp, lair hearts and the two new schools come in 0.20.0.
- **Slots (2.3):** as the table (Renown 0/100/300/700/1300: 1/2/3/5/7 sites, 0/1/2/3/5 lairs), `iMaxSites`,
  `iMaxLairs`. Renown is the sum of every instance's points (the Hunter's Hunt Points for the Hunter's Camp).
  Permanent slots come with 0.21.0.
- **Builder workbench (2.4):** FURN `HW_BuilderCamp` (0x874, the Hearthfire workbench model) in the neutral camp and
  in the War Camp, Night Roost and Caravan (placed clear of every piece by `tools/cosmetic_place.py`); the lairs use
  their lair builder. It shares `HW_LairBuilderKeyword`; the DLL mirrors `HW_BenchSite` (1-7 the site you are at,
  9 the neutral camp), `HW_BenchRank` and `HW_BenchBuilt0-11`. Each site's 12 ledger upgrades are recipes there (same
  materials and gold as the board; tokens 0xA40-0xA93, COBJ 0xB40-0xB93). The board's "Build" stays as well. Only the
  ledger upgrades are recipes in 0.19.0; the structure/furniture categories come with the compound stages.
- **Dedication:** at the neutral camp's workbench, "Dedicate this camp: <style>" (the style's old bundle materials
  plus 100 gold; tokens 0xAA0-0xAA3) turns the neutral instance into that style (its slot is kept), packs the neutral
  camp away (the chest empties into your pack, no Camp Kit back) and hands over that style's bundle (the Hunter's Camp:
  the Set up Camp power).
- **Bundle recipes:** a style's bundle is crafted at a tanning rack only while you own a camp of that style
  (`HW_Owns_*`, to replace a lost bundle). The Camp Kit needs a free slot or a neutral camp to re-pitch.
- **Upkeep (2.4):** +0.5 daily comfort decay per 5 upgrades built. "Leave supplies" is still at the board.
- **Co-save:** HWS1 version 4 (the v3 body, then the instance block), not a new HWS2 record. HWC1, HWO1 and the ground
  records stay keyed by camp kind and lair index (one standing camp per kind, one standing lair).
- **Migration (3.5):** a save without the instance block gets one instance per site with ledger progress or standing,
  per lair whose power you know, per camp whose bundle you carry or that stands, and the Hunter's Camp if learned or
  used. Owned styles count as unlocked (their quests are completed). Over-cap instances are kept.
- **Names:** the type name, numbered when taken ("War Camp 2"); rename on the SKSE Menu Framework Site Ledgers page.
- `bSiteInstances=0` turns the layer off: camps and lairs work as in 0.18 (bundle recipes on the old conditions).

## 11. As built in 0.20.0 (the Arcane path)
- **Types.** Instance types 9 (Destruction lair) and 10 (Illusion lair) follow the lair order (5 + `Layouts::kLairs`
  index); 11 is the Arcane Camp (camp kind 5, style bit 4). `HW_BenchSite` 10 is the Arcane Camp's workbench.
- **Unlock (2.2):** "First Ward" counts spells you cast within a standing camp or lair (50); the count is in the co-save.
  Dedication takes a common soul gem, 2 leather, 2 linen wraps and 100 gold.
- **Attunement:** six QUSTs (0xCB6-0xCBB) started once you own an Arcane Camp at rank III; each sets
  `HW_Attuned_<school>` (0xCB0-0xCB5). The Tonal Key reuses the Dwemer unlock rule (Dawnguard's "Lost to the Ages"
  looked up at runtime, or `bUnlockDwemerWithoutDawnguard`).
- **Hearts:** tokens 0xCC0-0xCC5, COBJ 0xCC6-0xCCB at the builder workbench, conditioned on BenchSite 10, BenchRank 3+,
  the school's attunement and `HW_FreeLairs` >= 1. No shock salts exist in the game, so the Conjuration heart uses
  void salts and the Destruction heart fire, frost and void salts.
- **Conversion:** the crafted heart converts the Arcane instance you stand at (it must be the active one and standing):
  the camp is packed without returning a kit, torn down, the instance becomes a lair of the school with its points
  (the ledger State starts fresh), the lair's power is taught and another Arcane instance (if any) is activated.
  The lair is raised with that power as usual.
- **New lairs:** full ledger parity (sites 9 and 10 in `esp/sites_data.SITES`), platform, stairs, dome, navmesh. They
  cannot be founded from the claim choice; the refusal points to the lair heart. Abilities run once a second in
  `Lair.cpp LairAbilities` while the ward is up.
- **Powers path:** unchanged for the four original lairs (`Unlocks.cpp`); the two new powers are never relocked.
- **Co-save:** HWS1 version 5 (v4 plus the First Ward count and the attunement bits).

## 12. As built in 0.21.0 (permanent bases)
- **Records (0xC03-0xC23):** three persistent XMarkerHeading anchors in the holding cell (one per slot; the DLL moves
  one to the base's centre and places everything from it), three LCTNs `HW_BaseLocation1-3` (LocTypePlayerHouse,
  LocTypeDwelling), nine PACKs (sleep 22:00 for 7 h, eat 18:00, sandbox; copied from the vanilla Default* packages
  with their templates, location "near the slot's anchor", radius 40/26/34 m), `HW_Residents` (start game enabled,
  priority 95, 30 aliases Base<n>Spouse/Child1-6/Follower1-3: optional, allow reserved, protected, allow cleared),
  seven GLOBs for the recipe conditions and five tokens with recipes at the builder workbench.
- **Founding (4.2):** Site care > Home, rank III, a free slot of `iMaxPermanent`, the temporary host standing and the
  placement check passing. The host is detached, not rebuilt: `Lair::DetachForBase` / `Bundles::DetachForBase` hand
  over their refs, cleared flora and terrain stroke and forget the site (the lair storage and the camp's chest/rack/trunk
  are emptied or stowed as on pack-up; the camp's bundle comes back). The neutral camp and the Hunter's Camp can't be
  founded. The instance's `mode` becomes 1 (the field reserved in 0.19.0); its ledger stays the type's active one
  while you are at the base.
- **Deviations from 4.2-4.7:**
  - palisade radii 20/30/40 m instead of 15/25/35 m: the host and ledger pieces reach 11.3 m and the tents need room
    (keep-out 11.7 m);
  - the cell rule allows 2x2 cells for every stage (one cell plus a margin rejected most real spots at 20 m);
  - the Hall is a large tent with a long table, not an interior cell; no static NAVM in the ESP;
  - the navmesh is built at run time on approach per base (the 0.16.4 bridge, with the base as a second owner after
    the lair), not cached in the co-save;
  - followers of other frameworks (Horde and custom follow quests) are not dismissed by us: the player is asked to
    dismiss them through their own dialogue first; Hearthfire Extended registration is not used (children move with
    "Bring the children here");
  - a cell is tied to the base's location only when it already has a location of its own (most wilderness cells);
    the tie is a run-time swap (the cell's original location becomes the parent), undone on abandon and on load;
  - children are taken from the adoption quest's Child aliases and must pass `IsChild`; they need one child bed each;
  - walls, the keep and Far Keep are 0.22.0.
- **Stages and styles:** `esp/base_data.py` holds the layouts (palisade segments around the circle with a gate at
  the south, tents placed on a ring, beds inside the tents), `tools/base_gen.py` writes `src/BaseDefs.inl`. Theme by
  type: Imperial (WR fence, Imperial tents), Nordic (woven fence, Nordic tents), Wild (hagraven fence, Nordic tents);
  forge wing for War, Roost, Caravan, Dwemer and Destruction, a library for the rest.
- **Placement (4.3):** `CheckSpot` in `src/Compound.inl` (grid 4 m, slope p90 12 degrees, spread 3/3/4.5 m, water
  0.5 m, settlement/owned cells by the cell location chain's keywords and the cell owner, roads by vanilla road
  statics, map markers, teleport doors, refs in other quests' aliases, 60 m between bases). The suggestion searches
  rings of 30 m up to 150 m in eight directions.
- **Budget (4.4):** checked offline by `tools/basecheck.py` (110 refs per stage-up, 170 per compound; Wild Wings is
  the largest at 123); no lights. Only the base within `fBaseTickMeters` runs its checks.
- **Residents (4.6):** filled with `ForceRefIntoAlias`, cleared through the alias's own `Clear`, beds owned by their
  resident (the double bed stays unowned), packages re-evaluated on both. Upkeep +0.25/day per resident unless fed in
  the last 3 days; raids skip bases with children.
- **Gates:** `tools/basecheck.py`, the compound cases in `tools/navcheck/run.sh` (`compound_dump.py`: six compounds
  reachable through the gate, three with the gate shut not reachable).
- **Co-save:** HWS1 version 6 (v5 plus the bases: slot, type, style, stage, frame, host/flora/piece refs, chest, beds,
  residents, fed day).


## 13. As built in 0.22.0 (walls, the keep, portal stones)
- **Records (0xC24-0xC2A):** GLOBs `HW_BaseWallsOK`, `HW_BaseKeepOK`; tokens `HW_Tok_BaseWalls`, `HW_Tok_BaseKeep`
  with their builder-workbench recipes; the activator `HW_PortalStone` (Skyrim.esm's GiantObeliskBlue01 model, verb
  "Touch", no script). The DLL keeps one table of all GLOBs and tokens across both blocks (`kGlobId`, `kTokenId`).
- **Walls (4.2, rank V):** the stage replaces the palisade with a wall ring and two gate towers; the yard's buildings
  stay. Kits by style: Imperial `ImpExtWall01` + `ImpExtTowerShort01`; Nordic `WRWallStr01Stockades03` +
  `StockadeTower01`; Wild `StockadeWallStraight01` + `StockadeTower01`. Two banners inside the gate
  (CivilWarBanner01/02, FarmBannerPost01). The gate gap is 6 m between the towers.
- **Keep (4.2, rank V + Renown 800):** a keep tower at 90 degrees, 38.6 m out (`ImpExtTower01`; Nordic and Wild:
  `NorTowerRuins01`), two banners, and the staff quarters (a large tent with three `CommonBed01`) for 0.23.0's hired
  staff.
- **Deviations from 4.2-4.7:**
  - both stages use a 50 m ring (the plan's 45 m and 60 m): a 60 m disk crosses up to 4x4 cells and needs a far larger
    flat spot; the Keep adds buildings inside the walls instead of moving them out;
  - the cell rule allows 3x3 cells for Walls and Keep (2x2 for the earlier stages); the spread under each building,
    wall segment and tower is 6 m;
  - the keep has no roof terrace or interior (vanilla statics only), no trophy slots and no Far Keep LOD proxy; the
    navmesh is still built at run time on approach (not cached);
  - raids still skip bases where children live; walls don't change that;
  - beds stay at the Wings' count; the staff beds are layout pieces, not resident slots.
- **Portal stones (#6):** every rank V site that stands right now has a stone: a permanent base at a fixed spot inside
  the Hearth's palisade (r 14.3 m at 225 degrees, checked by basecheck against every stage), a temporary site just
  outside its disk (r = max(12.9 m, radius + 3.6 m) at 225 degrees). The stone and an XMarkerHeading arrival mark
  (2.4 m toward the site's centre) are persistent references placed by the DLL when you are near; a temporary
  site's stone is taken down when the site packs up or moves and placed again when it stands. Touching a stone links
  it (kept per site, also across pack-ups); a linked stone lists the other linked stones standing now and moves you to
  the chosen one's mark (`MoveTo`), refused in combat; then the network rests `fPortalCooldownHours` (24). The plan's
  "fully upgraded sites" is read as rank V; the neutral camp and the Hunter's Camp have no stone.
- **Navmesh generator:** a crowded compound (tents with beds near their walls) could end the build with
  "Non-manifold mesh edge" or "Inconsistent triangle winding" after the seam repair; `DropOverloadedFaces` in
  `MeshBuilder.cpp` now drops the smallest faces on an edge used by three faces, or by two faces of the same winding,
  before the final check. The offline harness now uses the visual mesh for wall and fence pieces whose havok data sits
  away from the visual (the reader ignores the rigid body's transform).
- **Gates:** basecheck over 30 layouts plus the portal spot and the towers; navcheck compounds: eleven reachable
  (beds, staff beds, chest, portal mark) and six with the gate shut.
- **Co-save:** HWS1 version 7 (v6 plus the portal stones: site, stone and mark refs, linked, where; the cooldown end).

## 14. As built in 0.23.0 (hired staff, pets and mounts, wanderers)
- **Records (0xC2B-0xC2D):** MGEFs `HW_HorseRest_Stamina` (Stamina +50) and `HW_HorseRest_Regen` (StaminaRateMult +50),
  the ability `HW_HorseRest`. Staff, pets and wanderers are vanilla actor bases placed at run time (`src/Folk.inl`,
  every form checked by `tools/verify_ids.py`); no new NPC, package or quest records.
- **#10 staff:** per instance, in the ledger State (so they swap with the active instance like the companion). They
  stand only while the site stands; their goods go to the type's storage once a day and are caught up (7 days at
  most) when a stashed instance becomes active again. At a Keep-stage base they stand by the staff quarters and use
  its beds by sandbox-free activation (no alias or package), the same way the site companion uses beds and stations.
- **#13:** the plan's "raven at the Roost" is a wolf (no raven or bat actor in Skyrim.esm or the DLCs). Horse's Rest is
  on the horse, not the player (the player's rested buffs stay one per slot). Any standing camp counts, including the
  neutral camp and the Hunter's Camp, and every permanent base.
- **#14:** wanderers have no dialogue of their own: they greet you with a message box when you walk up (and from Tend
  the site); one trade and one rumor per visit. The rumor reuses the bounty finder (the three nearest uncleared bandit
  camps, forts and Forsworn camps).
- **Night Roost:** the Blood Font moved from x 200 to 215 (it touched the camp kit; `sites_layout.py` now reports no
  problem for any site).
- **Still open from the plan:** the Far Keep LOD proxy, the keep's roof terrace, interior and trophy slots, a cached
  (co-saved) navmesh for bases, the plan's 45/60 m Walls/Keep radii (both 50 m), and raids that take walls into
  account (raids still skip bases with children).
- **Co-save:** HWS1 version 8 (v7 plus, per site State: staff mask, goods days, staff refs, pet and its day, the
  wanderer and its kind, trade/rumor flags, day and leave time; then Horse's Rest: horse and end hour).
