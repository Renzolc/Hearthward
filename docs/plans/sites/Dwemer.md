# Dwemer Field Station: Site Ledger design (0.13.0)

Host: lair (Lair.cpp; lesser power). Points: **Salvage**. Base sleep buff (rank 0): SPEL 0x833.
Own FormIDs 0xDD0-0xDFF (ESL range, no compaction). Generated from `esp/sites_data.py`; do not edit by hand.

Same model as the Hunter's Camp (0.8.0-0.9.x): a board that takes offerings and opens the ledger, ranks 0-V at 10/35/80/150/260 points, upgrades paid with materials + gold at the needed rank, five journal quests with real stages, and 24-hour rested buffs that only apply while the base sleep buff from this site is active.

## Tiers

| Tier | Name | Rank title | Rank points |
|---|---|---|---|
| 0 | Field Camp | Scavenger | 0 |
| I | Survey Post | Tinker | 10 |
| II | Workshop | Artificer | 35 |
| III | Tonal Lab | Tonal Scholar | 80 |
| IV | Field Station | Arch-Artificer | 150 |
| V | Lost City Outpost | Heir of the Deep Folk | 260 |

Tier plan images: `/workspace/hearthward-design/sites/Dwemer/tier-0-plan.png` ... `tier-5-plan.png` and `tiers-sheet.png` (rendered by `tools/sites_layout.py`; grey = existing pieces, colour = rank needed). Positions are solved by `tools/sites_layout.py --solve` into `esp/sites_placed.json` (no overlap with existing pieces or each other; lair pieces stay on the floor or in the cleared yard ring, camp pieces inside the levelled disk).

## Board

**Salvage Ledger** (ACTI 0xDD0, model of `DweClutterPedestal01` (Skyrim 068762), verb "Hand in Salvage") at (4, -460), always placed with the site. Menu (MessageBoxMenu, 5 buttons per page + More): Offer / Ledger (quest status and hand-ins) / Build an upgrade / companion actions / Close.

### Offerings

| Item | Per | Points |
|---|---|---|
| `DwarvenScrapMetal` (Skyrim 0C886A) | 1 | 1 |
| `DwarvenScrapBent` (Skyrim 0C886C) | 1 | 1 |
| `DwarvenScrapLever` (Skyrim 0C886E) | 1 | 1 |
| `DwarvenScrapLever02` (Skyrim 0C8870) | 1 | 1 |
| `DwarvenGyro` (Skyrim 0C8868) | 1 | 3 |
| `DwarvenCog` (Skyrim 0AEBF1) | 1 | 1 |
| `IngotDwarven` (Skyrim 0DB8A2) | 1 | 2 |
| `DwarvenOil` (Skyrim 0F11C0) | 2 | 1 |
| `DwarvenCenturionDynamo` (Skyrim 0F4983) | 1 | 10 |

Also: +1 per kill of an actor with kw `ActorTypeDwarven` (Skyrim 01397A).

Leftovers below a "per" count stay in your inventory. Quest trophies are worth +25.

## Rank buffs (rested only, cumulative values)

| Rank | SPEL | Effects |
|---|---|---|
| I | 0xDDE | Steady Hammer (SmithingMod +5) |
| II | 0xDDF | Steady Hammer (SmithingMod +8), Tonal Ward (ResistShock +10) |
| III | 0xDE0 | Steady Hammer (SmithingMod +10), Tonal Ward (ResistShock +15), Dwemer Plate (HeavyArmorMod +10) |
| IV | 0xDE1 | Steady Hammer (SmithingMod +12), Tonal Ward (ResistShock +20), Dwemer Plate (HeavyArmorMod +15), Fine Mechanisms (LockpickingMod +15) |
| V | 0xDE2 | Steady Hammer (SmithingMod +15), Tonal Ward (ResistShock +25), Dwemer Plate (HeavyArmorMod +20), Fine Mechanisms (LockpickingMod +20) |

Hunter's Camp rank V for comparison: bows +20% damage, +20% draw, +40% sneak bow, Stamina regen +20%, Detect Animals 60 m.

## Upgrades

| Bit | Rank | Name | Cost | Effect | Pieces |
|---|---|---|---|---|---|
| 0 | I | **Survey Lanterns**: Dwemer lanterns light the yard. | 2x `DwarvenScrapMetal` (Skyrim 0C886A), 40 gold | decor | `DweFloorLantern` @ (-430, -250), `DweFloorLantern` @ (440, -221) |
| 1 | I | **Scrap Bin**: Every 3 days a little scrap and Dwarven oil go to the Lair Storage. | 2x `Firewood01` (Skyrim 06F993), 40 gold | provisions every 3 day(s): 1x `DwarvenScrapMetal` (Skyrim 0C886A), 1x `DwarvenOil` (Skyrim 0F11C0) | `RockCartPile01` @ (-500, 100) |
| 2 | I | **Gear Works**: A turning gear assembly behind the station. | 1x `DwarvenCog` (Skyrim 0AEBF1), 60 gold | decor | `DwePipeGearAssembly02` @ (0, 510) |
| 3 | II | **Smelting Crucible**: Once a day, melt up to 5 pieces of large Dwemer scrap into Dwarven metal ingots. | 2x `IngotDwarven` (Skyrim 0DB8A2), 3x `Firewood01` (Skyrim 06F993), 200 gold | station `transmute` (1) | `HW_SalvageCrucible` @ (500, 0) |
| 4 | II | **Tonal Resonator**: Rested here, you resist shock 15%. | 1x `DwarvenGyro` (Skyrim 0C8868), 1x `IngotDwarven` (Skyrim 0DB8A2), 150 gold | rested effect slot 0: Resonator (ResistShock +15) | `DwePipeValve01` @ (-480, -110) |
| 5 | II | **Tinker's Bench**: Rested here, you smith 10% better. | 2x `IngotIron` (Skyrim 05ACE4), 1x `Leather01` (Skyrim 0DB5D2), 150 gold | rested effect slot 1: Tinker's Hands (SmithingMod +10) | `DweFurnitureTableSqA01` @ (225, 390) |
| 6 | III | **Lexicon Reader**: Study a Dwemer lexicon once a day for Smithing practice. | 3x `IngotDwarven` (Skyrim 0DB8A2), 1x `GemSapphire` (Skyrim 063B44), 300 gold | station `study` (Smithing) | `HW_SalvageLexicon` @ (-263, 356) |
| 7 | III | **Steam Vent**: A warm steam vent keeps the station dry. | 2x `DwarvenOil` (Skyrim 0F11C0), 2x `IngotDwarven` (Skyrim 0DB8A2), 250 gold | decor | `DwePipe1wayVent01` @ (444, 124) |
| 8 | IV | **Automaton Dock**: A centurion bust watches the yard. Rested here, +30 armor rating. | 1x `DwarvenCenturionDynamo` (Skyrim 0F4983), 4x `IngotDwarven` (Skyrim 0DB8A2), 400 gold | rested effect slot 2: Automaton Guard (DamageResist +30) | `DweCenturionBust01` @ (-103, 345) |
| 9 | IV | **Aetherial Lens**: A small astrolabe turns slowly in the yard. | 1x `GemSapphireFlawless` (Skyrim 068523), 2x `IngotDwarven` (Skyrim 0DB8A2), 350 gold | decor | `DweAstrolabe` @ (381, -315) |
| 10 | V | **Heart Stone Engine**: A boiler hums behind the station. Rested here, you resist shock 25% and regenerate Stamina 20% faster. | 2x `DwarvenCenturionDynamo` (Skyrim 0F4983), 1x `IngotEbony` (Skyrim 05AD9D), 600 gold | rested effect slot 0: Resonator (ResistShock +25), Heart Engine (StaminaRateMult +20) | `DwePipeBoiler01` @ (41, 424) |
| 11 | V | **Deep Folk Vault**: Every 5 days a Dwarven ingot and a gyro go to the Lair Storage. | 5x `IngotDwarven` (Skyrim 0DB8A2), 2x `IngotGold` (Skyrim 05AD9E), 500 gold | provisions every 5 day(s): 1x `IngotDwarven` (Skyrim 0DB8A2), 1x `DwarvenGyro` (Skyrim 0C8868) | `DweShelf01` @ (-383, -328) |

## Quests

### Q1. Spare Parts (QUST 0xDD9; unlocks at rank 0)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | 3x `DwarvenScrapMetal` (Skyrim 0C886A), 1x `DwarvenCog` (Skyrim 0AEBF1) | The station is missing parts. Bring scrap and a cog. | Bring 3 Dwarven scrap metal and a Dwarven cog |
| 20 | kill 3 (kw `ActorTypeDwarven` (Skyrim 01397A)) | Spares come cheapest from automatons that still move. | Break 3 Dwemer automatons |
| 30 | sleep x1 | Sleep while the station runs in its new parts. | Sleep at the Field Station |
| 100 | done | The station hums. | - |

Reward (SPEL 0xDE3 while rested): rested effect Spare Parts (SmithingMod +5); +10 points.

### Q2. The Tonal Lexicon (QUST 0xDDA; unlocks at rank I)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | enter 1 distinct locations with `LocTypeDwarvenAutomatons` (Skyrim 0130E3) | A tonal lexicon could tune the station. Search a Dwemer ruin. | Enter a Dwemer ruin |
| 20 | unique foe `Centurion` at the end of a 3-marker trail | A rogue centurion carries a lexicon in its chest. Track its tremors. | Destroy the Rogue Centurion |
| 30 | 1x `HW_TrophyDwemer` (Renzo-Hearthward 000DD3) | Fit the lexicon into the ledger. | Bring the Tonal Lexicon to the Salvage Ledger |
| 100 | done | The station sings in tune. | - |

Reward (SPEL 0xDE4 while rested): rested effect Tonal Tuning (ResistShock +20); rested effect Tonal Tuning (HeavyArmorMod +10).

### Q3. Zenithar's Bargain (QUST 0xDDB; unlocks at rank II)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | enter 1 of `MarkarthLocation` (Skyrim 018A59) | The smiths of Markarth trade in Dwemer metal. | Visit Markarth |
| 20 | 3x `IngotDwarven` (Skyrim 0DB8A2), 500 gold | Strike a bargain: Dwarven ingots and gold for their secrets. | Bring 3 Dwarven metal ingots and 500 gold |
| 30 | build upgrade bit 5 | Build the Tinker's Bench to use what you learned. | Build the Tinker's Bench |
| 100 | done | A good bargain. | - |

Reward (SPEL 0xDE5 while rested): rested effect Zenithar's Bargain (SpeechcraftMod +10); provisions every 3 day(s): 1x `IngotDwarven` (Skyrim 0DB8A2).

### Q4. Deep Survey (QUST 0xDDC; unlocks at rank III)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | enter 3 distinct locations with `LocTypeDwarvenAutomatons` (Skyrim 0130E3) | Map three Dwemer ruins. | Survey 3 Dwemer ruins |
| 20 | 2x `DwarvenGyro` (Skyrim 0C8868), 1x `GemSapphire` (Skyrim 063B44) | Fit a survey lens. | Bring 2 Dwarven gyros and a flawed sapphire |
| 30 | sleep x1 | Sleep on your notes. | Sleep at the Field Station |
| 100 | done | The survey is complete. | - |

Reward (SPEL 0xDE6 while rested): rested effect Deep Survey (LockpickingMod +15); rested effect Deep Survey (CarryWeight +25).

### Q5. The Spider Assistant (QUST 0xDDD; unlocks at rank IV)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | 1x `DwarvenCenturionDynamo` (Skyrim 0F4983), 2x `DwarvenGyro` (Skyrim 0C8868) | Rebuild a spider worker: a dynamo core and gyros. | Bring a Centurion Dynamo Core and 2 Dwarven gyros |
| 20 | kill 5 (kw `ActorTypeDwarven` (Skyrim 01397A)) | It needs parts only working automatons carry. | Break 5 more automatons |
| 30 | sleep x1 | Let it wind up overnight. | Sleep at the Field Station |
| 100 | done | A spider worker now tends the station. | - |

Reward (SPEL 0xDE7 while rested): companion `Spider`; rested effect Spider Assistant (SmithingMod +5).

## Unique foes

- `Centurion`: **Rogue Centurion**, base `EncDwarvenCenturion01` (Skyrim 10F9B9) (levelled), scale 1.0, Health x1.3. Trail: 3 markers (ACTI 0xDD2) 150/50/50 m from the site, the foe 40 m past the last. Drops **Tonal Lexicon** (MISC 0xDD3, value 250).

## Companion

**Spider Worker** (base `EncDwarvenSpider01` (Skyrim 10EC86), renamed, levelled to you): appears after Q5 at (60, -60) in the site frame, calmed (player faction, aggression 0), stays at the site while it stands and is removed with it. Follow toggle from the board menu only with `bSiteCompanionsFollow=1` (default 0, like `bWolfFollow`).

## Stations

- **Smelting Crucible** (ACTI 0xDD6, model of `DLC2DweClutterBrazierPed01` (Dragonborn 020FDD), verb "Smelt").
- **Lexicon Reader** (ACTI 0xDD7, model of `DweClutterPedestal01` (Skyrim 068762), verb "Study").

## Notes

- Vanilla assets only; no new masters (Skyrim.esm). Dawnguard/HearthFires/Dragonborn forms are looked up at runtime by plugin + local ID.
- No hotkeys, no player dialogue, no scripts: activators + message boxes + event sinks, journal mirrored on scriptless QUST records.
- Co-save: record `HWS1` (all sites), site index 3.
