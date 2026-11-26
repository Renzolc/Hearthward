# Camp bundles: design plan (target 0.7.0)

Status: **approved by Renzo on 2026-11-26; building 0.7.0 in passes** (pass 1: framework, Menu Framework page, Hunter's Camp; pass 2: War Camp; pass 3: Night Roost; pass 4: Nomad's Caravan; pass 5: polish, docs and Nexus text).
Renzo's answers to the open questions are folded in below (section 9 keeps the record).
Renzo approved the four bundles on 2026-11-23 and asked for all four on 2026-11-26.
Facts below were checked on 2026-11-26 against the live Data folder on Renzo-Desktop (read-only): Skyrim.esm,
Dawnguard.esm, HearthFires.esm, Dragonborn.esm, Campfire.esm (Campfire 2026 1.2.0), Simple Hunting Overhaul.esp,
Better Vampires.esp, and the Hearthward 0.6.1 source (main @ 2b3513d).
Credit stays "Inspired by Tentapalooza". No new hotkeys, no barrier, no powers.

## 1. What the four bundles share

### Items, crafting, placing, packing up
- **Each bundle is one MISC item** (about 8 to 12 kg, value 150 to 400). It is not a spell or power, and it has no dome or barrier.
- **Crafting (Renzo, Q1): at ANY tanning rack.** One COBJ per bundle under the tanning-rack keyword `CraftingTanningRack` (Skyrim.esm 0x07866A):
  every vanilla rack, Campfire's tanning rack and the rack in the Hunter's Camp itself all carry it. No lair needed.
  The recipes have skill and perk conditions (per bundle below). The bundle is crafted once, and packing up gives the same item back.
- **Setting up:** drop the bundle in the world.
  - The DLL sees the drop (`TESContainerChangedEvent` with a null destination, item = bundle).
  - It deletes the dropped item and raises the camp 2 m in front of the player, facing the player.
  - Option: `bSetUpOnDrop=0` leaves the bundle lying on the ground with a "Set Up Camp" activation instead, to avoid accidental setups.
  - A refusal message gives the bundle back:
    - indoors;
    - in a settlement, when `bBlockInSettlements` is on (as for lairs);
    - in combat;
    - while swimming or mounted;
    - when another bundle camp of the same kind is standing (one of each kind at a time).
- **Packing up:** each camp has a **camp kit** activator, a small sack next to the entrance (new ACTI, sack model).
  - Activating it shows a message box: Pack Up / Cancel.
  - Packing up removes every piece, restores the cleared ground, flora, objects and grass (the existing `Ground`/`Terrain` restore), and puts the bundle back in the player's inventory.
  - If Renzo-MKF Extended is installed, an optional JSON rule adds a **Shift + E: Pack Up** label on the kit. Plain E still opens the message box, so there is no hard dependency.
- **Reused 0.6.1 systems:**
  - Footprint clearing and restore: `bClearFlora`, `bClearObjects`, `bClearLooseItems`, `bClearGrass`, kept in the pending co-save list.
  - Terrain levelling with SkyBuild, with a smaller ramp (`fTerrainRampUnits` per bundle, default 192).
  - Locked, keyframed pieces (`bLockObjects`).
  - Campfire's interactive fire, placed from Campfire.esm `_Camp_Campfire` 0x0009F2, with age-out off and Campfire's own `TakeDown` on pack-up. Without Campfire, the static fire with FX is used.
  - Manual cooking at the spit or pot.
  - The SMI warmth API from `Warmth.cpp`.
  - The layout self-test, which fails loudly if a piece doesn't resolve.
  - The owned-set and pending co-save records.
- **Settings (Renzo, Q3): a "Hearthward" SKSE Menu Framework section** with Lairs, Camp Bundles and Status pages. It edits the live
  settings and **saves them to Renzo-Hearthward.ini** (values rewritten in place, comments kept), and the INI is what loads at start-up,
  so the menu and the INI always agree. New keys go in a `[Bundles]` section. Without SKSE Menu Framework the INI alone still works.
- **Followers:**
  - Each camp has one player sleeping spot plus up to `iFollowerBedrolls` (default 2) extra bedrolls (`BedrollGround` 0x0B8371). Vanilla AI uses them like any bedroll.
  - Followers get the camp's warmth while inside its radius.
  - Followers travel with the player on Caravan trips (see 5.4).
  - No new dialogue.
- **Buffs:** the "while in camp" buffs are abilities the DLL adds when the player is within the camp radius (default 8 m) and removes when the player leaves.
  - "After sleeping" buffs follow the lair rule: sleep `fSleepMinHours`, then one Hearthward buff at a time for `fBuffDurationGameHours`.
  - Bundle buffs are smaller than lair buffs (non-magic camps).

### Base forms used by more than one bundle
| Piece | Base form | Notes |
|---|---|---|
| Interactive fire | Campfire.esm `_Camp_Campfire` 0x0009F2 | existing code path; fallback `Campfire01Off` + FX |
| Cook pot over the fire | Campfire.esm `_Camp_CookingPot` FURN 0x000BCD | snaps to the fire through Campfire's `_Camp_CampfireCookPotSnapMarker`; fallback Skyrim.esm `CraftingCookingPotSm` FURN 0x1010B3 |
| Follower bedroll | Skyrim.esm `BedrollGround` FURN 0x0B8371 | |
| Lantern | Campfire.esm `_Camp_Tent_LanternOnHang` STAT 0x000AA7 + `_Camp_LanternLight` LIGH 0x000AA8 | fallback Skyrim.esm `Lantern` STAT 0x09151C + a Hearthward LIGH |
| Camp kit (pack up) | new ACTI, model of Skyrim.esm `MiscSackLarge` | |

## 2. Hunter's Camp
- **Recipe:**
  - Leather ×4, Leather Strips ×6, Wolf Pelt ×2, Firewood ×4, Iron Ingot ×1.
  - Needs **Archery 25** or the Skills of the Wild "Art of the Hunt" first rank, when SOTW is present (looked up at run time; no master).
- **Pieces:**

| Piece | Base form |
|---|---|
| Lean-to tent | Campfire.esm `_Camp_Tent_SmallHideStatic` STAT 0x000A91 (fallback Skyrim.esm `StockadeLeanTo01` STAT 0x054623) |
| Fur bedroll, player | Campfire.esm `_Camp_Bedroll_ActualF` FURN 0x000801 (fallback `BedrollHay01F` 0x0189AD) |
| Skinning / tanning rack | Campfire.esm `_Camp_TanningRack` FURN 0x000AC2 (fallback Skyrim.esm `CraftingTanningRackMarker` FURN 0x0727A1) |
| Meat-drying rack | new ACTI `HW_DryingRack`, model of Skyrim.esm `WRHerbDryingRack01` 0x0B9BEA |
| Cook pot over the fire | see the shared table |

- **Layout** (about 6 × 5 m):
  - lean-to at the back, opening toward the fire;
  - bedroll inside it;
  - fire 2.5 m in front;
  - tanning rack on the left, drying rack on the right;
  - camp kit by the entrance;
  - follower bedrolls beside the lean-to.
- **Drying rack (jerky):**
  - Activating the rack takes the raw meat you carry (keyword `VendorItemFoodRaw` and in the meat list, so vegetables and ingredients are excluded) and hangs up to 10 pieces.
  - After 8 game hours each piece becomes **Hearthward Jerky**, a new ALCH. It restores 10 Health and 15 Stamina and counts as a medium meal for Survival Mode.
  - Jerky never spoils: the DLL adds it to the CC Survival food lists at load time, and it carries no spoil keywords.
  - The DLL keeps the drying queue (start time, count) in the co-save. Activating again collects the finished jerky.
  - Packing up returns any raw meat that is still drying.
- **Faster processing:**
  - With Simple Hunting Overhaul, while the player is in the camp radius the DLL scales SHO's skinning-time globals (`_SkinningTime*`, `_MinSkinningTime`, `_MaxSkinningTime`, found by editor ID) by `fHunterSkinTimeMult` (default 0.5). It puts the saved values back on leaving, pack-up or load.
  - Without SHO: tanning at the camp rack is unchanged, and only the jerky and the buff apply.
- **Buff, after sleeping:** "Hunter's Rest": +10% bow damage, +15% stamina regen, 24 game hours.
- **Warmth:** the fire gives the usual Campfire/Survival heat. The lean-to does not add shelter warmth.

## 3. Warrior's War Camp
- **Recipe:**
  - Leather ×6, Linen Wrap ×6 (canvas), Iron Ingot ×6, Steel Ingot ×4, Firewood ×6.
  - Needs **Smithing 30** and the **Steel Smithing** perk.
- **Pieces:**

| Piece | Base form |
|---|---|
| Canvas command tent | Skyrim.esm `ImperialTentLarge` STAT 0x0800D9; snow variant `ImperialTentLargeSnow` 0x0BE2A3 picked by region (a Stormcloak or Nord option `NorTentLarge` 0x0800DE goes in the INI) |
| Cot, player | Skyrim.esm `BedrollHay01F` 0x0189AD on a low frame inside the tent (Renzo, Q4: a hay bedroll on a low frame is fine; no custom mesh) |
| Anvil | Skyrim.esm `CraftingBlacksmithAnvil` FURN 0x01A2AD |
| Grindstone | Skyrim.esm `CraftingBlacksmithSharpeningWheel` FURN 0x06E9C2 |
| Workbench | Skyrim.esm `CraftingBlacksmithArmorWorkbench` FURN 0x0D932F |
| Weapon rack (displays gear) | Skyrim.esm `WeaponRackMidPlayerHouse` ACTI 0x06A4A3 + `WeaponRackMidACTIVATORPlayerHouse` ACTI 0x06A4A4 |
| Training dummy | Skyrim.esm `CombatDummy01` ACTI 0x0DB894 |
| Fire | interactive Campfire fire (no pot) |

- **Layout** (about 9 × 8 m):
  - tent at the back with the cot inside;
  - anvil, grindstone and workbench in a row on one side;
  - weapon rack on the tent's front pole;
  - dummy 4 m out on the open side;
  - fire in the middle;
  - follower bedrolls by the fire.
- **Weapon rack:**
  - The vanilla player-house rack is a pair (rack + activator) joined by linked refs, with a display trigger.
  - The DLL places both and sets their `ExtraLinkedRef` at placement, the same way the CK links them in houses.
  - Items on the rack go back to the player's inventory on pack-up. The DLL empties the rack before deleting it, so nothing is lost.
  - If the linking test fails in game, the fallback is a weapon-plaque STAT display with no gear (the rack is then decorative).
- **Training dummy XP:**
  - The DLL listens to `TESHitEvent`, where the target is the camp's dummy and the cause is the player.
  - One-Handed or Two-Handed: the skill of the weapon used.
  - Block: shield bashes (bash flag on the hit).
  - Each hit adds `fDummyXP` skill experience (default 1.5; a normal combat hit is about 6 to 8), through `PlayerCharacter::AddSkillExperience`.
  - Caps: nothing above skill level `iDummyMaxSkill` (default 50), and at most `iDummyHitsPerHour` (default 40) rewarded hits per game hour.
  - The dummy can't be destroyed (keyframed, no health).
- **Buff, after sleeping:** "Drilled": +5% melee damage, +10% block effectiveness, 24 game hours.
- **Followers:** followers in the camp radius sandbox at the dummy and anvil (vanilla idle markers on those pieces).
- **Warmth:** the tent counts as shelter for the SMI warmth top-up, and the fire gives the normal heat.

## 4. Vampire's Night Roost
- **Recipe:**
  - Leather ×4, Linen Wrap ×6, Iron Ingot ×2, Bone Meal ×4, Vampire Dust ×2, Firewood ×4.
  - Needs the player to be a vampire (`HasKeyword Vampire` on the player) and **Alchemy 30**.
  - Not shown to mortals.
- **Pieces:**

| Piece | Base form |
|---|---|
| Dark sun-proof shelter | Campfire.esm `_Camp_Tent_LargeLeatherStatic` STAT 0x000ADE with a dark texture swap (TXST, own record) |
| Curtains | Skyrim.esm `SOVTapestry01` STAT 0x0E9D70 ×2, hung on the tent mouth |
| Coffin bed | Dawnguard.esm `DLC1VampireCoffinHoriz01` FURN 0x00CCF0 (fallback Skyrim.esm `VampireCoffin01` FURN 0x0EAB24) |
| Blood chalice altar | new ACTI `HW_BloodChalice`, model of Dawnguard.esm `DLC1BloodChaliceActivatorFull` 0x0141A0, on a Skyrim.esm `RuinsAltar` 0x0289DA base |
| Alchemy table | Skyrim.esm `CraftingAlchemyWorkbench` FURN 0x0BAD0C |
| Light | one dim red Hearthward LIGH (no campfire) |

- **Layout** (about 6 × 6 m): a closed shelter with the coffin at the back, the altar on the left, the alchemy table on the right, and curtains at the mouth. The camp kit is outside the mouth.
- **Sun protection:**
  - While the player is inside the shelter volume (an oriented box from the tent bounds), the DLL treats them as sheltered and suppresses sun damage. Leaving the box, or pack-up, restores everything at once.
  - Vanilla sun damage: suppressed by dispelling and suppressing the vanilla `VampireSunDamage` effects each second.
  - Better Vampires (installed on Immersive 2026): BV's sun-damage global `VampireSunDamage2` is saved, set to off, and restored. A plan item is to read BV's MGEF conditions at build time and pick the least invasive switch.
  - Followers that are vampires (Serana) are covered the same way while inside the box.
- **Feeding:**
  - Activating the chalice with a **Vial of Blood** (Dawnguard potion) consumes it and calls `PlayerVampireQuest.VampireFeed()` through the VM.
  - That is the same entry point vanilla and Better Vampires use, so hunger stages, BV satiation and rank progress all update the normal way.
  - Without a vial, the altar says it's dry.
- **Buff, after sleeping in the coffin:** "Night's Repose": +25% Magicka regen at night, +10% Illusion, 24 game hours. No sleep penalty for vampires.
- **Warmth:** none needed; the shelter gives SMI shelter only.

## 5. Nomad's Caravan
- **Recipe:**
  - Leather ×6, Linen Wrap ×8, Iron Ingot ×4, Firewood ×10, Wheat ×5.
  - Needs **Speech 25**, and the player must **own a horse**: the condition checks that the last-ridden horse is in `PlayerHorseFaction` and alive.
- **Pieces:**

| Piece | Base form |
|---|---|
| Covered wagon-style tent | Skyrim.esm `VendorCartStatic01` STAT 0x0C18E2 (snow `VendorCartStatic01Snow` 0x0C25F2) + `HandCartCanopy` 0x0FE1F1, with a Campfire.esm `_Camp_Tent_LargeLeatherStatic` 0x000ADE lean-to off the cart's side for sleeping |
| Bedroll | Campfire.esm `_Camp_Bedroll_ActualF` 0x000801 |
| Persistent trunk | new CONT `HW_CaravanTrunk` + persistent REFR in the existing `HW_HoldingCell` (the Lair Storage pattern) |
| Cook pot | see the shared table |
| Lantern | see the shared table, hung on the cart |
| Hitching post | Skyrim.esm `NorHitchPost01` STAT 0x036AEF |

- **Layout** (about 10 × 7 m): the cart along the back, the sleeping lean-to off its side, fire and pot in front, the trunk at the cart's tail, and the hitching post 4 m to the side.
- **The trunk:**
  - One persistent chest is moved in on setup and back to the holding cell on pack-up, so its contents are kept between pack-ups (like Lair Storage).
  - It is separate from Lair Storage.
  - Weight inside the trunk does not count while the caravan is packed (answered: they never count toward carry weight).

### 5.1 Travel flow
1. Activate the hitching post: "Travel by caravan...". This only works at a standing caravan camp; the hitching post is the travel point.
2. The DLL checks the conditions (5.3). Any failure gives a clear message and does nothing else.
3. Destination picker (5.2), then a confirmation that shows the feed cost, the travel hours and the feed in your pack.
4. On confirm:
   - the feed is removed;
   - the camp **packs itself up** (normal pack-up: trunk home, ground restored, bundle back in the inventory);
   - then the DLL calls the vanilla fast-travel entry `Game.FastTravel(destinationRef)` through the VM, the same native the vanilla carriage uses.
   - It moves the player, the horse and followers, and passes time with the vanilla fast-travel time formula.
   - It works while Survival Mode has map fast travel switched off, exactly like the carriage.
5. On arrival:
   - extra travel fatigue applies (5.5);
   - the horse cooldown starts;
   - the message reads: "The caravan arrives at <place>. You used <n> <feed>."

### 5.2 Destinations
- The 9 hold capitals, using the vanilla carriage arrival markers.
- Those markers are read at load time from the vanilla carriage quest's script properties (`CarriageSystem`, the same refs the drivers use), so mods that move a carriage stop are respected.
- If that lookup fails, the city's map marker is used.
- **Player map marker:** the custom marker the player placed on the world map (`PlayerCharacter` player-map-marker handle). It is offered only if set and in the same worldspace.
  - It lands at the marker's position, snapped to the navmesh and ground, the way fast travel to a map marker does. If the spot is underwater or unreachable, the travel is refused before any cost.
- Picker: a vanilla message box in two pages ("Whiterun, Solitude, Windhelm, Riften, More..." / "Markarth, Falkreath, Morthal, Dawnstar, Winterhold, My map marker, Back").
  - The current city is greyed out (not listed) when you're within 3 cells of it.
  - The Menu Framework page can also show a read-only cost table.
- Solstheim (`DLC2SolstheimWorld`): not offered. Tamriel only, like the land carriages.

### 5.3 Conditions (edge cases)
| Situation | Result |
|---|---|
| Interior | No caravan camp can stand inside anyway. Travel refused ("You can't travel from here."). |
| In combat, or hostiles within 30 m that are aware of you | Refused ("Not with enemies nearby.") |
| Over-encumbered | Refused, as vanilla fast travel. The trunk is the way to carry more. |
| No owned horse (no last-ridden horse, or it isn't in `PlayerHorseFaction`, or it's a stolen or rented horse) | Refused ("You need your own horse to pull the caravan.") |
| Horse dead | Refused ("Your horse is dead.") The bundle still works as a plain camp. |
| Horse not nearby (not loaded, or more than 40 m from the hitching post) | Refused ("Bring your horse to the hitching post.") Option `bSummonHorseToPost=1` instead moves a loaded, living horse to the post first. |
| Player mounted | Fine: the DLL dismounts the player before the pack-up. |
| Horse cooldown active | Refused, with the time left ("Your horse needs rest: 9 hours."). |
| Not enough feed | Refused, showing need and have. |
| Quest-blocked fast travel (the game's fast-travel-disabled flag, or Dark Brotherhood/Civil War scenes that block travel) | Refused. The DLL checks the same flag the carriage uses. |
| Werewolf or Vampire Lord form | Refused. |
| Followers busy or far (waiting) | Same as vanilla fast travel: only following followers come. |
| Arrival point blocked | Vanilla fast travel handles the placement. |

### 5.4 Feed cost
- Distance `d` is the straight line from the camp to the destination, in exterior cells: world units / 4096.
- **Feed units = max(1, ceil(d / `fCellsPerFeed`))**, with `fCellsPerFeed` = 6.
  - Whiterun → Riverwood is about 1 unit.
  - Whiterun → Solitude is about 5 units.
  - Riften → Solitude, the longest trip, is about 9 or 10 units.
- What counts as feed, used in this order (cheapest first), mixing allowed:
  - **Wheat** (Skyrim.esm INGR 0x04B0BA) is the "hay": 1 unit each. Skyrim has no hay item.
  - **Carrot** (`FoodCarrot` ALCH 0x064B40): 1 unit each.
  - **Apple** (`FoodApple` 0x064B2E, `FoodApple02` 0x064B2F): 1 unit each.
  - Optional with `bAnyFoodAsFeed=1` (default off): any raw vegetable (`VendorItemFoodRaw`, not meat) at 1 unit.
- Gold is never used.
- **Travel hours** come from vanilla fast travel. A final top-up makes sure at least `max(1, d × 0.5)` game hours pass, so short trips are not instant.
- **Arriving hungrier and tired:**
  - With CC Survival Mode, the elapsed game time raises hunger and fatigue the normal way, plus an extra fatigue of `fTravelFatigue` × hours (default 0.5 per hour). This goes through Survival Mode's exhaustion need value, looked up by editor ID, and is clamped.
  - Without Survival: "Road-Weary" for 4 game hours, −10% Stamina regen and −10 carry weight.
- **Cooldown:** 24 game hours from arrival, kept as a game-days timestamp in the co-save. It belongs to the horse (the horse's FormID is stored), so another owned horse can travel at once.

## 6. Compatibility
- **Campfire 2026, including the ESL aliasing issue:**
  - Hearthward has no Campfire master. Every Campfire form is resolved at run time with `TESDataHandler::LookupForm(localID, "Campfire.esm")`.
  - After lookup, the form type and editor ID are checked. A mismatch logs an error and uses the vanilla fallback, never a wrong object.
  - All the Campfire forms above are below 0xFFF, so they resolve the same way whether Campfire 2026 is installed Regular or ESL.
  - The raw `0xFExxx` FormIDs are never built by hand.
  - The bundles add **no** old-ID Campfire patch records, so they can't alias onto Campfire 2026's 12-bit IDs. This is the problem `Renzo-Campfire 2026 ESL Alias Restore` fixes for older patches.
  - Campfire's tent `_ACT` objects are not used; only their statics. Campfire's own tent scripts never run on these pieces, and the Campfire tent count, exposure and "sleeping in tent" logic stay untouched.
- **Survival Mode:**
  - CC Survival (ccqdrsse001) is used through editor-ID lookups only: food lists for jerky, the exhaustion need for caravan fatigue.
  - SMI warmth goes through the existing `SurvivalModeImprovedApi` calls, with the same `bInstantWarmth` and top-up rules.
  - The caravan uses carriage-style fast travel, so Survival's ban on map fast travel is respected in spirit.
- **Frostfall-style warmth:**
  - SE has no Frostfall. Campfire 2026's own exposure is not active without Frostfall.
  - Fires are real Campfire fires, so any mod that reads Campfire heat sources or the vanilla `isCampfire` and heat keywords sees them.
  - An INI hook `sWarmthApi` (default `SMI`) leaves room for Sunhelm or Last Seed later; nothing is added for them now.
- **Simple Hunting Overhaul, Better Vampires, Skills of the Wild:** optional, all looked up at run time, no masters. Every global the DLL changes is saved first and restored on leaving, pack-up, game load and `bPrepareUninstall`.
- **Lairs:**
  - A bundle camp and a lair can stand at the same time if they don't overlap.
  - Setup is refused within 30 m of a standing lair.
  - Lair buffs and bundle buffs share the rule of one Hearthward sleep buff at a time.
- **Uninstall:** `bPrepareUninstall=1` also packs up every standing bundle camp, returns the bundles, rack items, drying meat and trunk contents (into the player's inventory, with a message if overweight), and restores every global.

## 7. ESP and record budget (stays ESL)
- 0.6.1 has 194 records using local IDs 0x800 to 0xD28.
- The header is HEDR 1.71, so the ESL range is 0x000 to 0xFFF.
- The bundles get their own block, **0xE00 to 0xE7F**, about 50 records. That's about 244 in total, well inside ESL.

| IDs | Type | Records |
|---|---|---|
| 0xE00 to 0xE03 | MISC | HW_Bundle_Hunter / War / Roost / Caravan |
| 0xE04 to 0xE07 | COBJ | the four recipes (tanning-rack keyword, conditions) |
| 0xE10 to 0xE13 | ACTI | HW_CampKit_<Bundle> (pack-up sack) |
| 0xE14 | ACTI | HW_DryingRack |
| 0xE15 | ACTI | HW_BloodChalice |
| 0xE16 | ALCH | HW_Jerky |
| 0xE17 | TXST | HW_RoostTentDark |
| 0xE18 | CONT | HW_CaravanTrunk |
| 0xE19 | REFR | HW_CaravanTrunkRef (persistent, in HW_HoldingCell 0x804) |
| 0xE1A | REFR | HW_CaravanTrunkHome (XMarker) |
| 0xE20 to 0xE27 | SPEL | camp abilities and sleep buffs (Hunter's Rest, Drilled, Night's Repose, Road-Weary, in-camp warmth) |
| 0xE28 to 0xE37 | MGEF | their effects |
| 0xE40 to 0xE47 | GLOB | recipe-visible state (horse owned, cooldown shown in the Menu Framework) |
| 0xE50 to 0xE53 | LIGH | lantern warm, roost dim red, camp fill lights |

- Masters stay **Skyrim.esm only**. Dawnguard, Campfire, SHO and Better Vampires pieces are looked up at run time, as the 0.6.1 lairs already do with Dawnguard and Dragonborn pieces.
- New models: none. Only vanilla, DLC and Campfire meshes are referenced. The ACTI and TXST records reuse their model paths.

## 8. Version and build estimate
- **Version 0.7.0.**
- **Order:** generic bundle framework, then Hunter, then War Camp, then Night Roost, then Caravan (the travel is the riskiest part).
- **Build effort:**

| Part | Code | Effort |
|---|---|---|
| Framework (drop, setup, kit, pack-up, co-save, Menu Framework page) | about 900 lines C++ | 1 pass |
| Hunter and War Camp layouts and mechanics | about 700 lines + layouts + records | 1 pass |
| Night Roost | about 400 lines + BV condition check | 1 pass |
| Caravan | about 700 lines | 1 pass |
| Polish, uninstall path, docs, Nexus refresh | | 1 pass |

- In total: 5 build passes, about 12 to 16 hours of build and checks, plus one in-game test round from Renzo per bundle (4 rounds; the Caravan probably needs 2).
- Each pass ends with the usual strict IDDB check and `verify_ids`, a layout self-test, a scripted deploy, and Renzo's in-game check.

## 9. Open questions (answered by Renzo on 2026-11-26)
1. **Where to craft:** ~~the vanilla or Campfire tanning rack, or only at a lair's builder?~~ **Answer: at ANY tanning rack.**
2. **Caravan trunk weight:** ~~count toward carry weight while packed?~~ **Answer: no. The trunk's contents never count toward carry weight** (they live in the persistent trunk ref in the holding cell).
3. **Settings menu:** ~~add a Menu Framework section?~~ **Answer: yes. Add a "Hearthward" Menu Framework page covering lair and bundle settings, saved to and loaded from the INI.**
4. **War Camp cot:** ~~hay bedroll on a low frame, or a custom mesh?~~ **Answer: a hay bedroll on a low frame is fine.**

## 10. Build passes (0.7.0)
| Pass | Contents | Status |
|---|---|---|
| 1 | Plan answers; bundle framework (drop to set up, camp kit + Pack Up box, clearing/levelling/grass restore, locked pieces, Campfire fire, co-save, uninstall path); "Hearthward" Menu Framework section saving to the INI; **Hunter's Camp** (recipe, lean-to, bedrolls, tanning rack, drying rack + jerky, cook pot over the fire, SHO skinning speed-up, Hunter's Rest) | done, deployed 2026-11-26 |
| 2 | Warrior's War Camp | built and deployed 2026-11-26 |
| 3 | Vampire's Night Roost | built and deployed 2026-11-26 |
| 4 | Nomad's Caravan | built and deployed 2026-11-26 |
| 5 | Polish, docs, Nexus page refresh (no upload) | done 2026-11-26 (Nexus text in docs/nexus only; nothing uploaded) |

Pass 1 build notes (decisions made while building, within the plan):
- One camp of each kind at a time; a bundle can't be set up within 30 m of a standing lair (and the ground edits never overlap).
- Recipes are hidden while that camp is standing or while you already carry its bundle (a DLL-kept global and GetItemCount).
- The Skills of the Wild alternative to Archery 25 is left out: a perk condition on a COBJ needs SOTW as a master. Archery 25 only.
- Meat for the drying rack: Survival Mode's `Survival_FoodRawMeat` list when it is loaded, plus the ten vanilla raw meats.
- Jerky restores hunger in Survival Mode through Update.esm's `Survival_FoodRestoreHungerMedium` effect, added to the jerky at load
  (with the magnitude vanilla medium meals use), so the plugin keeps Skyrim.esm as its only master.

Pass 2 build notes (War Camp):
- The weapon rack is a plain Hearthward container with the vanilla single rack's model (`HW_WarRack` 0xE1B), not the
  linked player-house rack pair: the vanilla pair needs its scripts' linked refs and display triggers. The first three
  weapons in it are laid out on an arms crate (`CommonCrate01`) as display copies with activation blocked; everything
  in the rack goes back to the player on pack-up (extra data such as tempering and enchantments kept).
- Exactly one tent is placed: Imperial, its snow version when the weather is snowy at set-up, or Nord (`iWarTentStyle=1`).
- `fWarTentYaw` and `fHunterLeanToYaw` turn the tent / lean-to at the next set-up, in case the door faces the wrong way.
- Training dummy: `TESHitEvent` on the camp's `CombatDummy01` from the player; weapon type picks One-Handed or
  Two-Handed, a bash picks Block; fists, bows, staffs and spells give nothing.
- The tent is shelter: inside it (2.3 m of its centre) the lair warmth rules apply (`bInstantWarmth`, top-up interval).
- Co-save `HWC1` version 2 adds the display refs per camp; version 1 saves still load.

Pass 3 build notes (Night Roost):
- Sun protection: every vanilla, Dawnguard and Better Vampires sun-weakness effect on this load order is conditioned on
  Dawnguard's `DLC1EclipseActive == 0` (checked in Better Vampires.esp: 211 conditions), so the shelter holds that global
  at 1 while you're inside the tent box and puts the saved value back when you leave, pack up or load. Better Vampires'
  `VampireBurnInSun01-10` abilities don't check it; they are removed while sheltered (re-checked every second) and
  given back afterwards. `VampireSunDamage2` itself (BV's option) is never changed. Followers are not covered separately.
- Feeding: the chalice drinks one `DLC1BloodPotion` through `ActorEquipManager` instead of calling `VampireFeed()`
  directly: the vial's own `DLC1BloodPotionEffectScript` (and Better Vampires' bottled-blood path) then runs exactly as
  when you drink it, which is the least invasive way to feed through both.
- No TXST dark texture swap: retexturing needs the tent mesh's shape names, and Campfire's leather tent is already dark
  leather. The two hangings are `SOVTapestry01` at 0.24 scale (about 2.8 m long) on the mouth's sides.
- The tent turn settings (`fHunterLeanToYaw`, `fWarTentYaw`, `fRoostTentYaw`) now rotate everything inside the tent's
  footprint around the tent centre, not just the tent.

Pass 4 build notes (Nomad's Caravan):
- Destinations are the carriage system's own markers (the nine `DialogueCarriageSystem` destination refs) plus your
  map marker when it is in the same worldspace and above the worldspace's water height. Two pages of 5.
- Travel is the game's `Game.FastTravel(dest)`, so vanilla travel time (and the horse coming along) apply; the planned
  minimum-hours top-up is left out. There is no separate "fast travel is blocked" check: if the trip hasn't started
  45 seconds after confirming, the feed is given back and you are told. The camp has already packed up by then; the
  bundle is in your pack.
- Mounted at the post: the DLL asks you to get down instead of dismounting you.
- "Your own horse": the last horse you rode, alive and in `PlayerHorseFaction` (bought horses; stolen ones are not).
  The recipe condition is a DLL-kept global (`HW_CaravanHorse`), updated every second.
- The trunk is one persistent chest (`HW_CaravanTrunkRef`), moved into the camp and back to the holding cell like the
  Lair Storage chest. With `bPrepareUninstall=1` its contents go to you before it is stored.
- Survival fatigue adds to `Survival_ExhaustionNeedValue` (capped at its max) only when `Survival_ModeEnabled` is 1.
- The covered canopy was left out: `HandCartCanopy` belongs to the hand cart and doesn't fit the vendor cart. The
  vendor cart has no snow version of its own (the snow form uses the same model), so one cart is used.
