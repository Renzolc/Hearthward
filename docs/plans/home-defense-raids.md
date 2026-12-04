# Home defense raids and alignment-matched attackers (design; not built in 0.25.0)

> **0.27.0:** folded into the camp-to-base model. See `camp-to-base.md` section 5 for what changes (camps at rank III+ and bases are raided, defenses are pieces you place, children are never killable, a lost raid wrecks placed pieces and never destroys them). It is built in milestone 5. The tables below stay the data source.

> **0.31.0: built** (`src/HomeRaid.inl`; see `camp-to-base.md` section 6, "As built in 0.31.0", for what differs: no storage loot, no lost-child rescue, no bounty threat).

Builds on the 0.18.0 raid system (`RAIDS` in `esp/sites_data.py`: one themed party per site, leveled-character lists such as `LCharBanditMelee1H`, `LCharVampire`, `LCharWerewolf`; cooldown `RAID_COOLDOWN` = 5 days; reward `RAID_REWARD` = (6 points, 3 more)). Nothing here exists in the 0.25.0 DLL or plugin; this file is the data the implementation will follow. No gold anywhere: rewards are points, theme-bank kills, materials and buffs.

## When a home defense can start

| Rule | Value |
|---|---|
| Sites | permanent bases at rank III+ (Hall built) that house a spouse or at least one child (Hearthward Residents quest aliases) |
| Trigger | periodic: every `fHomeRaidDays` (default 7) in-game days, roll `fHomeRaidChance` (default 35%); threat: +15% per hold bounty over 1000, +20% if the player is a vampire or werewolf (see below) |
| Loaded only | a raid only spawns while the base's cell is loaded and the player is within 8000 units; otherwise a **simulated outcome** is rolled (defense strength vs tier) and reported on return |
| Never | during the built-in test mode unless the test asks for it; in combat already at the base; within 24 h of the previous raid at any site |
| Defenses | each built style defense (palisade, stakes, wards, herbs) lowers the chance by 5% (cap -25%) and the party size by one per two defenses |

## Attacker faction (priority list, `sHomeRaidPriority`, default as listed)

| # | Condition on the player | Attackers | Leveled lists (vanilla / DLC) | Boss |
|---|---|---|---|---|
| 1 | vampire (`VampireFaction` / `Vampire` keyword on race) | Dawnguard | Dawnguard.esm `DLC1LCharDawnguardMelee1HNord`, `DLC1LCharDawnguardMissile` family | Dawnguard veteran (tier IV+), Isran's lieutenant (V) |
| 2 | Dawnguard member (`DLC1DawnguardFaction`) | vampires | `LCharVampire`, Dawnguard `DLC1LCharVampire*` | Vampire Lord (`DLC1VampireBeastRace`) at tier V |
| 3 | werewolf, or Companions Circle member | Silver Hand | `LCharSilverHand*` | Silver Hand Leader (tier IV+) |
| 4 | home is a Hunter's Camp base | animals | `LCharWolf`, `LCharBear`, `LCharSabreCat` | alpha (sabre cat / cave bear, tier IV+) |
| 5 | otherwise | bandits | `LCharBanditMelee1H`, `LCharBanditMissile`, `LCharBanditMelee2H` | `LCharBanditBoss` |

Exact Dawnguard/Silver Hand editor IDs are verified with `tools/verify_ids.py` before they go into the ESP.

## Compositions per tier (by home rank)

| Home rank | Party | Boss | Waves | Spawn distance |
|---|---|---|---|---|
| III | 3 | none | 1 | 2500-3500 units |
| IV | 5 | 1 | 1 | 3000-4000 |
| V | 7 | 1 | 2 (second wave 60 s after the first is down to 2) | 3000-4500 |

## Residents during a raid

| Who | Behaviour | Failure result |
|---|---|---|
| Children | run to the house / staff quarters and hide (sandbox package in the interior marker); flagged essential and ignored by the attackers | if the raid is lost, one child is "lost": rescue objective (follow tracks to the nearest bandit camp / lair) |
| Spouse | `iSpouseRaidMode`: 0 takes cover with the children, 1 fights (default 1) | injured: bleedout and a week of a "Recovering" spell; real death only with `bSpouseCanDie=1` (default 0) |
| Followers / staff | fight | bleedout only |

## Quest

A "Defend <home name>" objective (new QUST stage in the Hearthward Residents quest, with a map marker on the base anchor) starts when the raid spawns.

| Branch | Condition | Result |
|---|---|---|
| Won | every attacker dead or fled, home anchor never reached | reward (below); journal "The home held." |
| Lost | attackers reached the hearth for 30 s, or the player left the base during the raid | 1-3 upgrade pieces wrecked (disabled until rebuilt with their materials at the workbench), storage looted (25% of each stack, gold excepted), spouse injured, possibly a lost child |
| Rescue | a lost child | objective "Bring <child> home" at the nearest cleared location; reward: Renown 10 |

## Rewards (no gold)

| Tier | Points | Theme-bank kills | Items |
|---|---|---|---|
| III | 6 | +3 | a leveled material bundle of the home's theme |
| IV | 9 | +5 | + a boss trophy for the trophy wall |
| V | 12 | +8 | + a 24 h "Hearth Defended" buff (+10% damage while at the base) |

## Tests (mocked states)

Each faction row is tested with a forced player state (vampire flag, Dawnguard faction, werewolf flag, Hunter base, none) and the party list chosen is compared with the table; spawn/despawn and the residents' packages are checked on a spawned test base; a lost raid's wreck list is restored after the check.
