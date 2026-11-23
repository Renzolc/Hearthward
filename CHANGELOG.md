# Changelog

## 0.5.1
- Lairs always place outdoors. The ground is levelled since 0.5.0, so the placement refusals are off by default:
  - `bBlockInSettlements=0` (the "There's no room to raise a lair here" prompt in cities, towns and homes);
  - new `bRefuseUnevenGround=0` (the "too steep" / "too uneven" prompts, `fMaxEarthworkUnits`, `fMaxUnevenUnits`).
  Set either to 1 to bring the old rule back. Interiors, nearby hostiles, Hearth Broken and the re-summon cooldown still apply.

## 0.5.0
- Ground under a lair levelled with SkyBuild's terrain code (Sokco, GPL-3.0-or-later): flat floor area plus ramp, matching
  collision and LAND heights, grass hidden in the footprint, everything restored on pack-up and kept across save/load.
  Navmesh is not rebuilt. Hearthward as a whole is now GPL-3.0-or-later (own files also MIT).

## 0.4.0 and earlier
See the per-version notes in `README.md`.
