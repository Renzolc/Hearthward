# Nomad's Caravan: Site Ledger design (0.16.0)

Host: camp bundle (Bundles.cpp; dropped kit). Points: **Fortune**. Base sleep buff (rank 0): SPEL 0xFB0 (new: Wayfarer's Rest, the caravan had no sleep buff).
Own FormIDs 0xF80-0xFAF (ESL range, no compaction). Generated from `esp/sites_data.py`; do not edit by hand.

Same model as the Hunter's Camp (0.8.0-0.9.x): a board that takes offerings and opens the ledger, ranks 0-V at 10/35/80/150/260 points, upgrades paid with materials + gold at the needed rank, five journal quests with real stages, and 24-hour rested buffs that only apply while the base sleep buff from this site is active.

## Tiers

| Tier | Name | Rank title | Rank points |
|---|---|---|---|
| 0 | Peddler's Cart | Peddler | 0 |
| I | Trade Caravan | Trader | 10 |
| II | Merchant Train | Merchant | 35 |
| III | Market Caravan | Caravan Master | 80 |
| IV | Grand Caravan | Merchant Prince | 150 |
| V | Caravan of the Sands | Lord of the Roads | 260 |

Tier plan images: `/workspace/hearthward-design/sites/Caravan/tier-0-plan.png` ... `tier-5-plan.png` and `tiers-sheet.png` (rendered by `tools/sites_layout.py`; grey = existing pieces, colour = rank needed). Positions are solved by `tools/sites_layout.py --solve` into `esp/sites_placed.json` (no overlap with existing pieces or each other; lair pieces stay on the floor or in the cleared yard ring, camp pieces inside the levelled disk).

## Board

**Trader's Ledger** (ACTI 0xF80, model of `SMarketStall03` (Skyrim 0FA23D), verb "Settle Accounts") at (430, 50), always placed with the site. Menu (MessageBoxMenu, 5 buttons per page + More): Offer / Ledger (quest status and hand-ins) / Build an upgrade / companion actions / Close.

### Offerings

| Item | Per | Points |
|---|---|---|
| `Gold001` (Skyrim 00000F) | 100 | 1 |
| `GemGarnet` (Skyrim 063B45) | 1 | 1 |
| `GemAmethyst` (Skyrim 063B46) | 1 | 1 |
| `GemRuby` (Skyrim 063B42) | 1 | 2 |
| `GemSapphire` (Skyrim 063B44) | 1 | 2 |
| `GemEmerald` (Skyrim 063B43) | 1 | 3 |
| `GemDiamond` (Skyrim 063B47) | 1 | 4 |
| `IngotGold` (Skyrim 05AD9E) | 1 | 2 |
| `IngotSilver` (Skyrim 05ACE3) | 1 | 1 |
| `SaltPile` (Skyrim 034CDF) | 5 | 1 |

Also: +3 per caravan trip.

Leftovers below a "per" count stay in your inventory. Quest trophies are worth +25.

## Rank buffs (rested only, cumulative values)

| Rank | SPEL | Effects |
|---|---|---|
| I | 0xF8E | Silver Tongue (SpeechcraftMod +5) |
| II | 0xF8F | Silver Tongue (SpeechcraftMod +8), Pack Mule (CarryWeight +25) |
| III | 0xF90 | Silver Tongue (SpeechcraftMod +10), Pack Mule (CarryWeight +40), Road Legs (StaminaRateMult +15) |
| IV | 0xF91 | Silver Tongue (SpeechcraftMod +12), Pack Mule (CarryWeight +50), Road Legs (StaminaRateMult +20), Light Fingers (PickpocketMod +10) |
| V | 0xF92 | Silver Tongue (SpeechcraftMod +15), Pack Mule (CarryWeight +75), Road Legs (StaminaRateMult +25), Light Fingers (PickpocketMod +15) |

Hunter's Camp rank V for comparison: bows +20% damage, +20% draw, +40% sneak bow, Stamina regen +20%, Detect Animals 60 m.

## Upgrades

| Bit | Rank | Name | Cost | Effect | Pieces |
|---|---|---|---|---|---|
| 0 | I | **Lantern Posts**: Lanterns hung around the wagon circle. | 2x `Firewood01` (Skyrim 06F993), 1x `IngotIron` (Skyrim 05ACE4), 40 gold | decor | `Lantern` @ (-420, 0), `Lantern` @ (380, -300) |
| 1 | I | **Spice Crates**: Every 2 days salt and grain go to the caravan trunk. | 2x `Firewood01` (Skyrim 06F993), 60 gold | provisions every 2 day(s): 2x `SaltPile` (Skyrim 034CDF), 1x `Wheat` (Skyrim 04B0BA) | `CommonCrate01` @ (463, 156), `CommonCrate02` @ (380, 348) |
| 2 | I | **Road Shrine of Zenithar**: A small shrine to the god of trade. | 1x `IngotIron` (Skyrim 05ACE4), 80 gold | decor | `ShrineofZenithar` @ (-530, 60) |
| 3 | II | **Market Stall**: Sell loot at the stall: once a day, sell up to 500 gold of goods at 60% of value. | 4x `Firewood01` (Skyrim 06F993), 1x `Leather01` (Skyrim 0DB5D2), 200 gold | station `trade` (0) | `HW_FortuneStall` @ (378, -133) |
| 4 | II | **Pack Mule Harness**: A handcart rigged for a mule. Rested here, +25 carry weight. | 2x `Leather01` (Skyrim 0DB5D2), 4x `LeatherStrips` (Skyrim 0800E4), 150 gold | rested effect slot 0: Harness (CarryWeight +25) | `HandCart01` @ (-480, -150) |
| 5 | II | **Strongbox**: Interest: every day 25 gold goes to the caravan trunk. | 2x `IngotIron` (Skyrim 05ACE4), 150 gold | provisions every 1 day(s): 25x `Gold001` (Skyrim 00000F) | `StrongBox` @ (21, 70) |
| 6 | III | **Haggler's Table**: Rehearse your patter once a day for Speech practice. | 3x `Firewood01` (Skyrim 06F993), 1x `IngotSilver` (Skyrim 05ACE3), 250 gold | station `study` (Speech) | `HW_FortuneTable` @ (-405, 293) |
| 7 | III | **Zenithar's Favor**: Gild the road shrine. Rested here, prices are better (Speech +10). | 1x `IngotGold` (Skyrim 05AD9E), 250 gold | rested effect slot 1: Zenithar's Favor (SpeechcraftMod +10) | - |
| 8 | IV | **Second Wagon**: A second wagon joins the train. | 8x `Firewood01` (Skyrim 06F993), 2x `IngotIron` (Skyrim 05ACE4), 400 gold | decor | `VendorCartStatic01` @ (-290, -88) |
| 9 | IV | **Guards' Fire**: A second fire for the caravan guards. Rested here, +25 armor rating. | 6x `Firewood01` (Skyrim 06F993), 250 gold | rested effect slot 2: Guarded Road (DamageResist +25) | `Campfire01Off` @ (144, -402) |
| 10 | V | **Silk Pavilion**: A silk-hung stall. Rested here, +50 carry weight and faster healing. | 4x `Leather01` (Skyrim 0DB5D2), 1x `IngotGold` (Skyrim 05AD9E), 600 gold | rested effect slot 0: Harness (CarryWeight +50), Silk Pavilion (HealRateMult +20) | `SMarketStall01` @ (-140, 420) |
| 11 | V | **Factor's Office**: Every 3 days 100 gold of trade profit goes to the caravan trunk. | 2x `IngotGold` (Skyrim 05AD9E), 1x `GemEmeraldFlawless` (Skyrim 068520), 500 gold | provisions every 3 day(s): 100x `Gold001` (Skyrim 00000F) | `NobleChestDrawers01` @ (245, 454) |

## Quests

### Q1. The Long Road (QUST 0xF89; unlocks at rank 0)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | enter 3 distinct locations with `LocTypeCity` (Skyrim 013168) | A caravan lives by its routes. Visit three of the great cities. | Visit 3 cities |
| 20 | trips x1 | Travel with the caravan. | Travel with the caravan once |
| 30 | sleep x1 | Rest at the wagons. | Sleep at the caravan |
| 100 | done | The roads know your wheels. | - |

Reward (SPEL 0xF93 while rested): rested effect Long Road (StaminaRateMult +10); +10 points.

### Q2. The Bandit Toll (QUST 0xF8A; unlocks at rank I)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | kill 5 (fac `BanditFaction` (Skyrim 01BCC0)) | Bandits keep demanding tolls on your route. | Defeat 5 bandits |
| 20 | unique foe `Tollkeeper` at the end of a 3-marker trail | Their tollkeeper hides off the road. | Defeat the Tollkeeper |
| 30 | 1x `HW_TrophyCaravan` (Renzo-Hearthward 000F83) | Return the toll purse to your ledger. | Bring the Toll Purse to the Trader's Ledger |
| 100 | done | No more tolls. | - |

Reward (SPEL 0xF94 while rested): rested effect Toll-Breaker (OneHandedMod +10); rested effect Toll-Breaker (CarryWeight +25).

### Q3. Ledger of Debts (QUST 0xF8B; unlocks at rank II)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | enter 3 distinct locations with `LocTypeInn` (Skyrim 01CB87) | Three innkeepers owe the caravan money. Call on them. | Visit 3 inns |
| 20 | 300 gold | Square the books: the debts are paid, minus your expenses. | Pay 300 gold into the Trader's Ledger |
| 30 | trips x2 | Travel twice more. | Travel with the caravan twice |
| 100 | done | Accounts settled. | - |

Reward (SPEL 0xF95 while rested): rested effect Good Credit (SpeechcraftMod +10); provisions every 3 day(s): 50x `Gold001` (Skyrim 00000F).

### Q4. The Strongbox (QUST 0xF8C; unlocks at rank III)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | build upgrade bit 5 | Build a strongbox for the profits. | Build the Strongbox |
| 20 | 1x `GemRuby` (Skyrim 063B42), 1x `GemSapphire` (Skyrim 063B44), 1x `GemEmerald` (Skyrim 063B43), 500 gold | Stock it with gems and gold. | Bring a ruby, a sapphire, an emerald and 500 gold |
| 30 | wait x3 | Let the interest pile up. | Wait 3 days |
| 100 | done | The strongbox pays. | - |

Reward (SPEL 0xF96 while rested): rested effect Deep Pockets (PickpocketMod +10); provisions every 5 day(s): 100x `Gold001` (Skyrim 00000F).

### Q5. The Factor (QUST 0xF8D; unlocks at rank IV)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | trips x3 | A factor will join if you prove the routes. Travel three more times. | Travel with the caravan 3 times |
| 20 | 1000 gold | Stake her first trade. | Pay 1000 gold into the Trader's Ledger |
| 30 | sleep x1 | Rest at the wagons. | Sleep at the caravan |
| 100 | done | The factor joins the caravan. | - |

Reward (SPEL 0xF97 while rested): companion `Factor`; rested effect Factor's Advice (SpeechcraftMod +5).

## Unique foes

- `Tollkeeper`: **The Tollkeeper**, base `LCharBanditBoss` (Skyrim 03DF16) (levelled), scale 1.0, Health x1.5. Trail: 3 markers (ACTI 0xF82) 150/50/50 m from the site, the foe 40 m past the last. Drops **Toll Purse** (MISC 0xF83, value 200).

## Companion

**Factor Saadia** (base `WEMerchantMiscFemaleCommoner` (Skyrim 0B5D5A), renamed, levelled to you): appears after Q5 at (120, 60) in the site frame, calmed (player faction, aggression 0), stays at the site while it stands and is removed with it. Follow toggle from the board menu only with `bSiteCompanionsFollow=1` (default 0, like `bWolfFollow`).

## Stations

- **Market Stall** (ACTI 0xF86, model of `SMarketStall02` (Skyrim 0FA23B), verb "Trade").
- **Haggler's Table** (ACTI 0xF87, model of `CommonTableSquare01` (Skyrim 02F239), verb "Rehearse").

## Notes

- Vanilla assets only; no new masters (Skyrim.esm). Dawnguard/HearthFires/Dragonborn forms are looked up at runtime by plugin + local ID.
- No hotkeys, no player dialogue, no scripts: activators + message boxes + event sinks, journal mirrored on scriptless QUST records.
- Co-save: record `HWS1` (all sites), site index 6.
