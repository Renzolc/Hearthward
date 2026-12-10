# Camp crafting (0.36.0)

Hearthward's building is simple, Hearthfire-style crafting. This replaces the Fallout 4 style workshop of 0.35
(build mode, carrying pieces, the build circle and the size bar) and the 0.27 arrange keys.

## What the player does

1. Craft a **Camp Kit** at any tanning rack (2 Leather, 2 Leather Strips, 2 Firewood). Carrying it teaches **Set up
   Camp**. Cast it in open country to pitch the basic camp (0.36.2): a normal campfire (no Hearthward menu on it),
   three hide floors (under the shelter spot and either side of the fire) and the **Builder Workbench**, all placed
   by the power. There is no Camp Kit bag, no temporary bench and no fire menu. More floors are Camp-tier recipes.
2. Activate the **Builder Workbench** (E) to open the vanilla crafting list, exactly like a Hearthfire workbench. One
   list, seven categories:
   Rugs (0.48.0; was Structures and Floors), Furniture, Storage, Crafting Stations, Decor and Trophies, Lighting, Add-ons.
   Each recipe shows its materials and a description: what the piece does and where it will stand.
3. Craft. When the list closes, each crafted piece appears in **its own preset spot** in the camp layout. Nothing
   is placed by hand; there are no build keys.

Camp rank unlocks recipes in one linear progression (Camp, then ranks I-V). The bedroll, hide lean-to, chest and
trophy board are rank-0 recipes (the workbench itself is part of the basic camp and has no recipe). To pack the camp,
cast Set up Camp at it: one yes/no, "Break camp?". Everything built is kept; pitching it again puts every piece back in
its spot. There is no wait between breaking camp and making it again. Camp options (founding a base, home defense)
and the debug tools are in the MCM.

**Basic camp layout** (camp frame, units; fire at (0,-60)): hides PeltFloor02 (0,185) under the shelter spot,
PeltFloor01 (-150,-140), PeltFloor03 (150,-140), each about 145 wide, clear of the fire and the bench (235,20);
three distinct hide bases because the camp keeps one of each piece. Crafted floors stand out at (-380,-90),
(380,-90) and (0,-370), clear of the starter hides. Slopes: the camp site is levelled and each piece is lowered or
raised to the highest ground under its footprint after set-up.

## How it works

- Each recipe is a vanilla COBJ at the Builder Workbench (keyword `HW_LairBuilderKeyword`) that makes a kit token
  (`HW_Kit_*`, one per catalog piece). The DLL takes the token back (every 2 s, and when the menu closes) and builds
  the piece (`src/Slots.inl`, `SlotBuild`).
- Categories come from Crafting Categories (Exit-9B): `SKSE/Plugins/CraftingCategories/Hearthward.json`,
  generated with the recipes by `esp/build_menu_records.py`. Without that mod the recipes sit under MISC.
- Spots are in the camp's own frame (units, y forward, x right, the fire at (0,-60)), so they turn with the camp.
  A founded base uses the same table around its centre. A spot with no yaw faces the fire.

## The swap rule

Pieces that share a group swap. A new piece takes the **first empty spot** of its group. If every spot is taken, it
replaces the **first spot holding a different piece**: the old piece is taken down, anything stored in it and its
**full materials go back to your pack**. If every spot already holds this same piece, the craft is refused and the
materials go back. Under debug free crafting nothing is refunded.

## Spot table (`SlotGroups()` in `src/Slots.inl`)

| Group | Where | Spots | Pieces |
|---|---|---|---|
| workbench | by the fire, on the right (the basic camp's own bench; no recipe since 0.36.2) | 1 | Builder workbench |
| shelter | behind the fire at (0,205), open side to the fire, logs sunk 36 units | 1 | Hide lean-to, Nordic tent, Imperial tent |
| beds | under the shelter at (0,120) across the slope, then (-300,330) and (300,330) | 3 | Bedroll, Bed |
| floors | out on either side of the camp at (-380,-90) and (380,-90), then (0,-370) (the basic camp's three hides lie nearer the fire) | 3 | Small rug, Rug, Long runner, Round rug, Fur rug, Fur rug, dark, Fur rug, large, Plank floor, Plank floor, worn |
| foundation | on the left of the camp | 1 | Wooden platform, Wooden platform, open, Stone platform |
| storage | left of the fire, then by the workbench | 3 | Storage chest, Hunter's chest, Caravan trunk, Chest of drawers |
| cooking | at the fire | 1 | Cooking pot |
| woodpile | beside the fire | 1 | Firewood pile |
| trophy board | by the workbench | 1 | Trophy board |
| wall trophy | beside the trophy board | 1 | Cat's Eye charm |
| lights | at the corners of the camp | 4 | Lantern, Candle stand, Brazier, Standing brazier |
| seats | around the fire | 3 | Chair, Bench, Jarl's chair |
| table | on the left, by the storage | 1 | Square table, Round table, Fine table, Long hall table |
| shelf | behind the storage | 1 | Tall shelf |
| decor | around the camp | 3 | Crate, Planter, Banner post, Imperial banner, Stormcloak banner |
| hitching post | at the edge of the camp | 1 | Hitching post |
| tanning rack | back left | 1 | Tanning rack |
| drying rack | on the left | 1 | Drying rack |
| grindstone | front left | 1 | Grindstone |
| smithing workbench | front right | 1 | Workbench |
| anvil | on the right | 1 | Anvil |
| smelter | back right | 1 | Smelter |
| alchemy lab | at the back, left | 1 | Alchemy lab |
| arcane enchanter | at the back, right | 1 | Arcane enchanter |
| arcane altar | at the back | 1 | Arcane altar |
| blood chalice | back left corner | 1 | Blood chalice |
| fletching bench | front left corner | 1 | Fletching bench |
| bow rack | on the far left | 1 | Bow rack |
| weapon rack | front right corner | 1 | Weapon rack |
| training dummy | in front of the camp | 1 | Training dummy |
| ward totem | back right corner | 1 | Ward totem |
| lair heart | behind the shelter | 1 | Heart of Mercy, Heart of Stone, Heart of Sigils, Tonal Heart, Heart of Flame, Heart of Veils |
| halls | behind the camp, then either side | 3 | Large Imperial tent (hall), Large Nordic tent (hall) |
| fence | a ring around the camp | 12 on a 21 m ring | Plank fence, Woven fence, Stake fence |
| stakes | outside the fence | 12 on a 26 m ring | Stake |
| walls | the outer ring | 12 on a 37 m ring | Imperial wall, Stockade wall, Stockade corner, Timber wall |
| gate | the front of the outer ring | 1 | Plank fence gate, Imperial wall gate |
| towers | the corners of the outer ring | 4 on a 39 m ring | Stockade tower, Imperial gate tower |
| keep | at the back of the base | 1 | Imperial keep tower |

## Storage

The 0.35 workbench storage (HW_WorkshopStorageRef) is retired: feeding the vanilla crafting menu from a chest is not
simple, so materials come from your pack only. On the first load of 0.36.0 anything in that storage goes to your
pack, once. Refunds, the contents of a swapped-out chest and the camp chest when you pack up all go to your pack.
The records stay in the plugin so old saves load cleanly.

## Old saves

Built pieces still standing stay where they are. Pieces left in the old stash with no remembered spot are built into
their spots (a few at a time) once a camp stands. Arrangements saved by 0.27-0.35 are still applied when a camp is
pitched again.

## Removed in 0.36.0

- The workshop: hold V / E to enter, the folder rows, carrying and the ghost piece, turn/height/distance controls,
  move/store/scrap keys, the build circle and its red gating, the size bar, workbench storage.
- Arrange mode keys (G, Z/X, Page Up/Down, Home/End, Backspace, Delete, B, N) and live placement.
- The nested building menus (build a piece, place a piece, put back, style pieces, move this workbench).
- INI sections `[Arrange]` and `[Workshop]`; the INI has a small `[Camp]` section instead.

## Debug (MCM > Debug)

Set camp rank, free crafting, ignore rank gates, unlock everything, give a Camp Kit, grant Set up Camp, reset the
camp, Hunt Points and spawn pelts. Test mode's "camp crafting spots" group checks that every piece has a spot, a
lean-to builds, a Nordic tent swaps it out and crafting the same tent again is refused.

## Not tested in game yet

The look of every spot (overlaps at small camps, gaps in the wall ring), the craft-then-close flow in a live game,
and whether pieces appear while the crafting list is still open or only after it closes.

## 0.36.3 additions

- **Lean-to and bed.** `SlotSpecials()` gives the bed its own spot when the Hide lean-to is the shelter ((0,120), yaw 90, so
  the bed lies across the slope under the roof); `kLeanToSink` (36) lowers the lean-to so its deck clears the bed
  (`BottomOffset`). `SlotLegacies()` lists the retired spots; `SlotRelayout` moves any piece standing exactly in an old or
  special spot to the layout's spot, yaw and ground height (15 s after the camp is up, before each craft, and on shelter changes).
  `tests/test_preset_overlap.py` checks every preset against real mesh geometry (`tools/piece_geometry.json.gz`).
- **Take down.** `esp/build_menu_records.py` makes one "Take down: <group>" recipe per spot group (category Take down, no
  cost). `KitTick/TakeKits` call `SlotRemove`, which removes the last filled spot of the group, returns its contents and
  refunds the materials. Pieces that are part of the basic camp (hides, fire, bench) have no take-down.
- **Ward bubbles.** Group "ward bubble" (centre of the camp, one spot) holds the Lesser (700 units), plain (1000) and
  Greater (1400) ward bubble: the dome model scaled to the tier (model radius 296). Costs (`tools/catalog_gen.py`): filled Lesser Soul Gem + 2 Ectoplasm + Quicksilver Ingot;
  filled Common Soul Gem + 2 Void Salts + 2 Moonstone Ingots; filled Greater Soul Gem + 4 Void Salts + 2 Gold Ingots. A standing bubble makes the camp a warded one in
  `LairHeart.inl` and holds hostiles at 97% of its radius. Colour: `iWardBubbleColour` (0-7), applied each tick by `WardFxTick`.
- **0.36.5.** Inside a ward bubble (3D distance to its centre under 97% of its radius) `Lair::SetBubbleShelter` tells
  `Lair.cpp` to hide the precipitation particles (`WeatherShield`, `bDomeBlocksWeather`) and the player is kept warm
  (`bInstantWarmth`). Bubbles do not draw the dome's flat `HW_DomeRing` (it z-fought uneven ground at bubble scale).

## 0.37.0 foundations, the move key and saved layouts

- **Foundations** (`src/FoundationMath.h`: pure parts, host-tested; `src/FoundationState.inl` + `src/Foundation.inl` in
  Arrange.cpp). Every camp owner has one `FoundState`: tier (0 dirt pad, 1 small, 2 plain, 3 great), whether it stands,
  centre and heading, and its placed part refs. Tier 0 is `RoadStraight01FallForestDirt01` (Skyrim.esm 07F631), scaled
  0.85, flush. Tiers 1-3 use the Nordic platform kit (`NorPlatBgCorOut01` corners, `NorPlatBgWall01` edges, `NorPlatBgMid01`
  centre; the 2x2 grid at scale 1 for the small one, the 3x3 grid scaled 1000/1209 and 1400/1209). The square's half width
  is the ward radius (697 / 1000 / 1400). The top is `kLift` = 84 above the camp's ground. The stairs are
  `NorPlatBgStairMid01` plus both caps at 0.35 scale on the front rim, going toward -y.
  - **Pitch and pack.** `Bundles::SetUp` (neutral camp) calls `Arrange::FoundationPitched` after the clear pass, and
    `PlacePiece` adds `FoundationLift` to every basic-camp piece. `PackUp` calls `FoundationPacked`, which removes the
    parts and keeps the tier.
  - **Crafting a tier** (`FoundCraft`) refunds the old upgrade unless free crafting is on, then places the new parts.
    - `Bundles::LiftCamp(delta)` moves the hides and bench by the height change, and takes the Campfire fire down and lays
      it again (the FireUpkeep pattern).
    - The g_reg layout spots move up with them. `FoundReseat` puts every crafted piece of the camp on the top or the
      ground under it, keeping its spot.
  - **Take down: (foundation, back to dirt)** is `FoundTakeDown`.
  - **Rays.** The parts are run-time refs, and `Ground::CastDown` looks past those. `Ground::SurfaceAbove` and Arrange's
    `FloorAt` therefore return the analytic top (`FoundationTopAt`) on a raised foundation, so SnapCamp, slot building and
    redeploy never drop a piece through to the land.
  - **Missing parts.** `FoundTick` (from `SlotsTick`, every 3 s) gives a camp from an older save its dirt pad, and places
    the parts again if something deleted them.
- **Spot identity.** `g_slotOf` maps a built piece to (group index, spot). `SlotBuild` sets it, and `SlotOccupants` trusts
  it before falling back to position matching. `AssignSlot` fills it in for older pieces, matching by saved place first,
  then by the group's places.
- **Saved layouts.** `FoundationMath::Layout` maps (owner, group, spot) to `Rel{x, y, raise, yaw}` in the camp frame.
  - `SetDownFree` (the move key) calls `LayoutRemember`.
  - `SlotBuild` builds at the saved place when one exists.
  - `SlotRelayout` leaves saved spots alone.
  - Delete while holding (`LayoutResetPiece`) forgets one spot. The MCM's Reset camp layout (`ResetCampLayout`) forgets
    them all and moves the pieces back, basic-camp overrides included (`ResetWithin`).
  - Re-pitching works through the existing stash path: `OwnerGone` stashes spots and `PutBackRemembered` places them
    again, snapped to the floor (the foundation top).
- **Bench conditions** (`SyncBenchGlobs`, called from `SyncKitGlobals` every 2 s and forced after each build or take-down):
  - `HW_Take_<group>` is 1 when that group has a piece at the home you stand at.
  - `HW_TakeAny` is 1 when anything is built.
  - `HW_FoundTier` holds the current tier; the recipe for the current tier is hidden, and the back-to-dirt entry needs a tier of at least 1.
  - `HW_WardBuilt` is 1 while a bubble stands; the colour entries need it.
  - `HW_WardColour` holds the current colour; that colour's entry is hidden.
- **Ward colour.** `g_wardColour` (per save, -1 = the INI default) is set by the bench's colour tokens. `WardFxTick` uses
  `WardColourNow()`. The MCM slider was removed.
- **Move mode.** The 0.35.1 input path is restored without the workshop:
  - the input sink, the keyboard poll thread and the dispatch hook (wheel, clicks, Esc, attacks and shout blocked while
    holding);
  - the `Tick` key and act handling.
  The key is `[Camp] iMoveKey` (default 0x25, K). It moves `g_free` pieces and registered layout pieces of camps, sites
  and bases, but not the ward bubble (`PinnedPiece`) or the campfire, which is never offered.
- **Co-save HWF1 v1:** foundations (owner, tier, up, worldspace, centre, heading, part refs), layout spots, layout tiers, `g_slotOf`, the ward colour.
- **Not tested in game yet:**
  - the foundation pieces' look and collision at each scale on sloped ground;
  - walking up the scaled stairs;
  - the Campfire fire being laid again on a tier change;
  - the move key with other input mods;
  - whether the crafting list redraws its hidden or shown take-down entries without being reopened.
