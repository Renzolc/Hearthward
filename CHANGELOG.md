# Changelog

## 0.20.0 (lair specialization: the Arcane path, the Elemental Forgecamp and the Veiled Hollow)
Plan: `docs/plans/lair-specialization.md` (section 11 lists what 0.20.0 ships). ESP: 256 new records (lairs 0x814-0x815 with powers 0x824-0x825, buffs 0x834-0x835 and effects 0x849-0x84C, lair builders 0x875-0x876; the three new site blocks 0x940/0x970/0x9A0; their builder tokens and recipes 0xA94-0xAC4 and 0xB94-0xBC4; 0xCA5-0xCD3 the Arcane unlock, attunement, lair hearts and the Arcane Camp kit and buff; three new site recipes 0xF58-0xF6A); still ESL-flagged with Skyrim.esm as its only master.
- **Arcane Camp (a fifth camp style).** Unlock quest "First Ward": cast 50 spells at one of your standing camps or lairs. Then dedicate a neutral camp at its builder workbench (a common soul gem, 2 leather, 2 linen wraps and 100 gold). A leather tent with an enchanter, an altar with candles, a fire and cookpot, and the builder workbench. Its ledger (Insight, ranks I-V, 12 upgrades, 5 quests, the Scholar, the Apprentice companion) has an Insight Font (recharges your staffs and enchanted weapons) and a lectern that trains Enchanting. Rested buff "Arcane Rest" (Magicka +25, Magicka regen +10%).
- **School attunement.** Once you own an Arcane Camp at rank III, six journal quests open, one per lair school: Mara's Vigil (Restoration 30), Stone Answers (Alteration 30), Sigil Oath (Conjuration 50), The Tonal Key (finish "Lost to the Ages"; or the Dawnguard-less setting), Three Flames (Destruction 30), Unseen (Illusion 30 or Sneak 40).
- **Lair hearts.** At the Arcane Camp's builder workbench, at rank III, attuned to a school and with a free lair slot: craft that school's heart (a grand soul gem, 500 gold and the school's reagents: salt, corundum, void salts, Dwemer gears, fire/frost/void salts, nightshade). Crafting it converts that Arcane Camp into a lair of the school: the camp is packed away (its chest emptied into your pack), the site keeps its points and becomes the lair, you learn the lair's power, and another Arcane Camp you own (if any) becomes the active one.
- **Elemental Forgecamp (Destruction lair).** Raised platform at Sanctuary height with themed stairs, dome, runtime navmesh, the Ember Board ledger (Embers, ranks I-V, 12 upgrades, 5 quests, raids, the Pyromancer, the Kindler companion, trophy, dreams, season and the Ember Tea recipe), an Ember Crucible (transmute) and an Ember Codex that trains Destruction. Rested buff "Kindled Will" (Destruction spells 10% cheaper, Resist Fire +25%). Forge ward: hostiles held at the ward's edge burn (6 Health a second).
- **Veiled Hollow (Illusion lair).** The same parity: Veil Board (Whispers), the Faceless, the Shade companion, the Veil Mirror that trains Illusion, Shade Wine. Rested buff "Veil of Quiet" (Illusion spells 10% cheaper, sneaking 15% better). The veil: while you are inside, hostiles more than 20 m from the hollow lose track of you.
- **Old powers path kept.** The four original lairs are still raised with their powers, earned as before; old saves load unchanged. The two new lairs come only from a lair heart.
- **Saves:** HWS1 version 5 (adds the First Ward count and the attunements). Older saves load as before.
- **Fixes:** the site recipe tooltip named the wrong recipe for sites after the Hunter's Camp.
- **Gates:** walkcheck WALK_OK (Destruction riser 8.4, Illusion 9.9), navcheck NAVCHECK_OK, nifcheck OK, cosmetic placement 74 OK, verify_ids BAD 0.
- **Address Library:** strict 1.7.104 check passed (no new ID-resolving functions).
- **In-game test (not run yet):** load a 0.19.0 save and check the log's co-save line; cast 50 spells at a camp and finish First Ward; dedicate a neutral camp as an Arcane Camp; reach rank III and check the six attunement quests; craft a Heart of Flame and check the conversion, the Forgecamp's raise, ward burn and Kindled Will after sleeping; do the same for the Hollow and check that distant enemies drop combat; save, reload, check.

## 0.19.0 (lair specialization, core: site instances, the neutral camp, the builder workbench, unlock quests, slots)
Plan: `docs/plans/lair-specialization.md` (rev 2; section 10 lists what 0.19.0 ships). ESP: 210 new records (FURN HW_BuilderCamp 0x874; 0xA40-0xAA3 upgrade and dedication tokens; 0xB40-0xBA3 their recipes; 0xC80-0xCA4 the workbench and slot GLOBs, four unlock QUSTs, the Camp Kit, its recipe, kit and chest); still ESL-flagged with Skyrim.esm as its only master.
- **Site instances.** Every camp and lair you own is a site with its own ledger (rank, upgrades, quests, comfort, trophies...). You can own more than one of a type; when you set up a camp or raise a lair and own several of that type, a choice asks which one (and offers a new neutral camp or a new lair when a slot is free). The Hunter's Camp stays a single site.
- **Slots and Renown.** Renown is the sum of all your sites' points. Site slots: 1/2/3/5/7 at Renown 0/100/300/700/1300, of which lairs 0/1/2/3/5 (`iMaxSites`, `iMaxLairs`). A full slot table refuses a new site with the Renown needed for the next.
- **The neutral starter camp.** Craft a Camp Kit at a tanning rack (2 leather, 2 linen wraps, 2 firewood; needs a free slot or a neutral camp to re-pitch) and drop it: a bedroll on a pelt under a lean-to, a fire, a bench, a Camp Chest (emptied into your pack on pack-up) and the builder workbench. No buffs.
- **Unlock quests.** Four journal quests open the styles: The Hunter's Way (Archery 25), Muster (Smithing 30 and Steel Smithing), Blood Tithe (a vampire with Alchemy 30), The Long Road (Speech 25 and a horse). Then dedicate a neutral camp at its workbench (the style's materials and 100 gold): it becomes that style and you get its bundle.
- **Builder workbench (Hearthfire style).** The War Camp, Night Roost and Caravan get a builder workbench; the lairs use their lair builder. Each site's 12 ledger upgrades are recipes there (same cost as the board, which still works), shown by rank and only until built.
- **Upkeep:** a site's daily comfort decay grows by 0.5 per 5 upgrades built.
- **Ledger page:** "Your sites" lists Renown, slots, the styles' unlock state and every site (kind, standing or packed, points, founded), with Rename.
- **Saves:** HWS1 version 4. Older saves are migrated on load, nothing lost: each site with progress or standing, each lair whose power you know, each camp whose bundle you carry, and the Hunter's Camp become sites (over the cap if need be); their styles count as unlocked.
- **Placement fix:** `tools/sites_layout.py` now also sees the plugin's own camp pieces named by a constant (kits, racks, trunks, hitch posts); a few trophy slots and the Caravan banner slot moved off them.
- `bSiteInstances=0` = the 0.18 behaviour.
- **Address Library:** strict 1.7.104 check passed (new: Actor::HasPerk, AE ID 37698; the rest inline accessors).
- **In-game test (not run yet):** load a 0.18.1 save and check the log's migration line and the Site Ledgers page; craft a Camp Kit, pitch it, store something in the chest, pack up; with an unlocked style dedicate the camp at its workbench and pitch the new bundle; at a War Camp build an upgrade at the workbench; own two neutral camps and check the choice; with a full slot table check the refusal; rename a site; save, reload, and check everything stayed.

## 0.18.1 (planned features #5 seasons and #11 site recipes)
Plan: `docs/plans/planned-features.md`. ESP: 36 new records in a new block 0xC50-0xC7F (four season abilities and their MGEFs, GLOB HW_SiteHere, eleven timed recipe MGEFs, eight ALCH consumables, eight COBJ recipes); still ESL-flagged with Skyrim.esm as its only master (every recipe ingredient is a Skyrim.esm form). No co-save change (HWS1 stays version 3).
- **Seasons (#5).** The season comes from Seasons of Skyrim when `po3_SeasonsOfSkyrim.dll` is loaded (its INI: a permanent season, or its month map; Seasonal Landscapes follows it and is noted in the log), else from the calendar (Evening Star to Sun's Dawn winter, First Seed to Second Seed spring, Mid Year to Last Seed summer, Hearthfire to Sun's Dusk autumn). While you are rested at any site, one season effect is on: Winter Hearth (Resist Frost +20%, and warming at a site restores 50% more cold; that only shows if `fColdRestoreAmount` is below its "fully warm" default), Spring Thaw (Health regen +15%), Summer Plenty (Stamina regen +15%, and site provisions bring one more of each item), Harvest Moon (carry weight +20). Only one season spell at a time, only while rested, never stacking. Site care shows the season. `bSiteSeasons`.
- **Site recipes (#11).** Each site has its own recipe at its own cooking fire or pot (the vanilla cooking menu) once the site is rank II and you stand in it. The DLL sets `HW_SiteHere` to the site you are in; the recipe's condition reads it. Sanctuary: Blessed Bandages (linen wrap, salt, blue mountain flower -> 2; Restore Health 50, Cure Disease); Bastion: Rune-Etched Plate (iron and corundum ingots, filled petty soul gem -> 2; +60 armor for 300 s); Pocket Lair: Bound Weapon Tuning (void salts, empty petty soul gem, nightshade -> 2; one-handed, two-handed and archery +15% for 300 s); Field Station: Dwemer Gear Repair Kit (Dwemer gear, Dwarven oil, leather -> 2; Smithing +20%, heavy and light armor +10% for 600 s); War Camp: Rations of the Line (beef, bread, salt -> 2; Restore Stamina 50, +25 Stamina for 600 s); Night Roost: Nightwatch Draught (Alto wine, nightshade, deathbell -> 2; Sneak +20%, Illusion 10% cheaper for 600 s); Caravan: Trail Bread (2 wheat, salt, honey -> 3; Restore Health 10, +25 carry weight for 900 s); Hunter's Camp: Tracker's Tea (snowberries, juniper berries, canis root -> 2; Archery +15%, Sneak +10% for 600 s). These are consumables (normal potion/food timers), not rested buffs. Site care shows "Cook here: ...". `bSiteRecipes`.
- **Address Library:** strict 1.7.104 check passed (new: only inline accessors: Calendar::GetMonth, TESDataHandler::LookupLoadedModByName).
- **In-game test (not run yet):** rest at a site and check the season effect in Active Effects (and that it goes away when the rested buff ends); with Seasons of Skyrim, the log line "seasons from Seasons of Skyrim (type 5), Seasonal Landscapes loaded"; at a rank II+ site open the cooking fire/pot and craft its recipe (and check it is absent at a rank I site and away from sites); drink/eat each and check the effect and timer; in summer, collect provisions and count the extra item.

## 0.18.0 (planned features, batch 2: raids, companion life, trophy wall, rested dreams)
Plan: `docs/plans/planned-features.md`. ESP: nine new records in a new block (0xC40 SPEL HW_TrophyWall + 0xC41 MGEF, 0xC42-0xC48 the follow-up QUSTs); still ESL-flagged with Skyrim.esm as its only master.
- **Raids (#3).** Arriving at an established site (rank I+) can bring a raid (`fSiteRaidChance` 0.25, at most one per site every 5 game days): a warning, then 2-4 themed attackers from the edge of the site (vampires, rogue mages, dremora and conjurers, Dwemer automatons, a bandit reprisal, werewolves, road bandits). At a lair the dome throws each attacker back once as it crosses in. Beat them all: 6 + 3 x rank points and +10 comfort. Walk away and they scatter. Nothing is ever destroyed. `bSiteRaids`.
- **Companion life (#4).** A site companion that stays at the site sleeps in the bed farthest from you at night and uses the site's chairs, benches and stations by day; close by it says a line now and then (notifications; no new voiced dialogue). Each site gets a sixth ledger entry, the companion's follow-up quest, once the companion has joined. `bSiteCompanionLife`.
- **Trophy wall (#7).** Dragons, giants and named foes (unique enemies and the trail foes) leave a trophy. Site care > Trophy wall mounts up to five at a site, shown as a dragon skull, a mammoth skull or a named foe's skull (placed clear of everything by `tools/cosmetic_place.py`); take one down at any time. Rested there: +5 Health per trophy, one Trophy Wall effect from the best site you are rested at (never stacks). `bSiteTrophies`.
- **Rested dreams (#12).** Six or more hours of sleep at a site can bring a dream of its past (comfort 50+, at most one every 2 days). Some dreams leave a treasure chest or a patch of mushrooms 40-80 m away and tell you where. `bSiteDreams`.
- **Board:** Site care > "Tend the site" now holds Tidy up, Leave supplies and the companion's walk-with-me toggle.
- **Co-save:** HWS1 version 3 (sixth quest, raid, trophies, dreams); 0.17.0 and older saves load with the defaults.
- **Address Library:** strict 1.7.104 check passed (new: only inline/member accessors and TESObjectREFR::SetAngle).
- **In-game test (not run yet):** set `fSiteRaidChance=1` and arrive at a rank I+ site (camp and lair; at a lair watch the dome throw them back); finish a site's quest 5 and check the follow-up entry, the companion's bed at night and its lines; kill a dragon/giant/named foe, then Site care > Trophy wall > Mount and check the Trophy Wall effect after sleeping there; sleep 6+ hours at a site a few times for a dream and a cache; load a 0.17.0 save.

## 0.17.0 (planned features, batch 1: study XP, bounties, ledger page, upkeep, day and night, customization)
Plan: `docs/plans/planned-features.md` (all sixteen features, three batches). DLL only: the ESP is byte-identical to 0.16.4 (no new records, no new masters).
- **Study XP (#1).** A study station (Scriptorium, Stargazer, Grimoire Stand, Lexicon Reader, Tactician's Table, Mesmer's Mirror, Haggler's Table) gives XP in its own skill instead of a flat 250: (10% + 6% per site rank) of what the next level of that skill costs (the skill's own improve curve), x (1 + player level / 120, at most 1.5), x comfort (60-100%). Once a game day per station, as before. Nothing to learn at skill 100. `bSiteStudyScaled=0` = the old 250.
- **War Camp bounty board (#2).** Muster Roll > Bounties and site care > Bounty board: the three nearest uncleared locations with LocTypeBanditCamp, LocTypeForswornCamp or LocTypeMilitaryFort in the camp's worldspace (by the location's map marker), with distance and direction. One contract at a time; when the location's cleared flag is set it pays 120 + 60 x rank gold (forts x1.5) and +6 Renown (forts +10). Abandon any time. `bSiteBounties`.
- **Site Ledgers page (#8).** SKSE Menu Framework > Hearthward > Site Ledgers: every site's rank, points and next rank, comfort, whether it is standing, the rested buffs active now, its five quests with the current step, upgrades built and the rest with their rank and cost, the bounty and the chosen looks; the Hunter's Camp rank on top. A main-thread snapshot refreshed every second; read-only.
- **Upkeep (#9).** Comfort 25-100 per site (starts at 100). After five days without a visit to a site you have used, it drops 4 a day. Under 50 its provisions wait (they are delivered once it is tended, nothing is lost) and study XP drops (60-100%). Board > Site care: Tidy up (+20, once a day), Leave supplies (2 firewood and the 2 cheapest food items, +40); a night's sleep there +10. You get a note when you arrive at a site under 70. `bSiteUpkeep`.
- **Day and night (#15).** A night factor (0 by day, 1 from 21 to 4 h, ramps at dusk and dawn): the dome glows up to 50% brighter, Hearthward's own lights (the plugin's LIGH records within 40 m; flicker and pulse lights untouched) up to 35%. The Night Roost's rank and upgrade buffs are x1.25 from about 19:30 to 5:30 (the same rested-only spells, refreshed in place; still one of each). `bSiteDayNight`.
- **Customization (#16).** Board > Site care > Customize: banner (none, War standard, Old war standard, Farmstead pennants, Raven Rock banner post), rug (none or eight rugs and pelts) and, at the lairs, the dome colour (its own or eight presets). Cosmetic only. Each site has one banner slot and one rug slot, placed by the new `tools/cosmetic_place.py` with the `sites_layout.py` rules against the base layout, all twelve upgrades and the companion and visitor spots, for every style (rugs on one floor level; scaled down where a lair is crowded). `bSiteCosmetics`.
- **Board menu:** the companion's walk-with-me toggle and any second hand-in moved under "Site care" (the message box takes six buttons).
- **Co-save:** HWS1 version 2 (comfort, visit/decay/tidy days, bounty, cosmetics); version 1 records load with the defaults.
- **Address Library:** Actor::GetLevel (37334) added to `tools/used_functions.txt` with the inline ones used (BGSLocation::IsCleared, Calendar::GetHour, AlchemyItem::IsFood, TESObjectLIGH::GetNoFlicker, the InventoryEntryData flags); strict 1.7.104 check passed.
- **In-game test (not run yet):** study at any study station (note the % in the message and the skill bar); War Camp > Bounty board, take a contract, clear the place, check the payout; Site care > Customize at a lair and a camp (banner, rug, dome colour); wait at a site from 17:00 to 22:00 and watch the dome and lights brighten; rest at the Night Roost, check its buff magnitudes in the Active Effects at night and by day; open the Site Ledgers page.

## 0.16.4 (real navmesh for the lairs)
- **Navmesh is generated for a summoned lair.** Hearthward now includes SkyBuild's runtime navmesh (`src/skybuild/navmesh`, GPL-3.0-or-later, upstream 802b7a1; tested by its author on 1.7.104 Steam): it captures the havok collision of the lair's references and the levelled ground, builds a Recast navmesh over the footprint, stitches it to the cell's own navmesh along the seams and publishes it as native NavMesh forms in the engine. `src/NavmeshBridge.cpp` feeds it the lair's references and drives it: raise -> wait until every piece has its 3D and the ground level has finished building -> generate (a short gameplay pause while it publishes) -> installed. Dismiss -> once the ground is restored, generate again with no lair (puts the cell's own navmesh back); if you are far away, the cached lair navmesh is dropped so the cell loads its own when it attaches.
- **Save/load:** generated navmesh is not written to the co-save. A lair standing in a save gets its navmesh rebuilt after the load, when you are near it.
- **Fallback kept:** `bLairFollowerAssist` still lifts a follower stuck below the floor to the top of the stairs: after 15 s while navmesh is installed (it may be walking round to the stairs), 6 s otherwise.
- **Settings:** `[Ground] bLairNavmesh=1` (0 = off). Off by itself when SkyBuild.dll is loaded (two copies of the same engine hooks must not run), or if the navmesh load observer can't be installed on the runtime.
- **Generation tuning for the lairs** (marked `Hearthward:` in the source): Recast `walkableClimb` 26 instead of SkyBuild's 32, so the Sanctuary's 32-unit tier walls are not steps; short steep faces (<= 24 units tall, <= ~75 degrees: step lips, the Sanctuary dais edge) count as walkable, otherwise the dais was an island; unsupported havok shapes on furniture are skipped instead of failing the whole capture.
- **Offline evidence** (`tools/navcheck/run.sh`; it also renders top-down PNGs of each result): the real generation code (`Build`/`GenerateRecast`/`AssignConnectedOwners`) on each lair's decoded collision over a flat stand-in for the cell's navmesh. All four lairs: cast spot, top of the stairs, platform centre and every bed/chest/cook fire/crafting station/builder/shrine connected to the ground outside (12/12, 13/13, 12/12, 14/14). Control: with the stairs removed the platform is an island in all four.
- `tools/preview/cmsd.py`: triangle strips now alternate winding (heightmaps were unaffected; the navmesh check needs upward-facing triangles).
- **Address Library:** the 106 IDs the navmesh code uses plus its 3 vtables are in `tools/used_functions.txt`; all present in the 1.7.104 library (strict check passed).
- **In-game test (not run yet):** raise any lair with a follower, stand on the platform; the log (`Renzo-Hearthward.log`) should show `Navmesh: generating the lair navmesh` then `Navmesh: lair navmesh installed in the engine: ... triangles`; tell the follower to wait at the foot of the stairs and walk away up onto the platform, or command it to use a bed/chair up there: it should walk up the stairs. Pack the lair up next to it: `the cell's own navmesh is back in place`. Then save, load, and check it is rebuilt for a standing lair.
- DLL only: no ESP change.
- Release package: the unused `DomeField.dds` (pre-0.16.1 dome texture) is no longer shipped; `Source/external/CommonLibSSE-NG` leaves out that project's Windows maintenance scripts (.ps1/.cmd/.bat, not used to build); README.txt lists requirements (Tentapalooza not needed, Predator Vision optional) and uninstall steps; Nexus description in `docs/nexus/description.bbcode`.

## 0.16.3 (raised lair floors, stairs, follower assist)
- **Floors at the Sanctuary's height.** The Sanctuary's main ring has always stood 64 units above the ground it meets (2 tiers of 32; the dais 18 more). The Bastion of Stone, Daedric Pocket Lair and Dwemer Field Station used to sit 0-12 units up; they now stand at the same 64. Their floors stay at the floor origin (every bed, station, shrine, chest, builder, site piece and the companion spot keep their floor-relative place and height); what changed is where the ground meets them: `domeZ` (the dome equator and the platform's ground line) is now -64 for all four, `lift` is 4 for all four, and the land probes of the three raised floors read -64 (their bodies go down to the ground everywhere), so the DLL puts the floor top 66 units above the median ground and levels the ground inside the outline to -70 (unchanged rule: lowest floor level minus 6). The Nordic platform corners are 635 units deep, the Apocrypha slab 819, the Dwemer platform pieces 512, so their own sides reach the ground; nothing new underneath.
- **Stairs for all four lairs**, vanilla meshes in each lair's style, placed at the front (where you cast) by `tools/layouts.py` as floor pieces (appended after the items, so the item indices saved with a standing lair stay valid):
  - Sanctuary: `SERuinsStairsFree01` (Dawnguard) x0.45 over the two 32-unit outer tiers (the 32 tier only remains as a landing); top tread 1 unit under the ring. The braziers moved out to either side of it.
  - Bastion: `NorPlatBgStairCapL01` + `NorPlatBgStairMid02` + `NorPlatBgStairCapR01` x0.35 (the Nordic platform's own set), 411 wide, 8-unit risers.
  - Pocket Lair: `ApoPlatBStair01` (Dragonborn) x0.3, a stepped Apocrypha block, 8-unit steps, its top landing tucked under the slab edge.
  - Field Station: `DLC2DwePlatBgStairCapL01` + `DLC2DwePlatBgStairMid02` + `DLC2DwePlatBgStairCapR01` (Dragonborn) x0.3: stairs either side of a ramp, 279 wide.
  - The Nordic and Dwemer runs carry on under the levelled ground; only the part above the ground counts as footprint. Every stair and floor piece has havok collision (bhkCollisionObject + bhkCompressedMeshShape, checked in the NIFs).
- **Footprint, entrance, barrier.** The outline widens over the stairs (the ground under them is levelled too). You stand 32 units in front of the stairs when you cast; the barrier/dome radius takes that spot in like the Sanctuary's always did: Bastion 424 -> 459, Pocket Lair 410 -> 541, Field Station 436 (unchanged), Sanctuary 560 (unchanged); dome scales follow (1.481 -> 1.598, 1.431 -> 1.874, 1.520, 1.939). `HW_Dome<Lair>` OBND updated for the Bastion and Pocket Lair.
- **Walk checks.** The layout check refuses solid pieces on the stairs and walks from the first tread up; a new check on the real havok collision (decoded `bhkCompressedMeshShapeData`) walks from the cast spot to the top of the stairs with a 26-unit riser and ~48 degree slope limit: all four pass with the stairs and none without (the Sanctuary's 32 tiers and the raised edges are too high to step).
- **Navmesh (honest version).** There is no navmesh on a summoned lair: Skyrim can't generate navmesh at runtime and a pre-baked NAVM can't follow a lair raised anywhere. Followers and the site companions path on the world's navmesh underneath, so they can press against the floor's side instead of taking the stairs, may not path to furniture on the floor, and can drop off an edge. New `bLairFollowerAssist=1` ([Ground]): while you are up on the floor, an ally (teammate or your summon, not a mount) that has been on the ground below it, inside the barrier and out of combat, for 6 seconds is moved to the top of the stairs (logged). Hostiles are held outside the barrier, so they never need to climb.
- **Site Ledgers:** only the pieces that stood on the new stairs moved: Mara's Hearthstone (0,-395) -> (-158,-373) on the same tier, the Bastion's Stone Familiar Plinth (223,-403) -> (240,-416). Yard pieces are kept off the stair-widened outline as before.
- A lair already standing in a save keeps its old height (its pieces are saved); dismiss it and raise it again to get the raised floor and stairs.
- ESP: only `HW_DomeAlteration` and `HW_DomeConjuration` OBND changed; no new records, ESL flag only, no compaction, master Skyrim.esm only, no scripts.

## 0.16.2 (dome crash fix)
- **Fixed a crash when a lair rises** (seen on the Sanctuary of Mara's Mercy; every lair uses the same dome). Crash Logger showed an access violation in the game's NIF loader (`BSEffectShaderProperty` / `BSEffectShaderMaterial` on the stack) while loading `meshes\Renzo\Hearthward\HearthwardDome.nif`. Cause: the 0.16.1 mesh writer left out the `Particle Data Size` (uint32) that ends every SSE `BSTriShape`, so the engine took the next block's first four bytes (0xFFFFFFFF) as that field and read the effect shader property 4 bytes out of step.
- `tools/art/nifwrite.py` writes the field (0 = no particle data); the dome mesh is regenerated (4 shapes x 4 bytes larger, geometry and textures unchanged).
- New `tools/art/nifcheck.py`: strict check that every block parses to exactly its size in the header; `tools/art/dome.py` runs it and refuses to write a failing mesh. `tools/preview/nif.py` reads the field too.
- DLL and plugin are byte-identical to 0.16.1 (the DLL still logs version 0.16.1).

## 0.16.1 (Hearthward's own dome)
- **The lair dome is Hearthward's own art** and needs no Tentapalooza: `meshes\Renzo\Hearthward\HearthwardDome.nif` with `textures\Renzo\Hearthward\DomeHex.dds`, `DomeAurora.dds` and `DomeRunes.dds`, all generated by `tools/art/dome.py` (+ `tools/art/nifwrite.py`, a minimal SSE NIF writer). GPL-3.0-or-later, no third-party pixels or geometry. The old dome referenced Tentapalooza's `Ruse\necrosphere.nif` (with Campfire's `_Camp_MageSphereTex` on it) by path, so it was invisible without those assets.
- **Look:** four additive effect layers on a 296-unit sphere (same size as before, so every lair's dome scale is unchanged): a hex-lattice shell with a fresnel falloff (bright rim, almost clear face-on), aurora curtains just inside, strongest at mid-height, a rune band hugging the floor edge and fading upward, and a rune circle on the ground at the barrier line. Double-sided, so it reads from inside the lair too. No lights, no shadows, no particles, no collision (the barrier stays in code).
- **Animation (DLL):** per-lair tint on every layer (Restoration gold, Alteration icy cyan, Conjuration violet, Dwemer bronze); slow UV scrolling (shell and runes one way, aurora and ring the other); a ~2.2 s fade-in when the lair rises or the ward rekindles; a ~1.4 s fade-out on dismiss before the dome ref is deleted (a save in that moment removes it at once); a gentle breathing shimmer; a flare when the barrier holds a hostile back or stops a projectile. The 0.3.1 sphere workaround (field-texture swap, hidden blue inner shell) is gone.
- ESP: the four `HW_Dome<Lair>` STATs (0x850-0x853) and the retired M0 test dome (0x802) now point at the new mesh (MODL only); no other record changed. ESL flag only, no compaction, master Skyrim.esm only.
- Previews: `docs/plans/dome-sheet.png` and `docs/plans/dome-*.png` (rendered by `tools/art/dome_preview.py`, an approximation of the effect shader).
- Not verified in game yet: the exact brightness in daylight vs night, and the fade/flare timings.

## 0.16.0 (prototype: Site Ledgers, 7/7: Nomad's Caravan)
- **Wayfarer's Rest** (SPEL 0xFB0): sleeping 6+ hours at the Nomad's Caravan now gives an after-sleep buff like the other camps (carry +25, Stamina regen +10%, `fBundleCampBuffHours`, default 24 h). It replaces any other Hearthward sleep buff, as before.
- **Nomad's Caravan**: a **Trader's Ledger** at a market stall. *Settle accounts* (gold by the hundred, garnets, amethysts, rubies, sapphires, emeralds, diamonds, gold and silver ingots, salt) for **Fortune**; ranks I–V at 10/35/80/150/260. Provisions go into the caravan trunk.
  - **Rank buffs** ride on Wayfarer's Rest (rank V): Speech +15, carry +75, Stamina regen +25%, Pickpocket +15 (lower ranks scale up to that).
  - **12 upgrades**: Lantern Posts, Spice Crates (salt + wheat every 2 days), Road Shrine of Zenithar, **Market Stall** (station: once a day sell loose weapons, armour and misc goods up to 500 gold at 60% of value; equipped, favourited, quest and Hearthward items are kept), Pack Mule Harness (rested: carry +25), Strongbox (25 gold a day), **Haggler's Table** (Speech practice once a day), Zenithar's Favor (rested: Speech +10), Second Wagon, Guards' Fire (rested: armor +25), Silk Pavilion (rested: carry +50, Health regen +20%), Factor's Office (100 gold every 3 days).
  - **5 quests**: *The Long Road* (3 cities, one caravan trip, a night; Stamina regen +10%, +10 Fortune), *The Bandit Toll* (5 bandits, a trail of abandoned cookspits to **the Tollkeeper**, the Toll Purse; One-Handed +10, carry +25), *Ledger of Debts* (3 inns, 300 gold, two trips; Speech +10, 50 gold every 3 days), *The Strongbox* (build the Strongbox, a ruby, sapphire and emerald + 500 gold, wait 3 days; Pickpocket +10, 100 gold every 5 days), *The Factor* (3 trips, 1000 gold, a night; **Factor Saadia** stays with the caravan; Speech +5).
- ESP: 40 new records in 0xF80–0xFB2 (incl. Wayfarer's Rest and its two MGEFs; ESL flag only, no compaction, master Skyrim.esm only, no scripts/VMAD). Unchanged: every 0.15.0 record byte for byte.
- Not verified in game yet: piece placement around the wagon, Market Stall prices against vanilla barter, Saadia's AI, trips counted on arrival.

## 0.15.0 (prototype: Site Ledgers, 6/7: Night Roost)
- **Night Roost**: a **Blood Altar** (a small ruined altar). *Pay the tithe* (human flesh, human hearts, vampire dust, nightshade, deathbell, moon sugar, bone meal, filled black soul gems) for **Tithe**; ranks I–V at 10/35/80/150/260.
  - **Rank buffs** ride on Night's Repose (rank V): Sneak +20, Resist Frost 30%, Illusion +15, Magicka +30 (lower ranks scale up to that).
  - **12 upgrades**: Grave Candles, **Crypt Chest** (the site chest, moved in and out with the camp, contents kept), Nightshade Bed (nightshade + deathbell every 2 days), Bat Roosts (rested: move 5% faster), **Blood Font** (station: restores Health and Magicka and cures disease, once an hour), Shrouded Tapestry (rested: Sneak +10), **Mesmer's Mirror** (Illusion practice once a day), Bone Garden, Grand Coffin (rested: Health regen +25%), Moonlit Braziers, Throne of the Old Blood (rested: +25 Health, immune to disease), Blood Cellar (vampire dust + human flesh every 5 days).
  - **5 quests**: *Hunters of the Night* (3 Vigilants of Stendarr, 2 nightshade + 2 deathbell, a night; Sneak +5, +10 Tithe), *The Old Blood* (2 vampire dust, a trail of drained skulls to **the Elder Vampire**, the Ancient Blood; Resist Frost 20%, Magicka +20), *Moonless Night* (an old vampire court, 2 moon sugar + a filled black soul gem, wait a day; Illusion +10, Magicka regen +15%), *The Bone Garden* (5 rival vampires, build the Bone Garden, a night; armor +25, bone meal every 3 days), *The Thrall* (a human heart + 2 human flesh, 15 Illusion casts, a night; **Thrall Edric** stays at the roost; Sneak +5).
- ESP: 41 new records in 0xEB0–0xEDF (incl. CONT `HW_RoostChest` and its persistent REFR 0xEDF in `HW_HoldingCell`; ESL flag only, no compaction, master Skyrim.esm only, no scripts/VMAD). Unchanged: every 0.14.0 record byte for byte.
- Not verified in game yet: piece placement in the roost, the crypt chest move-in/move-out, Edric's AI.

## 0.14.0 (prototype: Site Ledgers, 5/7: War Camp)
- **Camps join the Site Ledgers.** The engine now uses a standing camp as a site frame (`Bundles::CampFrame`): the board, upgrade pieces, visitor and companion are placed in the camp once its cell is loaded and folded away when you pack up. Training-dummy hits and caravan trips feed quest steps. Camp sites with `storage='chest'` get one **persistent site chest** (a REFR in `HW_HoldingCell`, like the caravan trunk) that the DLL moves into the camp when its upgrade is built and back to the holding cell on pack-up, contents kept; provisions go there.
- **War Camp**: a **Muster Roll** (counter hanger by the arms crate). *Make an offering* (iron, steel, corundum, orichalcum and ebony ingots, leather, leather strips, firewood; bandits and Forsworn you defeat also count) for **Renown**; ranks I–V at 10/35/80/150/260 (Sergeant, Captain, Commander, Marshal, Warlord).
  - **Rank buffs** ride on Drilled (rank V): weapon damage +15%, Block +25, armor +60, Stamina regen +20% (lower ranks scale up to that).
  - **12 upgrades**: War Banners, Weapon Racks, **War Chest** (the site chest), Archery Butts (rested: Archery +10), Field Kitchen (bread and cooked salmon every 2 days), Sparring Ring (rested: One-Handed and Two-Handed +10), **Tactician's Table** (Block practice once a day), Palisade, Armorer's Stand (rested: Heavy and Light Armor +10), Watch Fire, Warlord's Standard (rested: Archery +10, Health +25), Veteran Barracks (followers who sleep at the camp wake fully healed).
  - **5 quests**: *Clear the Roads* (5 bandits, 2 iron ingots, a night; One-Handed +5, +10 Renown), *The Warlord's Banner* (5 more bandits, a trail of cold campfires to **the Bandit Warlord**, his banner; weapon damage +5%, Stamina +20), *The Old Soldier's Map* (scout 3 forts, 2 steel ingots + leather, the Tactician's Table; Block +10, carry +25), *Steel and Sinew* (100 dummy hits, 5 Forsworn, a night; Two-Handed +10, Stamina regen +15%), *The Recruit* (50 dummy hits, 2 steel ingots + 2 leather, a night; **Recruit Hilde** stays at the camp; armor +20).
- ESP: 42 new records in 0xE80–0xEAF (incl. the CONT `HW_WarChest` and its persistent REFR 0xEAF in `HW_HoldingCell`; ESL flag only, no compaction, master Skyrim.esm only, no scripts/VMAD). Unchanged: every 0.13.0 record byte for byte. The Muster Roll uses the vanilla counter-hanger mesh by path.
- Engine: the trade station (sell loose weapons, armour and misc goods once a day up to 500 gold at 60%; equipped, favourited, quest and Hearthward items are kept) for the caravan's Market Stall.
- Not verified in game yet: piece placement next to the War Camp's own layout and tent turn, the chest move-in/move-out, Hilde's AI.

## 0.13.0 (prototype: Site Ledgers, 4/7: Dwemer Field Station)
- **Dwemer Field Station** (Dwemer lair): a **Salvage Ledger** on a Dwemer pedestal. *Hand in salvage* (Dwemer scrap metal, bent scrap, levers, cogs, gyros, Dwarven ingots, Dwarven oil, Centurion Dynamo Cores) for **Salvage**; ranks I–V at 10/35/80/150/260 (Tinker, Artificer, Tonal Scholar, Arch-Artificer, Heir of the Deep Folk).
  - **Rank buffs** (rested, rank V): Smithing +15, Resist Shock 25%, Heavy Armor +20, Lockpicking +20 (lower ranks scale up to that).
  - **12 upgrades**: Survey Lanterns, Scrap Bin (scrap + Dwarven oil every 3 days), Gear Works, **Smelting Crucible** (station: once a day up to 5 large Dwemer scrap → 2 Dwarven metal ingots each), Tonal Resonator (rested: Resist Shock 15%), Tinker's Bench (rested: Smithing +10), **Lexicon Reader** (Smithing practice once a day), Steam Vent, Automaton Dock (rested: armor +30), Aetherial Lens, Heart Stone Engine (rested: Resist Shock 25%, Stamina regen +20%), Deep Folk Vault (a Dwarven ingot and a gyro every 5 days).
  - **5 quests**: *Spare Parts* (3 scrap metal + a cog, break 3 automatons, a night; Smithing +5, +10 Salvage), *The Tonal Lexicon* (enter a Dwemer ruin, a trail of scattered scrap to **the Rogue Centurion**, its Tonal Lexicon; Resist Shock 20%, Heavy Armor +10), *Zenithar's Bargain* (Markarth, 3 Dwarven ingots + 500 gold, the Tinker's Bench; Speech +10, a Dwarven ingot every 3 days), *Deep Survey* (3 Dwemer ruins, 2 gyros + a sapphire, a night; Lockpicking +15, carry +25), *The Spider Assistant* (a dynamo core + 2 gyros, 5 more automatons, a night; a **Spider Worker** stays at the station; Smithing +5).
- ESP: 38 new records in 0xDD0–0xDF9 (ESL flag only, no compaction, master Skyrim.esm only, no scripts/VMAD). Unchanged: every 0.12.0 record byte for byte.
- Not verified in game yet: piece heights at the station, the trail, the Spider Worker's AI (player faction, aggression 0) next to hostile automaton factions.

## 0.12.0 (prototype: Site Ledgers, 3/7: Daedric Pocket Lair)
- **Daedric Pocket Lair** (Conjuration lair): a **Sigil Altar**. *Make an offering* (daedra hearts, void/fire/frost salts, ectoplasm, bone meal, filled soul gems petty to black) for **Dominion**; ranks I–V at 10/35/80/150/260 (Binder, Summoner, Sigil-Keeper, Daedra-Lord, Master of the Pact).
  - **Rank buffs** (rested, rank V): Conjuration spells cost 15% less, Resist Fire 25%, summons 20% stronger, Magicka +30 (lower ranks scale up to that).
  - **12 upgrades**: Warding Candles, Soul Gem Reliquary (an empty petty soul gem every 3 days), Bone Pile (bone meal every 2 days), Summoning Circle (rested: summons and bound weapons 10% stronger), **Altar of Recharging** (station: once a day, full charge for the enchanted weapons you have equipped), Deadlands Brazier, **Grimoire Stand** (Conjuration practice once a day), Brazier of Coldharbour (rested: Resist Fire and Frost 15%), Soul Trap Sigils (an empty lesser soul gem every 4 days), Oblivion Obelisk, Throne of Dominion (rested: summons 15% stronger, Magicka +25), Black Soul Font (an empty common soul gem every 5 days).
  - **5 quests**: *Bound in Service* (10 Conjuration casts, a filled petty soul gem + 2 bone meal, a night; Conjuration cost −5%, +10 Dominion), *The Sigil Thief* (banish 5 daedra, a trail of guttered black candles to **the Sigil Thief**, the Stolen Sigil; Resist Fire 20%, summons +10%), *Azura's Twilight* (the Shrine of Azura, a filled greater soul gem + void salts, wait a day; Magicka regen +15%, an empty lesser soul gem every 4 days), *The Necromancer's Grimoire* (5 necromancers, **the Grimoire-Keeper**, the Black Grimoire; Conjuration cost −10%, Magicka +15), *The Familiar* (a daedra heart + filled grand soul gem, 25 Conjuration casts, a night; a **Bound Dremora** stays at the pocket; summons +10%).
- ESP: 38 new records in 0xDA0–0xDC9 (ESL flag only, no compaction, master Skyrim.esm only, no scripts/VMAD). Unchanged: every 0.11.0 record byte for byte.
- Not verified in game yet: piece heights in the pocket, the trail, the Bound Dremora's AI (player faction, aggression 0), weapon recharge through the item-charge actor values.

## 0.11.0 (prototype: Site Ledgers, 2/7: Bastion of Stone)
- **Bastion of Stone** (Alteration lair): a **Resonance Stone** (the blue obelisk in front of the ring). *Make an offering* (iron, silver, corundum, moonstone, malachite, ebony and quicksilver ore, amethysts, diamonds, filled petty/lesser/common soul gems) for **Resonance**; ranks I–V at 10/35/80/150/260 (Shaper, Mason of Kynareth, Stoneward, Warden of the Ring, Keeper of the Thirteen).
  - **Rank buffs** ride on the Bastion's sleep buff: armor +15–60, Alteration +5–15, Resist Shock +10–20%, Magicka +15–25.
  - **12 upgrades**: Wayfinder Cairns, Lodestone Brazier, Mineral Cache (iron + corundum ore every 3 days into the Lair Storage), **Transmutation Table** (station: once a day up to 3 iron ore → silver, or silver → gold, like Transmute Mineral Ore), Kynareth's Windchimes (rested: move 5% faster), Geode Garden, **Stargazer** (Dwemer astrolabe: Alteration practice once a day), Ward-Runes (rested: Resist Magic 10%), Henge Lintel, Stone Familiar Plinth (rested: armor +25), Crown of Stone (rested: Alteration spells 15% stronger), Shaper's Vein (ebony + moonstone ore every 5 days).
  - **5 quests**: *The Thirteen Stones* (touch a Guardian Stone and three other standing stones, then sleep in the ring; Thirteen Voices: Resist Magic 10%, +10 Resonance), *Shards of the Sky* (fire/frost/void salts, a trail of storm-scorched stones to the **Storm-Bound Shard**, its Sky-Shard; Resist Shock 20%, Magicka regen +10%), *Wind of Kynareth* (Temple of Kynareth, hawk feathers and iron, the Windchimes; Stamina regen +15%, carry +25), *The Rogue Transmuter* (5 warlocks, then **the Rogue Transmuter** at the end of a trail, his Transmuter's Stone; Alteration +10, a gold ingot every 7 days), *Apprentice of Stone* (25 Alteration casts, a filled common soul gem + 2 moonstone, two nights; **Apprentice Corvin** stays at the Bastion; armor +20).
- Engine: transmute and recharge stations (recharge restores the charge of the equipped weapons once a day; used by the Conjuration lair next). Transmute rows are a generated table (`TRANSMUTE` in `esp/sites_data.py`). Trail marker models per site moved into the data module (`MARKER`).
- ESP: 39 new records in 0xD70–0xD99 (ESL flag only, no compaction, master Skyrim.esm only, no scripts/VMAD). Unchanged: every 0.10.0 record byte for byte.
- Not verified in game yet: piece heights in the Bastion, the trail, Corvin's AI, standing-stone activation counting.

## 0.10.0 (prototype: Site Ledgers, 1/7: Sanctuary of Mara's Mercy)
- **Site Ledgers engine** (`src/Sites.cpp`, co-save `HWS1`): the Hunter's Camp treatment, data-driven for every other lair and camp. One data module (`esp/sites_data.py`) generates the ESP records (`esp/sites_records.py`), the DLL tables (`tools/sites_gen.py` -> `src/SiteDefs.inl`), the design docs and the tier plans. Design: `docs/plans/site-ledgers.md`, `docs/plans/sites/*.md`. This version enables the Restoration lair; the others follow one per version.
- **Sanctuary of Mara's Mercy** (Restoration lair): a **Votive Ledger** stands in the lair. Activate it: *Make an offering* (healing potions, Cure Disease, Lavender, Blue Mountain Flowers, an Amulet of Mara; items an open quest still needs are kept back; undead you kill also count) for **Mercy**; ranks I–V at 10/35/80/150/260 (Almsgiver, Caretaker, Healer, Matron of Mercy, Hand of Mara); the *Sanctuary Ledger* page; *Build an upgrade*; quest hand-ins.
  - **Rank buffs** ride on Mara's Mercy (24 h after sleeping in the Sanctuary): Restoration spells cost 5–15% less, Magicka regen +10–20%, Resist Poison +15–30%, Health +15–25.
  - **12 upgrades** (tiers I–V, materials + gold): Pilgrim Candles, Herbalist's Planters (herbs every 2 days into the Lair Storage), Cot for the Sick (rested: Resist Disease 50%), Healing Font (station: cures disease, restores Health/Magicka/Stamina, once an hour), Apothecary's Shelf (healing + Cure Disease potions every 3 days), Reliquary of Mara (rested: healing 10% stronger), Scriptorium (Book of Mercy: Restoration practice once a day), Bell of Mercy (rested: Health regen +20%), Hospice Ward (followers who sleep there wake fully healed), Lanterns of the Eight, Mara's Hearthstone (rested: immune to disease, +25 Health), Bridal Candles (sleeping there with your spouse grants vanilla Lover's Comfort for 8 h). Pieces are vanilla meshes placed by the DLL at solved, collision-checked spots.
  - **5 quests** (journal entries, objectives, compass marker on the trail): *The Fevered Pilgrim* (a visitor; a Cure Disease potion, a night's rest, herbs; Pilgrim's Blessing), *The Restless Dead* (10 undead, a trail of three cold votive candles to **the Hollow Priest**, his Hollow Censer; Warm Vigil), *A Knot of Two Hearts* (the Temple of Mara in Riften, an Amulet of Mara and silver, the Reliquary; Mara's Embrace + an Amulet of Mara), *The Garden of Mercy* (planters, seeds, three days; potions every 2 days + Green Thumb), *The Acolyte* (25 Restoration casts, 3 potions, two nights; **Acolyte Ilsabet** stays at the Sanctuary and tends you once a day, + Shared Prayer).
  - New INI keys: `bSiteLedgers=1` (0 = no board, no new steps; earned rewards stay), `bSiteCompanionsFollow=0` (1 = the board can ask the companion to walk with you).
- ESP: 37 new records in 0xD40–0xD68 (ESL flag only, no compaction, master Skyrim.esm only, no scripts/VMAD). Unchanged: every 0.9.x record byte for byte.
- Not verified in game yet: piece heights on the Sanctuary steps (from the floor profile), trail ground placement, the visitor's and the acolyte's AI.

## 0.9.2
- **Tentapalooza is optional.** It was never a master (the plugin's only master is Skyrim.esm); it is now also off the requirements lists (README, Nexus description and meta). The 0.7.2 Camping XP for its Conjure Lair / Memory of Spring is a soft check by runtime lookup: the sleep sinks are only registered when `Tentapalooza.esp` is loaded, and without it nothing runs. The Debug page hides the Tentapalooza spell/tome rows unless the plugin is loaded. The dome keeps referencing Tentapalooza's `Ruse\necrosphere.nif` by path as an optional visual (invisible without its assets; the barrier works either way).

## 0.9.1
- **Cat's Eye** grants Predator Vision's human lesser-power toggle (`Predator Vision.esp` / Gopher, `HuntersThermalVision` 0x019928, "Hunters Predator Vision") while the reward is earned and the 24 h rested buff is up. Looked up at runtime; the plugin is not a master. When the buff ends (or on uninstall) the power is removed again. If Predator Vision is not loaded, the existing Night Eye effect is the fallback. The old "while sneaking" auto-trigger is gone: you toggle the power yourself (Favorites / Powers, or the mod's own hotkey once it sees you have the power).

## 0.9.0 (prototype: the Hunter's Ledger)
- **License:** GPL-3.0-or-later only. The MIT dual license for Hearthward's own files is gone (`LICENSE-MIT` deleted, header notes removed, the package no longer ships it). Releases up to 0.4.0 were MIT. Third-party MIT notices (MC33) stay.
- **Trophy Board menu:** Offer pelts, Hunter's Ledger (status of all five quests and what unlocks them) and the current quest actions (feed the wolf, settle it, take on the apprentice, give her the quiver makings, call the wolf). The board keeps back pelts a quest still needs (one sabre pair for the plaque, three bear pelts for the apprentice, one wolf pelt for her quiver).
- **Quests Q1–Q5** as `QUST` records (0xF00–0xF04: stages with journal entries, objectives, reference aliases for compass markers; no scripts). The DLL keeps the progress (co-save `HWK2`) and mirrors it into the journal with the vanilla Quest natives (`SetCurrentStageID`, `SetObjectiveDisplayed/Completed`) and `TESQuest::ForceRefIntoAlias`.
  - *Orphans of the Pack* (rank 1, wolf den, 3 wolf pelts offered): a pup appears 50 m out, comes closer each day you feed it (raw meat or Hunter's Jerky, once a game day, 3 days), beds down in the den, stays after you sleep 6+ h at camp with it nearby, grows from scale 0.45 to 1.0 over 5 more feedings (different days), then keep the camp / walk with me (the latter only with `bWolfFollow=1`). **Pack Bond:** while rested, the wolf has +50 Health and +25% damage, you carry +10. The wolf stays decorative and non-hostile (player faction, Aggression 0).
  - *Beast of the Hunt* (rank 3): offer 8 wolf/ice wolf pelts, follow three claw-marked stumps (150 m out, then 50 m apart), kill **Greymantle** (unique wolf, 1.35 scale, levelled to you, ~3x health), offer **Greymantle's Pelt** (25 points, mounted on the trophy wall). **Ghost Step:** while rested, Sneak +10 (only while base Sneak is 90 or less).
  - *The White Stag* (after sleeping in a rank 4 camp): at dawn (5–8 am, clear weather, within 300 m of camp) a pale stag appears 80–150 m away; stalk it sneaking and unseen for 60 s (it moves on twice); if it sees you within 20 m it bolts until another dawn. In the glade, within 8 m: Spare (**Stag's Blessing:** Health regen +15% outdoors) or Hunt (**White Stag Pelt**, 25 points, trophy, and **Stag Strike**: sneak bow +10%). Killing it early counts as hunting.
  - *The Sabre Cat Pair* (rank 3): first Sabre Cat pelt, then a Snowy Sabre Cat pelt, then build the sabre-cat plaque (rank 4). **Cat's Eye:** while rested and sneaking, Night Eye (vanilla Night Eye effect and its imagespace script); +10% sneak bow. Replaced in 0.9.1 by Predator Vision's toggle (Night Eye remains the fallback).
  - *The Hunter's Apprentice* (rank 5 + cot): she arrives at the next set-up; take her on (200 gold, 3 bear pelts); lesson 1: skin 3 animals with her within 10 m (she keeps pace with you, `KeepOffsetFromActor`); lesson 2: 20 hits on the range targets; lesson 3: a Hunter's Jerky and a wolf pelt. **Lore of the Hunt:** jerky +50% from the rack, 20 iron arrows in the Hunter's Chest each morning, 1–3 pelts a week, and while rested +10 points of extra-hide chance and 2 jerky with the morning arrows.
- **Sneak-bow perk** `HW_Perk_HunterSneakBow` (hidden; Mod Sneak Attack Mult, Add Value, bows only, while rested): rank 3/4/5 add +0.30/+0.50/+0.80 to the sneak attack multiplier (+15/25/40% of vanilla's x2 bow sneak attack), Stag Strike and Cat's Eye +0.20 each. Added once you know Set up Camp.
- **Detect Animals** in the rank 4/5 buffs: a constant Detect Life effect (vanilla Detect Life data) limited to `ActorTypeAnimal`, 30 m / 60 m.
- **Fix: draw speed.** 0.8.0 put +8..20 on BowSpeedBonus (AV 78), which is Steady Hand's zoom time scale, not draw speed. Now WeaponSpeedMult (AV 85), the value vanilla Quick Shot adds 1.3 to: +1+x without Quick Shot, +x with it, and only while nothing else is changing that value (Survival hunger, other mods), so it can never slow the bow or stack wrongly.
- **Fix: extra hides** only come off dead animals (0.8.0 also gave them for pelts bought, taken from chests or out of the Hunter's Chest).
- **Simple Hunting Overhaul compat:** SHO's skinning adds the pelt from nowhere; a hide from nowhere within 20 s of activating an animal corpse now counts as skinned (extra hide, the apprentice's lesson). SHO's MCM rewrites its skinning-time globals; Hearthward notices, takes the new value as the original and re-applies the rank multiplier, and on restore leaves a global alone if SHO changed it.
- **Log:** "records 15/16" and "Caravan ... buff false" were not bugs (the Nomad's Caravan has no after-sleep buff by design); the count now skips it ("records 15/15", "buff n/a").
- **Decision:** `bBundleDropFlow` stays 0 (design 3.2: the Field Manual teaches Set up Camp; dropping it does nothing). New `bHunterQuests` (default 1). `fHunterBowDmg/Stamina/Draw` INI keys are reference only (the magnitudes live in the ESP). `bDevAutoShots=0`.

## 0.8.0 (prototype: Hunter's Camp upgrades)
- **Camp wolf is decorative by default** (`bWolfFollow=0`): no teammate flag, no follow; it joins the player faction with Aggression 0 so the wild-wolf record stays calm at its den. `bWolfFollow=1` restores the experimental follow toggle.
- **Dev test harness** (`[Dev] bDevAutoShots`, default 0, src/DevShots.cpp): from the main menu it loads the newest save with the game's own save-load call, sets up the Hunter's Camp, steps tiers 0-V, positions the player at two vantage points per tier and writes `HW-shot-request-NN.txt` files next to the log for a host-side capture script. No console commands, no input injection. Keep it 0.
- **Set up Camp** lesser power places the Hunter's Camp (with saved upgrades) in front of you, or packs it up when the camp is standing nearby. The tanning-rack "Hunter's Camp Field Manual" (same recipe as the old bundle) is consumed the first time it enters your pack and teaches the power. Dropping a bundle no longer sets the camp up (`bBundleDropFlow=1` restores the old drop). Existing saves with a standing camp or a leftover bundle learn the power on load. 1 game hour cooldown after pack-up (`fCampCooldownHours`).
- **Upgrade tiers 0–V** as compact placeable pieces, saved in co-save `HWK1` (bitmask, Hunt Points, wolf state) and rebuilt on every set-up. Build them from the camp kit (Use → Upgrade Camp) with material costs. The layout stays close to 7×6 m and grows only modestly (under 10×9 m), mostly upward or against the lodge. Coordinates match `docs/plans/camp_layout.json`.
- **Trophy Board:** offer pelts for Hunt Points and ranks 0–5. Rank 0 rested buff is Skinner's Rest only (faster SHO skinning + a chance of an extra hide, 24 game hours). Ranks 1–5 add bow damage, draw speed (BowSpeedBonus; fixed in 0.9.0) and Stamina regen. All hunter buffs last exactly 24 game hours; the old in-camp skinning aura is gone. Sneak-bow and detect-animals bonuses from the design are not in this prototype (next pass).
- **Debug page:** Learn Set up Camp, jump to Tier 0–V (sets points, builds every upgrade of that tier, rebuilds a standing camp, applies the 24h buff), and spawn a wolf companion. Needed for layout screenshots; no console and no key injection.
- **Wolf companion (Q1, partial):** debug spawn at the den (scaled EncWolf marked a teammate, not added to CurrentFollowerFaction). Activate it to toggle follow/stay. The full Orphans of the Pack feeding quest and later hunts (Beast of the Hunt, White Stag, sabre-cat pair, apprentice) are stubbed.
- INI: `bBundleDropFlow`, `fCampCooldownHours`, `iHunterRank1..5`, `fHunterSkinTime0..5`, `fHunterExtraHide0..5`, `fHunterBowDmg1..5`, `fHunterStamina1..5`, `fHunterDraw2..5`.


## 0.7.2
- Debug page in the "Hearthward" SKSE Menu Framework section (F1 opens the framework). Off until "Enable debug tools"
  is ticked (each session, never saved). Add/Remove per entry plus Add all/Remove all per group and Add/Remove
  everything: the four lair powers, Tentapalooza's Conjure Lair and Memory of Spring, the four camp bundles, Hunter's
  Jerky, the Pocket Lair tome and Tentapalooza's two tomes, and the seven Hearthward buffs plus Road-Weary. Shows what
  you already have. Centre shrines: "every shrine recipe" switch (the blessing gate) and one-click shrine swaps in the
  standing lair through the builder's own tokens. Powers given there are kept by the once-per-save relock; removing a
  bundle there never sets a camp up.
- Camping XP now also covers Tentapalooza's old Conjure Lair and Memory of Spring. Campfire's tent system skips every
  conjured shelter (`Setting_IsConjured`), so sleeping in them never counted; Hearthward now awards the same
  `AdvanceCampingSkill()` when you sleep within 900 units of their shelter activator (same once-per-day gate).
- License is GPL-3.0-or-later only. The MIT dual-license for Hearthward's own files (`LICENSE-MIT` and the
  "also available under MIT" header notes) has been removed so the release matches CommonLibSSE-NG's GPL.

## 0.7.1
- Campfire Camping experience for sleeping in a Hearthward shelter: sleeping in a standing lair or any camp bundle
  calls Campfire's own `CampfireTentSystem` `AdvanceCampingSkill()`, the same award as sleeping in a Campfire tent
  (same progress, level-up and perk-point handling, including Survival Skills' shared perk pool). Once per game day,
  sharing Campfire's `_Camp_LastSleptDay` gate with tents; any day other than the last slept one counts, so it keeps
  working after a month rolls over. Any length of sleep counts, as with tents. `bCampingXP` in `[Survival]` and in the
  SKSE Menu Framework page; does nothing without Campfire.

## 0.7.0
Camp bundles: four craftable, deployable camps (Hunter's Camp, War Camp, Night Roost, Nomad's Caravan) and a
"Hearthward" page in SKSE Menu Framework. Built in five passes:
- Pass 1: camp bundle framework and the Hunter's Camp. Bundles are MISC items crafted at any tanning rack
  (`CraftingTanningRack`); dropping one sets up its camp (clearing, levelling, grass, locked pieces, Campfire's fire,
  all restored on pack-up), the camp kit's Pack Up box packs it back into the bundle. Hunter's Camp: lean-to, fur
  bedroll, cook pot over the fire, tanning rack, meat-drying rack (raw meat to Hunter's Jerky in 8 game hours), SHO
  skinning times halved in camp, Hunter's Rest after sleeping. Co-save record `HWC1`. ESP: 9 new records in the
  0xE00 block (203 records, still ESL, Skyrim.esm the only master).
- "Hearthward" section in SKSE Menu Framework (Lairs, Camp Bundles, Status) that saves to and reloads from
  `Renzo-Hearthward.ini`; new `[Bundles]` INI section. SKSE Menu Framework 3 API header vendored (LGPL-2.1).
- A lair can't be raised within 30 m of a standing camp and vice versa; a lair blessing and a camp buff replace each other.
- Pass 2: the War Camp. Crafted at any tanning rack (Leather 6, Linen Wrap 6, Iron Ingot 6, Steel Ingot 4, Firewood 6;
  Smithing 30 and Steel Smithing). Large Imperial tent (its snow version in snowy weather, or a Nord tent with
  `iWarTentStyle=1`) with a hay cot on a low plank frame, anvil, grindstone and armour workbench, a weapon rack
  (a container; the first three weapons are laid out on the arms crate beside it, everything comes back on pack-up),
  the fire, a training dummy (melee hits and shield bashes give a little One-Handed, Two-Handed or Block experience,
  capped by skill level and hits per game hour), the tent keeps the cold out like a lair's shelter, and "Drilled"
  after sleeping (+5% melee damage, +10% block). New INI keys `fHunterLeanToYaw`, `iWarTentStyle`, `fWarTentYaw`,
  `bWarRackDisplay`, `fDummyXP`, `iDummyMaxSkill`, `iDummyHitsPerHour` (also on the Menu Framework page). Co-save
  record `HWC1` version 2 (reads version 1). ESP: 212 records, still ESL.
- Pass 3: the Night Roost (vampires only; Alchemy 30; Leather 4, Linen Wrap 6, Iron Ingot 2, Bone Meal 4, Vampire
  Dust 2, Firewood 4). Campfire's closed large leather tent (vanilla Imperial tent without Campfire) with dark hangings
  at the mouth, a Dawnguard coffin to sleep in, a blood chalice on a small altar, an alchemy table, a dim red light and
  no fire. Inside the tent the sun can't hurt a vampire: Dawnguard's `DLC1EclipseActive` (which every vanilla and
  Better Vampires sun-weakness effect checks) is held at 1 and Better Vampires' burn-in-sun abilities are taken off,
  all given back the moment you step out, pack up or load. The chalice drinks a Vial of Blood through the vial's own
  feeding script (vanilla or Better Vampires). "Night's Repose" after sleeping: Magicka regen +25% at night, Illusion
  +10%. `fRoostTentYaw` (now also for the other tents) turns the tent with everything inside it; `bRoostSunShelter`.
  Co-save `HWC1` version 3. ESP: 221 records, still ESL.
- Pass 4: the Nomad's Caravan (Speech 25 and a living horse of your own; Leather 6, Linen Wrap 8, Iron Ingot 4,
  Firewood 10, Wheat 5). A vendor cart, a hide lean-to with a bedroll, a small fire with a cook pot, a lantern, a trunk
  that keeps its contents from camp to camp (one persistent chest, stored in Hearthward's holding cell while packed),
  and a hitching post. Use the post with your horse within 40 m to travel: pick a carriage stop (the nine hold
  capitals, 5 per page) or your own map marker (not on water), see the feed cost (1 wheat, carrot or apple per
  `fCellsPerFeed` cells, at least 1) and confirm; the camp packs up and you fast travel with the game's own
  `Game.FastTravel`, so the usual travel time passes. On arrival: Survival Mode exhaustion (`fTravelFatigue` per hour) or,
  without Survival, Road-Weary (Stamina regen -10%, carry weight -10, `fRoadWearyHours`), and the horse rests
  `fHorseCooldownHours`. Refused in combat or near enemies, while mounted, over-encumbered, in beast form, without
  feed, or when the horse is dead, not yours or not at the post (`bSummonHorseToPost` calls it over). If the trip
  doesn't start within 45 s (fast travel blocked), the feed comes back. New INI keys `fCaravanTentYaw`,
  `fCellsPerFeed`, `bAnyFoodAsFeed`, `bSummonHorseToPost`, `fTravelFatigue`, `fHorseCooldownHours`, `fRoadWearyHours`
  (also in the menu). Co-save `HWC1` version 4. ESP: 233 records, still ESL.
- Pass 5 (polish): `bPrepareUninstall=1` now also empties the caravan trunk into your pack and removes Road-Weary (it
  already packed up every camp, emptied the weapon rack, returned drying meat, lifted the sun shelter, restored SHO
  skinning times and removed camp buffs). Sleeping at the caravan no longer logs a missing buff. README, test plan
  and the Nexus page text refreshed for 0.7.0.
- Bundles stay MISC items (drop to set up). A test build briefly made them ALCH items usable from the inventory or a
  favorites hotkey; that path duplicated bundles and is gone, along with `bRestoreBundleFavorites` and its menu option.
  Cause: using one fired an equip event (set up) and its consumption fired a container-change event with no dropped
  reference, which the drop handler also treated as a drop, so a second set-up ran, found the camp standing, refused
  and handed a bundle back (camp standing + bundle in pack, another on pack-up). Set-up now needs an actual dropped
  bundle in the world; any other removal (console/script RemoveItem, consumption) is ignored and never hands one back.
  Saves from that test build (co-save v5) are cleaned once on load: the same FormIDs load as MISC items, bundle
  favorites/hotkeys are cleared, and duplicates are removed (one bundle per camp type, none for a camp that is
  standing). Co-save `HWC1` version 6.
- Hunter's Camp redesign: the lean-to turned slightly off square with a fur bedroll on a bear pelt inside, the fire
  off centre with the pot hung from a small spit over it and a stump to sit on, the tanning rack angled to the fire
  with a small woodpile, a pole drying frame with a pelt hung on it as the meat-drying rack, firewood and a chopping
  block, a horned deer skull, an archery target, and follower bedrolls either side of the fire facing it.
- War Camp, Night Roost and Nomad's Caravan redesigns. War Camp: the smithy as a small yard on the left (armour
  workbench, grindstone, anvil angled to the fire, barrel, stacked crates, woodpile), the weapon rack backed against the
  tent front with the arms crate in front of it, a bench by the fire, the dummy on the open right, barrels and a crate
  by the tent. Night Roost: a runner rug from the mouth to the coffin, a skull and a blood bowl on the altar by the
  chalice, the alchemy table on a fur, horn candles flanking the mouth, candles by the coffin, follower bedrolls on
  furs. Nomad's Caravan: the cart angled at the back right with barrels and stacked crates unloaded beside it, a hay
  mound by the hitching post, the lean-to turned toward the fire with the trunk at its foot, the lantern on a small
  table, a bench by the fire, and the cook pot now hangs from a spit over the middle of the fire (it sat off to one
  side). The War Camp's weapon display follows the arms crate (`kArmsCrateX/Y`).
- Fix: camp bedrolls used `BedrollGround`, which is only an editor marker with no visible mesh, so the beds were
  invisible. Every camp now uses the vanilla fur bedroll (`Bedroll01`). ESP: 234 records, still ESL.

## 0.6.1
- Licensing (no binary change): GPL-3.0 notice (Copyright (C) 2026 Renzo) at the top of every own and SkyBuild-derived
  .cpp/.h; `LICENSE.txt` (unmodified GPL-3.0 text) and `README.txt` (copyright, GPL disclaimer, CommonLibSSE-NG, where the
  source is); `vcpkg.json` manifest; the main download now carries LICENSE.txt, README.txt and the complete source in
  `Source/` (including the CommonLibSSE-NG source used).
- Sanctuary rugs lie flush: the two dark round rugs by the bed now sit wholly on the raised dais (they straddled its edge and
  floated), the entrance rug wholly on the entrance level (it overhung the step). `tools/layouts.py` now applies the
  floor-level check to every floor-standing piece, solid or not, and requires rugs to lie on a single surface (<= 2 units),
  placed at floor z minus their bounds' min z.
- Entrance braziers burn: a compact fire (FXfireWithEmbers01_Cheap) above each bowl plus a warm light each (the 0.6.0 flame
  was buried inside the bowl). The hearth's ember effect is centred in the fire ring (the old mesh spilled embers to one side).

## 0.6.0
- Clearing covers the whole dome perimeter and pre-placed loose world items (`bClearLooseItems=1`); persistent-flagged mod
  trees/logs/stumps are cleared (0.5.1 skipped them as "persistent" - the log that stayed); logs, trunks, stumps and trees are
  cleared at any size; landscape-scale pieces are skipped by model path (mountains, cliffs, roads, glaciers...); markers are
  no longer disabled. Everything is restored exactly on pack-up.
- Hard rule: an explicit owned set of every ref any lair placed (co-save `HWOR`) is excluded from clearing absolutely;
  self-test after each clearing, on dismiss and on load; host unit test `tests/run_tests.sh`.
- Sanctuary of Mara's Mercy: kettle and pot removed; Statue of Mara, candelabras, Temple of Mara bowl, rugs, braziers,
  flower planters, shelf, end table, candles and two soft lights added (vanilla statics only).
- `bDomeBlocksWeather=1`: rain and snow particles hidden while the player is inside a dome (visual only).
- `bGateShrinesByBlessing=1`: each deity's shrine recipe needs that deity's blessing received once (co-save `HWB1`,
  globals `HW_Blessed_<deity>` 0xD00+).

## 0.5.1
- Lairs always place outdoors. The ground is levelled since 0.5.0, so the placement refusals are off by default:
  - `bBlockInSettlements=0` (the "There's no room to raise a lair here" prompt in cities, towns and homes);
  - new `bRefuseUnevenGround=0` (the "too steep" / "too uneven" prompts, `fMaxEarthworkUnits`, `fMaxUnevenUnits`).
  Set either to 1 to bring the old rule back. Interiors, nearby hostiles, Hearth Broken and the re-summon cooldown still apply.
- Objects in the way are cleared (`bClearObjects=1`, `fObjectClearMarginUnits=64`, `fMaxClearObjectUnits=2048`): every placed
  STAT, MSTT, TREE, FLOR, FURN and ACTI whose rotated bounds intersect the lair is disabled (a fallen log across the footprint
  was left standing in 0.5.0). Skips actors, the player, doors, containers, items, run-time refs, persistent/quest/alias,
  enable-parented and player-owned refs, scripted furniture/activators, triggers, markers and landscape-sized pieces.
  Exactly those refs are re-enabled on pack-up; ones in unloaded cells are kept in the co-save (HWE1) and re-enabled when
  their cell loads.
- `bPrepareUninstall=1`: on load, packs up the standing lair and restores everything so the mod can be removed cleanly.

## 0.5.0
- Ground under a lair levelled with SkyBuild's terrain code (Sokco, GPL-3.0-or-later): flat floor area plus ramp, matching
  collision and LAND heights, grass hidden in the footprint, everything restored on pack-up and kept across save/load.
  Navmesh is not rebuilt. Hearthward as a whole is now GPL-3.0-or-later (own files also MIT).

## 0.4.0 and earlier
See the per-version notes in `README.md`.
