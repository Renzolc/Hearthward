# 0.25.0: the objective economy (no gold)

Every gold price in Hearthward is gone. What used to cost gold now costs **the same materials as before plus kills that fit the site's theme**, and every rank is gated by **lifetime foe counts, places visited, nights camped and your character level**. The full tables (every gold cost and its replacement, the rank tiers, the spending, totals per site) are generated from the code into [`objectives-tables.md`](objectives-tables.md) by `tools/objectives_doc.py`.

## Two kinds of progress

| | What it is | Where it is kept | How it is used |
|---|---|---|---|
| **Theme banks** (11) | Kills that match a theme: beasts or bow kills, warriors felled, kills by night, bandits on the roads, kills with magic, undead laid to rest, hostile mages, daedra banished, Dwemer automatons, Destruction kills, kills from hiding. One kill can fill several banks. | co-save HWS1 v10 (`bank`, plus a lifetime `total`) | **Spent** like gold used to be: upgrades, dedication, lair hearts, base stages, quest steps, staff, pets. |
| **Lifetime counts** | 34 foe kinds (wolves, skeevers, bandits, bears, sabre cats, trolls, spriggans, frostbite spiders, draugr / level 14+ / level 36+, giants, mammoths, dragons, dragon priests, vampires, vampire lords, Dwarven centurions, Dwemer automatons, daedra, atronachs, undead, hostile mages, Forsworn, hagravens, Falmer, people, animals, bow kills, magic kills, kills by night, kills from hiding, bandits on the roads, Destruction kills), distinct locations entered, nights slept at a site | co-save HWS1 v10 | **Never spent**: they gate the rank tiers. |

Site of theme: Hunter's Camp = beasts or bow kills; War Camp = warriors felled; Night Roost = kills by night; Nomad's Caravan = bandits on the roads; Arcane Camp = kills with magic; Sanctuary of Mara's Mercy = undead laid to rest; Bastion of Stone = hostile mages; Daedric Pocket Lair = daedra banished; Dwemer Field Station = Dwemer automatons; Elemental Forgecamp = Destruction kills; Veiled Hollow = kills from hiding.

## What counts as a kill

- `TESDeathEvent`: the killer is the player **or a follower** (`IsPlayerTeammate`). Allies' kills count (a follower's kill never counts as a bow, magic or sneak kill: those read the player's own killing blow).
- `TESHitEvent` remembers the last bow/crossbow, staff or spell (and its school) that hit each target for 10 s, so "bow kills", "magic kills" and "Destruction kills" are the killing blow's source.
- Foe kinds are read from vanilla data only: races (`WolfRace`, `SkeeverRace`, `TrollRace`, `DraugrRace`, `GiantRace`, `DragonPriestRace`, `DwarvenCenturionRace`, ...), keywords (`ActorTypeNPC`, `ActorTypeAnimal`, `ActorTypeUndead`, `ActorTypeDaedra`, `ActorTypeDwarven`, `ActorTypeDragon`), factions (`BanditFaction`, `VampireFaction`, `WarlockFaction`, `ForswornFaction`) and Dawnguard's `DLC1VampireBeastRace` by plugin name. Draugr wights and lords are draugr of level 14+ / 36+. Every FormID is in `src/Objectives.inl` with its editor ID and is checked against Skyrim.esm.
- "Kills by night" (20:00-06:00) need a foe that was hostile, a bandit, a vampire or undead (no chickens). "Kills from hiding" need the player sneaking. "Bandits on the roads" are bandits killed in an exterior cell.

## Gates

`RankNow = min(RankOf(points), TierCap)`; `TierCap` = the highest rank whose tier (and every tier below) is met, never below the rank a save already had (`rankFloor`, set by the v9 -> v10 migration). The ledger header shows the next rank's needs, e.g. `rank II: Bandits 6/15, draugr 0/5, places visited 3/5, nights at your sites 1/1, level 8 (you 6)`, and what the rank grants.

| Tier | Level | Places | Nights |
|---|---:|---:|---:|
| I | 1 | 0 | 0 |
| II | 8 | 5 | 1 |
| III | 18 | 20 | 5 |
| IV | 28 | 40 | 10 |
| V | 40 | 70 | 20 |

Base stages: Hall level 24, Wings 30, Walls 36, Keep 42. Lair heart level 25.

## INI (`[Bundles]`)

| Key | Default | Effect |
|---|---|---|
| `bGoldCosts` | 0 | 1 = the 0.24 gold prices come back instead of the kill objectives (materials as before; the rank tiers still apply unless `bProgressionGates=0`). |
| `fGrindMultiplier` | 1.0 | Multiplies every kill, place and night count (0.25-4). Materials and levels never scale. |
| `bProgressionGates` | 1 | 0 = ranks follow points only (no tier/level gate). |
| `bPetsEarned` | 1 | 0 = every pet kind is free again. |

## Old saves (v9 -> v10)

Nothing earned is taken away: every site keeps its rank (`rankFloor`), the Hunter's Camp keeps its rank (taken from the first query after load), and every pet a site already had or had chosen is marked earned. Banks and counts start at 0 and fill from the next kill.

## Playtime estimate (fGrindMultiplier 1.0, normal play)

Assumptions: about 20-30 hostile kills per hour of ordinary questing and dungeon play, of which roughly a third fit any one theme; vanilla levelling speed. The level gates dominate the later tiers; the kill counts dominate the early ones.

| Milestone | Typical binding gate | Estimate (hours of play from a new character) |
|---|---|---:|
| Neutral camp dedicated | 5 theme kills | 0.5-1 |
| Rank I site, first three upgrades | tier I + 9 bank kills | 1-2 |
| Rank II | level 8, 5 places | 4-6 |
| Rank III (base can be founded) | level 18, 20 places, 5 nights | 15-20 |
| Lair heart | level 25, 15 theme kills | 25-30 |
| Rank IV | level 28, 40 places, 10 nights | 30-40 |
| Rank V, portal stone | level 40, 70 places, 20 nights, dragons/priests/lords | 60-80 |
| Keep (largest base) | level 42, 50 bank kills | 70-90 |
| One site fully upgraded (12 upgrades) | 96 bank kills | spread over the above |

At `fGrindMultiplier=0.5` the kill, place and night counts halve (levels do not change); at 2.0 the early tiers roughly double.

## Not in 0.25.0 (designed, not built)

See the CHANGELOG 0.25.0 "Not done" list: dynamic footprints, the quarried-stone pad, style defenses, the rank V house, sleep-buff stacking and capstones, the Town Portal lair, travelling vendors, sending the spouse to a home, home defense raids and alignment-matched attackers ([`home-defense-raids.md`](home-defense-raids.md)), the per-style building bench and cross-path elements.
