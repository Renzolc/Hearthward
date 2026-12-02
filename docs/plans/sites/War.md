# War Camp: Site Ledger design (0.14.0)

Host: camp bundle (Bundles.cpp; dropped kit). Points: **Renown**. Base sleep buff (rank 0): SPEL 0xE21.
Own FormIDs 0xE80-0xEAF (ESL range, no compaction). Generated from `esp/sites_data.py`; do not edit by hand.

Same model as the Hunter's Camp (0.8.0-0.9.x): a board that takes offerings and opens the ledger, ranks 0-V at 10/35/80/150/260 points, upgrades paid with materials + gold at the needed rank, five journal quests with real stages, and 24-hour rested buffs that only apply while the base sleep buff from this site is active.

## Tiers

| Tier | Name | Rank title | Rank points |
|---|---|---|---|
| 0 | Bivouac | Sellsword | 0 |
| I | Picket Line | Sergeant | 10 |
| II | Fortified Camp | Captain | 35 |
| III | Stockade | Commander | 80 |
| IV | Garrison | Marshal | 150 |
| V | Warlord's Hold | Warlord | 260 |

Tier plan images: `/workspace/hearthward-design/sites/War/tier-0-plan.png` ... `tier-5-plan.png` and `tiers-sheet.png` (rendered by `tools/sites_layout.py`; grey = existing pieces, colour = rank needed). Positions are solved by `tools/sites_layout.py --solve` into `esp/sites_placed.json` (no overlap with existing pieces or each other; lair pieces stay on the floor or in the cleared yard ring, camp pieces inside the levelled disk).

## Board

**Muster Roll** (ACTI 0xE80, model of `Clutter\Common\CommonCounterHanger01.nif`, verb "Read the Roll") at (400, 40), always placed with the site. Menu (MessageBoxMenu, 5 buttons per page + More): Offer / Ledger (quest status and hand-ins) / Build an upgrade / companion actions / Close.

### Offerings

| Item | Per | Points |
|---|---|---|
| `IngotIron` (Skyrim 05ACE4) | 1 | 1 |
| `IngotSteel` (Skyrim 05ACE5) | 1 | 2 |
| `IngotCorundum` (Skyrim 05AD93) | 1 | 2 |
| `IngotOrichalcum` (Skyrim 05AD99) | 1 | 3 |
| `IngotEbony` (Skyrim 05AD9D) | 1 | 5 |
| `Leather01` (Skyrim 0DB5D2) | 1 | 1 |
| `LeatherStrips` (Skyrim 0800E4) | 4 | 1 |
| `Firewood01` (Skyrim 06F993) | 5 | 1 |

Also: +1 per kill of an actor with fac `BanditFaction` (Skyrim 01BCC0); +1 per kill of an actor with fac `ForswornFaction` (Skyrim 043599).

Leftovers below a "per" count stay in your inventory. Quest trophies are worth +25.

## Rank buffs (rested only, cumulative values)

| Rank | SPEL | Effects |
|---|---|---|
| I | 0xE8E | Drill (AttackDamageMult +5) |
| II | 0xE8F | Drill (AttackDamageMult +8), Shield Wall (BlockMod +10) |
| III | 0xE90 | Drill (AttackDamageMult +10), Shield Wall (BlockMod +15), Iron Hide (DamageResist +30) |
| IV | 0xE91 | Drill (AttackDamageMult +12), Shield Wall (BlockMod +20), Iron Hide (DamageResist +45), Second Wind (StaminaRateMult +15) |
| V | 0xE92 | Drill (AttackDamageMult +15), Shield Wall (BlockMod +25), Iron Hide (DamageResist +60), Second Wind (StaminaRateMult +20) |

Hunter's Camp rank V for comparison: bows +20% damage, +20% draw, +40% sneak bow, Stamina regen +20%, Detect Animals 60 m.

## Upgrades

| Bit | Rank | Name | Cost | Effect | Pieces |
|---|---|---|---|---|---|
| 0 | I | **War Banners**: Banners at the corners of the camp. | 1x `Leather01` (Skyrim 0DB5D2), 2x `Firewood01` (Skyrim 06F993), 60 gold | decor | `CivilWarBanner01` @ (-462, 156), `CivilWarBanner01` @ (434, 230) |
| 1 | I | **Weapon Racks**: Weapon racks by the forge. | 3x `Firewood01` (Skyrim 06F993), 1x `IngotIron` (Skyrim 05ACE4), 60 gold | decor | `WeaponRackMid` @ (-530, 80), `WeaponRackMid` @ (-514, 115) |
| 2 | I | **War Chest**: A chest that packs up with the camp kit. Provisions go here. | 2x `Firewood01` (Skyrim 06F993), 1x `IngotIron` (Skyrim 05ACE4), 50 gold | site chest (packs up with the kit) | `HW_WarChest` @ (430, 150) |
| 3 | II | **Archery Butts**: Rested here, bows do 10% more damage. | 3x `Firewood01` (Skyrim 06F993), 1x `Leather01` (Skyrim 0DB5D2), 100 gold | rested effect slot 0: Range Drill (MarksmanMod +10) | `ArcheryTarget` @ (480, -71), `ArcheryTarget` @ (482, 26) |
| 4 | II | **Field Kitchen**: Every 2 days bread and a hot meal go to the war chest. | 4x `Firewood01` (Skyrim 06F993), 1x `IngotIron` (Skyrim 05ACE4), 120 gold | provisions every 2 day(s): 1x `FoodBread01A` (Skyrim 065C97), 1x `FoodSalmonCooked` (Skyrim 064B3B) | `CommonTableSquare01` @ (-360, -290) |
| 5 | II | **Sparring Ring**: A trampled ring of hay. Rested here, melee weapons do 10% more damage. | 4x `Firewood01` (Skyrim 06F993), 100 gold | rested effect slot 1: Sparring (OneHandedMod +10), Sparring (TwoHandedMod +10) | `HayMound01` @ (339, -289) |
| 6 | III | **Tactician's Table**: Plan a campaign once a day for Block practice. | 2x `Leather01` (Skyrim 0DB5D2), 1x `IngotSteel` (Skyrim 05ACE5), 250 gold | station `study` (Block) | `HW_RenownTactics` @ (0, -490) |
| 7 | III | **Palisade**: Sharpened stakes along the camp edge. | 8x `Firewood01` (Skyrim 06F993), 200 gold | decor | `TrapWoodSpikeBed01` @ (-311, -179), `TrapWoodSpikeBed01` @ (378, -57) |
| 8 | IV | **Armorer's Stand**: Rested here, armor protects 10% better. | 3x `IngotSteel` (Skyrim 05ACE5), 2x `Leather01` (Skyrim 0DB5D2), 300 gold | rested effect slot 2: Armorer's Care (HeavyArmorMod +10), Armorer's Care (LightArmorMod +10) | `BYOHBYOHMannequinBase01` @ (-436, -250) |
| 9 | IV | **Watch Fire**: A tall brazier keeps watch at night. | 6x `Firewood01` (Skyrim 06F993), 2x `IngotIron` (Skyrim 05ACE4), 250 gold | decor | `WRBrazier01` @ (383, 284) |
| 10 | V | **Warlord's Standard**: Rested here, +25 Health. | 1x `IngotEbony` (Skyrim 05AD9D), 3x `Leather01` (Skyrim 0DB5D2), 500 gold | rested effect slot 0: Range Drill (MarksmanMod +10), Warlord's Standard (Health +25) | `CivilWarBanner02` @ (-420, 88) |
| 11 | V | **Veteran Barracks**: A rack of spare kit for your companions. Followers who sleep with you here wake healed. | 4x `Leather01` (Skyrim 0DB5D2), 8x `Firewood01` (Skyrim 06F993), 500 gold | followers healed and cured on waking | `WeaponRackMid` @ (440, 260) |

## Quests

### Q1. Clear the Roads (QUST 0xE89; unlocks at rank 0)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | kill 5 (fac `BanditFaction` (Skyrim 01BCC0)) | The roads near camp are thick with bandits. Thin them out. | Defeat 5 bandits |
| 20 | 2x `IngotIron` (Skyrim 05ACE4) | Turn their weapons into ingots for the forge. | Bring 2 iron ingots to the Muster Roll |
| 30 | sleep x1 | Rest with the camp. | Sleep at the War Camp |
| 100 | done | The roads are safer. | - |

Reward (SPEL 0xE93 while rested): rested effect Road Warden (OneHandedMod +5); +10 points.

### Q2. The Warlord's Banner (QUST 0xE8A; unlocks at rank I)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | kill 5 (fac `BanditFaction` (Skyrim 01BCC0)) | A bandit warlord flies a stolen war banner. Draw him out. | Defeat 5 more bandits |
| 20 | unique foe `Warlord` at the end of a 3-marker trail | His raiders left a trail. | Defeat the Bandit Warlord |
| 30 | 1x `HW_TrophyWar` (Renzo-Hearthward 000E83) | Hang his banner on the muster roll. | Bring the Warlord's Banner to the Muster Roll |
| 100 | done | The banner flies over your camp now. | - |

Reward (SPEL 0xE94 while rested): rested effect Captured Banner (AttackDamageMult +5); rested effect Captured Banner (Stamina +20).

### Q3. The Old Soldier's Map (QUST 0xE8B; unlocks at rank II)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | enter 3 distinct locations with `LocTypeMilitaryFort` (Skyrim 0130E7) | An old map marks the forts of the Reach and beyond. Scout three. | Scout 3 forts |
| 20 | 2x `IngotSteel` (Skyrim 05ACE5), 1x `Leather01` (Skyrim 0DB5D2) | Draw a proper campaign map. | Bring 2 steel ingots and a leather |
| 30 | build upgrade bit 6 | Build the Tactician's Table. | Build the Tactician's Table |
| 100 | done | The map is pinned to the table. | - |

Reward (SPEL 0xE95 while rested): rested effect Campaigner (BlockMod +10); rested effect Campaigner (CarryWeight +25).

### Q4. Steel and Sinew (QUST 0xE8C; unlocks at rank III)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | hits x100 | Train hard: 100 hits on the dummy. | Land 100 hits on the training dummy |
| 20 | kill 5 (fac `ForswornFaction` (Skyrim 043599)) | Test yourself against the Forsworn. | Defeat 5 Forsworn |
| 30 | sleep x1 | Rest your sore arms. | Sleep at the War Camp |
| 100 | done | You are harder than you were. | - |

Reward (SPEL 0xE96 while rested): rested effect Steel and Sinew (TwoHandedMod +10); rested effect Steel and Sinew (StaminaRateMult +15).

### Q5. The Recruit (QUST 0xE8D; unlocks at rank IV)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | hits x50 | A young recruit asks to train with you. Show her: 50 hits on the dummy. | Land 50 hits on the training dummy |
| 20 | 2x `IngotSteel` (Skyrim 05ACE5), 2x `Leather01` (Skyrim 0DB5D2) | Kit her out. | Bring 2 steel ingots and 2 leathers |
| 30 | sleep x1 | Rest before her first campaign. | Sleep at the War Camp |
| 100 | done | The recruit joins your camp. | - |

Reward (SPEL 0xE97 while rested): companion `Recruit`; rested effect Shield-Sister (DamageResist +20).

## Unique foes

- `Warlord`: **The Bandit Warlord**, base `LCharBanditBoss` (Skyrim 03DF16) (levelled), scale 1.05, Health x1.6. Trail: 3 markers (ACTI 0xE82) 150/50/50 m from the site, the foe 40 m past the last. Drops **Warlord's Banner** (MISC 0xE83, value 150).

## Companion

**Recruit Hilde** (base `WEAdventurerWarriorNordF` (Skyrim 103503), renamed, levelled to you): appears after Q5 at (250, -330) in the site frame, calmed (player faction, aggression 0), stays at the site while it stands and is removed with it. Follow toggle from the board menu only with `bSiteCompanionsFollow=1` (default 0, like `bWolfFollow`).

## Stations

- **Tactician's Table** (ACTI 0xE86, model of `CommonTableSquare01` (Skyrim 02F239), verb "Plan").

## Notes

- Vanilla assets only; no new masters (Skyrim.esm). Dawnguard/HearthFires/Dragonborn forms are looked up at runtime by plugin + local ID.
- No hotkeys, no player dialogue, no scripts: activators + message boxes + event sinks, journal mirrored on scriptless QUST records.
- Co-save: record `HWS1` (all sites), site index 4.
