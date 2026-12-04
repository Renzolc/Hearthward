# Planned features (0.17.0 - 0.23.0)

> **0.27.0: the direction changed.** There are no prebuilt lairs anymore. You start with a camp that develops into a base, and every piece of it is customizable. The plan and its milestones are in `camp-to-base.md`. The lair features below stay in the game until milestone 3 retires them, and saves are migrated then.

Addendum to `site-ledgers.md`. Sixteen features on top of the Site Ledgers, built in three batches. Same rules as the
ledgers: data-driven (`esp/sites_data.py` -> `tools/sites_gen.py` -> `src/SiteDefs.inl`), Skyrim.esm the only master
(anything else is looked up at run time), ESL flag only, rested-only and non-stacking buffs (one spell per slot,
riding on the host's own sleep buff), nothing the player built is ever destroyed. Each feature has an INI switch.

## 0.17.0 (batch 1)

| # | Feature | How |
|---|---------|-----|
| 1 | Study XP | A study station gives XP in its own skill (Restoration, Alteration, Conjuration, Smithing, Block, Illusion, Speech): a share of what the next skill level costs (the skill's AVSK improve curve, divided by its use mult) = 10% + 6% per site rank (16-40%), x (1 + player level/120, max 1.5), x comfort (#9, 0.6-1.0). Once a game day per station, as before. `bSiteStudyScaled`. |
| 2 | War Camp bounties | "Bounty board" on the Muster Roll: the three nearest uncleared locations with LocTypeBanditCamp, LocTypeMilitaryFort or LocTypeForswornCamp in the camp's worldspace (location map marker position). Take one contract at a time; when the location's cleared flag is set it pays 120 + 60 x rank gold (forts x1.5) and +6 Renown (forts +10). Abandon any time. `bSiteBounties`. |
| 8 | Ledger page | "Site Ledgers" page in the Hearthward SKSE Menu Framework section: per site rank, points, next rank, comfort, whether its rested buffs are active, quests with their current step, upgrades built and the next ones with costs, bounty, cosmetics. Hunter's Camp rank and upgrades on top. Main-thread snapshot every second. |
| 9 | Upkeep | Comfort 0-100 per site (starts 100). Five days without a visit, it drops 4 a day (floor 25). Under 50 the site's provisions wait (they are not lost) and study XP drops to 60-100%. Board > "Tend the site": tidy once a day (+20), leave supplies (2 firewood + 2 food, +40); a night's sleep there +10. `bSiteUpkeep`. |
| 15 | Day and night | Night factor (0 by day, ramps 18-21 h and 4-7 h): the dome glows up to 50% brighter, Hearthward's own lights (LIGH records of the plugin, within 40 m) up to 35% brighter (flicker/pulse lights untouched). Night Roost: rank and upgrade buff magnitudes x1.25 after dark (same spells, refreshed; still rested-only). `bSiteDayNight`. |
| 16 | Customization | Board > "Customize": banner (none / four standing banners), rug (none / eight rugs and pelts), dome colour (lairs: own colour / eight presets). Cosmetic only: one banner slot and one rug slot per site, placed by `tools/cosmetic_place.py` against every existing piece (`sites_layout.py` overlap rules). `bSiteCosmetics`. |

## 0.18.0 (batch 2)

| # | Feature | How |
|---|---------|-----|
| 3 | Raids | `RAIDS` per site: themed leveled lists (vampires at the Sanctuary, storm/ice mages at the Bastion, dremora and conjurers at the Pocket Lair, Dwemer spiders/spheres at the Field Station, a bandit reprisal at the War Camp, werewolves at the Night Roost, road bandits and wolves at the Caravan). When you arrive at an established site (rank I+), `fSiteRaidChance` (0.25) of a raid, at most one per site every 5 days: a warning, then 2 + rank/2 attackers (max 4) 25 m out (camps) or just outside the dome (lairs), told to attack you. Barrier siege: at a lair the dome throws each attacker back once as it crosses in (30% of its Health). All dead: 6 + 3 x rank points, comfort +10. Leave and they scatter. Nothing is ever destroyed; bodies are cleared when you leave. Lairs keep their 0.16.4 runtime navmesh, so attackers path up the stairs. `bSiteRaids`. |
| 4 | Companion life | When the site companion is not walking with you and you are at the site: at night (22-6 h) it activates the bed farthest from you, by day a random chair, bench or work station of the site (re-picked every 2 game hours). Close by, a line every 2 game hours (`COMPANION_LINES`: day, night, low comfort, after a raid, rank IV+; a notification, no new voiced dialogue). A sixth ledger entry per site (`FOLLOWUP`, QUST 0xC42-0xC48) opens once the companion has joined (quest 5 done), with the same step engine; rewards are points, an item or provisions. `bSiteCompanionLife`. |
| 7 | Trophy wall | Dragons, giants and named foes (unique actors hostile to you, and the sites' trail foes) leave a trophy credit (max 9 of each kind). Site care > Trophy wall mounts up to 5 at a site (dragon skull, mammoth skull, a named foe's skull; five display slots placed by `tools/cosmetic_place.py`, keys `<Site>/trophy/<n>`) or takes the last one down again (back to your credits, nothing lost). One shared rested spell, HW_TrophyWall (SPEL 0xC40, MGEF 0xC41): +5 Health per trophy at the best site you are rested at; it never stacks. `bSiteTrophies`. |
| 12 | Rested dreams | After 6+ hours of sleep at a site (comfort 50+, at most one every 2 days, 35%): a dream of the site's past in a message box (`DREAMS`, three per site). The cache dream places a vanilla treasure chest (leveled loot; `DREAM_CACHE`), the herb dream four mushroom flora, 40-80 m out, and tells you the direction and distance. They stay 3 days (never vanishing in front of you). Comfort +5. `bSiteDreams`. |

Menus: Site care now holds the bounty board, "Tend the site" (tidy, leave supplies, the companion's walk-with-me), Customize, Trophy wall and Back (six buttons at most).
Co-save HWS1 version 3: six quests, 18 provision slots, raid (day, out, won, attackers), five trophy slots, dream (day, until, refs) per site, then the unmounted trophy credits. Versions 1 and 2 load with the defaults.

## 0.18.1 (#5 and #11, ahead of batch 3)

| # | Feature | How |
|---|---------|-----|
| 5 | Seasons | `SEASONS`, SPEL 0xC50-0xC53 (MGEF 0xC54-0xC57). Source: Seasons of Skyrim (`po3_SeasonsOfSkyrim.dll`; its INI `Season Type` 1-4 = permanent, 5 = the month map; 0 = off, then the calendar), else the calendar (`SEASON_MONTHS`). Seasonal Landscapes.esp is detected and logged. While rested at any site exactly one season ability is on: winter Resist Frost +20 (+ warming at a site x1.5), spring HealRate +15, summer StaminaRate +15 (+ provisions +1 of each item), autumn carry weight +20. `bSiteSeasons`. |
| 11 | Site recipes | `RECIPES`: one per site plus the Hunter's Camp, COBJ 0xC78-0xC7F at the vanilla CraftingCookpot keyword (every site has a cooking fire or pot), condition GetGlobalValue HW_SiteHere (GLOB 0xC58) == site (ENABLED index + 1, 8 = Hunter). The DLL writes HW_SiteHere while you stand in a site of rank II+ (Hunter: HW_HunterRank 2+), else 0. Outputs ALCH 0xC70-0xC77, own timed MGEFs 0xC60-0xC6A plus vanilla restore/cure effects; ingredients all Skyrim.esm. `bSiteRecipes`. |

## 0.19.0 (lair specialization core, ahead of batch 3)
Site instances, slots from Renown, the neutral starter camp, the builder workbench, the four style unlock quests and the save migration: see `docs/plans/lair-specialization.md` section 10. Co-save HWS1 version 4. Batch 3 now builds on instances: 0.20.0 the Arcane path (Destruction and Illusion lairs), 0.21.0 permanent bases with residents, then 0.22.0+ walls and keep and the held features below.

## 0.20.0 (the Arcane path)
The Arcane Camp, its unlock, school attunement, lair hearts and conversion, and the Destruction and Illusion lairs: see `docs/plans/lair-specialization.md` section 11. Co-save HWS1 version 5.

## 0.21.0 (permanent bases)
Permanent bases as player homes (residents: spouse, children, followers), the temporary and permanent modes, the
compound stages Hearth, Hall and Wings, placement rules, the performance budget and navmesh at scale: see
`docs/plans/lair-specialization.md` section 12. Co-save HWS1 version 6. Walls, the keep and Far Keep: 0.22.0.

## 0.22.0 (walls, the keep, portal stones)
The Walls and Keep stages of the permanent bases and #6 portal stones (rank V sites, linked by touch, a 24-hour rest):
see `docs/plans/lair-specialization.md` section 13. Co-save HWS1 version 7.

## 0.23.0 (batch 3, the rest)

| # | Feature | How |
|---|---------|-----|
| 10 | Hired staff | Unlocked by the Caravan's companion quest ("The Factor", in the active or a stashed caravan ledger). Site care > Tend the site > Staff at rank III+: hire a cook (250), a guard (400), a smith (400), or let one go. Vanilla bases (WEFarmerFemale, WEAdventurerBerserkerRedguardF, WEAdventurerWarriorNordF) placed while the site stands and you are within 114 m; at the companion's home, or at a Keep-stage base by the staff quarters (`STAFF_HOME`/`STAFF_OFF` in `esp/base_data.py`, checked by navcheck). By day a matching station within 21 m (by furniture name), by night the nearest free bed, re-picked every 2 game hours (the companion-life code). Goods into the site's storage once a day, away or not (7 days caught up): cook 2 meals (3 at rank V), guard 1 leather + 10 gold (15), smith 1 iron/steel ingot + 5 steel arrows (8). The guard is aggressive and brave. `bSiteStaff`. |
| 13 | Pets and mounts | `kPets` by site type: Roost wolf, Sanctuary fox, Bastion goat, Pocket Lair and Arcane familiar, Field Station small frostbite spider, Forgecamp hound, Hollow pale fox (no raven or bat actor exists in vanilla). Placed next to the companion's home (calmed, brave), held within 21 m; within 5.7 m it keeps close for 8 s with a line, once per visit; a dead pet comes back the next day. Horse's Rest (SPEL 0xC2D, MGEF 0xC2B-0xC2C): after 1+ hour of sleep at any standing camp or a base with your own horse (PlayerHorseFaction) within 40 m, +50 Stamina and +50% stamina regeneration on the horse for 12 game hours; refreshed, never stacked. `bSitePets`, `bHorseRest`. |
| 14 | Wanderers | `kWanderers` (pilgrim, scholar, peddler, hunter, sellsword), two kinds per site style. On arrival at a rank II+ site, 60% if the last one came `fWandererDays` (2) or more ago; placed by the board for 8 game hours or until you leave. Within 4 m they greet you once (a message box, not while another menu is open): one trade (2 potions / 6 lockpicks / 2 leather for 40-60 gold) and one rumor (a random one of the three nearest uncleared outlaw holds, with direction and distance), also under Tend the site. `bSiteWanderers`, `fWandererDays`. |

Co-save HWS1 version 8. Details and deviations: `docs/plans/lair-specialization.md` section 14.

## Co-save
HWS1 version 3 (0.18.0) is described under 0.18.0. Version 2 appends per site: comfort, last visit day, decay day, tidy day, bounty (location, kind, day, done
count), cosmetics (banner, rug, dome). Version 1 records load with the defaults.
