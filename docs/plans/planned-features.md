# Planned features (0.17.0 - 0.19.0)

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
3 raids (themed attackers, barrier siege, navmesh), 4 companion life (stations, beds, comments, a follow-up quest each),
7 trophy wall (named-enemy trophies mounted at the site, small rested-only bonus each), 12 rested dreams (site lore, some
with a nearby cache or ingredient spot).

## 0.19.0 (batch 3)
5 seasons (Seasonal Landscapes / Seasons of Skyrim soft-detected; winter frost resist and fire warmth, summer yields),
6 rank V portal stones between fully upgraded sites (cooldown), 10 hired staff at rank III+ (cook, guard, smith via
Factor Saadia; goods into storage), 11 site recipes (blessed bandages, rune-etched plates, bound weapon tuning,
Dwemer gear repair and one per camp), 13 pets and mounts (horse stamina rest at camps, an idle pet per lair),
14 visitors (pilgrim, scholar, trader with trades or rumours).

## Co-save
HWS1 version 2 appends per site: comfort, last visit day, decay day, tidy day, bounty (location, kind, day, done
count), cosmetics (banner, rug, dome). Version 1 records load with the defaults.
