# Daedric Pocket Lair: Site Ledger design (0.12.0)

Host: lair (Lair.cpp; lesser power). Points: **Dominion**. Base sleep buff (rank 0): SPEL 0x832.
Own FormIDs 0xDA0-0xDCF (ESL range, no compaction). Generated from `esp/sites_data.py`; do not edit by hand.

Same model as the Hunter's Camp (0.8.0-0.9.x): a board that takes offerings and opens the ledger, ranks 0-V at 10/35/80/150/260 points, upgrades paid with materials + gold at the needed rank, five journal quests with real stages, and 24-hour rested buffs that only apply while the base sleep buff from this site is active.

## Tiers

| Tier | Name | Rank title | Rank points |
|---|---|---|---|
| 0 | Pocket of Oblivion | Supplicant | 0 |
| I | Warded Circle | Binder | 10 |
| II | Summoning Hall | Summoner | 35 |
| III | Sigil Sanctum | Sigil-Keeper | 80 |
| IV | Dark Bastion | Daedra-Lord | 150 |
| V | Throne of Dominion | Master of the Pact | 260 |

Tier plan images: `/workspace/hearthward-design/sites/Conjuration/tier-0-plan.png` ... `tier-5-plan.png` and `tiers-sheet.png` (rendered by `tools/sites_layout.py`; grey = existing pieces, colour = rank needed). Positions are solved by `tools/sites_layout.py --solve` into `esp/sites_placed.json` (no overlap with existing pieces or each other; lair pieces stay on the floor or in the cleared yard ring, camp pieces inside the levelled disk).

## Board

**Sigil Altar** (ACTI 0xDA0, model of `MehrunesDagonAltar01` (Skyrim 0BF2B6), verb "Offer") at (150, 10), always placed with the site. Menu (MessageBoxMenu, 5 buttons per page + More): Offer / Ledger (quest status and hand-ins) / Build an upgrade / companion actions / Close.

### Offerings

| Item | Per | Points |
|---|---|---|
| `DaedraHeart` (Skyrim 03AD5B) | 1 | 5 |
| `VoidSalts` (Skyrim 03AD60) | 1 | 2 |
| `FireSalts` (Skyrim 03AD5E) | 1 | 1 |
| `FrostSalts` (Skyrim 03AD5F) | 1 | 1 |
| `Ectoplasm` (Skyrim 03AD63) | 2 | 1 |
| `BoneMeal` (Skyrim 034CDD) | 3 | 1 |
| `SoulGemPettyFilled` (Skyrim 02E4E3) | 1 | 1 |
| `SoulGemLesserFilled` (Skyrim 02E4E5) | 1 | 2 |
| `SoulGemCommonFilled` (Skyrim 02E4F3) | 1 | 3 |
| `SoulGemGreaterFilled` (Skyrim 02E4FB) | 1 | 4 |
| `SoulGemGrandFilled` (Skyrim 02E4FF) | 1 | 6 |
| `SoulGemBlackFilled` (Skyrim 02E504) | 1 | 8 |

Also: +1 per kill of an actor with kw `ActorTypeDaedra` (Skyrim 013797).

Leftovers below a "per" count stay in your inventory. Quest trophies are worth +25.

## Rank buffs (rested only, cumulative values)

| Rank | SPEL | Effects |
|---|---|---|
| I | 0xDAE | Binding (ConjurationMod +5) |
| II | 0xDAF | Binding (ConjurationMod +8), Oblivion Ward (ResistFire +10) |
| III | 0xDB0 | Binding (ConjurationMod +10), Oblivion Ward (ResistFire +15), Dark Pact (ConjurationPM +10) |
| IV | 0xDB1 | Binding (ConjurationMod +12), Oblivion Ward (ResistFire +20), Dark Pact (ConjurationPM +15), Soul Well (Magicka +20) |
| V | 0xDB2 | Binding (ConjurationMod +15), Oblivion Ward (ResistFire +25), Dark Pact (ConjurationPM +20), Soul Well (Magicka +30) |

Hunter's Camp rank V for comparison: bows +20% damage, +20% draw, +40% sneak bow, Stamina regen +20%, Detect Animals 60 m.

## Upgrades

| Bit | Rank | Name | Cost | Effect | Pieces |
|---|---|---|---|---|---|
| 0 | I | **Warding Candles**: Horn candles ring the summoning pedestal. | 2x `BoneMeal` (Skyrim 034CDD), 40 gold | decor | `CandleHornFloor01` @ (0, 110), `CandleHornFloor01` @ (-150, 20) |
| 1 | I | **Soul Gem Reliquary**: Every 3 days an empty petty soul gem forms in the Lair Storage. | 1x `IngotIron` (Skyrim 05ACE4), 1x `SoulGemPetty` (Skyrim 02E4E2), 80 gold | provisions every 3 day(s): 1x `SoulGemPetty` (Skyrim 02E4E2) | `DLC2DweClutterBrazierPed01` @ (-460, -120) |
| 2 | I | **Bone Pile**: Every 2 days some bone meal goes to the Lair Storage. | 3x `BoneMeal` (Skyrim 034CDD), 40 gold | provisions every 2 day(s): 2x `BoneMeal` (Skyrim 034CDD) | `BoneHumanSkullFullStatic` @ (-460, 60) |
| 3 | II | **Summoning Circle**: A rug of sigils by the entrance. Rested here, summons and bound weapons are 10% stronger. | 1x `VoidSalts` (Skyrim 03AD60), 1x `SoulGemLesserFilled` (Skyrim 02E4E5), 200 gold | rested effect slot 0: Strong Bonds (ConjurationPM +10) | `RugRound03` @ (-10, -120) |
| 4 | II | **Altar of Recharging**: Once a day, fully recharges the enchanted weapons you have equipped. | 1x `SoulGemCommon` (Skyrim 02E4E6), 1x `IngotGold` (Skyrim 05AD9E), 200 gold | station `recharge` (0) | `HW_DominionAltar` @ (330, -330) |
| 5 | II | **Deadlands Brazier**: A brazier of Deadlands fire outside the pocket. | 1x `FireSalts` (Skyrim 03AD5E), 1x `IngotIron` (Skyrim 05ACE4), 150 gold | decor | `WRBrazier01` @ (460, 90) |
| 6 | III | **Grimoire Stand**: Read the grimoire once a day for Conjuration practice. | 2x `Leather01` (Skyrim 0DB5D2), 2x `Ectoplasm` (Skyrim 03AD63), 250 gold | station `study` (Conjuration) | `HW_DominionGrimoire` @ (-407, -251) |
| 7 | III | **Brazier of Coldharbour**: Rested here, you resist fire and frost 15%. | 1x `FrostSalts` (Skyrim 03AD5F), 2x `IngotIron` (Skyrim 05ACE4), 250 gold | rested effect slot 1: Coldharbour Flame (ResistFire +15), Coldharbour Flame (ResistFrost +15) | `WRBrazier01` @ (-452, 120) |
| 8 | IV | **Soul Trap Sigils**: Every 4 days an empty lesser soul gem forms in the Lair Storage. | 1x `SoulGemGreater` (Skyrim 02E4F4), 2x `VoidSalts` (Skyrim 03AD60), 350 gold | provisions every 4 day(s): 1x `SoulGemLesser` (Skyrim 02E4E4) | `GlazedCandlesStatic02` @ (410, 280) |
| 9 | IV | **Oblivion Obelisk**: A dark obelisk behind the pocket. | 2x `DaedraHeart` (Skyrim 03AD5B), 400 gold | decor | `GiantObelisk01` @ (4, 480) |
| 10 | V | **Throne of Dominion**: Rested here, summons are 15% stronger and you have +25 Magicka. | 2x `IngotEbony` (Skyrim 05AD9D), 2x `DaedraHeart` (Skyrim 03AD5B), 600 gold | rested effect slot 0: Strong Bonds (ConjurationPM +15), Dominion (Magicka +25) | `DLC2DarkElfThrone01` @ (356, 336) |
| 11 | V | **Black Soul Font**: Every 5 days an empty common soul gem forms in the Lair Storage. | 1x `SoulGemBlack` (Skyrim 02E500), 3x `Nightshade` (Skyrim 02F44C), 500 gold | provisions every 5 day(s): 1x `SoulGemCommon` (Skyrim 02E4E6) | `HagravenBloodbowl01` @ (-274, -405) |

## Quests

### Q1. Bound in Service (QUST 0xDA9; unlocks at rank 0)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | cast 10 Conjuration spells | The pocket answers to those who command. Cast 10 Conjuration spells. | Cast 10 Conjuration spells |
| 20 | 1x `SoulGemPettyFilled` (Skyrim 02E4E3), 2x `BoneMeal` (Skyrim 034CDD) | Feed the sigil a soul and bone. | Bring a filled Petty Soul Gem and 2 bone meal |
| 30 | sleep x1 | Sleep in the pocket and let it learn you. | Sleep at the Pocket Lair |
| 100 | done | The pocket knows its master. | - |

Reward (SPEL 0xDB3 while rested): rested effect Bound in Service (ConjurationMod +5); +10 points.

### Q2. The Sigil Thief (QUST 0xDAA; unlocks at rank I)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | kill 5 (kw `ActorTypeDaedra` (Skyrim 013797)) | A dremora stole a sigil from the pocket. Banish the daedra that hide it. | Banish 5 daedra |
| 20 | unique foe `SigilThief` at the end of a 3-marker trail | The thief fled into Tamriel. Follow its burning trail. | Banish the Sigil Thief |
| 30 | 1x `HW_TrophyConjuration` (Renzo-Hearthward 000DA3) | Return the sigil to the altar. | Bring the Stolen Sigil to the Sigil Altar |
| 100 | done | The sigil is home. | - |

Reward (SPEL 0xDB4 while rested): rested effect Sigil Bound (ResistFire +20); rested effect Sigil Bound (ConjurationPM +10).

### Q3. Azura's Twilight (QUST 0xDAB; unlocks at rank II)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | enter 1 of `ShrineofAzuraLocation` (Skyrim 092497) | Azura's priestess knows how to keep a soul from going to waste. | Visit the Shrine of Azura |
| 20 | 1x `SoulGemGreaterFilled` (Skyrim 02E4FB), 1x `VoidSalts` (Skyrim 03AD60) | She asked for a filled greater soul gem and void salts. | Bring a filled Greater Soul Gem and Void Salts |
| 30 | wait x1 | Wait for twilight. | Wait a day |
| 100 | done | Twilight lingers in the pocket. | - |

Reward (SPEL 0xDB5 while rested): rested effect Twilight (MagickaRateMult +15); provisions every 4 day(s): 1x `SoulGemLesser` (Skyrim 02E4E4).

### Q4. The Necromancer's Grimoire (QUST 0xDAC; unlocks at rank III)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | kill 5 (fac `NecromancerFaction` (Skyrim 034B74)) | Necromancers have been copying your sigils. Stop five of them. | Defeat 5 necromancers |
| 20 | unique foe `Grimoire` at the end of a 3-marker trail | Their master carries the grimoire. | Defeat the Grimoire-Keeper |
| 30 | 1x `HW_TrophyConjuration2` (Renzo-Hearthward 000DA4) | Lay the grimoire on the altar. | Bring the Black Grimoire to the Sigil Altar |
| 100 | done | You keep the grimoire. | - |

Reward (SPEL 0xDB6 while rested): rested effect Black Grimoire (ConjurationMod +10); rested effect Black Grimoire (Magicka +15).

### Q5. The Familiar (QUST 0xDAD; unlocks at rank IV)

| Stage | Step | Journal | Objective |
|---|---|---|---|
| 10 | 1x `DaedraHeart` (Skyrim 03AD5B), 1x `SoulGemGrandFilled` (Skyrim 02E4FF) | Offer a daedra heart and a grand soul to bind a servant. | Bring a Daedra Heart and a filled Grand Soul Gem |
| 20 | cast 25 Conjuration spells | Hold the binding: cast 25 Conjuration spells. | Cast 25 Conjuration spells |
| 30 | sleep x1 | Sleep while the binding sets. | Sleep at the Pocket Lair |
| 100 | done | A dremora now serves the pocket. | - |

Reward (SPEL 0xDB7 while rested): companion `Familiar`; rested effect Familiar Bond (ConjurationPM +10).

## Unique foes

- `SigilThief`: **The Sigil Thief**, base `EncDremoraMelee02` (Skyrim 016EF0) (levelled), scale 1.05, Health x1.5. Trail: 3 markers (ACTI 0xDA2) 150/50/50 m from the site, the foe 40 m past the last. Drops **Stolen Sigil** (MISC 0xDA3, value 200).
- `Grimoire`: **The Grimoire-Keeper**, base `LCharWarlockBossNecro` (Skyrim 0E104F) (levelled), scale 1.0, Health x1.5. Trail: 3 markers (ACTI 0xDA2) 150/50/50 m from the site, the foe 40 m past the last. Drops **Black Grimoire** (MISC 0xDA4, value 200).

## Companion

**Bound Dremora** (base `EncDremoraMelee02` (Skyrim 016EF0), renamed, levelled to you): appears after Q5 at (-60, -60) in the site frame, calmed (player faction, aggression 0), stays at the site while it stands and is removed with it. Follow toggle from the board menu only with `bSiteCompanionsFollow=1` (default 0, like `bWolfFollow`).

## Stations

- **Altar of Recharging** (ACTI 0xDA6, model of `DweClutterPedestal01` (Skyrim 068762), verb "Recharge").
- **Grimoire Stand** (ACTI 0xDA7, model of `NorBookPedestal` (Skyrim 052570), verb "Read").

## Notes

- Vanilla assets only; no new masters (Skyrim.esm). Dawnguard/HearthFires/Dragonborn forms are looked up at runtime by plugin + local ID.
- No hotkeys, no player dialogue, no scripts: activators + message boxes + event sinks, journal mirrored on scriptless QUST records.
- Co-save: record `HWS1` (all sites), site index 2.
