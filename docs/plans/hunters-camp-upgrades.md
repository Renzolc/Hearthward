# Hearthward - Camp & Lair Upgrades: Hunter's Camp design (rev. 2)

Design only. No code, ESP, build or push was made. Based on Hearthward 0.7.2 (read: README, `src/Bundles.cpp`, `src/BundleLayouts.h`,
`src/Lair.cpp`, `esp/build_esp.py`, `tools/sizes.json`).
Concept art (same folder): `hunters-camp-a-baseline.jpg`, `-b-fully-upgraded.jpg`, `-c-trophy-board.jpg`, `-d-midtier-night.jpg`, `-e-wolf-companion.jpg`.

**Rev. 2 changes (playtest feedback):** (1) the starting buff is *only* a skinning bonus; (2) every buff is a rested buff lasting exactly 24 game hours,
no auras (the archery range is now a station); (3) quests unlock perks, including a wolf companion; (4) the camp is placed by a lesser power
**"Set up Camp"** instead of dropping a bundle.

---

## 0. What exists today (the design builds on this)

| Kind | Items | How it appears | Persistence today |
|---|---|---|---|
| **Lairs** (domed, True Barrier, ground levelled) | Sanctuary of Mara's Mercy (Restoration), Bastion of Stone (Alteration), Daedric Pocket Lair (Conjuration), Dwemer Field Station | A lesser power (earned by quest/tome, `Unlocks.cpp`); cast it and the lair is built in front of you | Co-save `HWL1`, `HWO1` (per-lair builder choices), `HWOR` (owned refs), `HWG1` (ground), `HWP1` |
| **Camp bundles** (no dome, no power) | Hunter's Camp, War Camp, Night Roost (vampire), Nomad's Caravan | Crafted at a tanning rack as an item; **drop it** and the camp sets up in front of you; camp kit sack -> Pack Up returns the bundle | Co-save `HWC1` (`Camp`: worldspace, centre, heading, groundZ, stroke, `objects[]` + `items[]` piece indices, cleared flora) |

**Hunter's Camp today (about 7 x 6 m, `BundleLayouts::kHunter`, 19 pieces):** hide lean-to + bedroll on a bear pelt; Campfire's fire with cook pot and stump seat;
**tanning rack**; **drying rack** (up to 10 raw meat -> Hunter's Jerky in 8 h) with a pelt on it; firewood, chopping block, horned deer skull, archery target
(decor), two follower bedrolls, camp kit sack. Recipe: Leather 4, Leather Strips 6, Wolf Pelt 2, Firewood 4, Iron Ingot 1, Archery 25.
Current effects: Simple Hunting Overhaul (SHO) skinning times x0.5 **while you stand in the camp** (`SkinSpeed()` rewrites SHO's `_*SkinningTime` globals,
saves the originals in `HWC1` and restores them on leaving); **Hunter's Rest** (sleep 6+ h): bows +10%, Stamina regen +15% for 24 h; Camping XP.

**Lair builder pattern (reused):** each lair has a Hearthfire-workbench builder whose COBJ recipes toggle options, saved per lair in `HWO1`.

---

## 1. Core mechanic (all camps and lairs)

1. **Camp Rank (0-5)**: earned by the camp's own task (Hunter: pelts offered, plus quests below). Rank gates which upgrades can be built and which buff tier is active.
2. **Upgrades**: placeable pieces built from the camp kit's menu with real material costs; saved with the camp and rebuilt on every set-up.
3. **Buffs**: **all are rested buffs.** Sleep 6+ hours (`fSleepMinHours`) in the camp -> the current Rank's tier spell lasts **exactly 24 game hours**
   (fixed constant; drop `fBundleCampBuffHours` for camps so it can't drift). One Hearthward buff at a time stays true (a lair blessing replaces a camp buff, as now).
   The buff **does not** care where you are afterwards and there are **no near-camp auras** (the old "skinning x0.5 while in camp" is removed).
4. **Stations are not buffs.** Things you use at the camp (tanning rack, fletching bench, smoking rack, archery range, roasting spit) work on use.

**Upgrade menu:** the camp kit sack gets a second activation, "Upgrade Camp", opening a crafting-style menu (same trick as the lair builder). Recipes hide once
built (a `HW_Up_Hunter_<Name>` global). The "Pack Up" choice stays (see section 4).

---

## 2. HUNTER'S CAMP

### 2.1 Baseline ("Bare Camp", Rank 0) and the starting buff

Baseline = today's 19 pieces, exactly. Image (a).

**Rank 0 buff = "Skinner's Rest" (skinning bonus only), rested, 24 h:**

| Part | Value | How it works (feasible) |
|---|---|---|
| **Faster skinning** (needs SHO) | Skinning time x0.75 (25% faster) | Reuse `SkinSpeed()`: multiply SHO's skinning-time globals for the 24 h, restore on expiry, load or pack-up (`HWC1` already stores originals). Only change: the trigger becomes "the rested buff is active" instead of "player is in the camp" |
| **Extra hide chance** (works with or without SHO) | 10% chance of **+1 pelt/hide** each time you skin an animal | A `TESContainerChangedEvent`/`TESActivateEvent` sink: when the player takes a Pelt, Hide or Leather from a dead animal's body (or SHO's skinning result within ~10 s after activating an animal corpse), roll the chance and `AddObjectToContainer` one more of the same item with a HUD note "Skinner's Rest: an extra pelt". Keyword-filtered to pelts, hides, leather and leather strips |
| Display | Spell "Skinner's Rest" with a marker magic effect | Only a *label* so it shows in the Active Effects menu; the DLL applies the actual numbers |

Without SHO there is no skin timer to speed up, so only the extra-hide roll applies (the spell text says so).

### 2.2 Rank table and rested buffs (pelt progression unchanged)

Hunt Points are lifetime points from pelts deposited on the **Trophy Board** (a persistent pelt-only container; points count on **deposit only**, so taking pelts
back out can't be exploited). Rank can never drop. Points per pelt: Wolf, Fox, Snow Fox 1; Ice Wolf, Bristleback 2; Bear (incl. Cave Bear) 3; Snow Bear,
Sabre Cat 4; Snowy Sabre Cat 5; unique trophies 25. (FormIDs to verify with `tools/verify_ids.py`; weights INI-tunable.)

Each rank's buff is **cumulative** (a new tier spell replaces the old one when you next sleep), shown as the *total* at that rank:

| Rank | Title | Hunt Points | Skinning (all ranks) | Combat / hunting buffs (rested, 24 h) |
|---|---|---|---|---|
| 0 | Bare Camp | 0 | skin time x0.75, 10% extra hide | none |
| 1 | Tracker | 10 | x0.70, 12% | Bow damage +5%, Stamina regen +10% |
| 2 | Hunter | 35 | x0.65, 15% | Bow +8%, Stamina regen +10%, **bow draw speed +8%** |
| 3 | Stalker | 80 | x0.60, 18% | Bow +12%, draw +12%, **sneak bow bonus +15%**, Stamina regen +15% |
| 4 | Warden of the Wild | 150 | x0.55, 22% | Bow +15%, draw +15%, sneak bow +25%, **Detect Life (animals only) 30 m** |
| 5 | Master of the Hunt | 260 | x0.50, 25% (and bears/sabre cats always give a second pelt) | Bow +20%, draw +20%, sneak bow +40%, Detect animals 60 m, Stamina regen +20% |

**Balance (Ordinator / Adamant / Vokriinator):** these overhauls already scale bow damage, draw speed, sneak multipliers and stamina heavily, so the numbers are small and
capped at +20% bow damage and +20% draw speed (past about 1.5x animation speed bows look wrong); the sneak bonus is a modifier added to the perk multiplier,
not a multiplier of it. First estimates, need in-game testing; all in the INI (`fHunterBowDmg1..5` etc.). Rank 5 at 260 points is roughly 60 bears, 40 sabre cats and 100 wolves
or the equivalent; most players reach Rank 3 naturally and Rank 5 as an end-game goal.

**Quest perks** (2.5) are extra rested effects layered on top of the tier spell, also 24 h, and listed with their quest.

### 2.3 Upgrade tiers (placeable, saved per camp kind)

Vanilla materials only (no new masters). "R" = Camp Rank required. Every piece is a new slot in `BundleLayouts::kHunter` tagged with an upgrade bit (like
`Opt::kBed1/kBed2`), placed and overlap-checked by `tools/layouts.py`.

| Tier | Name | R | Upgrade (placeable piece) | Cost | What it does |
|---|---|---|---|---|---|
| **0** | **Trophy Board** (keystone) | 0 | Pelt Trophy Board + offering bin (image c) | Firewood 6, Leather Strips 6, Iron Ingot 1, Wolf Pelt 2 | Starts the progression; also the **Hunter's Ledger** (quests, rank, points) |
| **I** | Tracker's Camp | 1 | Hunter's Chest (persistent camp storage) | Firewood 8, Iron Ingot 2, Leather 2 | Storage kept camp to camp |
| | | 1 | Arrow barrel + quiver stand | Firewood 4, Leather Strips 2 | Once per game day refills up to 20 Iron Arrows (station) |
| | | 1 | Hanging lanterns + stake torches | Iron Ingot 1, Firewood 2 | Light |
| | | 1 | **Wolf den bed** (needed for the wolf quest) | Firewood 2, Leather 2, Wolf Pelt 1 | Home spot for the wolf |
| **II** | Skinner's Yard | 2 | **Fletching bench** (keyword `HW_Fletching`) | Firewood 10, Iron Ingot 4, Leather Strips 6, Steel Ingot 1 | Crafts arrows and bolts (gated by Smithing so perk mods still matter) |
| | | 2 | **Smoking rack** | Firewood 8, Leather 3, Iron Ingot 2 | +10 meat capacity (20 total); Smoked Jerky (Health 15, Stamina 25) after 12 h |
| | | 2 | Hide stretchers (second tanning frame) | Leather Strips 8, Firewood 6 | Extra tanning station |
| **III** | Hunter's Lodge | 3 | **Lodge tent** replaces the lean-to | Leather 10, Leather Strips 12, Firewood 10, Iron Ingot 4, Bear Pelt 3 | Bigger shelter, third follower bedroll, lair-style warmth |
| | | 3 | **Archery range** (3 targets, practice arrows) | Firewood 8, Leather Strips 6, Hay 3 | **Station:** target hits give small Archery XP (same rules as the War Camp dummy: `fDummyXP`, skill cap 50, 40 hits/h). No buff |
| | | 3 | Roasting spit + stone ring | Iron Ingot 2, Firewood 4 | Cooks game: Hearty Venison Roast (Health 20, Stamina 30, 5 min), a meal not an aura |
| **IV** | Master Hunter's Camp | 4 | **Lookout platform** | Firewood 16, Leather Strips 12, Iron Ingot 6, Steel Ingot 2 | Climbable perch with a view (no buff) |
| | | 4 | Bow rack + two mannequins | Iron Ingot 4, Steel Ingot 2, Leather 4, Firewood 4 | Stores bows, returned on pack-up (like the War Camp rack) |
| | | 4 | Sabre-cat trophy plaque | the two sabre cat pelts + Leather Strips 4 | Mount slot for the Sabre Cat Pair quest |
| **V** | Great Hunt Lodge | 5 | **Great trophy wall** | Firewood 12, Leather 10, Iron Ingot 4 + the special trophies | Mounted unique kills |
| | | 5 | **Apprentice's cot and corner** | Leather 8, Firewood 6, 200 gold | Home for the Apprentice quest |
| | | 5 | Antler ridge-beams and banner | Firewood 4, Leather Strips 6 | Cosmetic |

**How upgrades are saved:** a per-kind **bitmask** plus Hunt Points, quest state and wolf state in a **new co-save record** (suggest `'HWK1'`, version-gated,
beside `HWC1`). A new upgrade places its piece at its fixed local offset (centre and heading are already saved per camp) and sets its bit; when the camp is
packed up and set up again, `SetUp` builds the core plus every owned bit. Chest, rack and board contents follow the existing rack/trunk rule (given back at pack-up,
restored at the next set-up).
Free-placement ("Place" mode saving local offsets) is possible later; fixed slots first.

**Footprint:** later ranks need more cleared, levelled ground than the core 7 x 6 m. Set up at the footprint of the *highest owned upgrade* and extend the clearing
when a build needs more (the clearing and ground-stroke code runs once per raise); refuse an upgrade whose slot would be on uncleared ground.

### 2.4 Rested buff only (decision)

All buffs are rested buffs of exactly 24 game hours. Near-camp auras are dropped completely, including the old skinning-while-in-camp speed-up (now
Skinner's Rest) and the lookout/archery-range effects (stations only).

### 2.5 Quests that unlock perks (the "Hunter's Ledger")

**Delivery without new dialogue/quest records (matches "no new dialogue, quests or markers"):** quests are DLL-driven task chains shown through the
**Hunter's Ledger**, a message-box menu you open by activating the Trophy Board (Bundles already uses message-box menus for pack-up and the caravan stops). Progress counters
live in `HWK1`; HUD notifications mark each step. No journal entries or compass markers in v1. *Optional later:* real `QUST` records with objectives and
markers (`build_esp.py` would need a QUST writer). **No keypress injection**: everything is activator/message-box/event-sink driven. No player dialogue is added, so the
vampire DBVO check does not trigger; a real QUST later would still avoid new player lines.

Reward perks are *extra rested effects* (24 h, added to the tier spell) or *permanent capabilities* (the wolf, the apprentice). A capability's bonus effects still
apply only while the rested buff is active.

#### Q1. Orphans of the Pack (wolf companion) - image (e)
- **Rank:** Rank 1 to start (Wolf den bed built); no upper gate.
- **Trigger:** offering **3 Wolf pelts** at the Trophy Board unlocks a Ledger entry: "A pup watches the camp from the tree line". The DLL spawns a **Wolf Pup** (a Hearthward ESP wolf actor, scale about 0.45, unhostile, skittish) 40-60 m from the camp, on the next set-up or sleep.
- **Steps:**
  1. **Win its trust:** activate the pup to open a message box ("Offer food"), spending 1 raw meat or Hunter's Jerky. Needs 3 offerings on 3 different game days (each day the pup comes a bit closer; the third day it enters camp).
  2. **Give it a den:** the Wolf den bed upgrade must stand in camp; the pup beds down there.
  3. **First night:** sleep in the camp (6+ h) with the pup in camp; it follows you on waking.
  4. **Raise it:** feed 5 raw meat or jerky over 7 game days. The DLL scales it day by day (0.45 -> 1.0 with `SetScale`, health and damage steps).
  5. **Naming and choice:** at full growth the Ledger offers "Keep at camp / Follow me".
- **Reward perk "Pack Bond" (permanent companion + rested effect):** a Wolf Companion that lives at camp and can follow you; **while the Skinner's Rest/tier buff is active** it also gets +25% damage and +50 health, and you get 10 extra Carry Weight ("the wolf hauls a pelt"). Wolf stats are modest so it doesn't carry fights.
- **Feasibility:**
  - **Actor:** one new `NPC_` wolf in the esp using the vanilla wolf race and skeleton (no new meshes; vanilla has no pup, so a scale is used). Flag it *Protected* (bleeds out instead of dying); persistent so it saves with the game.
  - **Follow / stay without dialogue:** give it ESP **AI packages** with conditions on a Hearthward global `HW_Wolf_Mode` (0 stay/sandbox at the den-bed, 1 follow the player): a *Follow* package (`PACK` template Follow, target player, 150-300 unit distance, run in combat) and a *Sandbox* package at a marker in camp. The DLL flips the global from the Ledger/wolf activation menu (activate the wolf: "Follow me / Stay at camp / Go home"). Needs a small PACK writer in `build_esp.py`. Game evaluates package conditions itself: no script, no key.
  - **Combat ally:** mark it a player teammate / add to `PlayerFaction` (verify the CommonLibSSE-NG call for teammate status). Keep it **out of `CurrentFollowerFaction`** by default so NFF, AFT or EFF don't adopt it and fight over its packages; an INI option (`bWolfJoinsFollowerFaction`) can put it in for frameworks that want it. It will not count against a one-follower limit unless that option is on.
  - **Camp handling:** when the camp packs up, the wolf either follows you (mode 1) or is **disabled and held** (mode 0), then moved to the den-bed at the next set-up (same display-ref pattern used for the War Camp weapons). The wolf's ref and state are saved in `HWK1`. Never left alone in the world.
  - **Risks:** `SetScale` on an actor can look odd for the first frame; vanilla wolves are hostile to many NPCs; a ragdolled or lost wolf needs a recovery path ("Call wolf" in the Ledger moves it to you).

#### Q2. Beast of the Hunt
- **Rank:** Rank 3. **Trigger:** the Ledger offers "A great grey wolf has been killing at the edge of the marches" after Rank 3 and 8 wolf-type (Wolf or Ice Wolf) pelts offered.
- **Steps:** (1) offer 8 wolf-type pelts (the board "tracks" the beast); (2) find **three claw-marked trees** (Hearthward activators placed by the DLL in a ring 150-300 m from a randomly chosen wilderness marker; each gives a HUD hint and reveals the next, a rested Detect Animals pulse shows them if you have Rank 4 buff); (3) **kill Greymantle** (a unique wolf, scale 1.35, about 3x wolf health, levelled to the player, sets a fixed ambush spawn); (4) **skin it** (a unique Greymantle Pelt) and offer it at the board.
- **Reward perk "Ghost Step" (rested, 24 h):** Sneak +10 skill (capped so it can't exceed 100) and **animals notice you 20% later** (via the same Sneak modifier on animal detection).
  The pelt is worth 25 Hunt Points and mounts on the Great trophy wall.
- **Feasibility:** unique `NPC_` actor placed with `PlaceAtMe`; kill detection via `TESDeathEvent`; pelt as a custom `MISC`; the ring spots chosen at run time from loaded exterior cells (avoid cities with the existing `InSettlement` check). Sneak AV modifier is a vanilla `ValueModifier`.

#### Q3. The White Stag
- **Rank:** Rank 4. **Trigger:** after sleeping once in a Rank 4 camp, the Ledger records "a white hind was seen at dawn" and a one-time dawn window opens.
- **Steps:** (1) **find the stag at dawn** (5-8 am, clear weather, forest cell near the camp) - it appears 120-180 m away, skittish; (2) **stalk it** in Sneak for about 60 seconds to a glade (it moves between three markers if you stay unseen; if it bolts, retry the next dawn); (3) **choose:** Spare it, or Hunt it (the choice is a message box shown when you are within about 8 m).
- **Rewards:** *Spare* -> **"Stag's Blessing" (rested):** Health regen +15% while outdoors. *Hunt* -> **White Stag Pelt** (25 points, trophy on the wall) and **"Stag Strike" (rested):** sneak attack bow bonus +10% more. One path per save, the other is lost.
- **Feasibility:** an `NPC_` based on the vanilla elk or deer with a Hearthward TXST for a white coat. Vanilla textures can't be shipped, so the retexture would be a *procedural* near-white fur DDS made by `tools/art` (like `DomeField.dds`); acceptable but plain. Stag AI = a travel package between markers with a flee-on-detection condition; "Protected" while the spare path is live. A stand-in (a pale named elk) works in the prototype.

#### Q4. The Sabre Cat Pair
- **Rank:** Rank 3 (the plaque upgrade needs Rank 4). **Trigger:** offering your first Sabre Cat Pelt opens "The mate is white".
- **Steps:** (1) offer a **Sabre Cat Pelt**; (2) offer a **Snowy Sabre Cat Pelt** (any natural one, found in the cold highlands); (3) build the **Sabre-cat trophy plaque** with both pelts; (4) the pair is mounted on it.
- **Reward perk "Cat's Eye" (rested):** while rested you can toggle Predator Vision (Gopher's *Predator Vision* mod, the human lesser power). If that mod is not loaded, Night Eye is the fallback. Plus +10 sneak bow bonus.
- **Feasibility:** all vanilla forms and a COBJ; no actors to write. The condition is evaluated by the game each frame.

#### Q5. The Hunter's Apprentice
- **Rank:** Rank 5 (needs the Apprentice's cot). **Trigger:** building the cot makes a young hunter arrive at the camp at the next set-up ("asks to learn").
- **Steps:** (1) **Welcome her:** activate to take her on (200 gold, 3 Bear Pelts, in a message box); (2) **Lesson 1:** skin 3 animals while she is within 10 m of you; (3) **Lesson 2:** land 20 bow hits on the range targets (counted by `TESHitEvent` on the target objects); (4) **Lesson 3:** give her a Hunter's Jerky and a Wolf Pelt to make her first arrow quiver; (5) she is a journeyman.
- **Reward perk "Lore of the Hunt":** the apprentice tends the camp: jerky output +50%, restocks 20 arrows in the chest daily, leaves 1-3 pelts weekly; and a rested effect: **+10 percentage points to the extra-hide chance** and a "Hunter's Provisions" pack (jerky and arrows) waiting in the chest each morning.
- **Feasibility:** a basic Nord hunter `NPC_` with a sandbox package at the cot; activator-driven (no dialogue). She is disabled on pack-up and re-placed at the next set-up. Not a follower, so no framework issues.

**Hunter's Mark (optional repeat):** the board posts "5 wolf pelts in 2 days" for double points. Not required.

---

## 3. The "Set up Camp" lesser power (replaces dropping the bundle)

**Concept:** the Hunter's Camp (and later the other camps) is placed by a **lesser power** named **Set up Camp**. Cast it to raise the camp at a valid spot in front of you,
with all saved upgrades rebuilt. Cast it again (or use the kit sack) to pack it up. The camp's saved state is the camp kind's record, so upgrades, Hunt Points, quests
and the wolf all persist with the power rather than with an item in your pack.

### 3.1 How it works
- **One power, a camp menu:** "Set up Camp" is a single lesser power (one slot instead of four). When you cast it:
  - **No camp standing:** a message box lists the camps you have learned (just "Hunter's Camp" for now; War Camp, Night Roost, Nomad's Caravan join as they get the same treatment). Pick one and the checks run. With only one learned camp it skips the menu.
  - **A camp standing within the camp's radius:** message box "Pack up camp? (Pack up / Cancel)" (same code path as the kit sack).
  - **A camp standing far away:** "Your Hunter's Camp stands at <place>. Pack it up in person." (packing needs the camp's cell loaded). No move-from-afar in v1.
- **Placement:** the camp centre is in front of the player along the facing direction, exactly like the existing drop (`center = Local(ppos, heading, 0, d.front)`), with the same ground probe, earthwork limits, grass/flora clearing and ground stroke already in `Bundles::SetUp`. There is no ghost preview; refusals are clear messages.
- **Checks (all already exist in `Bundles::SetUp`; reused unchanged):** outdoors only (no interiors), not in a settlement (`InSettlement`, `bBlockInSettlements`), not in combat and no hostile within 2000 units, not swimming, not mounted, no other camp within `clearRadius` sums, **not near the standing lair** (`Lair::StandingCenter`), `bPrepareUninstall` refuses, plus the Rank footprint (larger at higher Rank) fitting on cleared ground. Refusal no longer "gives the bundle back" (nothing to give back); it just explains and does not start a cooldown.
- **Cooldown:** 1 game hour after a pack-up (an INI `fCampCooldownHours=1`, bypassed by test mode, same idea as the lair's `resummonCooldownHours`), so a spam-cast can't strobe the ground edits. No Magicka cost; no upkeep (unlike lairs).
- **Pack up:** everything goes (pieces, ground, grass, cleared flora) as today. The tier buff, if active, keeps running to its 24 h end (it is not tied to the camp). Upgrades stay saved; nothing is returned to the pack.
- **Wolf / apprentice / contents:** wolf follows you if in follow mode, else is held and re-placed at next set-up; chest, board and rack contents are returned and restored as today.

### 3.2 How the bundle / drop flow changes
- **The bundle becomes the way to learn the power.** Crafting the Hunter's Camp bundle at a tanning rack stays (same recipe and skills: Leather 4, Leather Strips 6, Wolf Pelt 2, Firewood 4, Iron Ingot 1, Archery 25). The crafted item is renamed "Hunter's Camp Field Manual"; **the first time it enters your pack the DLL consumes it and teaches Set up Camp** ("You've learned how to Set up Camp"). The recipe hides after (`HW_Learned_Camp` global) so the cost is one-time.
  - (Alternative: make it a real `BOOK` so reading it teaches the power, matching lair tomes. Needs a BOOK record writer in `build_esp.py`; a plain MISC consumed on pickup is simpler for the prototype.)
- **Dropping a bundle no longer sets up a camp** (the drop sink stays only for legacy items). The old item path is gated by `bBundleDropFlow` (default 0).
- **Existing saves:** on load, any camp standing or any bundle item in the pack **grants the power** and removes the item; a standing camp keeps working and packs up with the kit or the power. The 0.7.0 pass-8 migration logic and `g_suppress` already handle items leaving the pack, so reuse them. `GiveBundle()` on pack-up and on refusals goes away.
- **Debug menu:** "Add bundle" becomes "Learn Set up Camp / Forget Set up Camp"; `DebugCount` reports learned or not.
- **Uninstall:** `bPrepareUninstall` also removes the power and the camp buffs (it already removes camp buffs).

### 3.3 Feasibility (prototype checklist)
- **Spell:** a lesser power `HW_Power_SetUpCamp` (Fire and Forget, Self, no cost) with a marker magic effect; add it to the esp like the four lair powers (`build_esp.py` already generates SPEL/MGEF); learn/forget through `player->AddSpell/RemoveSpell`.
- **Cast detection:** `TESMagicEffectApplyEvent` sink (already installed in `Lair.cpp`, "magic-effect sinks"); on the marker effect, queue the work to the main thread and show the message box (the pack-up menu and caravan page already do this).
- **Placement/ground checks:** `Bundles::SetUp` is already the full routine (probes, earthwork limits, clearing, `TerrainStroke`). Change only its trigger (cast instead of drop) and remove the `GiveBundle()`/dropped-ref handling.
- **No keypress, no hotkeys:** power selection through the Magic menu or favorites; no new keys (reserved hotkeys untouched).
- **Edge cases:** casting while a lair power is standing, mid-load, mid-sleep or in a menu; two casts in a frame (queue and ignore the second); cast while another Hearthward task (caravan travel) runs: refuse with a message.
- **Cost of the change:** low for the power and routing; medium for the migration and removing the bundle item; the camp menu page reuses the Caravan paged-list code.

---

## 4. Other lairs and shelters (baseline + 3-4 upgrade ideas each)

Same rule: every buff is a rested buff of exactly 24 game hours, no auras; stations are not buffs. Upgrades save with the lair/camp.

### Lairs (domed, True Barrier)
- **Sanctuary of Mara's Mercy (Restoration).** Baseline: canopy bed, Mara shrine, storage, campfire, cooking table, Mara's Ledger. Rank task: **healing and prayers** (potions given to followers, prayers at the shrine). Upgrades: (1) herb garden and drying frames (ingredients regrow weekly); (2) healing font (a station: cures disease on use); (3) wedding bed (spouse/follower comfort); (4) Hall of Candles (rest-buff tier: Magicka regen).
- **Bastion of Stone (Alteration).** Baseline: Nordic platform, bed on furs, Kynareth shrine, enchanting and alchemy. Rank task: **the 13 Guardian Stones** (activating them) or Alteration wards. Upgrades: (1) runestone circle (a station: Alteration cost -5% rested); (2) armour and weapon stands; (3) stone wardens (decor); (4) obelisk beacon (rested resist-magic tier).
- **Daedric Pocket Lair (Conjuration).** Baseline: Apocrypha slab, Dunmer bed, Azura shrine, summoning table, enchanter. Rank task: **summons and soul gems filled.** Upgrades: (1) soul-gem altar (slow recharge station); (2) conjure library (rested Conjuration duration +10%); (3) binding circle (a free bound-weapon ritual); (4) Daedric vault (extra chest).
- **Dwemer Field Station.** Baseline: platform, Dwemer bed, Zenithar shrine, workbench/grindstone/smelter. Rank task: **Dwemer relics and automaton cores recovered.** Upgrades: (1) automaton sentry (decor, only fires inside the existing True Barrier rules); (2) soul-gem charger (station); (3) steam vent (rested Smithing tier); (4) ore feeder (more smelter capacity).

### Camp bundles (same Set up Camp menu)
- **War Camp.** Baseline: tent, cot, anvil, grindstone, armour bench, weapon rack, dummy. Rank task: **bandit camps cleared and dummy hits.** Upgrades: (1) second dummy yard (station); (2) banner staff (rested follower damage +5%); (3) quartermaster tent (storage and arrows); (4) war table (armour recipes).
- **Night Roost (vampires).** Baseline: tent, coffin, blood chalice, alchemy table. Rank task: **feedings and coffin sleeps.** Upgrades: (1) candle shrine; (2) blood-pressing table (vials); (3) Veil of Night (sun shelter radius, still a place effect and already existing); (4) raven perches.
- **Nomad's Caravan.** Baseline: cart, lean-to, fire, lantern, hitching post, trunk. Rank task: **distinct places travelled to.** Upgrades: (1) trade crate (vendor stock grows); (2) second cart/horse; (3) map table (more stops); (4) horse hay rack (cooldown halved).

---

## 5. SKSE / ESP feasibility summary

- **Persistence:** new `HWK1` record holds per-kind upgrade mask, Hunt Points, quest steps, wolf and apprentice state; `Bundles::Save/LoadRecord` extended, old saves start at Rank 0. A standing camp keeps its `HWC1` data.
- **Pelt counting:** the existing container-changed sink watches the board's container ref; consume the pelt, add points, notify; count deposits only.
- **Buffs:** six tier SPELs (Rank 0-5) in `build_esp.py`, swapped with the existing Add/RemoveSpell logic, all with a 24-game-hour timer the DLL enforces (the existing `buffExpires`); bow damage (AV 98) and stamina regen (AV 157) MGEFs exist; draw speed needs its AV MGEF; sneak bow bonus as a hidden perk with a Mod Sneak Attack Mult entry and a bow condition; Detect Life with an animal condition (check in-game); Night Eye with `IsSneaking`; skinning via the SHO globals trick plus the extra-hide roll.
- **Skinning without SHO:** only the extra-hide roll; document it.
- **Quests:** DLL-driven counters and message-box Ledger; spawn actors with `PlaceAtMe`, `TESDeathEvent`/`TESHitEvent`/`TESActivateEvent` sinks; optional QUST later; no keypress injection, no new hotkeys, no player dialogue.
- **Follower frameworks:** the wolf runs on its own conditional AI packages and a Hearthward global; it is not put in `CurrentFollowerFaction` by default, so NFF/AFT/EFF do not take it over; apprentice is not a follower.
- **Assets:** only the White Stag (white coat) and, optionally, a pup mesh need new assets; everything else uses vanilla forms and meshes.
- **Behaviour change vs 0.7.x:** Hunter's Rest's +10% bow / +15% stamina is no longer given at the start (it becomes the Rank 1 buff), the in-camp skinning x0.5 aura becomes the rested Skinner's Rest, and the bundle drop flow is replaced by Set up Camp; each needs a changelog line and the INI keys listed above.

---

## Implementation status (0.9.0 prototype)

Implemented: Set up Camp power, tiers 0–V, Trophy Board ranks and the 24 h rested buffs (0.8.0); quests Q1–Q5 with QUST journal records,
objectives and compass aliases, driven from the DLL (co-save `HWK2`); the rewards Pack Bond, Ghost Step, Stag's Blessing / Stag Strike,
Cat's Eye and Lore of the Hunt; the hidden sneak-bow perk (ranks 3–5); Detect Animals (ranks 4/5); draw speed on WeaponSpeedMult;
Greymantle's and the White Stag's pelts as trophy-wall mounts.

Differences from the design above:
- Wolf and apprentice interactions are on the Trophy Board menu (creatures can't be activated reliably); no player dialogue.
- Feeding counts distinct game days (3 for trust, 5 to grow); there is no strict 7-day window.
- The White Stag uses a pale tint on the vanilla elk, not a new texture. Ghost Step is Sneak +10 only.
- Detect Animals is a constant effect while its conditions hold. Cat's Eye (0.9.1) grants Predator Vision's toggle power while rested; Night Eye is the fallback if that mod is not loaded.
- Hunter's Mark (the optional repeatable hunt) is not implemented.
- `bBundleDropFlow` stays 0; the wolf stays decorative unless `bWolfFollow=1`.
