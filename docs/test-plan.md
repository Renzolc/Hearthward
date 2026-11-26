# Hearthward 0.2.0: in-game test plan

Setup: load a save outdoors in the wilderness, not in a town. The Powers menu lists the four lairs. The plans are in `docs/plans/`:
- `<Lair>.png` is the top-down plan. You stand at the green triangle, facing up. The coloured line is the dome rim, red is where hostiles are held, and cyan is the area you can walk to.
- `<Lair>-3q.png` is a 3/4 view with the dome.

## For each lair
1. **Summon.** Face open, fairly flat ground and use the power. The lair is built in front of you, and you stand at its entrance.
   - The stone floor is level, with no gap under its edge. On a slope the downhill edge shows a bit of the platform wall and the uphill edge sinks into the ground.
   - On very uneven ground you get "The ground here is too uneven…" and nothing is placed.
2. **Dome.** The dome rim sits on the floor edge: no gap under it, and it isn't sunk into the ground. Colours:
   - Restoration: warm gold
   - Alteration: pale blue
   - Conjuration: violet
   - Dwemer: bronze

   The dome follows the floor shape: a hexagon, a square, a circle and a long rectangle.
3. **Layout.** Walk in from the entrance and check:
   - you can reach every station, bed, shrine and the chest;
   - nothing floats, sinks or sits inside another piece.
4. **Shrines.** Activate each one. You should get the normal shrine blessing, with Wintersun's worship prompt where it applies.

   | Lair | Shrines |
   |---|---|
   | Restoration | Mara, Arkay, Stendarr |
   | Alteration | Kynareth, Julianos, Magnus |
   | Conjuration | Azura, Mannimarco |
   | Dwemer | Zenithar, Julianos |
5. **Stations.**
   - Cooking spit, tanning rack and grindstone (all lairs).
   - Alchemy: Restoration, Alteration, Conjuration.
   - Enchanting: Alteration.
6. **Lair Storage.** Put something in the chest, dismiss, then summon another lair. It's the same chest, in that lair's style, with your items. Save, reload and check again.
7. **Sleep blessing (fixed in 0.2.0).** Sleep 6 or more hours anywhere inside the dome. You wake with the lair's blessing, and the log shows:
   - `Sleep start at <h> … -> counts for the blessing`;
   - `Sleep stop at <h>: slept <n> h (need 6.0) …`;
   - `Blessing applied: <name> … has it true, expires at <h>`.

   Sleeping less than 6 hours shows how long you slept. One blessing at a time, 24 game hours.
8. **Dismiss and save safety.** Dismiss removes every piece, puts plants and grass back and stows the chest. Save with a lair standing, reload (the chest keeps its lair model), then dismiss.
9. **Upkeep.** Walk away from the lair and wait a few hours: about 2% of max Magicka per game hour, never below 25%.

## Log lines to send if something looks wrong
`Documents/My Games/Skyrim Special Edition/SKSE/Renzo-Hearthward.log`:
- `Self-test: N/N layout pieces resolve … optional Wintersun shrines 3/3 - OK`
- `Summon <Lair>: centre … floor origin z … dome … rim z … (edge X above lowest ground, N probes) … placed N missing 0 optional skipped 0`

## 0.5.0: ground levelling (SkyBuild terrain port)
Test outdoors on a gentle slope with grass (e.g. the plains around Whiterun), with a save made first.
1. **Raise** any lair. Within a second or two the ground inside the dome is flat, just under the floor, and
   ramps smoothly back to the hillside outside it. No hillside pokes through the floor; no gap under the
   floor edge. Landscape textures match the surrounding ground (no seams or black patches).
2. **Collision:** walk around inside and on the ramp. You walk on the visible ground (no floating, no sinking
   knee-deep); drop an item on the ramp and it lands on the visible surface.
3. **Grass:** no grass inside the floor/footprint; grass on the ramp sits on the new ground (not floating or
   buried). Trees, plants, rocks and clutter in the footprint are gone as before.
4. **Save, reload** next to the lair: the ground is still levelled (a short moment of the old ground while the
   cell rebuilds is OK), grass still hidden. Fast-travel away and back: the same. Walk 3+ cells away and back.
5. **Pack up:** the original hillside, its grass and clutter come back exactly; walking over it is normal.
   Save, reload: still the original ground.
6. **0.4.0 save with a lair standing:** load it; the lair's ground is levelled on the first load.
7. NPC/follower pathing over the levelled ground uses the old navmesh (not rebuilt): followers may take a
   slightly odd route on the ramp. Report anything worse (stuck followers).

Log lines (Renzo-Hearthward.log): `Installed edited-terrain below-ground recovery query hook.`,
`Summon <Lair>: ... ground level queued 1 grass cleared 1 (stroke N)`, `Terrain: levelling footprint N at
(...) z ..., flat radius ... + ramp ..., K cell(s).`, `Dismiss <Lair>: ... ground restore queued for stroke N`,
`Terrain: restoring footprint N: K loaded cell(s) rebuilt, ...`, and on load `Co-save: terrain ...` and
`Standing <Lair>: ground stroke N ...`. Any `Terrain conversion:` / `Terrain collision` / `giving up` error.

## 0.4.0: earning the powers
Use the save you play now (it holds all four test powers) and keep the log open.
1. **Relock on load.** Load with no lair standing. Expect one notification "Hearthward: lair powers are now earned. Relocked: ..." and in the log `Unlocks: relocked <power> (needs <quest>)` for each lair whose quest you haven't finished, `Unlocks: <power> kept (already earned)` for any you have. Save, reload: no second relock (`Co-save: unlocks migrated true`).
2. **Standing lair.** On a save with a lair standing, that lair's power stays (`will be taken back once the standing lair is packed up`). Use it to pack up; a moment later it is removed ("must now be earned again"). The chest keeps its items.
3. **Quest unlocks (console test on a throwaway save).** `setstage t02 200`, `setstage MGRitual05 200`, `setstage DLC1LD 255` (each only once its quest is running, or use `startquest` first). Within 2 seconds: "You can now raise the ..." and `Unlocks: learned <power> (<quest>)`.
4. **Tome vendor.** With base Conjuration under 50 the log shows vendors not stocking it. `player.setav conjuration 50`, wait for the vendor restock (48 game hours), then check Phinis Gestor or a court wizard: Spell Tome: Daedric Pocket Lair, about 900 gold. Read it: the Daedric Pocket Lair power is learned; vendors stop stocking it.
5. **Necromancer drop.** For a quick test set `fTomeDropChance=100`, kill a necromancer (e.g. at a necromancer camp or Fellglow Keep): the corpse has the tome; the log shows `carries the Pocket Lair tome`. Set it back to 3.
6. **Settings.** `Settings: relock unearned 1 tome drop 3% vendors at Conjuration 50 ...` and `Unlocks: tome 1 list 1 gate 1 ... tome list added to 7 vendor chests` appear at startup.

## 0.7.0: camp bundles
Craft each bundle at any tanning rack, drop it outdoors (not mounted, no enemies near), check the layout, then use the
camp kit (the sack) and Pack Up. Every camp: ground levelled, grass and clutter hidden and back after pack-up, pieces
don't move when bumped, save/load with the camp standing keeps it intact, the bundle comes back on pack-up.
- **Hunter's Camp** (Archery 25): lean-to faces the fire (else `fHunterLeanToYaw`); hang raw meat on the drying rack,
  wait 8 h, collect Hunter's Jerky; pack up early gives the meat back; SHO skinning is faster in camp; sleep 6 h for
  Hunter's Rest.
- **War Camp** (Smithing 30 + Steel Smithing): one tent (snowy version in snow, Nord with `iWarTentStyle=1`); cot inside;
  put weapons in the rack, the first three show on the crate; hit the dummy with a 1H/2H weapon or bash it, skill XP
  until 50 and 40 hits an hour; inside the tent the cold stops; pack-up returns all rack items; Drilled after sleeping.
- **Night Roost** (vampire, Alchemy 30): recipe hidden when not a vampire; tent mouth faces the kit (else
  `fRoostTentYaw`); daytime inside the tent: no sun damage or weakness, back on stepping out; chalice with a Vial of
  Blood feeds, without one says it's dry; Night's Repose after sleeping in the coffin.
- **Nomad's Caravan** (Speech 25 + own horse): recipe hidden without a horse; cart, lean-to, fire, lantern glow, trunk,
  hitching post; put items in the trunk, pack up, set up elsewhere: items still there. Use the post with the horse
  within 40 m: destination list (two pages + your map marker), feed cost shown, Travel packs up and fast travels,
  feed removed, arrival message, Survival exhaustion or Road-Weary (gone after 4 h), using the post again on the
  same horse within 24 h is refused. Refusals: mounted, enemies near, over-encumbered, werewolf/Vampire Lord, no feed,
  horse far away (`bSummonHorseToPost=1` calls it over).
- **Uninstall path:** with camps standing, `bPrepareUninstall=1` and load: every camp packed, rack/trunk contents and
  drying meat in your pack, buffs and Road-Weary gone.

- **Click to use / favorites (all four bundles):** use a bundle from the inventory: the camp sets up, the bundle is
  gone; use it indoors or with enemies near: refused, bundle back. Favorite a bundle and bind it to a hotkey (e.g. 3),
  press the hotkey outdoors: camp sets up; pack up: the bundle is back, favorited, still on hotkey 3. Drop a favorited
  bundle instead: same result after pack-up. Bind something else to 3 while the camp stands: the bundle comes back
  favorited without a hotkey. `bRestoreBundleFavorites=0`: comes back unfavorited. Save/load while the camp stands
  keeps the owed favorite.
- **Camp looks (all four):** bedrolls visible (main and followers), the Hunter's and Caravan pots hang from their spits
  over the fire, stacked crates sit on each other, the lantern sits on the Caravan table, nothing floats or sinks on
  sloped ground. War Camp: the rack's first three weapons lie on the arms crate in front of the rack.

Log lines: "Bundle <Kind>: ... pieces n/n - OK", "<Kind>: favorited bundle left the pack", "<Kind>: bundle back in the pack: refavorited", "Bundles: Nomad's Caravan trunk true (ref true), hitching post true ...",
"Set up ...", "Pack up ...", "Caravan: travel to ...", "Caravan: arrived at ...".
