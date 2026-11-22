# Hearthward M0: in-game test plan

Install (only after the install is approved, with the game closed): enable the `Renzo-Hearthward` mod in Vortex, deploy,
check `Renzo-Hearthward.esp` is in plugins.txt (ESL-flagged, before FCF), 0 missing masters.

Load a save outdoors. The log is `Documents/My Games/Skyrim Special Edition/SKSE/Renzo-Hearthward.log`.

## 0. Load
- [ ] Log shows `Forms: MGEF true SPEL true STAT true`, `Warmth backend: SurvivalModeImprovedApi.RestoreColdLevel`,
      `Installed: PlayerCharacter::Update hook...`, `Gave the player the M0 test power`.
- [ ] Magic menu > Powers has **Hearthward: Test Lair (M0)**. No new hotkeys.

## 1. Summon / dismiss
- [ ] In an interior: casting says "only outdoors". With an enemy nearby or in combat: refuses.
- [ ] Outdoors, calm: "test lair raised"; a translucent 18 m dome appears centred on you (Tentapalooza mesh).
- [ ] Cast again: "dismissed"; dome gone; trees, plants and grass come back.

## 2. (a) Barrier and Sanctuary Pact
- [ ] Raise the lair, then aggro a bandit/wolf pack (e.g. `player.placeatme` a hostile 40 m away, or walk out, aggro, run in).
      Melee hostiles stop about 3 m outside the dome edge and cannot get in. Log: `Barrier: held N hostile(s)`.
- [ ] Archers/mages outside: their arrows and spells vanish at the dome. Log: `Barrier: stopped incoming projectile`.
- [ ] From inside, shoot an arrow / cast Firebolt at them: it fizzles at the edge, HUD "your attack fizzles at the ward".
- [ ] Healing/buff spells on yourself and followers inside still work.
- [ ] Force a leak (e.g. a shout or cloak that lands on a hostile): HUD "Hearth Broken", dome disappears, hostiles can enter;
      re-casting says the ward will not answer for m:ss. After 3 real minutes, once no hostile is inside 21 m,
      "The hearth-ward rekindles" and the dome returns.
- [ ] Followers inside do not get shoved; your horse is not shoved; dead bodies are not shoved.
- Watch for: hostiles jittering on slopes at the hold ring, dragons (flying), giants/mammoths, ragdolled enemies sliding in.

## 3. (b) Ground clearing
- [ ] Trees and harvestable plants inside the dome vanish on summon and return on dismiss. Log: `Flora: disabled N`.
- [ ] Grass inside the dome vanishes within ~2 s. Log line `Grass cull: ... culled N ... -> FEASIBLE`
      (or `NOT FEASIBLE`, with the reason). Look for a sample line: decoded instance world position must fall
      inside the logged cell, which proves the position decode.
- [ ] Walk away (cells unload) and back: grass inside the dome is cleared again. Dismiss: grass returns.
- [ ] Save with the lair up, reload: dome, cleared flora and grass come back. Load an older save: nothing left over.
- Watch for: grass flicker, crashes near cell borders, any CTD with NGIO / Grass Cache Helper NG in the stack.

## 4. (c) Warmth
- [ ] With Survival Mode on, get cold (snowy area, wet, at night). Step into the dome: HUD "Kindled Haven: warmth surrounds you",
      cold meter goes to warm immediately, SMI cold stage effects clear. Stays warm while inside (top-up every 5 s).
- [ ] Step out: SMI resumes normal cold gain. Followers are unaffected (cosmetic only, by design).

## 5. Regression
- [ ] Campfire, SMI, AutoWheel, SkyrimNet still load; no new errors in their logs. Game closes cleanly.
