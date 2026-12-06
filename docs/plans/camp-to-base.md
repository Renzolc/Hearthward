# Camp to base: one camp that grows into your base (0.27.0 onward)

**Decision (Dec 4 2026):** no prebuilt lairs (Sanctuary of Mara's Mercy, Bastion of Stone, Daedric Pocket Lair, Dwemer
Field Station, the Forgecamp, the Hollow) and no prebuilt layouts swapped in by rank. You start with a **camp** (the
Camp Kit), and that camp **develops into a base** as you upgrade it and progress. **Every part of it is yours to
customize**: the floor, the furniture, the crafting stations, the decor, the lights and, where it can be done safely,
the walls and structure.

This file replaces the lair parts of `lair-specialization.md` (sections 10-13) and folds in `home-defense-raids.md`
and the open milestone B/C items of 0.26. It is built in milestones. Each one ships on its own and keeps saves safe.

## 1. The model

| Before (0.19-0.26) | Camp to base |
|---|---|
| A neutral camp is *dedicated* to a style, which swaps in that style's prebuilt camp | One camp. A style is a **piece set** you unlock and build from, so you can mix styles |
| Four (then six) lesser powers / lair hearts raise prebuilt, domed lairs | No lairs. A school's pieces (Mara's healing font, the Resonance Stone, the Sigil Altar...) are built **at your camp** |
| Ranks and base stages place fixed layouts (Hearth, Hall, Wings, Walls, Keep) | Ranks and stages **unlock piece categories and tiers**. You place every piece yourself |
| Pieces stand on fixed layout spots | Every piece can be picked up, moved, turned, raised and set down (arrange mode, 0.27.0) |

**Camp rank** (I-V) and then the **base stages** are the progression spine. Each step unlocks more categories, bigger
pieces and more room:

| Step | Unlocks (categories) | Room |
|---|---|---|
| Camp (Camp Kit) | bedroll, fire, a crafting spot (tanning rack or cooking pot), one storage piece, lights I, floors I (rugs, pelts, wood planks), foundations (wood and stone platforms), floors II | 10 m |
| Camp rank I | furniture I (seating, tables), decor I | 12 m |
| Camp rank II | crafting stations I (workbench, grindstone, alchemy, enchanting by path), lights II, tents and lean-tos; optional Ward totem add-on (0.34.0) | 14 m |
| Camp rank III | **found it as a base**: the Hearth (a home marker). **Lair Heart / school attunement** of this camp or base (0.34.0). Spouse and children may move in only after a proper house stands (a hall, walls on every side, a door, and a bed for each; 0.33.1) | 18 m |
| Camp rank IV (0.28.0, until the base stages take over in M4) | furniture II (beds, tall shelves, fine tables, chests of drawers) | 18 m |
| Camp rank V (0.28.0, until M4) | crafting stations II (anvil, smelter), the Jarl's chair | 18 m |
| Base: Hall | walls and roofs I (timber), doors, beds for residents, furniture II, the staff pieces | 25 m |
| Base: Wings | walls II (stone), stairs, interior decor II, crafting stations II (forge, smelter, tanning) | 32 m |
| Base: Walls | palisade and stone wall sections, gates, watchtowers, defense pieces (stakes, wards, braziers) | 50 m ring |
| Base: Keep | keep tower pieces, banners, the portal stone, the throne and capstone pieces | 60 m |

Since 0.36.0 there is no build circle: every crafted piece has its own spot in the camp layout
(docs/plans/camp-crafting.md), and a founded base uses the same table around its centre.

The gates stay as in 0.25.0: materials plus kills that fit the theme, character level, places visited and nights
camped. **No gold anywhere** (`bGoldCosts=1` still brings gold back). `fGrindMultiplier` still scales the kills.

## 2. Styles are piece sets

The ten styles (Hunter, War, Night Roost, Caravan, Arcane; Restoration/Mara, Alteration, Conjuration, Dwemer,
Destruction, Illusion) keep their **alignment**: their ledgers, points, ranks I-V, quests, companions and kill
themes stay. What a style rank now unlocks is that style's **piece set**:


As of 0.33.1 the old camp identities are **add-on pieces** at the one camp or base (trophy board, drying rack, Cat's Eye charm, training dummy, blood chalice, hitching post, arcane altar, and the rest). Their perks, stations and sleep blessings apply where those pieces stand. Separate per-style ledgers still feed **camp standing** (the best rank is kept, nothing earned is lost) and The Hearthward Road is the one progression line.

- its signature piece (the 0.26.0 cross-path element) and its station (study, cure, transmute, recharge, trade);
- its 12 upgrades as pieces (the War Chest, the Healing Font, the Smelting Crucible...), each built once at the
  bench and then placed wherever you like;
- its three decor pieces (0.26.0) and its variants (light and container sets, banners, rugs, dome colour).

Sleeping near a style's signature piece grants that style's blessing (the 0.26.0 cross-path rule, now for every
style). Blessings still stack (`iSleepBuffStack`). The camp's **style** is the set its most pieces come from. That
picks raids, wanderers and the pet's look, and it can be changed just by building.

The **ward dome** becomes an optional piece (rank II) instead of every lair's shell. See §2.1.

## 2.1 Lairs are an attunement of the one camp (decision, Dec 5 2026)

Named lairs (Sanctuary of Mara's Mercy, Bastion of Stone, Daedric Pocket Lair, Dwemer Field Station, and the other
school hollows) no longer exist as separate summoned sites. A **lair** is an attunement you build onto your one camp
or founded base, the same way Hunter, War, Night Roost, Caravan and Arcane features became add-on pieces in 0.33.1.
Pets, furniture and the look of the place stay yours to place and rearrange at that site.

**Where it sits on the ladder:**

| Step | Lair-related unlock |
|---|---|
| Camp (Camp Kit) | Floors, platforms, basics and lights (0.33.2). No attunement yet: you pitch the camp and lay the ground first. |
| Rank I | Furniture and decor only. Still no lair gate. |
| Rank II | Stations, tents, lights II, and the **Ward** (the old lair bubble or dome as an optional add-on you place). A developed camp can raise a ward before it is a permanent home. School furnishings (an altar, a font) may appear as pieces, but they do not attune the site by themselves. |
| Rank III | Found the camp as a base, as now. This is also the **attunement** step: craft and place a **Lair Heart** of one school (Restoration/Mara, Alteration, Conjuration, Dwemer, Destruction, Illusion). The heart attunes *this* camp or base: that school's abilities apply here, its pet can be bound, and its piece set opens at the bench. One heart at a time on a site; replacing it changes the school. |
| Hall, Wings, Walls, Keep | Do not gate the lair. They only give more room to furnish it (fonts, study, kennel, ward anchors). A later version may let the ward grow with the home's ring. |

**Customization:** the pet, the furniture, the school's decor and the ward (if placed) are ordinary arranged pieces, saved per site. No prebuilt lair layout is swapped in.

**Migration (0.34.0):** nothing earned is lost. If a save already has a lair of a school, that school's Lair Heart and the Ward are unlocked. A standing prebuilt lair is retired like the 0.29.0 camp-to-base pass: its pieces go into the stash with their spots, containers empty into the camp chest or your pack, and the dome folds away. Placing the heart and ward at the one camp restores the functions. A bound pet is kept, or re-bound when the heart is placed. Unused hearts already in the pack stay, or refund as materials if the old form is retired. `bLegacySites=1` still keeps old sites for anyone who wants them.

**Versions:** 0.33.2 recorded this decision and shipped floors at the Camp tier. 0.34.0 ships it (`src/LairHeart.inl`):
- **Ward totem** (vanilla SOVStoneTotem01, category "Lair ward", rank II): holds hostiles at the place's ring while you are there. It stands down during a raid fight and counts as +1 raid defense.
- **Six hearts** (vanilla statics, category "Lair heart", rank III; each recipe also needs `HW_Attuned_<school>` = 1). Each gives:
  - its ability once a second at the place;
  - `Lair::GrantBlessing` on sleep there;
  - the lair site's pet, run at the heart (`HeartFrameFor`, its `petKind` and name kept);
  - the lair's ledger upgrades at camp rank (`HeartRankFor`).
- **Swapping:** the first heart found at a place rules; a second gets a notice.
- **Migration** (`HeartMigrate`, `g_mig.done` bit 1): earned lairs (attunement, heart token, lair instance or ledger) get their heart stashed and attunement kept, plus one ward. A pet already bound marks its kind earned. Prebuilt lairs retire through `RetireStanding`, unchanged. `bLegacySites=1` (C2B off) skips all of it.
- Placed hearts and wards are ordinary arranged pieces, saved per site, so per-site customization is unchanged.

## 3. Placing and arranging pieces

> **0.36.0:** superseded by Hearthfire-style camp crafting (`docs/plans/camp-crafting.md`): pieces are crafted at
> the Builder Workbench and appear in fixed spots. Arrange mode, the stash menus and the workshop are removed; the
> notes below are history.

- **Arrange mode (0.27.0, done):** look at any piece of your camp, site or base and press `G` (`iArrangeKey`). The
  piece follows your view and sits on the floor or ground under it. `[` and `]` turn it, Page Up and Page Down raise
  and lower it, Home and End bring it nearer or push it farther, and `G` sets it down. Backspace puts it back where
  you picked it up. Delete returns it to its own layout spot and forgets the arrangement. Arrangements are saved per
  spot (co-save `HWA1`) and come back after a rebuild or when the camp is pitched again elsewhere.
  Site care > Customize shows how many pieces are arranged and can put them all back.
- **The piece stash (0.28.0, done):** `G` on a camp or lair builder workbench (or Site care > "Build and place
  pieces") opens the building menu. "Build a piece" lists the unlocked categories, then the pieces with their material
  costs; a built piece waits in the stash. "Place a piece" puts it in front of you in arrange mode; it is set down
  within `fArrangeMaxMeters` of a standing camp, site or base and belongs to the nearest one. The reset key (Delete)
  is the "Store" key for built pieces: it takes a held built piece back into the stash (a storage piece empties into
  your inventory first); a layout piece still goes back to its own spot. When a camp packs up or a lair is dismissed,
  its built pieces go into the stash and remember their spot, and "Put back n pieces as they were" places them again
  in the camp's new frame. Co-save `HWA1` v2 (v1 loads with an empty stash).
- **The catalog (0.28.0):** generated by `tools/catalog_gen.py` (`src/CatalogDefs.inl`, `esp/catalog_ids.json`, read
  by `tools/assetcheck.py`). Vanilla Skyrim.esm forms only; materials only. Until milestone 3, the camp rank is the
  best rank among the ledger sites, lairs and the Hunter's Camp; a founded base counts as rank III (Hall IV, Wings V).

| Category | Camp rank | Pieces |
|---|---|---|
| Camp basics | camp | Bedroll, Cooking pot, Storage chest, Firewood pile |
| Lights I | camp | Lantern, Candle stand |
| Furniture I | I | Chair, Bench, Square table, Round table |
| Floors I | camp | Small rug, Rug, Long runner, Round rug, Fur rug, Fur rug, dark, Fur rug, large, Plank floor |
| Decor I | I | Crate, Planter |
| Crafting stations I | II | Tanning rack, Grindstone, Workbench, Alchemy lab, Arcane enchanter |
| Lights II | II | Brazier, Standing brazier |
| Tents | II | Nordic tent, Imperial tent |
| Foundations | camp | Wooden platform, Wooden platform, open, Stone platform |
| Floors II | camp | Plank floor, worn |
| Furniture II | IV | Bed, Tall shelf, Fine table, Chest of drawers |
| Crafting stations II | V | Anvil, Smelter, Jarl's chair |
- **Snap to floor:** a piece set down on the floor stays on it (it is snapped again after a rebuild). A piece raised
  on purpose (a lantern on a shelf) keeps its height, and the 0.26.0 snap pass leaves arranged pieces alone.
- **Limits:** pieces stay within the camp's room (the table in section 1; `fArrangeMaxMeters` for now). No piece is
  placed in a town, on a road or inside another site.

## 4. Save migration (milestone 3, co-save HWS1 v12)

Nothing a player built, earned or stored is lost:

| What the save has | Becomes |
|---|---|
| The neutral camp (any rank) | your camp, at the same rank |
| A dedicated camp (Hunter, War, Roost, Caravan, Arcane) | your camp, with that style's pieces already built and placed where they stood |
| Several camps | the active one becomes your camp. The others' built pieces go to the stash |
| A standing lair | its pieces are handed to your camp like a base hand-over (they stay where they are). The dome folds away. **Lair Storage contents move to the camp's storage chest**, or to your inventory if no camp stands |
| A lair's ledger (points, ranks, upgrades, quests, companion) | kept: the school's style keeps its rank and built upgrades as pieces (placed if they stood, else in the stash) |
| Lair powers and lair hearts | the powers are taken away (with a message). Unused lair hearts are refunded as their materials |
| A permanent base (any stage) | stays a base at the same stage. Its structures become placed pieces, and the residents stay |
| Arrangements, the stash and built pieces (HWA1 v2) | kept |

**As built in 0.29.0 (deviations from the table):** a standing styled camp or lair is not handed over in place; it
is retired when the player comes near it (its refs must be loaded): its pieces go into the stash with their spots in
the neutral camp's frame, so "Put back n pieces as they were" lays them out around your camp, and the site folds away.
A dedicated camp is retired the same way (a Camp Kit is given when you have no camp). The upgrade effects of style
pieces (stations, provisions, buffs) do not apply to placed pieces yet, and the Hunter's Camp upgrades are not offered
as style pieces. The base steps of The Hearthward Road return in milestone 4. `bLegacySites=1` keeps the old sites.

HWS1 v11 and older load as before, and the migration runs once at the first tick after the load (as 0.19.0's did),
before the next save. A 0.27.0 save still loads in 0.26.x, which skips the HWA1 record (the arranged pieces keep
the spots they were saved at).

## 5. Home defense on the camp-to-base model (milestone 5)

`home-defense-raids.md` stays the data source, with these changes:

- **Who is raided:** a camp at rank III+ or a base that houses a spouse or a child. Attackers are matched to the
  player's alignment (priority list unchanged: vampire -> Dawnguard, Dawnguard -> vampires, werewolf/Companions ->
  Silver Hand, a mostly-Hunter camp -> animals, else bandits).
- **Defenses are pieces you place:** stakes, palisade sections, wards, braziers and watchtowers each lower the chance
  and the party size (same caps). The gate and the walls are where you put them, and the attackers path to the
  hearth piece.
- **Residents:** children are **never killable** (essential and ignored by attackers in every raid, test or not).
  They run to the nearest placed bed or hiding spot inside a structure piece. The spouse takes cover with them
  (`iSpouseRaidMode=0`) or fights (1), and can only be injured (bleedout and Recovering) unless `bSpouseCanDie=1`.
- **Losing** wrecks 1-3 *placed pieces* (disabled until rebuilt with their materials) and loots 25% of storage. It never
  destroys a piece, and never a child. A "lost" child is a rescue objective, never a death.
- **Rewards (no gold):** points, theme-bank kills, material bundles, a boss trophy and the Hearth Defended buff (tiers III-V).
- Visual checks in the test mode: raiders spawn outside the walls you placed, residents reach their hiding spots,
  and no piece is left floating after a wreck and rebuild.

## 6. Milestones

| # | Version | Scope | Status |
|---|---|---|---|
| 1 | 0.27.0 | Arrange mode (move, turn, raise, set down, reset; saved per spot), The Hearthward Road objective spam fix, this plan | **done** |
| 2 | 0.28.0 | The piece stash and "Place a piece" at the bench. Floors and foundations catalog (rugs, pelts, plank and stone platforms). Camp rank I-V unlocks categories (section 1) | **done** |
| 3 | 0.29.0 | Prebuilt lairs and styled-camp layouts retired: lair powers and hearts off, every style a piece set (section 2), the save migration (section 4), co-save v12. The Hearthward Road rewritten for camp -> base | **done** (see the 0.29.0 notes below) |
| 4 | 0.30.0 | Base growth piece by piece: walls, roofs, doors, stairs, palisade, gates, towers and keep pieces; navmesh rebuilt after structure moves; resident beds as pieces | **done** (see the 0.30.0 notes below) |
| 5 | 0.31.0 | Home defense raids (section 5), faction-matched by alignment, with defense pieces, residents' hiding spots and no-gold rewards | **done** (see the 0.31.0 notes below) |
| 6 | 0.33.1 | Old camp-type features as add-ons at the one camp; Set up Camp from the first Camp Kit; family move-in only after a proper house; interiors planned only | **done** (ships with 0.33.2) |
| 7 | 0.33.2 | Floors I, Floors II and Foundations (wood and stone platforms) unlock with the Camp Kit. Rank I is furniture and decor only. Lair attunement planned as camp add-ons (section 2.1) | **done** |
| 8 | 0.34 | Lair Heart, Ward, school attunement and pets as placed add-ons at the one camp or base; migrate old lair sites (section 2.1) | **done (0.34.0)** |
| 9 | 0.35.0 | The Fallout 4 style workshop, milestone W1 (removed in 0.36.0): hold V or E on the workbench; top menu; carry, turn, place; move, store, scrap; workbench storage; strict build circle by rank and stage; pack and redeploy; bedroll fix | **this drop** |
| 10 | 0.36.0 | Simple camp crafting, Hearthfire style (`docs/plans/camp-crafting.md`): the workshop and arrange mode are removed; crafted pieces appear in fixed spots, variants swap, seven categories. |

**As built in 0.30.0:** at camp rank III the workbench founds your camp as a base (Imperial, Nordic or Wild theme;
the instance is a War, Caravan or Roost ledger). Such a base has no prebuilt stages: Hall (rank IV, a hall), Wings
(rank IV, three buildings), Walls (rank V, eight wall or palisade sections and a gate) and Keep (rank V, two towers
and a keep tower) follow from the structure pieces set down there (new categories Palisade, Halls, Walls and gates,
Towers, Keep). The SkyBuild runtime navmesh is generated again 4 s after a structure is set down, moved or stored at
a base or a camp with structures (`NavmeshBridge::Refresh`), and residents in the way are moved to their beds. Older
bases' palisade and stage buildings can be moved. Style upgrades work where their pieces stand (provisions, sleep
buffs, stations) and the Hunter's Camp upgrades are style pieces. The road's base steps are back (HWS1 v13).
Deviations: roofs, doors and stairs are not separate pieces (halls and towers are whole vanilla buildings); resident
beds are still placed with the stage; a piece-mode Keep needs no Renown; `NorTowerRuins01` was left out (its origin
sits below ground); a road completed in 0.29.0 does not reopen for the new steps.

**As built in 0.31.0:** `src/HomeRaid.inl`, the quest `HW_HomeDefense` (stages 10 warned, 20 attack, 100 held, 110 held
without you, 150 overrun, 160 repaired), section `[HomeDefense]`, co-save HWS1 v14. Raided: the camp at rank III+ and
bases with a spouse or child, never within `fHomeRaidSafeMeters` of a city or town (location world markers with the
LocTypeCity or LocTypeTown keyword), never in the test mode unless its raid check forces one, never within the
cooldown. Attackers follow the priority list plus the civil war sides and the Penitus Oculatus for a Dark Brotherhood
member (the Vigilants stand in for the Dawnguard without Dawnguard.esm). Defenses are counted from placed pieces
(walls/4 + towers + stakes/3 + braziers/2, at most 5). Children are protected four ways (ghost, essential, restrained,
health restored every second) and attackers are pulled off them; the spouse takes cover or fights. Rewards are tiered
(points, kills, a theme material bundle, a trophy piece at IV+, Hearth Defended at V). A lost or ignored raid wrecks
1-3 placed catalog pieces (disabled, never deleted; style pieces, lights, furniture, stations and chests are spared),
repaired at half their materials from the building menu.
Deviations: no storage loot and no lost-child rescue (no item loss; children are never taken); no bounty threat;
raiders fight the player instead of pathing to a hearth piece; Hearth Defended applies at home only; spouse injury is
read from health (no bleedout check); the camp's map marker shows only while its anchor is loaded.

Every milestone: the strict 1.7.104 Address Library and format-5 versionlib checks, `tools/assetcheck.py`, ESL flag
only, Skyrim.esm the only master, and the in-game test mode extended for what it adds.
