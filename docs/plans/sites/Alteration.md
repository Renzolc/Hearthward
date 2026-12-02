# Bastion of Stone: Site Ledger design (0.11.0)

Host: lair (Lair.cpp; lesser power). Points: **Resonance**. Base sleep buff (rank 0): SPEL 0x831.
Own FormIDs 0xD70-0xD9F (ESL range, no compaction). Generated from `esp/sites_data.py`; do not edit by hand.

Same model as the Hunter's Camp (0.8.0-0.9.x): a board that takes offerings and opens the ledger, ranks 0-V at 10/35/80/150/260 points, upgrades paid with materials + gold at the needed rank, five journal quests with real stages, and 24-hour rested buffs that only apply while the base sleep buff from this site is active.

## Tiers

| Tier | Name | Rank title | Rank points |
|---|---|---|---|
| 0 | Standing Ring | Stone-Listener | 0 |
| I | Stone Circle | Shaper | 10 |
| II | Henge | Mason of Kynareth | 35 |
| III | Observatory | Stoneward | 80 |
| IV | Bastion | Warden of the Ring | 150 |
| V | Crown of Stone | Keeper of the Thirteen | 260 |

Tier plan images: `/workspace/hearthward-design/sites/Alteration/tier-0-plan.png` ... `tier-5-plan.png` and `tiers-sheet.png` (rendered by `tools/sites_layout.py`; grey = existing pieces, colour = rank needed). Positions are solved by `tools/sites_layout.py --solve` into `esp/sites_placed.json` (no overlap with existing pieces or each other; lair pieces stay on the floor or in the cleared yard ring, camp pieces inside the levelled disk).

## Board

**Resonance Stone** (ACTI 0xD70, model of `GiantObeliskBlue04` (Skyrim 0BB9A2), verb "Attune") at (0, -500), always placed with the site. Menu (MessageBoxMenu, 5 buttons per page + More): Offer / Ledger (quest status and hand-ins) / Build an upgrade / companion actions / Close.

### Offerings

| Item | Per | Points |
|---|---|---|
| `OreIron` (Skyrim 071CF3) | 3 | 1 |
| `OreSilver` (Skyrim 05ACDF) | 2 | 1 |
| `OreCorundum` (Skyrim 05ACDB) | 2 | 1 |
| `OreMoonstone` (Skyrim 05ACE0) | 1 | 1 |
| `OreMalachite` (Skyrim 05ACE1) | 1 | 2 |
| `OreEbony` (Skyrim 05ACDC) | 1 | 3 |
| `OreQuicksilver` (Skyrim 05ACE2) | 1 | 2 |
| `GemAmethyst` (Skyrim 063B46) | 1 | 2 |
| `GemDiamond` (Skyrim 063B47) | 1 | 4 |
| `SoulGemPettyFilled` (Skyrim 02E4E3) | 1 | 1 |
| `SoulGemLesserFilled` (Skyrim 02E4E5) | 1 | 2 |
| `SoulGemCommonFilled` (Skyrim 02E4F3) | 1 | 3 |

Leftovers below a "per" count stay in your inventory. Quest trophies are worth +25.

## Rank buffs (rested only, cumulative values)

| Rank | SPEL | Effects |
|---|---|---|
| I | 0xD7E | Stoneskin (DamageResist +15) |
| II | 0xD7F | Stoneskin (DamageResist +25), Shaper (AlterationMod +5) |
| III | 0xD80 | Stoneskin (DamageResist +35), Shaper (AlterationMod +8), Grounded (ResistShock +10) |
| IV | 0xD81 | Stoneskin (DamageResist +45), Shaper (AlterationMod +10), Grounded (ResistShock +15), Deep Well (Magicka +15) |
| V | 0xD82 | Stoneskin (DamageResist +60), Shaper (AlterationMod +15), Grounded (ResistShock +20), Deep Well (Magicka +25) |

Hunter's Camp rank V for comparison: bows +20% damage, +20% draw, +40% sneak bow, Stamina regen +20%, Detect Animals 60 m.

## Upgrades

| Bit | Rank | Name | Cost | Effect | Pieces |
|---|---|---|---|---|---|
| 0 | I | **Wayfinder Cairns**: Cairns of stacked stone mark the path in. | 2x `OreIron` (Skyrim 071CF3), 40 gold | decor | `GiantObelisk04` @ (-160, -480), `GiantObelisk04` @ (160, -480) |
| 1 | I | **Lodestone Brazier**: A brazier of lodestone at the entrance. | 2x `OreIron` (Skyrim 071CF3), 2x `Firewood01` (Skyrim 06F993), 60 gold | decor | `WRBrazierBowl01` @ (100, -190) |
| 2 | I | **Mineral Cache**: Every 3 days the stones give up a little ore into the Lair Storage. | 2x `Firewood01` (Skyrim 06F993), 60 gold | provisions every 3 day(s): 2x `OreIron` (Skyrim 071CF3), 1x `OreCorundum` (Skyrim 05ACDB) | `RockCartPile01` @ (-480, -210) |
| 3 | II | **Transmutation Table**: Once a day turn up to 3 iron ore into silver ore, or silver into gold (like Transmute Mineral Ore). | 2x `IngotIron` (Skyrim 05ACE4), 1x `OreQuicksilver` (Skyrim 05ACE2), 200 gold | station `transmute` (0) | `HW_ResonanceTable` @ (433, -215) |
| 4 | II | **Kynareth's Windchimes**: Chimes of hawk feathers and iron by the entrance. Rested here, you move 5% faster. | 1x `IngotIron` (Skyrim 05ACE4), 2x `HawkFeathers` (Skyrim 0E7ED0), 120 gold | rested effect slot 0: Light Step (SpeedMult +5) | `Lantern` @ (-100, -190) |
| 5 | II | **Geode Garden**: Crystal clusters glitter between the outer stones. | 1x `GemAmethyst` (Skyrim 063B46), 1x `GemGarnet` (Skyrim 063B45), 150 gold | decor | `GiantObeliskBlue04` @ (450, 190), `GiantObeliskBlue04` @ (-450, 190) |
| 6 | III | **Stargazer**: A Dwemer astrolabe on the yard. Look through it once a day for Alteration practice. | 2x `IngotDwarven` (Skyrim 0DB8A2), 1x `IngotGold` (Skyrim 05AD9E), 300 gold | station `study` (Alteration) | `HW_ResonanceLens` @ (-238, -399) |
| 7 | III | **Ward-Runes**: Runes cut into the floor stones. Rested here, you resist magic 10%. | 2x `OreMoonstone` (Skyrim 05ACE0), 250 gold | rested effect slot 1: Ward-Runes (ResistMagic +10) | - |
| 8 | IV | **Henge Lintel**: A great slab joins the north stones into a henge. | 6x `OreIron` (Skyrim 071CF3), 2x `IngotSteel` (Skyrim 05ACE5), 350 gold | decor | `GiantObelisk03` @ (-103, 451) |
| 9 | IV | **Stone Familiar Plinth**: Rested here, +25 armor rating. | 1x `SoulGemCommonFilled` (Skyrim 02E4F3), 2x `OreMalachite` (Skyrim 05ACE1), 300 gold | rested effect slot 2: Stone Familiar (DamageResist +25) | `DweClutterPedestal01` @ (223, -403) |
| 10 | V | **Crown of Stone**: A tall blue stone crowns the ring. Rested here, Alteration spells are 15% stronger. | 2x `OreEbony` (Skyrim 05ACDC), 1x `GemDiamondFlawless` (Skyrim 06851F), 500 gold | rested effect slot 0: Light Step (SpeedMult +5), Crown of Stone (AlterationPM +15) | `GiantObeliskBlue01` @ (115, 451) |
| 11 | V | **Shaper's Vein**: Every 5 days a little ebony and moonstone ore goes to the Lair Storage. | 1x `IngotEbony` (Skyrim 05AD9D), 2x `IngotQuicksilver` (Skyrim 05ADA0), 400 gold | provisions every 5 day(s): 1x `OreEbony` (Skyrim 05ACDC), 1x `OreMoonstone` (Skyrim 05ACE0) | `RockCartPile01` @ (436, -193) |

## Quests

### Q1. The Thirteen Stones (QUST 0xD79; unlocks at rank 0)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | activate 1 of `DoomstoneWarrior`, `DoomstoneMage`, `DoomstoneThief` | The ring wants to hear the Guardian Stones. Touch one of them. | Touch one of the Guardian Stones |
| 20 | activate 3 of `DoomstoneLady`, `DoomstoneApprentice`, `DoomstoneLover`, `DoomstoneSteed`, `DoomstoneAtronach`, `DoomstoneShadow`, `DoomstoneLord`, `DoomstoneRitual`, `DoomstoneTower`, `DoomstoneSerpent` | Now three of the other standing stones. | Touch 3 more standing stones |
| 30 | sleep x1 | Sleep within the ring and listen. | Sleep at the Bastion |
| 100 | done | The ring hums with the voices of the Thirteen. | - |

Reward (SPEL 0xD83 while rested): rested effect Thirteen Voices (ResistMagic +10); +10 points.

### Q2. Shards of the Sky (QUST 0xD7A; unlocks at rank I)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | 1x `VoidSalts` (Skyrim 03AD60), 1x `FireSalts` (Skyrim 03AD5E), 1x `FrostSalts` (Skyrim 03AD5F) | The resonance needs the salts of the three storms. | Bring Fire, Frost and Void Salts |
| 20 | unique foe `StormShard` at the end of a 3-marker trail | Something answered: a storm atronach bound to a fallen sky-shard. Track it down. | Break the Storm-Bound Shard |
| 30 | 1x `HW_TrophyAlteration` (Renzo-Hearthward 000D73) | Set the shard in the Resonance Stone. | Bring the Sky-Shard to the Resonance Stone |
| 100 | done | The shard sings in the stone. | - |

Reward (SPEL 0xD84 while rested): rested effect Sky-Shard (ResistShock +20); rested effect Sky-Shard (MagickaRateMult +10).

### Q3. Wind of Kynareth (QUST 0xD7B; unlocks at rank II)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | enter 1 of `WhiterunTempleofKynarethLocation` (Skyrim 01F87D) | Kynareth's priests know how to set wind into stone. | Visit the Temple of Kynareth in Whiterun |
| 20 | 3x `HawkFeathers` (Skyrim 0E7ED0), 1x `IngotIron` (Skyrim 05ACE4) | Feathers for the chimes, iron to hang them. | Bring 3 Hawk Feathers and an iron ingot |
| 30 | build upgrade bit 4 | Hang Kynareth's Windchimes. | Build Kynareth's Windchimes |
| 100 | done | The wind never quite stops at the Bastion now. | - |

Reward (SPEL 0xD85 while rested): rested effect Fair Winds (StaminaRateMult +15); rested effect Fair Winds (CarryWeight +25).

### Q4. The Rogue Transmuter (QUST 0xD7C; unlocks at rank III)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | kill 5 (fac `WarlockFaction` (Skyrim 026724)) | A transmuter is stripping standing stones for gold. Thin out the mages who work for him. | Defeat 5 hostile mages |
| 20 | unique foe `Transmuter` at the end of a 3-marker trail | His trail leads into the wild. | Stop the Rogue Transmuter |
| 30 | 1x `HW_TrophyAlteration2` (Renzo-Hearthward 000D74) | Return his stolen stone to the ring. | Bring the Transmuter's Stone to the Resonance Stone |
| 100 | done | The stone is returned. | - |

Reward (SPEL 0xD86 while rested): rested effect Stolen Secrets (AlterationMod +10); provisions every 7 day(s): 1x `IngotGold` (Skyrim 05AD9E).

### Q5. Apprentice of Stone (QUST 0xD7D; unlocks at rank IV)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | cast 25 Alteration spells | A young mage wants to learn stone-craft. Show him: cast 25 Alteration spells. | Cast 25 Alteration spells |
| 20 | 1x `SoulGemCommonFilled` (Skyrim 02E4F3), 2x `OreMoonstone` (Skyrim 05ACE0) | He needs a filled common soul gem and moonstone for his focus. | Bring a filled Common Soul Gem and 2 moonstone ore |
| 30 | sleep x2 | Watch the stars with him. | Sleep at the Bastion twice |
| 100 | done | The apprentice stays to listen to the stones. | - |

Reward (SPEL 0xD87 while rested): companion `StoneApprentice`; rested effect Shared Ward (DamageResist +20).

## Unique foes

- `StormShard`: **Storm-Bound Shard**, base `EncAtronachStorm` (Skyrim 023AA8) (levelled), scale 1.15, Health x1.5. Trail: 3 markers (ACTI 0xD72) 150/50/50 m from the site, the foe 40 m past the last. Drops **Sky-Shard** (MISC 0xD73, value 150).
- `Transmuter`: **The Rogue Transmuter**, base `LCharWarlockBossConjurer` (Skyrim 0E0FFD) (levelled), scale 1.0, Health x1.4. Trail: 3 markers (ACTI 0xD72) 150/50/50 m from the site, the foe 40 m past the last. Drops **Transmuter's Stone** (MISC 0xD74, value 200).

## Companion

**Apprentice Corvin** (base `WEAdventurerBattlemageBretonM` (Skyrim 1034F3), renamed, levelled to you): appears after Q5 at (-60, 160) in the site frame, calmed (player faction, aggression 0), stays at the site while it stands and is removed with it. Follow toggle from the board menu only with `bSiteCompanionsFollow=1` (default 0, like `bWolfFollow`).

## Stations

- **Transmutation Table** (ACTI 0xD76, model of `UpperTableSquare01` (Skyrim 02136C), verb "Transmute").
- **Stargazer** (ACTI 0xD77, model of `DweAstrolabe` (Dawnguard 0190D5), verb "Observe").

## Notes

- Vanilla assets only; no new masters (Skyrim.esm). Dawnguard/HearthFires/Dragonborn forms are looked up at runtime by plugin + local ID.
- No hotkeys, no player dialogue, no scripts: activators + message boxes + event sinks, journal mirrored on scriptless QUST records.
- Co-save: record `HWS1` (all sites), site index 1.
