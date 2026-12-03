# Night Roost: Site Ledger design (0.15.0)

Host: camp bundle (Bundles.cpp; dropped kit). Points: **Blood Tithe**. Base sleep buff (rank 0): SPEL 0xE22.
Own FormIDs 0xEB0-0xEDF (ESL range, no compaction). Generated from `esp/sites_data.py`; do not edit by hand.

Same model as the Hunter's Camp (0.8.0-0.9.x): a board that takes offerings and opens the ledger, ranks 0-V at 10/35/80/150/260 points, upgrades paid with materials + gold at the needed rank, five journal quests with real stages, and 24-hour rested buffs that only apply while the base sleep buff from this site is active.

## Tiers

| Tier | Name | Rank title | Rank points |
|---|---|---|---|
| 0 | Hidden Roost | Fledgling | 0 |
| I | Shadowed Den | Stalker | 10 |
| II | Crypt Hollow | Night-Blooded | 35 |
| III | Blood Court | Shadow Courtier | 80 |
| IV | Night Manor | Elder of the Roost | 150 |
| V | Court of the Old Blood | Lord of the Night | 260 |

Tier plan images: `/workspace/hearthward-design/sites/Roost/tier-0-plan.png` ... `tier-5-plan.png` and `tiers-sheet.png` (rendered by `tools/sites_layout.py`; grey = existing pieces, colour = rank needed). Positions are solved by `tools/sites_layout.py --solve` into `esp/sites_placed.json` (no overlap with existing pieces or each other; lair pieces stay on the floor or in the cleared yard ring, camp pieces inside the levelled disk).

## Board

**Blood Altar** (ACTI 0xEB0, model of `RuinsAltar` (Skyrim 0289DA), verb "Pay the Tithe") at (0, -330), always placed with the site. Menu (MessageBoxMenu, 5 buttons per page + More): Offer / Ledger (quest status and hand-ins) / Build an upgrade / companion actions / Close.

### Offerings

| Item | Per | Points |
|---|---|---|
| `HumanFlesh` (Skyrim 1016B3) | 1 | 2 |
| `HumanHeart` (Skyrim 0B18CD) | 1 | 4 |
| `vampireDust` (Skyrim 03AD76) | 1 | 3 |
| `Nightshade` (Skyrim 02F44C) | 2 | 1 |
| `deathBell` (Skyrim 0516C8) | 2 | 1 |
| `MoonSugar` (Skyrim 0D8E3F) | 2 | 1 |
| `BoneMeal` (Skyrim 034CDD) | 3 | 1 |
| `SoulGemBlackFilled` (Skyrim 02E504) | 1 | 8 |

Also: +2 per kill of an actor with fac `VigilantOfStendarrFaction` (Skyrim 0B3292); +1 per kill of an actor with fac `VampireFaction` (Skyrim 027242).

Leftovers below a "per" count stay in your inventory. Quest trophies are worth +25.

## Rank buffs (rested only, cumulative values)

| Rank | SPEL | Effects |
|---|---|---|
| I | 0xEBE | Night Stalker (SneakMod +5) |
| II | 0xEBF | Night Stalker (SneakMod +8), Cold Blood (ResistFrost +15) |
| III | 0xEC0 | Night Stalker (SneakMod +12), Cold Blood (ResistFrost +20), Mesmer (IllusionMod +10) |
| IV | 0xEC1 | Night Stalker (SneakMod +15), Cold Blood (ResistFrost +25), Mesmer (IllusionMod +12), Dark Gift (Magicka +20) |
| V | 0xEC2 | Night Stalker (SneakMod +20), Cold Blood (ResistFrost +30), Mesmer (IllusionMod +15), Dark Gift (Magicka +30) |

Hunter's Camp rank V for comparison: bows +20% damage, +20% draw, +40% sneak bow, Stamina regen +20%, Detect Animals 60 m.

## Upgrades

| Bit | Rank | Name | Cost | Effect | Pieces |
|---|---|---|---|---|---|
| 0 | I | **Grave Candles**: Candles flicker among the stones. | 2x `BoneMeal` (Skyrim 034CDD), 40 gold | decor | `GlazedCandlesStatic02` @ (-330, -60), `GlazedCandlesStatic02` @ (330, -60) |
| 1 | I | **Crypt Chest**: A chest that packs up with the roost kit. Provisions go here. | 2x `Firewood01` (Skyrim 06F993), 1x `IngotIron` (Skyrim 05ACE4), 50 gold | site chest (packs up with the kit) | `HW_RoostChest` @ (210, 330) |
| 2 | I | **Nightshade Bed**: Every 2 days some nightshade and deathbell go to the crypt chest. | 2x `Nightshade` (Skyrim 02F44C), 50 gold | provisions every 2 day(s): 1x `Nightshade` (Skyrim 02F44C), 1x `deathBell` (Skyrim 0516C8) | `HHBigPlanter01` @ (-315, 294) |
| 3 | II | **Bat Roosts**: Rested here, you move 5% faster. | 3x `Firewood01` (Skyrim 06F993), 100 gold | rested effect slot 0: Night Wings (SpeedMult +5) | `WerewolfHeadSpike1` @ (-414, 235) |
| 4 | II | **Blood Font**: Drink to restore Health and Magicka (once an hour). | 1x `IngotSilver` (Skyrim 05ACE3), 1x `HumanHeart` (Skyrim 0B18CD), 200 gold | station `cure` (1) | `HW_TitheFont` @ (215, -330) |
| 5 | II | **Shrouded Tapestry**: A tapestry over the back of the tent. Rested here, you sneak 10% better. | 2x `Leather01` (Skyrim 0DB5D2), 120 gold | rested effect slot 1: Shroud (SneakMod +10) | `SOVTapestry01` @ (0, 420) |
| 6 | III | **Mesmer's Mirror**: Practice your gaze once a day for Illusion practice. | 2x `IngotSilver` (Skyrim 05ACE3), 1x `GemAmethyst` (Skyrim 063B46), 250 gold | station `study` (Illusion) | `HW_TitheMirror` @ (420, -150) |
| 7 | III | **Bone Garden**: Skulls on stakes ring the roost. | 5x `BoneMeal` (Skyrim 034CDD), 200 gold | decor | `WerewolfHeadSpike2` @ (414, 235), `WerewolfHeadSpike3` @ (-414, -235) |
| 8 | IV | **Grand Coffin**: Rested here, you regenerate Health 25% faster. | 1x `IngotGold` (Skyrim 05AD9E), 2x `Leather01` (Skyrim 0DB5D2), 350 gold | rested effect slot 2: Deep Slumber (HealRateMult +25) | `VampireCoffin01` @ (-366, -161) |
| 9 | IV | **Moonlit Braziers**: Pale braziers either side of the altar. | 1x `FireSalts` (Skyrim 03AD5E), 2x `IngotIron` (Skyrim 05ACE4), 250 gold | decor | `ImpBrazier01` @ (300, -330), `ImpBrazier01` @ (-200, -330) |
| 10 | V | **Throne of the Old Blood**: Rested here, +25 Health and immunity to disease. | 1x `IngotEbony` (Skyrim 05AD9D), 2x `HumanHeart` (Skyrim 0B18CD), 600 gold | rested effect slot 0: Night Wings (SpeedMult +5), Old Blood (Health +25), Old Blood (ResistDisease +100) | `NorThroneSTATIC` @ (-11, 461) |
| 11 | V | **Blood Cellar**: Every 5 days vampire dust and flesh go to the crypt chest. | 2x `IngotSilver` (Skyrim 05ACE3), 2x `vampireDust` (Skyrim 03AD76), 500 gold | provisions every 5 day(s): 1x `vampireDust` (Skyrim 03AD76), 1x `HumanFlesh` (Skyrim 1016B3) | `Barrel02Static` @ (440, 110), `Barrel02Static` @ (460, 50) |

## Quests

### Q1. Hunters of the Night (QUST 0xEB9; unlocks at rank 0)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | kill 3 (fac `VigilantOfStendarrFaction` (Skyrim 0B3292)) | Vigilants are hunting the roost. Deal with them first. | Defeat 3 Vigilants of Stendarr |
| 20 | 2x `Nightshade` (Skyrim 02F44C), 2x `deathBell` (Skyrim 0516C8) | Lay a warding of nightshade and deathbell. | Bring 2 nightshade and 2 deathbell |
| 30 | sleep x1 | Sleep the day away in the roost. | Sleep at the Night Roost |
| 100 | done | The roost is quiet. | - |

Reward (SPEL 0xEC3 while rested): rested effect Hunter Hunted (SneakMod +5); +10 points.

### Q2. The Old Blood (QUST 0xEBA; unlocks at rank I)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | 2x `vampireDust` (Skyrim 03AD76) | An elder sleeps somewhere in the wild. Vampire dust will show the way. | Bring 2 vampire dust |
| 20 | unique foe `Elder` at the end of a 3-marker trail | Follow the blood trail. | Destroy the Elder Vampire |
| 30 | 1x `HW_TrophyRoost` (Renzo-Hearthward 000EB3) | Pour its blood on the altar. | Bring the Ancient Blood to the Blood Altar |
| 100 | done | The old blood is yours. | - |

Reward (SPEL 0xEC4 while rested): rested effect Old Blood (ResistFrost +20); rested effect Old Blood (Magicka +20).

### Q3. Moonless Night (QUST 0xEBB; unlocks at rank II)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | enter 1 of `BloodletThroneLocation` (Skyrim 016F85), `MovarthsLairLocation` (Skyrim 01BDFC), `DLC1VampireCastleLocation` (Dawnguard 004C20) | Old vampire courts held their rites in hidden halls. Find one. | Visit an old vampire court |
| 20 | 2x `MoonSugar` (Skyrim 0D8E3F), 1x `SoulGemBlackFilled` (Skyrim 02E504) | A moonless rite needs moon sugar and a black soul. | Bring 2 moon sugar and a filled Black Soul Gem |
| 30 | wait x1 | Wait for the moonless night. | Wait a day |
| 100 | done | The rite is done. | - |

Reward (SPEL 0xEC5 while rested): rested effect Moonless (IllusionMod +10); rested effect Moonless (MagickaRateMult +15).

### Q4. The Bone Garden (QUST 0xEBC; unlocks at rank III)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | kill 5 (fac `VampireFaction` (Skyrim 027242)) | Rival vampires prowl your hunting ground. | Destroy 5 rival vampires |
| 20 | build upgrade bit 7 | Plant their bones in a garden. | Build the Bone Garden |
| 30 | sleep x1 | Sleep among the bones. | Sleep at the Night Roost |
| 100 | done | Rivals keep away now. | - |

Reward (SPEL 0xEC6 while rested): rested effect Bone Garden (DamageResist +25); provisions every 3 day(s): 2x `BoneMeal` (Skyrim 034CDD).

### Q5. The Thrall (QUST 0xEBD; unlocks at rank IV)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | 1x `HumanHeart` (Skyrim 0B18CD), 2x `HumanFlesh` (Skyrim 1016B3) | A lost soul offers you his service. Seal it in blood. | Bring a human heart and 2 human flesh |
| 20 | cast 15 Illusion spells | Bind his will: cast 15 Illusion spells. | Cast 15 Illusion spells |
| 30 | sleep x1 | Sleep while he keeps watch. | Sleep at the Night Roost |
| 100 | done | The thrall serves the roost. | - |

Reward (SPEL 0xEC7 while rested): companion `Thrall`; rested effect Thrall Watch (SneakMod +5).

## Unique foes

- `Elder`: **The Elder Vampire**, base `LCharVampireBoss` (Skyrim 0339A9) (levelled), scale 1.05, Health x1.5. Trail: 3 markers (ACTI 0xEB2) 150/50/50 m from the site, the foe 40 m past the last. Drops **Ancient Blood** (MISC 0xEB3, value 200).

## Companion

**Thrall Edric** (base `WERJ07Thrall` (Skyrim 0BF33F), renamed, levelled to you): appears after Q5 at (-250, -150) in the site frame, calmed (player faction, aggression 0), stays at the site while it stands and is removed with it. Follow toggle from the board menu only with `bSiteCompanionsFollow=1` (default 0, like `bWolfFollow`).

## Stations

- **Blood Font** (ACTI 0xEB6, model of `HagravenBloodbowl01` (Skyrim 0ACAFC), verb "Drink").
- **Mesmer's Mirror** (ACTI 0xEB7, model of `NobleWashBasin01` (Skyrim 0C4BBE), verb "Gaze").

## Notes

- Vanilla assets only; no new masters (Skyrim.esm). Dawnguard/HearthFires/Dragonborn forms are looked up at runtime by plugin + local ID.
- No hotkeys, no player dialogue, no scripts: activators + message boxes + event sinks, journal mirrored on scriptless QUST records.
- Co-save: record `HWS1` (all sites), site index 5.
