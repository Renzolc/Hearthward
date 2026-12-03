# Sanctuary of Mara's Mercy: Site Ledger design (0.10.0)

Host: lair (Lair.cpp; lesser power). Points: **Mercy**. Base sleep buff (rank 0): SPEL 0x830.
Own FormIDs 0xD40-0xD6F (ESL range, no compaction). Generated from `esp/sites_data.py`; do not edit by hand.

Same model as the Hunter's Camp (0.8.0-0.9.x): a board that takes offerings and opens the ledger, ranks 0-V at 10/35/80/150/260 points, upgrades paid with materials + gold at the needed rank, five journal quests with real stages, and 24-hour rested buffs that only apply while the base sleep buff from this site is active.

## Tiers

| Tier | Name | Rank title | Rank points |
|---|---|---|---|
| 0 | Wayside Shrine | Novice of Mercy | 0 |
| I | Pilgrim's Rest | Almsgiver | 10 |
| II | Hospice | Caretaker | 35 |
| III | Sanctuary | Healer | 80 |
| IV | Temple of Mercy | Matron of Mercy | 150 |
| V | Mara's Own Hearth | Hand of Mara | 260 |

Tier plan images: `/workspace/hearthward-design/sites/Restoration/tier-0-plan.png` ... `tier-5-plan.png` and `tiers-sheet.png` (rendered by `tools/sites_layout.py`; grey = existing pieces, colour = rank needed). Positions are solved by `tools/sites_layout.py --solve` into `esp/sites_placed.json` (no overlap with existing pieces or each other; lair pieces stay on the floor or in the cleared yard ring, camp pieces inside the levelled disk).

## Board

**Votive Ledger** (ACTI 0xD40, model of `NobleLectern01` (Skyrim 0F4B4B), verb "Make an Offering") at (300, -235), always placed with the site. Menu (MessageBoxMenu, 5 buttons per page + More): Offer / Ledger (quest status and hand-ins) / Build an upgrade / companion actions / Close.

### Offerings

| Item | Per | Points |
|---|---|---|
| `RestoreHealth01` (Skyrim 03EADD) | 1 | 1 |
| `RestoreHealth02` (Skyrim 03EADE) | 1 | 1 |
| `RestoreHealth03` (Skyrim 03EADF) | 1 | 2 |
| `RestoreHealth04` (Skyrim 03EAE3) | 1 | 2 |
| `RestoreHealth05` (Skyrim 039BE4) | 1 | 3 |
| `RestoreHealth06` (Skyrim 039BE5) | 1 | 4 |
| `CureDisease` (Skyrim 0AE723) | 1 | 3 |
| `Lavender` (Skyrim 045C28) | 3 | 1 |
| `MountainFlower01Blue` (Skyrim 077E1C) | 3 | 1 |
| `ReligiousMaraLove` (Skyrim 0C891B) | 1 | 10 |

Also: +1 per kill of an actor with kw `ActorTypeUndead` (Skyrim 013796).

Leftovers below a "per" count stay in your inventory. Quest trophies are worth +25.

## Rank buffs (rested only, cumulative values)

| Rank | SPEL | Effects |
|---|---|---|
| I | 0xD4E | Gentle Hands (RestorationMod +5) |
| II | 0xD4F | Gentle Hands (RestorationMod +8), Quiet Mind (MagickaRateMult +10) |
| III | 0xD50 | Gentle Hands (RestorationMod +10), Quiet Mind (MagickaRateMult +15), Clean Blood (PoisonResist +15) |
| IV | 0xD51 | Gentle Hands (RestorationMod +12), Quiet Mind (MagickaRateMult +15), Clean Blood (PoisonResist +25), Warm Heart (Health +15) |
| V | 0xD52 | Gentle Hands (RestorationMod +15), Quiet Mind (MagickaRateMult +20), Clean Blood (PoisonResist +30), Warm Heart (Health +25) |

Hunter's Camp rank V for comparison: bows +20% damage, +20% draw, +40% sneak bow, Stamina regen +20%, Detect Animals 60 m.

## Upgrades

| Bit | Rank | Name | Cost | Effect | Pieces |
|---|---|---|---|---|---|
| 0 | I | **Pilgrim Candles**: Tall candelabra on the outer steps light the way in. | 1x `IngotIron` (Skyrim 05ACE4), 50 gold | decor | `ImpCandelabraCandle02` @ (-440, 30), `ImpCandelabraCandle02` @ (440, -30) |
| 1 | I | **Herbalist's Planters**: Two planters of lavender and mountain flower. Every 2 days a few herbs go to the Lair Storage. | 2x `Firewood01` (Skyrim 06F993), 60 gold | provisions every 2 day(s): 1x `Lavender` (Skyrim 045C28), 1x `MountainFlower01Blue` (Skyrim 077E1C), 1x `Wheat` (Skyrim 04B0BA) | `HHBigPlanter01` @ (-250, -370), `HHBigPlanter01` @ (230, -410) |
| 2 | I | **Cot for the Sick**: Clean linens and a washbasin for the sick on the west steps. Rested here, you resist disease 50%. | 1x `Leather01` (Skyrim 0DB5D2), 2x `Firewood01` (Skyrim 06F993), 40 gold | rested effect slot 0: Hardy (ResistDisease +50) | `NobleWashBasin01` @ (-420, -60) |
| 3 | II | **Healing Font**: A basin blessed in Mara's name: cures disease and restores Health, Magicka and Stamina (once an hour). | 1x `IngotSilver` (Skyrim 05ACE3), 2x `SaltPile` (Skyrim 034CDF), 150 gold | station `cure` (0) | `HW_MercyFont` @ (330, 250) |
| 4 | II | **Apothecary's Shelf**: Every 3 days a Potion of Healing and a Cure Disease potion go to the Lair Storage. | 3x `Firewood01` (Skyrim 06F993), 1x `IngotIron` (Skyrim 05ACE4), 120 gold | provisions every 3 day(s): 1x `RestoreHealth02` (Skyrim 03EADE), 1x `CureDisease` (Skyrim 0AE723) | `UpperShelf02` @ (405, -128) |
| 5 | II | **Reliquary of Mara**: Candles and a silver bowl before the statue. Rested here, healing spells are 10% stronger. | 1x `IngotGold` (Skyrim 05AD9E), 200 gold | rested effect slot 1: Mara's Devotion (RestorationPM +10) | `SovCandleStick03Static` @ (-250, 380), `HW_Deco_SilverBowl01` @ (-215, 395) |
| 6 | III | **Scriptorium**: A lectern of healing texts. Read it once a day for Restoration practice. | 2x `IngotIron` (Skyrim 05ACE4), 1x `Leather01` (Skyrim 0DB5D2), 250 gold | station `study` (Restoration) | `HW_MercyLectern` @ (-345, -175) |
| 7 | III | **Bell of Mercy**: A bronze bowl-bell on the north steps. Rested here, you regenerate Health 20% faster. | 2x `IngotIron` (Skyrim 05ACE4), 1x `IngotSilver` (Skyrim 05ACE3), 250 gold | rested effect slot 2: Bell of Mercy (HealRateMult +20) | `RiftenTempleofMaraBowl01` @ (200, 400) |
| 8 | IV | **Hospice Ward**: The follower beds get clean linens. Followers who sleep with you here wake fully healed (Health, Magicka, Stamina). | 2x `Leather01` (Skyrim 0DB5D2), 4x `Firewood01` (Skyrim 06F993), 300 gold | followers fully healed on waking | - |
| 9 | IV | **Lanterns of the Eight**: Braziers burn on the outer ring. | 2x `IngotSilver` (Skyrim 05ACE3), 300 gold | decor | `ImpBrazier01` @ (-331, -282), `ImpBrazier01` @ (300, -320), `ImpBrazier01` @ (-130, 410), `ImpBrazier01` @ (359, 180) |
| 10 | V | **Mara's Hearthstone**: A ruby hearthstone on the bowl by the entrance. Rested here: immune to disease, +25 Health. | 2x `IngotGold` (Skyrim 05AD9E), 1x `GemRubyFlawless` (Skyrim 068522), 500 gold | rested effect slot 0: Hardy (ResistDisease +100), Mara's Hearthstone (Health +25) | `HW_Deco_SilverBowl01` @ (-158, -373) |
| 11 | V | **Bridal Candles**: Candles for a wedding night. Sleeping here near your spouse grants the Lover's Comfort. | 2x `IngotSilver` (Skyrim 05ACE3), 1x `GemAmethystFlawless` (Skyrim 06851E), 400 gold | Lover's Comfort when your spouse is near | `SovCandleStick03Static` @ (260, 380), `SovCandleStick03Static` @ (160, 410) |

## Quests

### Q1. The Fevered Pilgrim (QUST 0xD49; unlocks at rank 0)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | 1x `CureDisease` (Skyrim 0AE723) | A pilgrim came to the shrine burning with fever. A Cure Disease potion would help. | Bring a Cure Disease potion to the Votive Ledger |
| 20 | sleep x1 | I gave the pilgrim the cure. She needs a night of rest by the shrine. | Sleep at the sanctuary |
| 30 | 2x `Lavender` (Skyrim 045C28), 2x `MountainFlower01Blue` (Skyrim 077E1C) | The fever broke. She asked for herbs for a poultice. | Bring 2 Lavender and 2 Blue Mountain Flowers |
| 100 | done | The pilgrim went on her way and left a blessing on the sanctuary. | - |

Reward (SPEL 0xD53 while rested): rested effect Pilgrim's Blessing (ResistDisease +25); +10 points.

### Q2. The Restless Dead (QUST 0xD4A; unlocks at rank I)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | kill 10 (kw `ActorTypeUndead` (Skyrim 013796)) | Mara grieves for the restless dead. Lay ten of them to rest. | Lay 10 undead to rest |
| 20 | unique foe `HollowPriest` at the end of a 3-marker trail | They whisper of a priest who wears death like a robe. Follow the cold trail. | Lay the Hollow Priest to rest |
| 30 | 1x `HW_TrophyRestoration` (Renzo-Hearthward 000D43) | His censer still smokes. Set it on the Votive Ledger. | Bring the Hollow Censer to the Votive Ledger |
| 100 | done | The censer burns clean now. | - |

Reward (SPEL 0xD54 while rested): rested effect Warm Vigil (ResistFrost +15); rested effect Warm Vigil (ResistMagic +5).

### Q3. A Knot of Two Hearts (QUST 0xD4B; unlocks at rank II)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | enter 1 of `RiftenTempleofMaraLocation` (Skyrim 02264E) | The priests of Mara in Riften keep the old rites of the sanctuary. | Visit the Temple of Mara in Riften |
| 20 | 1x `ReligiousMaraLove` (Skyrim 0C891B), 1x `IngotSilver` (Skyrim 05ACE3) | They asked for an Amulet of Mara and silver to bless a new hearth. | Bring an Amulet of Mara and a silver ingot |
| 30 | build upgrade bit 5 | Raise the Reliquary of Mara to keep the blessing. | Build the Reliquary of Mara |
| 100 | done | Mara knots her blessing into the sanctuary. | - |

Reward (SPEL 0xD55 while rested): rested effect Mara's Embrace (HealRateMult +15); 1x `ReligiousMaraLove` (Skyrim 0C891B) once.

### Q4. The Garden of Mercy (QUST 0xD4C; unlocks at rank III)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | build upgrade bit 1 | A garden needs planters first. | Build the Herbalist's Planters |
| 20 | 3x `Lavender` (Skyrim 045C28), 3x `MountainFlower01Blue` (Skyrim 077E1C), 3x `Wheat` (Skyrim 04B0BA) | Seed the planters. | Bring 3 each of Lavender, Blue Mountain Flower and Wheat |
| 30 | wait x3 | Tend the garden for three days. | Let the garden grow (3 days) |
| 100 | done | The garden blooms in any weather. | - |

Reward (SPEL 0xD56 while rested): provisions every 2 day(s): 1x `RestoreHealth03` (Skyrim 03EADF), 1x `RestoreMagicka02` (Skyrim 03EAE1); rested effect Green Thumb (AlchemyMod +10).

### Q5. The Acolyte (QUST 0xD4D; unlocks at rank IV)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | cast 25 Restoration spells | A young priestess asks to learn from you. Show her healing: cast 25 Restoration spells. | Cast 25 Restoration spells |
| 20 | 3x `RestoreHealth03` (Skyrim 03EADF) | She wants to keep potions for the needy. | Bring 3 Potions of Vigorous Healing |
| 30 | sleep x2 | Let her keep vigil with you. | Sleep at the sanctuary twice |
| 100 | done | The acolyte stays to tend the sanctuary. | - |

Reward (SPEL 0xD57 while rested): companion `Acolyte`; rested effect Shared Prayer (RestorationMod +5).

## Unique foes

- `HollowPriest`: **The Hollow Priest**, base `LCharWarlockBossNecro` (Skyrim 0E104F) (levelled), scale 1.05, Health x1.5. Trail: 3 markers (ACTI 0xD42) 150/50/50 m from the site, the foe 40 m past the last. Drops **Hollow Censer** (MISC 0xD43, value 150).

## Companion

**Acolyte Ilsabet** (base `WEAdventurerSpellswordBretonF` (Skyrim 1034FB), renamed, levelled to you): appears after Q5 at (-300, 120) in the site frame, calmed (player faction, aggression 0), stays at the site while it stands and is removed with it. Follow toggle from the board menu only with `bSiteCompanionsFollow=1` (default 0, like `bWolfFollow`). Heals you once per day when you sleep at the site.

## Stations

- **Healing Font** (ACTI 0xD46, model of `NobleWashBasin01` (Skyrim 0C4BBE), verb "Pray").
- **Book of Mercy** (ACTI 0xD47, model of `NobleLectern01` (Skyrim 0F4B4B), verb "Read").

## Notes

- Vanilla assets only; no new masters (Skyrim.esm). Dawnguard/HearthFires/Dragonborn forms are looked up at runtime by plugin + local ID.
- No hotkeys, no player dialogue, no scripts: activators + message boxes + event sinks, journal mirrored on scriptless QUST records.
- Co-save: record `HWS1` (all sites), site index 0.
