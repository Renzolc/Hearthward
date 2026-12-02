# Site Ledgers: the Hunter's Camp treatment for every other lair and camp (0.10.0-0.16.0)

Status: design (this document and `docs/plans/sites/*.md`). Implementation is per site, one minor version each:

| Version | Site | Host | Points | Doc |
|---|---|---|---|---|
| 0.10.0 | Sanctuary of Mara's Mercy | Restoration lair | Mercy | `sites/Restoration.md` |
| 0.11.0 | Bastion of Stone | Alteration lair | Resonance | `sites/Alteration.md` |
| 0.12.0 | Daedric Pocket Lair | Conjuration lair | Dominion | `sites/Conjuration.md` |
| 0.13.0 | Dwemer Field Station | Dwemer lair | Salvage | `sites/Dwemer.md` |
| 0.14.0 | War Camp | camp bundle | Renown | `sites/War.md` |
| 0.15.0 | Night Roost | camp bundle | Blood Tithe | `sites/Roost.md` |
| 0.16.0 | Nomad's Caravan | camp bundle | Fortune | `sites/Caravan.md` |

The Hunter's Camp (0.8.0-0.9.x, `hunters-camp-upgrades.md`) keeps its own code (HWK1/HWK2, `HunterLedger.inl`).

## One source of truth

`esp/sites_data.py` holds every site: tiers, rank titles, offerings, rank buffs, 12 upgrades (with pieces), 5 quests (steps,
journal text, objectives, rewards), unique foes, trophies, companion and stations. Tools generate everything else:

- `tools/sites_resolve.py <esmindex.json>` -> `esp/sites_ids.json` (editor ID -> plugin, FormID, type, model, bounds), committed.
- `tools/sites_layout.py --solve` -> `esp/sites_placed.json` (collision-free positions), then `tools/sites_layout.py <out>` renders
  `<out>/<Site>/tier-0..5-plan.png` + `tiers-sheet.png` and fails on any overlap / off-floor / outside-yard piece.
- `tools/sites_docs.py` -> `docs/plans/sites/<Site>.md`.
- (implementation) `tools/sites_gen.py` -> `src/SiteDefs.inl` (C++ tables) and `esp/build_esp.py` imports the same data for the records.

## Engine (src/Sites.cpp, new, decoupled)

- **State**: per site `mask` (upgrade bits), `points`, quest `stage[5]`, per-step counters, distinct-sets (locations, activated
  bases), unique foe/marker refs, provision timers, station cooldowns, companion ref. Co-save record `HWS1` v1 (all seven sites).
- **Host frame**: lairs ask Lair for the standing lair's centre/heading/floor z/lair index; camps ask Bundles for a standing camp
  of that kind. Sites places its own pieces (board always, upgrade pieces by mask) relative to that frame when the host stands
  and removes them when the host goes away (contents of a site chest move to the host storage). Lair yard pieces sit on the land
  height; floor pieces at the floor z given per piece.
- **Rested gating**: no ESP conditions. While the player has the host's base sleep buff (Lair/Bundles add it on sleep and take it
  off after 24 h), Sites adds the site's rank SPEL (rank I-V), reward SPELs (completed quests) and upgrade SPELs (built slots);
  it removes them the moment the base buff is gone. The base buff itself is rank 0 (unchanged).
- **Board menu** (MessageBoxMenu, 5 per page + More, like the Trophy Board): Offer (offerings table, leftovers kept) / Ledger
  (status of all five quests; hand-ins for the current offer step) / Build an upgrade (rank + materials + gold checked, then the
  site rebuilds its pieces) / companion follow toggle (INI-gated) / Close.
- **Quest steps**: offer, kill (keyword or faction, player kills only), unique (3 trail markers + foe, health boost on load,
  trophy MISC into its inventory), visit (LCTN or a child of it), visitkw (distinct locations with a keyword), activate (distinct
  base forms), sleep (at the site), build, cast (school of the spell cast, TESSpellCastEvent), hits (War dummy), trips (caravan
  Depart), wait (days, checked on sleep). Journal mirror through the Quest natives exactly like the Hunter's Ledger.
- **Stations**: cure, study (AddSkillExperience once per game day), transmute (iron->silver->gold ore, or large Dwemer scrap ->
  ingots), recharge (equipped weapons' charge), trade (sell up to 500 gold of goods at 60%, once a day).
- **Provisions**: every N days into the host storage (Lair Storage chest 0x805, the site chest for War/Roost, the caravan trunk).
- **Companions**: vanilla actor bases placed at the site home spot, renamed, calmed; follow only with `bSiteCompanionsFollow=1`.
- **INI**: `bSiteLedgers=1` (0 = no boards/quests; earned rewards stay), `bSiteCompanionsFollow=0`.

## Hooks into existing code (small)

- `Lair::Tick` calls `Sites::Tick` before its no-lair early return; `Lair` exposes `StandingFrame()` and a "lair raised / dismissed"
  callback. `Bundles` exposes `CampFrame(kind)`, calls `Sites::OnCampPlaced/Removed`, `Sites::OnDummyHit`, `Sites::OnCaravanTrip`;
  the Caravan gets a base sleep buff (`Wayfarer's Rest`, SPEL 0xFB0) so its ledger has something to ride on.
- Activation of a site board/station: the existing activate sink forwards our base forms to `Sites::OnActivate`.

## FormIDs

One 0x30 block per site: Restoration 0xD40, Alteration 0xD70, Conjuration 0xDA0, Dwemer 0xDD0, War 0xE80, Roost 0xEB0,
Caravan 0xF80; shared 0xFB0-0xFB2 (Wayfarer's Rest). Offsets: +00 board ACTI, +01 site chest CONT, +02 trail marker ACTI,
+03-05 trophies MISC, +06-08 stations ACTI, +09-0D QUST Q1-Q5, +0E-12 rank SPEL I-V, +13-17 reward SPEL, +18-1A upgrade SPEL,
+1B-2F MGEF. All inside 0x800-0xFFF, ESL flag only, no compaction; nothing collides with 0.9.x (checked against build_esp).

## Balance (vs the Hunter's Camp)

Rank V buffs carry 4 effects of the same size class as the Hunter's (15-25% skill/regen, 20-30 resist, +25 attribute). Quest
rewards are single 5-20 effects, a provision or the companion, like Pack Bond / Ghost Step. Upgrade buffs are capped at three
slots per site. Everything is rested-only (24 h after sleeping at that site) and never stacks across sites, because only the
site you slept at has its base buff active.

## Risks / open points

- Pieces are vanilla meshes placed by the DLL; bounds come from the forms cache, so a few may need hand nudging after the first
  in-game look (the plan images are top-down footprints only). Yard pieces sit on natural ground outside the levelled floor.
- Trail markers and unique foes can land on steep ground like Greymantle's stumps; they are re-grounded when their cell loads.
- `ShrineOfZenithar` (Caravan) is the vanilla scripted shrine: activating it gives Zenithar's normal blessing.
