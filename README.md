# Hearthward

Summoned shelters and camps for Skyrim SE/AE: one DLL for SE 1.5.97, AE 1.6.640+ (incl. 1.6.1170 and GOG 1.6.1179) and 1.7.x (1.7.104), Address Library. Inspired by Tentapalooza.

**Status: 0.19.0 prototype (Site Ledgers: all four lairs (Sanctuary of Mara's Mercy, Bastion of Stone, Daedric Pocket Lair, Dwemer Field Station) and the three other camps (War Camp, Night Roost, Nomad's Caravan) get the Hunter's Camp treatment; Hunter's Camp: the Hunter's Ledger quests Q1–Q5, sneak-bow perk, Detect Animals; 0.8.0 Set up Camp power, compact tiers 0–V, Trophy Board ranks, 24h rested buffs).** Four lesser powers raise furnished, themed lairs. Each power is earned in play (below); `bGiveTestPowers=1` still hands out all four for testing.

**0.44.0: Hearthward's own foundation, movable campfire, a new Trophy Board.** Every camp foundation is now an original round mesh (a fieldstone drum under one closed timber ring, the floor flush with it) with stairs built in (20-unit steps, a 32-degree walkable ramp under them), in five floors: dirt, wood, flagstone, dressed stone, Nordic. The campfire can be moved with the move key and keeps its spot. Plants, rocks and clutter no longer block a camp (they are hidden until pack-up); only buildings, big boulders, people and quest things do, and the refusal names them. The Trophy Board is a sturdier roofed log frame with the pelts hanging from its crossbars. See CHANGELOG.md.

**0.43.0: raised plinth foundations, Horsefeed.** Every camp foundation is now a round raised plinth (HearthFires' round tower base) 3-6 ft above the highest ground, levelled under and round it, with a deep wall reaching below the lowest ground so no edge floats, stairs on the low side, and the clutter and grass under it cleared and given back on pack-up; ground too rough is refused with a message. The Route Planning Table now costs one Horsefeed a trip (cooked at any cooking pot from vegetables or fruit) and breaks camp as you ride out. The Alchemy totem's boosted brews give +100-500% Alchemy experience by tier. See CHANGELOG.md.

**0.41.0: the camp well.** A new camp piece under Structures, no camp rank needed (6 firewood, 2 iron ingots, 1 bucket): the vanilla farm well. With Tears of Kyne it is one of that mod's wells: activate it to refill a waterskin, fill your empty bottles and drink your fill (Tears of Kyne's own refill, the same as its well buckets). Without Tears of Kyne it gives a CACO Jug of Water, or with neither mod a drink. No new masters. See CHANGELOG.md.

**0.40.2: bench exit guard.** If the player is still standing in a Hearthward bench after its crafting menu closed, the game's own furniture exit now takes them out; a held piece that no longer exists is let go at once; and Esc, Tab or Q that open no menu are logged for diagnosis. See CHANGELOG.md.

**0.40.1: Alchemy totem crash fixed.** A camp-brewed poison or potion could be freed while it was still in your pack (0.40.0 released the engine reference it was made with) and its form ID reused, so opening a container could crash the game. Camp brews are now held for good, checked before anything is swapped, and broken entries left by 0.40.0 are taken out on load. The bonus is now really +200-500 gold per potion (0.40.0 fell back to x2). See CHANGELOG.md.

**0.40.0: the Route Planning Table, and the Alchemy totem fixed.** A new camp piece, the Route Planning Table (Crafting Stations, rank II): with your horse nearby it opens the world map for a horse trip, fast travel in Survival Mode included, for horse feed and the travel time. The Alchemy totem now really boosts camp brews: +200-500 gold and as much Alchemy experience on each, 5 brews then a 30-minute real-time rest. The training dummy gives 5 skill level-ups, then rests 30 real minutes. See CHANGELOG.md.

**0.39.0: one build for SE, AE and 1.7.** The same DLL and plugin load on Skyrim SE 1.5.97, AE 1.6.640 and later (1.6.1170, GOG 1.6.1179) and 1.7.x. On SE 1.5.97 the runtime lair navmesh is off (followers use the follower assist). Not for VR. See CHANGELOG.md.

**0.38.0: the Alchemy totem and garden planters.** An Alchemy totem at a camp makes every potion and poison brewed at that camp's alchemy lab worth twice as much; garden planters grow any crop or ingredient, ready 12 in-game hours after planting, kept per spot through pack-up and re-summon. See CHANGELOG.md.

**0.37.4: the hitching post finds modded horses, rounder foundations that clear their ground, the fire pit hides the campfire's round stones.** See CHANGELOG.md.

**0.37.3: round foundations, storage that stays, crafting from storage.** Foundations are discs in six materials and three sizes (12 / 20 / 30 m), ranked and priced by both; the ward bubble has no levels and always covers the foundation. Each camp and lair keeps its storage chests' things through pack-up and re-summon, and crafting stations there use what is in storage. New: a wood chopping block that fills storage, and a stone fire pit round the campfire. See CHANGELOG.md.

**0.37.1: foundations fixed, craft-then-place, quest gates.** The raised foundations now stand (a form-lookup bug had stopped every platform piece from being placed), with their own bench category; pieces you craft go straight into your hands to place; the Cat's Eye totem, cooking spit, standing brazier and camp fire are fixed; ward colors have their own category; Imperial, Stormcloak and Blood chalice pieces unlock with their quests. See CHANGELOG.md.

**0.37.0: foundations, the move key and saved layouts.** Every camp stands on a foundation. It starts as a free dirt pad, and three raised stone platforms with stairs, sized to the ward bubbles (20 / 28 / 40 m), replace it from the bench. The Fallout 4 style move key is back (default K; MCM or `[Camp] iMoveKey`). Where you put each crafted piece is remembered and rebuilt wherever you pitch the camp. "Take down: (everything)" clears what you built. Take-down entries show only for what is built. The ward bubble's colour is chosen at the bench.

**0.36.5: ward bubbles keep the weather out and no longer flicker.** Inside a crafted ward bubble no rain or snow falls (the particles are hidden, as under a lair dome; the sky and light stay the same), you stay warm, and the bubble's ground ring that shimmered on uneven ground is gone.

**0.36.4: crafting description sits on the right.** The "Hearthward piece" box no longer covers the workbench list; it is right-aligned under the top-right of the menu, above the vanilla item card, at 3440x1440 (21:9) and 16:9.

**0.36.3: lean-to and bedroll fixed, take-down recipes, ward bubbles.** The bedroll now lies fully under the hide lean-to (its open side faces the fire), crafted floors and rugs no longer intersect each other or the shelter (an automated overlap test checks every preset spot), the workbench can take a placed piece down again ("Take down" recipes, materials refunded), and three crafted ward bubbles (soul gem powered) hold hostiles off the camp, with a colour choice in the MCM (`iWardBubbleColour`). Pieces already placed move into the new spots after a load or pitch.

**0.36.2: a simple basic camp.** Set up Camp pitches a normal campfire (no menu on it), three hide floors and a builder workbench that opens the camp crafting list like a Hearthfire workbench. Casting it at your camp asks one question, "Break camp?". The wait before making camp again, the drop-the-kit way to make camp, the Camp Kit bag, the fire menu and the temporary bench are gone. bTestMode is 0 in the shipped INI. **0.36.1: a rock-solid basic camp.** No more extra Camp Kits after packing up; no camps under water or inside walled cities; the Camp Kit and bedroll use leather strips instead of linen; debug Reset camp to basic works. See CHANGELOG.md.

**0.36.0: simple camp crafting.** Building is Hearthfire-style now: activate the Builder Workbench, craft a piece from one tidy, categorized list, and it appears in its own spot at your camp. The Fallout 4 style workshop (build mode, carrying pieces, turn/height keys, the build circle and size bar) and the arrange keys are gone. See "Camp crafting" below.

**0.31.0: camp to base, milestone 5: home defense.** Your camp (rank III+) and a base where your family lives can be raided, by attackers matched to who you are. Children always hide and can never be killed; rewards are never gold; a lost raid wrecks placed pieces (never items) that you repair with materials. See *Home defense* below and `CHANGELOG.md`.

**0.29.0: camp to base, milestone 3: the lairs and styled camps are retired.** Your camp is the one site now, and its rank is the best of all your ledgers (one camp ledger). Lair powers are taken away, lairs cannot be raised and styled bundles no longer pitch (`[CampToBase] bLegacySites=1` keeps the old sites). A save migration (co-save HWS1 v12) runs once: storage goes to your camp chest (or your pack), styled bundles and leftovers are refunded as materials, built upgrades become stash pieces, and a styled camp or lair that still stands folds away when you come near it, its pieces stashed with their spots ("Put back n pieces as they were" at your camp). The building menu offers your styles' upgrades as **Style pieces**. The Hearthward Road is rewritten for camp to base (`HW_CampRoad`). The catalog's lantern, candle stand and braziers give real light. See `CHANGELOG.md` for the details.

**0.27.0: camp to base, milestone 1: arrange every piece.** Hearthward is moving to one camp that grows into your base, with no prebuilt lairs and every part customizable (plan and milestones: `docs/plans/camp-to-base.md`). The first step is **arrange mode**. Look at any piece of your camp, site or base (furniture, crafting stations, beds, decor, lights, boards, rugs, the builder workbench) and press `G` to pick it up. It follows your view and sits on the floor or ground under it. `[` and `]` turn it, Page Up and Page Down raise and lower it, and Home and End bring it nearer or push it farther. `G` sets it down, Backspace puts it back where it was, and Delete returns it to its own layout spot. Arrangements are saved per spot (co-save record `HWA1`; the HWS1 record stays v11) and come back after a rebuild or when the camp is pitched elsewhere. The 0.26.0 snap pass leaves arranged pieces alone. Site care > Customize counts the arranged pieces and can put them all back. Keys are set in `[Arrange]` (`bArrange=0` turns it off). Also fixed: The Hearthward Road no longer shows its objective ("Craft a Camp Kit...") again every 2 seconds when the quest does not take the stage. A base's palisade and stage buildings are not arrangeable yet (milestone 4), and the prebuilt lairs are retired with a save migration in milestone 3.

**0.26.0: the building bench, cross-path elements and stacking sleep buffs.** The builder workbench at each site also builds three decor pieces per style (ranks I-III) and, once a style reaches rank III, its signature element at the other sites (2 slots); sleeping at a site with another style's element adds that style's blessing. Sleep blessings stack (`iSleepBuffStack=3`) instead of replacing each other. Floating pieces are lowered onto the floor with a Havok ray after each build (`bSnapPieces=1`). A home's spouse slot frees itself when that person is no longer your spouse; the Home board explains renaming. Co-save v11.

**0.25.0: no gold anywhere.** Every gold price (147 of them: site upgrades, lair hearts, dedications, base stages, quest steps, staff, the Hunter's apprentice) now costs its materials plus kills that fit the site's theme, and ranks are gated by themed foe counts, character level (rank V at 40), places visited and nights camped. Pets are earned with kills and have roles (hunting, foraging, gifts in the storage). Progress shows on recipes, ledgers, refusals and the quest journal. `bGoldCosts=1` brings gold back; `fGrindMultiplier` scales the kills. Co-save v10; old saves keep their ranks and pets. Tables: `docs/plans/objectives-tables.md`.

**0.24.5: the lair navmesh now generates next to flawed authored navmeshes.** Some authored navmeshes (for example `0401B42B` in Solstheim) have a triangle edge whose neighbour does not link back, or a portal to a triangle that does not exist, and the navmesh builder refused to work there. The builder now treats such an edge as an unlinked border in its own working copy (with a warning in the log); the game's records and the engine's navmesh are never changed. The test mode's leave-mid-generation case now only passes when a generation was really running when the player left.

**0.24.4: leaving a lair while its navmesh is being generated.** Walking off, crossing into another cell or fast travelling before the lair's navmesh is in place now cancels the generation cleanly on the main thread, and the navmesh is generated again when you come back (before, it was given up after 60 s). The test mode walks the player between the test sites instead of jumping 74 m, waits for the lair navmesh before moving, and ends with a deliberate leave-mid-generation case.

**0.24.3: the test mode can spawn its own sites.** `[Test] bAutoTestSpawnSite=1` (default 0): when the loaded save has no site near the player, the test raises a temporary lair with its dome, a War Camp and the neutral camp with Hearthward's own set-up code, applies two sets of Customize choices to them, re-applies, and checks the placed refs, orphans, duplicates and the dome NIF. It never saves: it forces `bAutoTestQuit`, ignores `bAutoTestRoundTrip` and quits to the desktop, so the temporary sites vanish.

**0.24.2: a built-in test mode.** `[Test] bAutoTest=1` (default 0; with 0 it does nothing at all) loads a save from the main menu with the game's own load-game call (no key presses or mouse input are sent), waits for it to settle and writes PASS / FAIL lines to `Hearthward-Test.log` next to the Hearthward log: The Hearthward Road quest at the step its ownership gives (this also proves the native Quest.Start works on it), site, ledger and co-save v9 counts, every site's Customize choices (read back, re-applied and compared with the placed refs), the dome, and orphaned or duplicated refs. Optional: `sAutoTestSave` (a named save, else the newest), `iAutoTestSettleSeconds`, `bAutoTestReapply`, `bAutoTestRoundTrip` (save, reload, compare), `bAutoTestQuit` (quit to the desktop when done). See "Test mode" below.

**0.24.1: customize piece by piece.** Site care > Customize > Furniture lists every built upgrade with swappable pieces (tables, shelves, storage, braziers, candles...); each cycles through its variants. A permanent base's Home > Furnishings sets the bed style and each stage's banners. Only variants that passed the overlap and area checks (`tools/sites_layout.py --variants`, `tools/basecheck.py --variants`) are offered, and in linear mode variant n opens with the (n-1)th style you unlock. Customize and Furnishings are paged, so Done is always in reach. The plugin's own pieces (stations, chests, boards), workbenches, real thrones, coffins, tents, palisades and towers stay as built. Saves: co-save v9.

**0.24.0: The Hearthward Road.** One guided main quest line (journal: "The Hearthward Road"): each stage unlocks the next, slots follow the chain, and every refusal names the next step. Everything about a site is customizable under Site care > Customize (style presets, lights, containers, banner, rug, dome colour, pet) and stays swappable once unlocked. The dome no longer flickers. `bLinearProgression=0` restores the old open mode.

**0.23.0: hired staff, pets and wanderers.** Once the Caravan's Factor works for you, rank III+ sites can hire a cook, a guard and a smith; they work the site while you are away and leave meals, leather, gold, ingots and arrows in its storage (at a Keep base they live in the staff quarters). Lairs, the Night Roost and the Arcane Camp keep a pet that comes to greet you; sleeping at a camp with your horse close gives it Horse's Rest (stamina). Themed wanderers (pilgrims, scholars, peddlers, hunters, sellswords) stop by rank II+ sites with a small trade and a rumor. `bSiteStaff`, `bSitePets`, `bHorseRest`, `bSiteWanderers`, `fWandererDays`.

**0.22.0: walls, the keep and portal stones.** A permanent base grows two more stages at rank V: the Walls (a 50 m wall ring with a gate between two watchtowers: Imperial fort walls, Whiterun stockade or a bandit stockade by style) and the Keep (Renown 800: a keep tower, banners and staff quarters with three beds for the hired staff of 0.23.0). Every standing rank V site gets a portal stone: touch it to link it, then travel to any other linked stone that stands right now; the stones then rest for a day. `bPortalStones`, `fPortalCooldownHours`.

**0.21.0: permanent bases.** A rank III lair or styled camp can be founded where it stands as a permanent base: a palisade compound that grows from the Hearth to the Hall and the Wings at the builder workbench (Imperial, Nordic or Wild style), and works as a player home. Your spouse, up to six adopted children and up to three followers can live there through a Hearthward residents quest (the vanilla marriage and adoption quests are only read). Placement rules keep bases off roads, towns and steep ground. Temporary sites work as before and hold no residents. Walls and the keep come in 0.22.0. `bPermanentBases`, `iMaxPermanent`, `bBaseLocations`, `fBaseTickMeters`, `sResidentIgnore`.

**0.20.0: the Arcane path.** A fifth camp style, the Arcane Camp (unlock: cast 50 spells at your sites). At rank III it opens six school attunement quests; an attuned school's lair heart, crafted at its workbench, converts the camp into a lair of that school. Two new lairs come this way only: the Elemental Forgecamp (Destruction: a forge ward that burns hostiles at its edge, Kindled Will) and the Veiled Hollow (Illusion: enemies outside lose track of you, Veil of Quiet), each with a full Site Ledger. The original lairs and their powers work as before.

**0.19.0: site instances.** Every camp and lair you own is a site with its own ledger; slots open with Renown (the sum of your sites' points). Every site starts as a neutral camp (a Camp Kit from a tanning rack) with a builder workbench, where you dedicate it to a style once that style's unlock quest is done; the camps' ledger upgrades are workbench recipes. Old saves are migrated, nothing lost. `bSiteInstances`, `iMaxSites`, `iMaxLairs`.

**0.18.1: seasons and site recipes.** While you are rested at a site, one seasonal effect (Seasons of Skyrim's month map when it is installed, else the calendar): winter Resist Frost and warmer fires, spring health regen, summer stamina regen and fuller provisions, autumn carry weight; never stacking. Each site has its own recipe at its cooking fire once it is rank II (Blessed Bandages, Rune-Etched Plate, Bound Weapon Tuning, Dwemer Gear Repair Kit, Rations of the Line, Nightwatch Draught, Trail Bread, Tracker's Tea). `bSiteSeasons`, `bSiteRecipes`.

**0.18.0: planned features, batch 2.** Raids on established sites (themed attackers; at a lair the dome throws them back first), companion life (beds, stations, lines, a follow-up ledger entry per site), a trophy wall (dragon, giant and named-foe trophies, +5 Health each while rested there, never stacking) and rested dreams (some leave a cache or an ingredient spot nearby). Each has its own INI/MCM switch; nothing is ever destroyed.

**0.17.0: planned features, batch 1.** Study stations give XP in their own skill, a share of your next level that grows with the site's rank, your level and its comfort (16-40% of a level at rank I-V, up to x1.5 at higher levels). The War Camp's Muster Roll has a bounty board: contracts on the three nearest uncleared bandit camps, forts and Forsworn camps, paid in gold and Renown when the place is cleared. Every site has comfort: left alone for more than five days it slowly gathers dust (provisions wait and study XP drops under 50; nothing is ever destroyed); tidy it or leave firewood and food at the board. At night the dome and Hearthward's own lights glow brighter and the Night Roost's buffs are 25% stronger. Each board's new "Site care" menu also picks a banner, a rug and (lairs) the dome colour, cosmetic only. The SKSE Menu Framework section has a new "Site Ledgers" page with every site's rank, active rested buffs, quests and upgrade costs. Plan for all sixteen: `docs/plans/planned-features.md`.

**0.16.4: real navmesh for the lairs.** A couple of seconds after a lair has loaded, Hearthward builds navmesh for it from its own havok collision (floor, stairs, furniture, levelled ground) and stitches it into the cell's own navmesh, so followers and companions path up the stairs, across the platform and to the beds, chests and crafting stations. It uses SkyBuild's runtime navmesh (Recast generation plus native publication into the engine; SkyBuild is tested on 1.7.104), ported like its terrain code in 0.5.0. Publishing pauses the game for a moment. When the lair is packed up the cell's own navmesh is put back. Generated navmesh isn't saved: a lair standing in a save gets it rebuilt after the load. `bLairNavmesh` (on by default) turns it off; it switches itself off if SkyBuild.dll is installed (SkyBuild does the same job). The 0.16.3 follower assist stays as the fallback (15 s instead of 6 while navmesh is in place). Offline check: `tools/navcheck/run.sh` runs the same generation code on each lair's real collision and confirms the cast spot, the top of the stairs, the platform and every piece of furniture are connected, and that without the stairs the platform is not. **Needs an in-game test** (see the 0.16.4 changelog entry for the steps).

**0.16.3: raised lair floors with stairs.** The Bastion of Stone, Daedric Pocket Lair and Dwemer Field Station now stand at the Sanctuary of Mara's Mercy's height: the main floor is 64 units (about 0.9 m) above the ground it meets, as Mara's main ring always was (her dais is 18 higher). Their platforms are hundreds of units deep, so their own stone, Apocrypha and Dwemer sides reach the ground; nothing on the floor moved relative to the floor. Every lair now has walkable stairs at the front, in its own style: a Snow Elf stair up Mara's two 32-unit outer tiers (a jump before), the Nordic platform's stair set (cap, middle, cap) for the Bastion, an Apocrypha stepped stair block for the Pocket Lair, and the Dwemer platform's stair set (stairs either side of a ramp) for the Field Station. Risers 3 to 9 units on the pieces' own havok collision. You now cast standing just in front of the stairs; barrier and dome take that spot in (Bastion 459, Pocket Lair 541, Field Station 436, Sanctuary 560 units). Site Ledger pieces that stood where the stairs go moved aside (Mara's Hearthstone, the Bastion's Stone Familiar Plinth). **Navmesh:** a summoned lair has none (Skyrim can't build navmesh at runtime, and a pre-made one can't follow a lair raised anywhere), so followers path on the world's navmesh underneath. New `bLairFollowerAssist=1`: while you are up on the floor, an ally that has stood on the ground below it, inside the barrier and out of combat, for 6 seconds is moved to the top of the stairs. Hostiles are held outside by the barrier anyway. A lair already standing in a save keeps its old height until you dismiss it and raise it again.

**0.16.2: dome crash fix.** Setting up a lair crashed the game while it loaded the new dome mesh: `HearthwardDome.nif` was missing the 4-byte "particle data size" field that every SSE `BSTriShape` ends with, so the engine read the next block (the effect shader) out of step and hit a garbage texture string. The mesh writer now writes it, and `tools/art/nifcheck.py` checks that every block parses to its exact size (`dome.py` refuses to write a mesh that fails). Only the mesh changed; the DLL and plugin are byte-identical to 0.16.1.

**0.16.1: Hearthward's own dome.** The lair force field no longer borrows Tentapalooza's sphere: it is Hearthward's own mesh and textures, generated by `tools/art/dome.py` (GPL-3.0-or-later, no third-party pixels), and visible on every install. Four light, additive layers: a hex-lattice shell with a soft fresnel rim (bright at the edges, nearly clear face-on), slow aurora curtains inside, a band of runes above the floor edge and a rune circle on the ground. Each lair keeps its colour (Restoration gold, Alteration icy cyan, Conjuration violet, Dwemer bronze). The DLL scrolls the layers slowly, fades the dome in over ~2 s when the lair rises and out over ~1.4 s when it is dismissed, gives it a gentle breathing shimmer, and makes it flare when the barrier holds a hostile back or stops a projectile. No lights, no shadows, no particles. Barrier rules are unchanged. Previews: `docs/plans/dome-*.png`.

**0.16.0: Site Ledgers, Nomad's Caravan.** The last site: a Trader's Ledger at the caravan takes gold, gems, gold/silver ingots and salt for Fortune, ranks I–V (Speech, carry weight, Stamina regen, Pickpocket), 12 upgrades (Spice Crates, Market Stall: sell loot once a day up to 500 gold at 60%, Pack Mule Harness, Strongbox, Haggler's Table, Zenithar's Favor, Guards' Fire, Silk Pavilion, Factor's Office, ...) and five quests (The Long Road, The Bandit Toll with the Tollkeeper, Ledger of Debts, The Strongbox, The Factor: Factor Saadia then stays with the caravan). Sleeping at the caravan now grants **Wayfarer's Rest** (carry +25, Stamina regen +10%, 24 h), which the rank buffs ride on. Every lair and camp now has its ledger.

**0.15.0: Site Ledgers, Night Roost.** A Blood Altar in the Night Roost takes human hearts and flesh, vampire dust, nightshade, deathbell, moon sugar, bone meal and filled black soul gems for Tithe, ranks I–V (Sneak, Resist Frost, Illusion, Magicka), 12 upgrades (Crypt Chest, Nightshade Bed, Bat Roosts, Blood Font, Shrouded Tapestry, Mesmer's Mirror, Grand Coffin, Throne of the Old Blood, Blood Cellar, ...) and five quests (Hunters of the Night, The Old Blood with the Elder Vampire, Moonless Night, The Bone Garden, The Thrall: Thrall Edric then stays at the roost). Rested buffs ride on Night's Repose.

**0.14.0: Site Ledgers, War Camp.** The first camp with a ledger: a Muster Roll in the War Camp takes ingots, leather and firewood (and bandits/Forsworn you defeat) for Renown, ranks I–V (weapon damage, Block, armor, Stamina regen), 12 upgrades placed in the camp (War Chest: a chest that keeps its contents and packs up with the camp, Archery Butts, Field Kitchen, Sparring Ring, Tactician's Table, Armorer's Stand, Warlord's Standard, Veteran Barracks, ...) and five quests (Clear the Roads, The Warlord's Banner with the Bandit Warlord, The Old Soldier's Map, Steel and Sinew, The Recruit: Recruit Hilde then stays at the camp). Rested buffs ride on Drilled.

**0.13.0: Site Ledgers, Dwemer Field Station.** The Dwemer lair gets a Salvage Ledger: hand in Dwemer scrap, cogs, gyros, ingots, oil and centurion dynamo cores for Salvage, ranks I–V (Smithing, Resist Shock, Heavy Armor, Lockpicking), 12 upgrades (Scrap Bin, Smelting Crucible: up to 5 large scrap into Dwarven ingots a day, Tonal Resonator, Tinker's Bench, Lexicon Reader, Automaton Dock, Heart Stone Engine, Deep Folk Vault, ...) and five quests (Spare Parts, The Tonal Lexicon with the Rogue Centurion, Zenithar's Bargain, Deep Survey, The Spider Assistant: a Spider Worker then tends the station). All four lairs now have ledgers; the three camps follow.

**0.12.0: Site Ledgers, Daedric Pocket Lair.** The Conjuration lair gets a Sigil Altar: offer daedra hearts, salts, ectoplasm, bone meal and filled soul gems for Dominion, ranks I–V (Conjuration cost, Resist Fire, summon strength, Magicka), 12 upgrades (Soul Gem Reliquary, Summoning Circle, Altar of Recharging: recharges your equipped enchanted weapons once a day, Grimoire Stand, Brazier of Coldharbour, Throne of Dominion, Black Soul Font, ...) and five quests (Bound in Service, The Sigil Thief, Azura's Twilight, The Necromancer's Grimoire, The Familiar: a Bound Dremora then serves the pocket).

**0.11.0: Site Ledgers, Bastion of Stone.** The Alteration lair gets a Resonance Stone: offer ore, gems and filled soul gems for Resonance, ranks I–V (Stoneskin armor, Alteration, Resist Shock, Magicka), 12 upgrades (Mineral Cache, Transmutation Table: up to 3 iron→silver or silver→gold ore a day, Kynareth's Windchimes, Stargazer, Ward-Runes, Stone Familiar Plinth, Crown of Stone, Shaper's Vein, ...) and five quests (The Thirteen Stones, Shards of the Sky with the Storm-Bound Shard, Wind of Kynareth, The Rogue Transmuter, Apprentice of Stone: Apprentice Corvin then stays at the Bastion).

**0.10.0: Site Ledgers, Sanctuary of Mara's Mercy.** The Restoration lair now has a Votive Ledger: offer healing potions, herbs and Amulets of Mara (and lay undead to rest) for Mercy, climb ranks I–V (rested buffs on top of Mara's Mercy), build 12 upgrades placed in the lair (Healing Font, Scriptorium, Apothecary's Shelf, Bell of Mercy, Mara's Hearthstone, ...), and follow five journal quests (The Fevered Pilgrim, The Restless Dead with the Hollow Priest, A Knot of Two Hearts, The Garden of Mercy, The Acolyte, who then stays at the Sanctuary). Design for all seven sites: `docs/plans/site-ledgers.md`. The other lairs and camps follow one per version. `bSiteLedgers=0` turns the boards and new quest steps off.

**0.9.2:** Tentapalooza is no longer a requirement in any way: no master (there never was one), not in the requirements list, and the conjured-shelter Camping XP hooks only register when `Tentapalooza.esp` is loaded (otherwise they do nothing; the Debug page hides its rows). (Since 0.16.1 the dome is Hearthward's own mesh, so nothing of Tentapalooza is used at all.)

**0.9.1:** Cat's Eye now grants Predator Vision's human toggle power (soft dependency on `Predator Vision.esp`) while you are rested; vanilla Night Eye is the fallback if that mod is not loaded. It is no longer always-on Night Eye while sneaking.

**0.9.0 prototype: the Hunter's Ledger.** Activating the Trophy Board opens Offer pelts / Hunter's Ledger / the quest actions. Five quests, each in the journal (side quests) with objectives and compass markers: Orphans of the Pack (feed a wolf pup on 3 days, give it a den, sleep with it at camp, raise it over 5 feedings; reward Pack Bond), Beast of the Hunt (8 wolf pelts, three claw-marked stumps, kill Greymantle and offer its pelt; Ghost Step), The White Stag (stalk it at dawn, spare or hunt it; Stag's Blessing or Stag Strike), The Sabre Cat Pair (sabre and snowy sabre pelts, then the plaque; Cat's Eye: Predator Vision's toggle while rested, or Night Eye if that mod is not loaded) and The Hunter's Apprentice (take her on, three lessons; Lore of the Hunt). Quest rewards are rested effects that ride with the tier buff. Rank 3–5 rested buffs add a hidden sneak-bow perk; ranks 4/5 sense animals within 30/60 m. Draw speed now uses WeaponSpeedMult like vanilla Quick Shot (0.8.0 used BowSpeedBonus, which is Steady Hand's zoom time scale). `bHunterQuests=0` turns the quests off. The wolf stays decorative unless `bWolfFollow=1`.

**0.8.0 prototype: Hunter's Camp upgrades.** A lesser power, Set up Camp, places the Hunter's Camp (saved upgrades included) or packs it up when you are standing at it. Craft the Field Manual at a tanning rack once to learn the power. The camp kit opens Pack Up / Upgrade Camp; upgrades are paid with materials and saved in co-save `HWK1`. Offer pelts at the Trophy Board to raise ranks 0–5. The starting 24-hour rested buff is Skinner's Rest only (faster skinning with Simple Hunting Overhaul, plus a chance of an extra hide). Later ranks add bow damage, draw speed and Stamina regen, always for 24 game hours. The compact layout stays near 7×6 m. On the Debug page (F1, Enable debug tools): Learn Set up Camp, jump to Tier 0–V (rebuilds a standing camp and applies the buff), and spawn a wolf companion. Not a Nexus release; do not take this as the published 0.7.2 page.

**0.7.2: Debug page and conjured-shelter Camping XP.** The "Hearthward" section in SKSE Menu Framework (F1) has a Debug page, off until you tick *Enable debug tools* (never saved): add or remove each lair power, Tentapalooza's Conjure Lair and Memory of Spring, every camp bundle, Hunter's Jerky and the tomes, and each Hearthward buff, with Add all / Remove all, plus centre-shrine swaps for a standing lair. Sleeping inside Tentapalooza's Conjure Lair or Memory of Spring now gives Campfire Camping XP too (Campfire itself skips conjured shelters).

**0.7.1: Campfire Camping experience.** Sleeping in a standing lair or any camp bundle calls Campfire's own `AdvanceCampingSkill()`, the same award as a Campfire tent (same progress, level-up and perk-point handling, including Survival Skills' shared perk pool). Once per game day, sharing Campfire's `_Camp_LastSleptDay` gate with tents; any day other than the last slept one counts, so it keeps working after a month rolls over. Any length of sleep counts, as with tents. `bCampingXP` in `[Survival]` and on the SKSE Menu Framework page; does nothing without Campfire.

**0.7.0 (passes 1-3): camp bundles and a settings page.**
- **Hunter's Camp bundle.** Crafted at any tanning rack (Leather 4, Leather Strips 6, Wolf Pelt 2, Firewood 4, Iron Ingot 1; Archery 25). Drop it from your inventory and the camp sets itself up in front of you on levelled, cleared ground: a hide lean-to (Campfire's, or a vanilla stockade lean-to without Campfire) with a fur bedroll on a bear pelt, Campfire's interactive fire with a cook pot hung over it and a stump seat, a tanning rack, a meat-drying frame with a pelt on it, firewood and a chopping block, an archery target, two follower bedrolls and the camp kit. Use the camp kit (a sack by the entrance) and choose Pack Up: every piece goes, the ground, grass and anything cleared come back, and the bundle returns to your pack. No barrier, no power.
- **Drying rack:** hang up to 10 pieces of raw meat (Survival Mode's raw-meat list plus the vanilla meats); after 8 game hours they are Hunter's Jerky (10 Health, 15 Stamina; a medium meal in Survival Mode). Packing up early gives the raw meat back.
- **Faster skinning:** with Simple Hunting Overhaul, skinning times are halved while you're in the camp (restored when you leave, pack up or load).
- **Hunter's Rest:** sleep 6+ hours in the camp for bows +10% damage and Stamina regen +15% for 24 game hours (one Hearthward after-sleep buff at a time).
- **War Camp bundle.** Crafted at any tanning rack (Leather 6, Linen Wrap 6, Iron Ingot 6, Steel Ingot 4, Firewood 6; Smithing 30 and the Steel Smithing perk). A large Imperial command tent (the snow version in snowy weather, or a Nord tent with `iWarTentStyle=1`) with a hay cot on a low plank frame, an anvil, grindstone and armour workbench, a weapon rack, the fire, a training dummy, two follower bedrolls and the camp kit.
  - **Weapon rack:** store anything in it; the first three weapons are laid out on the arms crate beside it (display copies you can't pick up). Packing up gives everything in the rack back, tempering and enchantments included.
  - **Training dummy:** melee hits give a little One-Handed or Two-Handed experience and shield bashes a little Block (`fDummyXP`, nothing above skill `iDummyMaxSkill` 50, at most `iDummyHitsPerHour` 40 rewarded hits per game hour).
  - **Tent:** inside it the cold is kept out like in a lair (same warmth backend and top-up). **Drilled:** sleep 6+ hours in the camp for +5% one- and two-handed damage and +10% block for 24 game hours.
  - If a tent or the Hunter's lean-to faces the wrong way, `fWarTentYaw` / `fHunterLeanToYaw` (or the Menu Framework page) turn it for the next set-up.
- **Night Roost bundle (vampires only).** Crafted at any tanning rack (Leather 4, Linen Wrap 6, Iron Ingot 2, Bone Meal 4, Vampire Dust 2, Firewood 4; Alchemy 30; the recipe only shows while you are a vampire). A closed leather tent (Campfire's; a vanilla Imperial tent without Campfire) with dark hangings at its mouth, a Dawnguard coffin, a blood chalice on a small altar, an alchemy table and a dim red light; no fire.
  - **Sun shelter:** inside the tent the sun can't hurt you (vanilla, Dawnguard and Better Vampires sun weakness and Better Vampires' burning); it all comes back the moment you step out (`bRoostSunShelter`).
  - **Blood chalice:** with a Vial of Blood, activate it to drink the vial; it feeds you the same way the vial does (vanilla or Better Vampires).
  - **Night's Repose:** sleep 6+ hours in the coffin for Magicka regen +25% at night (8 pm to 6 am) and Illusion +10% for 24 game hours. `fRoostTentYaw` turns the tent and everything in it.
- **Nomad's Caravan bundle.** Crafted at any tanning rack (Leather 6, Linen Wrap 8, Iron Ingot 4, Firewood 10, Wheat 5; Speech 25; the recipe only shows while you own a living horse). A vendor cart, a hide lean-to with a bedroll, a small fire with a cook pot, a lantern, a hitching post and a trunk that keeps its contents from camp to camp.
  - **Travel:** with your horse at the hitching post (within 40 m), use the post, pick a carriage stop or your map marker and confirm. It costs horse feed (1 wheat, carrot or apple per 6 cells, at least 1), packs the camp up and fast travels you there; the usual travel time passes.
  - **On arrival:** Survival Mode exhaustion for the hours on the road, or Road-Weary (Stamina regen -10%, carry weight -10 for 4 hours) without Survival. Each horse rests 24 game hours between trips.
  - Not in combat or near enemies, mounted, over-encumbered or in beast form. `bSummonHorseToPost=1` calls a nearby horse to the post; `bAnyFoodAsFeed=1` takes any raw vegetable or fruit.
- **Uninstalling with camps standing:** `bPrepareUninstall=1` and a load packs up every camp (cleared objects, grass and ground put back), gives back the weapon rack's and the caravan trunk's contents and any meat on the drying rack, lifts the Night Roost sun shelter, and removes camp buffs and Road-Weary. Wait a few seconds, save, then remove the mod.
- **"Hearthward" in SKSE Menu Framework:** Lairs, Camp Bundles and Status pages; Save to INI writes the values back into `Hearthward.ini` (comments kept), Reload from INI reads it again. New `[Bundles]` INI section.

**0.6.1:** Sanctuary polish from in-game testing. The rugs lie flush (the dark round rugs by the bed are wholly on the raised dais, the entrance rug wholly on the entrance level; the layout check now refuses any rug or floor piece across a step edge). The entrance braziers have a visible fire and a warm light each. The hearth's embers are centred in the fire ring.

**0.6.0:**
- **Clearing, take three.** Everything pre-existing inside the whole dome perimeter (the larger of the dome radius and the footprint, + `fObjectClearMarginUnits`) is hidden while the lair stands and put back exactly on pack-up: fallen logs and trunks (any size), rocks, stumps, trees, bushes, plants and - new, `bClearLooseItems=1` - pre-placed loose world items (books, misc clutter, ingredients, potions, weapons, armour, soul gems, notes, carryable lights). Persistent-flagged trees/logs/stumps from mods are now cleared too (0.5.1 skipped them as "persistent", which is why the log stayed). Still left alone: actors, the player, doors, containers, quest objects and alias refs, the player's own drops (made at run time), player-owned and enable-parented refs, scripted furniture/activators, markers, and landscape-scale pieces judged by model path (mountains, cliffs, roads, glaciers, rock walls, waterfalls...) or non-woody size over `fMaxClearObjectUnits`.
- **Hard rule: a lair never touches its own refs.** Every ref a lair places (dome, floor, furniture, decor, shrine, lights, hearth, beds, the Lair Storage chest) goes into an explicit owned set (co-save `HWOR`), built before the clearing runs and excluded absolutely, across save/load and re-summons. A self-test runs after each clearing, on dismiss and on every load ("Clear self-test (...): ... 0 lair-owned refs in the cleared list - OK"); anything owned found in a cleared list is taken out and enabled again (logged as an error). Host unit test: `tests/run_tests.sh`. Clearing still runs once per raise, before any piece is placed.
- **Sanctuary of Mara's Mercy refurnished.** Kettle and cooking pot gone from the cooking table (a candle and a silver bowl instead). New, all vanilla statics: a Statue of Mara in the back-left corner flanked by two tall Imperial candelabras, the Temple of Mara offering bowl on the back step, a round rug at the foot of the entrance steps and two small rugs either side of the bed, two small braziers with low flames at the entrance, two flower planters on the front step, a low shelf with candles and a bowl, an end table with a candle by the herb planter (the herb planter is now always there), and two extra soft lights (entrance and front step). All placed by `tools/layouts.py` with its overlap, floor-level and reach checks; paths, bed, shrine, chests and stations stay usable.
- **The dome keeps the rain and snow out** (`bDomeBlocksWeather=1`). While you stand inside a standing dome (or, since 0.36.5, a crafted ward bubble) the engine's precipitation particles are hidden; they come back the moment you step out, the lair goes, or the setting is off. Visual only: rain sound, cloudy sky, fog, lighting and the wet look stay. Nothing is written to the weather or the save.
- **Shrines unlocked by blessings** (`bGateShrinesByBlessing=1`). A deity's centre shrine appears at the lair builder only after you have received that deity's blessing at least once. Counts: an active "Blessing of <deity>" effect (vanilla altars and Wintersun shrines), a Wintersun "Follower of <deity>" spell, and Wintersun's Mara prayer record (`WSN_Effect_Global_MaraLastPrayed`). Seen once, remembered for good (co-save `HWB1`). One global per deity (`HW_Blessed_<deity>`) gates each shrine recipe. Blessings that expired before 0.6.0 cannot be seen: pray once more at that shrine. The lair's default shrine is unaffected.

**0.5.1:**
- **No more placement refusals.** With the ground levelled since 0.5.0 (confirmed in game), a lair always rises outdoors. The settlement check ("There's no room to raise a lair here") is off by default (`bBlockInSettlements=0`), and the steep/uneven-ground refusals ("too steep" / "too uneven", `fMaxEarthworkUnits`, `fMaxUnevenUnits`) only apply with the new `bRefuseUnevenGround=1` (default 0). Interiors are still refused, and so are the hostiles-nearby, Hearth Broken and re-summon cooldown rules.
- **Everything in the way is cleared.** On raise, every placed object whose bounds would intersect the lair (footprint + `fFootprintMarginMeters` + `fObjectClearMarginUnits`, between just under the floor and the dome top) is disabled: statics, movable statics, trees, flora, furniture and activators - fallen logs, rocks, stumps, bushes, fences, clutter. The test is the object's own rotated bounding box, so a long log lying across the edge counts. Left alone: actors, the player, doors, containers, items, anything made at run time (the player's drops, other lairs' pieces), persistent/quest/alias refs, enable-parented refs, the player's own refs, scripted furniture/activators, trigger volumes, markers, and anything bigger than `fMaxClearObjectUnits` (cliffs, mountains, roads). Each disabled ref and each skipped one is logged ("Clear: ..."). Exactly those refs are re-enabled on pack-up; refs whose cell isn't loaded then are kept in the co-save and re-enabled when it loads. `bClearObjects=0` goes back to the 0.3.2 flora/clutter rule (`bClearFlora`).
- **Uninstalling:** set `bPrepareUninstall=1`, load the save: the standing lair is packed up and the cleared objects, grass and ground are put back (no new lairs while it is on). Wait a few seconds, save, then remove the mod.

**0.5.0: the ground under a lair is levelled with SkyBuild's terrain code**
- Hearthward now includes **SkyBuild**'s terrain subsystem (by Sokco, Nexus 196275, GPL-3.0-or-later; `src/skybuild/`). Hearthward's own 0.3.x ground shaping and grass detour, which never took visible effect on this setup, are no longer used.
- **Raise:** the footprint (the floor outline's furthest point + 16 units) becomes a flat disk 6 units under the lowest floor surface, blended back to the original ground over `fTerrainRampUnits` (384). SkyBuild replaces each touched cell's landscape with its own native meshes (the cell's own landscape material and textures), builds matching havok collision (MOPP), lowers the LAND height grid to a recovery envelope so nothing falls through, and hides the original landscape and its collision. The level is queued and builds over a few frames (a few chunks per frame; collision one chunk per frame).
- **Grass:** cleared inside the footprint + margin through SkyBuild's persistent grass mask (its own `AddGroup` hook, works with grass caches, NGIO and Community Shaders' grass), and grass on the ramp follows the new surface. **Clutter:** trees, plants, rocks and clutter are still disabled and restored by Hearthward as before.
- **Pack-up** removes this lair's stroke from every edited cell. Loaded cells are rebuilt; cells left with no edits are given back to the game's own landscape, LAND heights and collision exactly. The grass mask is cleared again.
- **Save/load:** the edited cells (SkyBuild's TRRN record) and the grass mask (GCLR) are in Hearthward's co-save, with the lair's stroke and footprint (HWG1). Edited cells are rebuilt whenever they stream in, after a load, fast travel or a cell change. A lair raised by 0.4.x, or saved before its level finished, is levelled on the first load.
- **Navmesh:** 0.16.4 ports SkyBuild's runtime navmesh too (see above and `src/skybuild/README.md`). Before 0.16.4 NPCs and followers pathed over the world's original navmesh under the lair.
- Limits: up to 64 edited cells at once (SkyBuild's limit; a lair touches 1 to 4); one level or restore runs at a time (they queue). Uninstalling with a lair standing leaves the game's own ground (nothing is written to the plugin).
- **License:** because SkyBuild's code is included, Hearthward as a whole is now **GPL-3.0-or-later** (`LICENSE`, `COPYRIGHT.md`). The archive carries the licenses and `SOURCE.txt` in `SKSE/Plugins/Hearthward-licenses/`.

**0.4.0: earning the powers** (plan: `docs/plans/power-unlocks.md`)

| Lair | How you learn its power |
|---|---|
| Sanctuary of Mara's Mercy | Finish **The Book of Love** (Temple of Mara, Riften): T02 stage 200 |
| Bastion of Stone | Finish Tolfdir's **Alteration Ritual Spell** (College of Winterhold): MGRitual05 stage 200 |
| Dwemer Field Station | Finish **Lost to the Ages** (Dawnguard), any ending: DLC1LD stage 255 |
| Daedric Pocket Lair | Read **Spell Tome: Daedric Pocket Lair**: about a 3% drop from slain necromancers; court wizards (Farengar, Sybille Stentor, Wylandriah, Madena, Wuunferth, Calcelmo) and Phinis Gestor stock it from their next restock once your Conjuration is 50 |

- The quests are read at run time (Dawnguard is looked up, not a master), on every load and whenever one of them changes stage, so quests finished before updating unlock on the first load. Unlocking shows "You can now raise the ... (Lesser power learned)".
- **Existing saves:** once per save, powers held without having earned them (the free test powers of earlier builds) are taken back (`bRelockUnearnedPowers=1`). A lair that is standing keeps its power until you pack it up with it; the Lair Storage chest is never touched. Set `bRelockUnearnedPowers=0` to keep them.
- The tome (900 gold) is a vanilla-style Conjuration spell tome. The vendor list is added to the merchant chests by the DLL (no container overrides); its chance-none global stays at 100 until your base Conjuration is 50 and goes back to 100 once you know the power. The drop never repeats while you carry a tome or know the power.
- INI `[Unlocks]`: `bRelockUnearnedPowers`, `fTomeDropChance`, `fTomeVendorSkill`, `bUnlockDwemerWithoutDawnguard`, `bForceUnlock<Lair>`.
- No new dialogue, quests or quest markers; nothing for DBVO to voice. The esp still has Skyrim.esm as its only master.


**0.3.3:**
- **The hearth is Campfire's interactive campfire.** With Campfire (Campfire.esm) loaded, each lair's hearth (the Restoration and Conjuration campfire, the Alteration fire pit, the Dwemer brazier bowl) is Campfire's own `_Camp_Campfire`, the furniture a player-built campfire is, placed from its base object so Campfire's `CampCampfire` script sets it up exactly as for a fire you build: add fuel, light it, the Campfire menu, sitting and the cooking-pot spot. It starts unlit like any new Campfire fire. The cooking spit stays. The fire is keyframed like every other piece, its age-out is switched off, and if it ever disappears while the lair stands a new one is put back. Pack-up calls Campfire's own take-down (which removes its fuel, light, embers, steam, sit spots and markers), then makes sure the fire is gone. Campfire.esm is looked up at run time and is **not** a master; without it the old static hearth and flames are used.

**0.3.2 (fixes after the in-game test of 0.3.1):**
- **Grass is removed when it loads, not edited afterwards.** 0.3.1's log showed the edits and refreshes ran (70 groups, 318 blades) but the grass stayed: with Grass Cache files, NGIO and Community Shaders' Grass Optimizations, what is drawn is built from a group's data when it is created, so later edits never show. The AddGroup detour now drops every blade inside the floor and the inner half of the blend ring from the instance data before the group is created, and raising or packing up a lair unloads and reloads the grass of the cells it touches through the game's own grass task (cache or generation). Cells that stream in later are filtered too; pack-up reloads them unfiltered. Log: "Grass: filter on ...", then "Grass: N groups created since the reload, M with blades cut, K blades removed".
- **Trees, plants, rocks, boulders, bushes and clutter are cleared.** 0.3.1 searched around the freshly placed dome and found nothing ("flora 0"). The loaded cells' own reference lists are walked now: trees, flora, and statics whose model is a rock, boulder, plant, bush, stump, log or clutter, within the footprint plus margin, are disabled. Persistent, quest, owned, scripted and enable-parented refs are left alone, and so is anything far bigger than the footprint (cliffs, mountains; logged). The list is kept in the co-save and everything is re-enabled on pack-up, or when a save without a standing lair loads. Log: "Clear: disabled N refs" / "Clear: restored N refs".
- **The visible ground follows the shaping.** 0.3.1 matched the landscape mesh in world space and found 0 of 289 vertices on this setup, so only heights and collision were shaped. The mesh is now matched by its own 17x17 grid and a constant height offset.

**0.3.1 (fixes after the first in-game test of 0.3.0):**
- **Ground actually shapes now.** LAND heights in memory are relative to a per-cell base (the float at LoadedLandData+0x49C0 that the engine's own height lookup adds). 0.3.0 compared the raw values with `GetLandHeight`, decided every quad disagreed and left all of them alone ("shaped 0 quads"). Heights are now read and written as base + value; when the stored base and `GetLandHeight` disagree, the offset `GetLandHeight` implies is used if it is consistent across the quad. Quads that still cannot be read are logged once, not every second.
- **Grass actually disappears now.** Re-registering a group gave it a new index, while Community Shaders kept drawing its copy of the old one. Groups are now edited in place at the same index (blades under the floor sunk out of sight, ring blades moved onto the new ground) and the shape is asked to add that same group again; a detour on the native `AddGroup` (1.7.104 ID 76323, prologue byte-checked before patching) answers that call with the existing index, so Community Shaders recaptures the edited group where it already is. Pack-up copies the original instances back the same way.
- **Builders are Hearthfire carpenter's workbenches.** Mara's Ledger, Runecarver's Table, Summoning Table and Engineer's Schematic Table use the Hearthfire workbench mesh (`_BYOH\Furniture\CraftingWorkbench01.nif`) and its furniture data, stand on the floor (no table), are keyframed like every other piece and carry only Hearthward's builder keyword, so they open the 49 Hearthward recipes and nothing else. 0.3.0 had copied the alchemy/enchanting stations' keywords (`isAlchemy`, `WICraftingAlchemy`...), which opened the alchemy menu, and set a tabletop mesh on a table, which floated.
- **Vivid dome colours.** The sphere's own texture is pure blue, so 0.3.0's tint multiplied out to the same blue. The dome now uses Hearthward's own procedural near-white field texture (`textures\Renzo\Hearthward\DomeField.dds`, generated by `tools/art/dome_texture.py`) and hides the sphere's blue inner shell on our dome only: Restoration gold, Alteration icy cyan, Conjuration violet, Dwemer bronze-orange (`docs/plans/dome-tints.png`).
- Raise a lair again after updating: lairs standing from 0.3.0 keep their old builder position until packed up.

**0.3.0:**
- **Ground shaping** (technique learned from SkyBuild, Nexus 196275; no SkyBuild code is used). The ground under the floor is cut and filled to sit just under it and blended back over a ring around it (`fTerrainRampUnits`). The LAND height grid, the rendered landscape quads and the havok heightfield are all edited in memory, each only after Hearthward has checked that its reading of that copy matches the others. Grass is re-registered without the blades under the floor and with the blades on the ring moved onto the new ground, so Community Shaders' grass copy follows.
- **Full restore on pack-up:** pieces, flora, grass, heights, normals, render vertices and collision are put back. Nothing is written to the plugin or to the save. A cell that unloads, a crash, a reload or an uninstall all bring back the game's own ground. The co-save keeps only the shape of the standing lair, so the ground is shaped again when its cells load.
- **Locked:** every piece is a static copy or furniture, and each one's collision is switched to keyframed once it has 3D. Nothing can be pushed, knocked over or picked up (`bLockObjects`).
- **Force-field dome back:** Tentapalooza's `Ruse\necrosphere.nif` sphere, referenced by path (optional: without Tentapalooza's assets the dome is invisible and the barrier still works). It is sized to each floor with its equator on the floor edge, and tinted per lair: Restoration gold/white, Alteration pale blue, Conjuration violet, Dwemer bronze.
- **Furniture rules:**
  - Every lair has storage, a bed, a hearth with cooking, and a centre shrine.
  - Mage lairs get alchemy or enchanting only: Restoration alchemy, Alteration enchanting and alchemy, Conjuration enchanting.
  - The Dwemer lair has the workbench, grindstone and smelter.
- **Centre shrine:** a real Divine or Wintersun shrine, on the centre pedestal or standing on the floor in its place. It defaults to your Wintersun deity when it can be read, else the lair's own (Mara, Kynareth, Azura, Zenithar). The choice is kept per lair. The gold prompt is handled by Renzo-Firmament Disable Shrine Cost.
- **Lair builder:** a Hearthfire-style crafting station in every lair, disguised as a theme object (Mara's Ledger, Runecarver's Table, Summoning Table, Engineer's Schematic Table). Its free recipes switch the crafting stations, extra furnishings and decor, extra lights, follower beds (0 to 3) and the centre shrine (9 Divines, plus 32 Wintersun deities when Wintersun is installed). Choices are kept per lair in the co-save.

| Lair | Floor | Core | Builder options |
|---|---|---|---|
| Sanctuary of Mara's Mercy (Restoration) | Snow Elf waygate dais | Canopy bed and nightstands, centre shrine (Mara), Lair Storage, campfire with spit, cooking table (kettle, pot), Mara's Ledger | Alchemy lab; planter and gold candles; 3 extra lights; 3 follower beds |
| Bastion of Stone (Alteration) | Nordic platform, square | Bed on furs, centre shrine (Kynareth) on a pelt, Lair Storage, fire pit with spit, cooking table, Runecarver's Table | Enchanter and alchemy lab; rune obelisks and standing stones, barrel, firewood, candles; 2 lights; 3 follower beds |
| Daedric Pocket Lair (Conjuration) | Apocrypha slab, round | Dunmer double bed and nightstand, centre shrine (Azura), Lair Storage, hearth with spit, cooking table, Summoning Table | Enchanter; sigil stone, candelabra, skull, urn; 2 lights; 3 follower beds |
| Dwemer Field Station (Dwemer) | Dwemer platform, rectangle | Dwemer double bed, centre shrine (Zenithar), Lair Storage, bowl hearth with spit, cooking table, Engineer's Schematic Table | Workbench, grindstone, smelter; shelf, lantern, incense; 2 lights; 3 follower beds |

**0.2.1:** The Conjuration lair's Shrine of Azura uses Wintersun's visible statue idol (`WSN_Altar_Daedra_Azura_Activator_Idol`) instead of the bare ruins-altar activator, which only showed an empty stone frame. The wooden Dunmer shelf in that lair, the Restoration linen wardrobe, and the Dwemer shelves are turned so their fronts face the walkable floor (they had been placed with bed-style `in_yaw`, which put the back panel toward the room).

**Every lair also has:**
- the shared, persistent **Lair Storage** chest, which takes each lair's own chest model;
- the **True Barrier**: hostiles are held 3 m outside the dome, projectiles are stopped, and the Sanctuary Pact applies;
- the ground levelled (0.5.0, SkyBuild terrain port), flora cleared and grass removed **only under the footprint**, all restored on pack-up;
- SMI **Kindled Haven** warmth;
- a sleep blessing for 6 hours inside (24 game hours).

**Placement:**
- You arrive at the entrance; the lair is built in front of you.
- The floor edge sits at the median ground height and the ground is levelled to it (0.5.0: SkyBuild's native terrain, render and collision).
- Lairs always rise outdoors (0.5.1). With `bRefuseUnevenGround=1`, a lair refuses where more than `fMaxEarthworkUnits` of earth would move (or, with `bShapeTerrain=0`, where `fMaxUnevenUnits` is exceeded); with `bBlockInSettlements=1`, inside cities, towns and homes.

A standing lair costs a small Magicka upkeep while you're away.

No Papyrus scripts, no MCM, no new hotkeys. Settings: `SKSE/Plugins/Hearthward.ini`. Log: `Documents/My Games/Skyrim Special Edition/SKSE/Hearthward.log`.

## Camp crafting (0.36.0)
Building is Hearthfire-style crafting. There is no build mode, nothing to carry or place by hand, and no build keys.

1. **Pitch the basic camp.** The first Camp Kit in your pack teaches the Set up Camp lesser power (Magic menu > Powers). Cast it outdoors to pitch the basic camp: a normal campfire (no Hearthward menu on it), three hide floors around it and a builder workbench. Cast it again at your camp and it asks one question, "Break camp?". There is no Camp Kit bag to look for and no wait between breaking camp and making it again. Craft the kit at any tanning rack (2 Leather, 2 Leather Strips, 2 Firewood). Not inside walled cities or on ground under water.
2. **Craft at the Builder Workbench.** Activate the workbench your camp comes with (E), like a Hearthfire workbench, to open the game's own crafting list, with one recipe per piece your camp rank allows. Each recipe shows its materials and a short description of the piece and where it will stand. No popups sit in front of it.
3. **The piece appears in its spot.** When you leave the list, every piece you crafted stands in its own fixed spot in the camp layout (the bedroll under the shelter, chests left of the fire, crafting stations around the edge, and so on).

**Swapping variants:** pieces that share a spot (the three shelters, rugs and floors, chests, seats, tables, lights...) swap. A new piece takes the first free spot of its group; if every spot is taken, it replaces the first one holding a different piece, and the old piece is taken down with **its full materials (and anything stored in it) given back to your pack**. Crafting a piece that already fills every spot of its group is refused and its materials are given back.

**Categories** (with Crafting Categories by Exit-9B, under a HEARTHWARD section; without it everything is under MISC): Structures and Floors, Furniture, Storage, Crafting Stations, Decor and Trophies, Lighting, Add-ons (Ward totem, Lair Hearts). File: `SKSE/Plugins/CraftingCategories/Hearthward.json`.

**Progression:** the basic camp is a campfire, three hide floors and the workbench (more rugs, plank floors and platforms are Camp-tier recipes). The bedroll, hide lean-to, chest and trophy board are rank-0 recipes; camp ranks I-V unlock the rest, one list. Recipes are conditioned on two GLOBs the DLL keeps: `HW_BuildRank` (camp rank; 99 with the debug "ignore rank gates") and `HW_BuildFree` (1 with debug free crafting). Records: `esp/build_menu_records.py`.

**Pack up and pitch again:** casting Set up Camp at a standing camp packs it; everything built (and the camp chest's contents) comes with you, and pitching the camp again puts every piece back in its spot.

**Camp options** (founding your camp as a permanent base, home defense) and the debug tools are in the SKSE Menu Framework page (Hearthward > Camp crafting).

Design notes and the full spot table: `docs/plans/camp-crafting.md`.

| Setting (`[Camp]`) | Default | |
|---|---|---|
| `bCampBasicOnly` | 1 | A new camp is only a campfire, three hide floors and the builder workbench; everything else is crafted |
| `iWardBubbleColour` | 0 | Ward bubble color a new save starts with, 0-7 (each save picks its own at the Builder Workbench, Ward Colors) |
| `bCampSounds` / `fCampSoundVolume` | 1 / 0.80 | The building sound when a piece appears |

Saves from 0.35 or older: built pieces still standing stay where they are; pieces waiting in the old stash are built into their spots, and anything in the old workbench storage goes to your pack, once.

### 0.37.2 at a glance
Camp rank now comes from points (5 / 15 / 30 / 50 / 80) with a Camper's Guide book that explains it; nine cheap rank-0 basics; furniture tiers; the Cat's Eye totem (stays once built); rebindable move keys; a reorganised SKSE Menu Framework page set; a hitching post that hitches your horse; hanging pelts on the Trophy Board. Pets, raids, bounties, bases and the site ledgers are shelved (`kShelved` in `Settings.h`). Not in 0.37.2: pretty foundations, foundation floors, the chopping block, persistent camp storage and craft-from-storage (see `docs/plans/0.37.3.md`).

### Ward totem and Lair Hearts (0.34.0)
The lair is an add-on of your one camp or base (Builder Workbench > Add-ons):
- **Ward totem** (camp rank II): holds hostiles at the edge of the place while you are there. It stands down during a home raid's fight and counts as one raid defense.
- **Lair Heart** (rank III; each school's recipe shows once you are attuned, which opens at camp rank III): attunes the camp or base where it stands. You get the school's ability there and its blessing when you sleep there (its pet is shelved in 0.37.2; your chosen kind and name are kept). One heart per place: crafting another school's heart swaps it in (the old heart's materials come back).

Hearts: Mercy (Restoration), Stone (Alteration), Sigils (Conjuration), Tonal (Dwemer), Flame (Destruction), Veils (Illusion).

Saves from 0.33 or older: every earned lair gives its heart (and one ward) once. `bLegacySites=1` keeps the old prebuilt lairs.

### Camp to base: what an older save becomes (0.29.0, `[CampToBase]`)

| The save has | After the migration |
|---|---|
| Lair powers | taken away |
| Lair Storage, site chests, the caravan trunk | emptied into your camp chest, else your pack (a base's own chest is kept) |
| Styled bundles in your pack | refunded as their recipe materials; a Camp Kit if you have no camp and no kit |
| Built upgrades of a style ledger whose site does not stand | pieces in the stash |
| A standing styled camp or lair | retired when you come near: pieces into the stash with their spots, containers emptied, then it folds away |
| Ledger points and ranks | the camp ledger starts at the best of them |
| A permanent base and built pieces | kept |

`bLegacySites=1` (default 0) keeps the old sites and skips the migration.

| Category | Camp rank | Pieces |
|---|---|---|
| Camp basics | camp | Bedroll, Cooking pot, Storage chest, Firewood pile |
| Lights I | camp | Lantern, Candle stand |
| Furniture I | I | Chair, Bench, Square table, Round table |
| Floors I | camp | Small rug, Rug, Long runner, Round rug, Fur rug, Fur rug, dark, Fur rug, large, Plank floor |
| Decor I | I | Crate, Planter |
| Crafting stations I | II | Tanning rack, Grindstone, Workbench, Alchemy lab, Arcane enchanter |
| Lights II | II | Brazier, Standing brazier |
| Tents | II | Nordic tent, Imperial tent |
| Foundations | camp | Wooden platform, Wooden platform, open, Stone platform |
| Floors II | camp | Plank floor, worn |
| Furniture II | IV | Bed, Tall shelf, Fine table, Chest of drawers |
| Crafting stations II | V | Anvil, Smelter, Jarl's chair |
| Palisade | III | Plank fence, Plank fence gate, Woven fence, Stake fence, Stake |
| Halls | IV | Large Imperial tent (hall), Large Nordic tent (hall), Long hall table |
| Walls and gates | V | Imperial wall, Imperial wall gate, Stockade wall, Stockade corner, Timber wall |
| Towers | V | Stockade tower, Imperial gate tower |
| Keep | V | Imperial keep tower, Imperial banner, Stormcloak banner, Banner post |

Pieces and costs come from `tools/catalog_gen.py` (`src/CatalogDefs.inl`, `esp/catalog_ids.json`). Built pieces and the stash are saved in co-save `HWA1` v2.

### Bases built piece by piece (0.30.0)
At camp rank III your camp's workbench offers **Found your camp as a permanent base** (theme: Imperial, Nordic or Wild). The base stays where the camp stands and has no prebuilt layout: it grows from the structures you build and set down there.

| Stage | Camp rank | Set down at the base |
|---|---|---|
| Hearth | III | (founding) |
| Hall | IV | a hall (large tent) |
| Wings | IV | three buildings (halls or tents) |
| Walls | V | eight wall or palisade sections and a gate |
| Keep | V | two towers and a keep tower |

A stage never goes down. A few seconds after a structure is set down, moved or stored at a base (or at a camp with structure pieces), the SkyBuild runtime navmesh there is generated again, and residents standing in the way are moved to their beds first. Older bases keep their prebuilt stages, and their palisade and buildings can now be moved in arrange mode.

**Style effects on placed pieces:** a built style upgrade works where its pieces stand at your camp or base (provisions into the base or camp chest, the rested blessing and upgrade buffs when you sleep there, stations when activated). **Style pieces** also lists the Hunter's Camp upgrades. The Hearthward Road's base steps (Found a base, The Hall, The Wings, The Walls, The Keep) follow the camp ranks. Co-save `HWS1` v13.

### Home defense (0.31.0, `[HomeDefense]`)
Your camp at rank III or more, and a base where your spouse or a child lives, can be raided. A runner warns you and the quest **Defend Your Home** shows the way; get home in time and drive the raiders off. Attackers match who you are: the Dawnguard (or the Vigilants) hunt a vampire, the Silver Hand a werewolf or a Companion of the Circle, vampires a Dawnguard, the other side of the civil war a soldier, the Penitus Oculatus a Dark Brotherhood member, beasts a Hunter's camp, else bandits. Rank III brings 3 raiders, IV 5 with a boss, V 7 with a boss in two waves; every two defenses you placed (walls, towers, stakes, braziers) send one fewer.

**Children hide and can never be killed** (invulnerable, essential, held in a hall or tent, healed every second). Your spouse takes cover with them or fights. Rewards are points, kills, materials, a trophy piece (rank IV+) and Hearth Defended (rank V), never gold. A lost or ignored raid takes nothing: it wrecks 1-3 placed pieces, repaired for half their materials under **Home defense** in the building menu. No raids near a city or town, during the cooldown or during the built-in test mode. Co-save `HWS1` v14.

| Key | Default | What it does |
|---|---|---|
| `bHomeRaids` | 1 | 0 = no home raids (a raid in progress scatters). Only in camp-to-base mode (`bLegacySites=0`). |
| `fHomeRaidDays` | 7 | Game days between raid rolls (1-60). |
| `fHomeRaidChance` | 0.35 | Chance per roll, +20% for a vampire or werewolf, -5% per defense (at most -25%). |
| `fHomeRaidCooldownHours` | 72 | No new raid this soon after the last one ended (24-720 game hours). |
| `fHomeRaidWarnHours` | 24 | Game hours to get home after the warning; after that the raid is fought without you (2-72). |
| `fHomeRaidSafeMeters` | 150 | No raids on a home this close to a city or town (0 = off). |
| `bHomeRaidConsequences` | 1 | 0 = a lost or ignored raid wrecks nothing. |
| `iSpouseRaidMode` | 0 | 0 = your spouse takes cover with the children, 1 = fights. |
| `bSpouseCanDie` | 0 | 1 = a fighting spouse can die (children never can). |

## Test mode
For checking a build without playing. `Hearthward.ini`, section `[Test]` (all off or inert by default):

| Key | Default | What it does |
|---|---|---|
| `bAutoTest` | 0 | 1 = at the main menu load a save and run the checks. 0 = completely inert: no thread, no files, no game calls. |
| `sAutoTestSave` | (empty) | Name of a save in the Saves folder, without `.ess`. Empty = the newest one. |
| `iAutoTestSettleSeconds` | 20 | Seconds to wait after the save has loaded before the checks run (5-300). |
| `bAutoTestReapply` | 1 | Also rebuild each standing site near the player (this re-applies its Customize choices) and compare the placed refs with them. |
| `bAutoTestRoundTrip` | 0 | 1 = save `HWTest-roundtrip`, load it back and compare every Customize choice, then run the checks again. The temporary save is deleted afterwards. |
| `bAutoTestSpawnSite` | 0 | 1 = if no site stands near the player after the load, build temporary ones (the Restoration lair with its dome, a War Camp, the neutral camp), apply two sets of Customize choices and run the checks on them. In memory only: the run never saves, forces `bAutoTestQuit` and ignores `bAutoTestRoundTrip`. |
| `bAutoTestQuit` | 0 | 1 = quit the game cleanly to the desktop when the checks are done. |
| `fCampMaxSlopeDegrees` ([Ground]) | 12 | 0.31.5: the steepest ground a camp is set up on (it is moved to flatter ground nearby, or refused); 0 = off. |
| `bAutoTestCamp` | 0 | 0.31.6: 1 = after the load, pack the standing camp away and pitch it again where you stand, then check the clearing, the ground placement (rocks under the camp), the kit hand-back and the arrange key. Never saves; quits at the end. |
| `bAutoTestFlatSite` | 0 | 0.31.3: 1 = before the base build check, move the test camp and you to a spot where a base may be founded (the normal founding check; nothing is loosened). Only with `bAutoTest=1`. |
| `fAutoTestFlatX`, `fAutoTestFlatY` | 0 | That spot in world units (your worldspace); both 0 = search the loaded land up to 7200 units around the camp, then (0.31.4) up to three carriage stops on open land (Whiterun, Morthal, Dawnstar). |

Output, next to `Hearthward.log`: `Hearthward-Test.log` (one `PASS`, `FAIL`, `WARN`, `SKIP` or `INFO` line per check and a final `RESULT:` line), `HW-test-done.txt` (the RESULT line, written last), `HW-test-stage.txt` (progress) and `HW-test-snapshot.txt` (the Customize choices of the last run; the next run of the same, unchanged save must read back the same). Checks that need a site standing near the player (placed refs, orphans, the dome) report `SKIP` when the loaded save is elsewhere; use a save made at a site.

## Credits and license
- **SkyBuild** by Sokco (Nexus 196275, https://github.com/Sokco/SkyBuild): the terrain levelling, collision, grass clearing and load recovery are SkyBuild's code, ported in `src/skybuild/` (GPL-3.0-or-later). Thank you, Sokco.
- MC33++ (MIT, David E. Vega M.), MinHook (BSD-2-Clause, Tsuda Kageyu), CommonLibSSE-NG. See `THIRD_PARTY_NOTICES.md` and `CREDITS.md`.
- Hearthward (C) 2026 Renzo, GPL-3.0-or-later (`COPYRIGHT.md`). Source: https://github.com/Renzolc/Hearthward

## Requirements
If the Builder Workbench shows no Hearthward pieces at all, the DLL is not running: check that SKSE and Address Library for SKSE Plugins match your game version (SE 1.5.97, AE 1.6.640+, 1.7.x). Recipes above your camp rank are hidden until you reach it.

SKSE64 for your game version (SE 1.5.97: 2.0.20; AE 1.6.640+ / 1.7: the matching build, GOG build on GOG), Address Library for SKSE Plugins (SE file on 1.5.97, AE / All in One on 1.6 and 1.7), Dawnguard and Dragonborn (both are in every SE/AE install). Nothing else is required; Hearthward has no master but Skyrim.esm. Optional: Tentapalooza (with its plugin loaded, sleeping in its Conjure Lair or Memory of Spring also gives Campfire Camping XP; the dome is Hearthward's own since 0.16.1), Survival Mode Improved (warmth) and Wintersun (32 more centre-shrine deities).

## Build
1. `./build.sh` (Linux: clang-cl + lld-link + xwin sysroot + the vcpkg packages in `vcpkg.json`). In the source download, `external/CommonLibSSE-NG` is the exact CommonLibSSE-NG source used and is picked up automatically.
2. `python3 tools/iddb_check.py build/Hearthward.dll <versionlib-1-7-104-0.bin> <CommonLibSSE-NG>` (strict 1.7.104 Address Library check), and `python3 tools/iddb_multi.py <linker map> <CommonLibSSE-NG> version-1-5-97-0.bin versionlib-1-6-640-0.bin versionlib-1-6-1170-0.bin versionlib-1-6-1179-0.bin versionlib-1-7-104-0.bin` (every runtime; see BUILDING.txt).
3. Layouts live in `tools/layouts.py`. It checks overlaps, floor levels and reachability, and writes:
   - `src/Layouts.h`;
   - `esp/generated.json`;
   - `tools/sizes.json`;
   - with `--plans`, the plans in `docs/plans/`.
4. `python3 esp/build_esp.py esp/Hearthward.esp`.
5. `python3 tools/verify_ids.py <Data>` checks every layout form against the real masters.
6. `tools/package.sh` makes the Vortex archive in `dist/`, with `LICENSE.txt`, `README.txt` and the complete source (`Source/`, from `tools/source_tree.sh`) at its root.

See `docs/test-plan.md` for the in-game checklist.
