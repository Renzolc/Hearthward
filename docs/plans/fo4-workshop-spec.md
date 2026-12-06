# Fallout 4 workshop: behavior spec and the Hearthward workshop plan

Status: written for 0.35.0, refined for 0.35.1 with values measured from Fallout 4's own plugin data (December 2026).
Clean room. Nothing here is decompiled or copied from Fallout 4: no Bethesda code, scripts, meshes, textures, UI files or
display strings are in Hearthward. Fallout 4 is installed on the test PC; its plugins (Fallout4.esm and the six DLC
ESMs) were read **read-only** by our own record parser (record headers, EDIDs, GMST values, keywords, form lists,
COBJ bench/category keywords, linked references, primitive bounds, and the property values a script attachment
carries in VMAD). No .pex was decompiled, no Papyrus source read, the executable not disassembled, and the game not
launched. Tags:
- **[data]** measured from the plugin data, cited as "FO4 data: <record EDID or form id>";
- **[doc]** stated by a public page; **[obs]** commonly reported in-game behavior (wikis, forums, videos);
- **[ours]** Hearthward's pick where neither exists (or where Skyrim forces something else).

## References (behavior only)
- Fallout Wiki / fallout.wiki "Workshop Mode" and "Workshop (Fallout 4)": entering by holding the Change View key in the
  build area, the 5-second leave timeout, the green/red outline, scrap and store, menu navigation.
- fallout.wiki "Console Commands (Fallout 4)/Settlements": the size budget as triangle and draw-call actor values on the
  workbench (348/349, 34A/34B).
- r/fo4 "Changing settlement object and population limits" (fireundubh, 2015): budget defaults and the workbench being
  a container with actor values.
- Steam Community "What are the default keys for Workshop Mode?" and r/Fallout4_PC "ALL PC CONTROLS": PC bindings.
- Creation Kit wiki (Fallout 4) workshop pages: workshop keywords, WorkshopScript ratings (food, water, safety, beds,
  happiness, power), connect points for snapping, build area as a linked bound.
- Open-source Skyrim placement work is not used in code; Hearthward's placement (src/ArrangeLive.inl) is its own.

## 0. Measured from Fallout 4's data (0.35.1)
What the plugins hold, and what they do not: **none of the control feel lives in plugin data.** Fallout4.esm has 2,039
GMSTs and only five numeric workshop/workbench ones (all experience); the DLC ESMs add none; Fallout4_Default.ini and
Fallout4_High.ini have no workshop keys. Snap ranges, rotate speed and grab distances are engine settings compiled
into the executable, which we do not read, so they stay [obs]/[ours] below.

| Value | Fallout 4 | Source |
|---|---|---|
| Workbench XP per build: base / mult / max | 2.0 / 0.1 / 25.0 | [data] FO4 data: GMST fWorkshopExperienceBase / Mult / Max |
| Crafting-bench XP: base / mult / max | 2.0 / 0.03 / 50.0 | [data] FO4 data: GMST fWorkbenchExperienceBase / Mult / Max |
| Workbench base objects | CONT 0C1AEB, 0C1AEC (wire only), 12E2C4 (interior), 246F86 (non-settlement) | [data] FO4 data: CONT WorkshopWorkbench* |
| Script on every workbench base | one script; its only base property is the parent quest | [data] FO4 data: CONT WorkshopWorkbench VMAD (WorkshopParent) |
| Budget per settlement | set per workbench REFR, not globally: MaxTriangles 400,000-5,000,000, MaxDraws 400-5,000 | [data] FO4 data: REFR *WorkshopRef VMAD MaxTriangles / MaxDraws (31 refs) |
| Draws vs triangles | MaxDraws = MaxTriangles / 1,000 at 29 of 31 benches (exceptions: 066EB6 1.0 M / 1,600; 019956 0.5 M / 1,000) | [data] same |
| Common budget | 1,000,000 / 1,000 (18 of 31); 0250FE 3,000,000 / 3,000 (the "3 M" in public docs is that one bench); 161F4B 5,000,000 / 5,000 is the largest; 0B3506 400,000 / 400 the smallest | [data] same |
| Pre-counted budget | each bench starts with the world's own objects already counted: CurrentTriangles 68,175-1,136,059, CurrentDraws 134-2,222 (7-71 % of the max, typically 15-40 %) | [data] FO4 data: REFR VMAD CurrentTriangles / CurrentDraws |
| Build area | not a circle: 1-14 box primitives per settlement, each linked to the bench by keyword WorkshopLinkedPrimitive; one more ref per bench links by WorkshopLinkedBuildAreaEdge (the border) | [data] FO4 data: KYWD WorkshopLinkedPrimitive, WorkshopLinkedBuildAreaEdge; REFR XLKR/XPRM |
| Build-area reach (farthest primitive corner from the bench, XPRM bounds read as half-extents) | 2,614-14,075 units = 37-201 m; median 4,302 units = 61 m; 21 of 29 between 2,600 and 4,900 units (37-70 m) | [data] FO4 data: REFR XPRM linked by WorkshopLinkedPrimitive |
| Other bench links | WorkshopLinkCenter (an XMarker: the settlement centre), WorkshopLinkSpawn, WorkshopLinkContainer (the shared resource container), WorkshopLinkSandbox (a settler sandbox primitive, separate from the build area) | [data] FO4 data: REFR XLKR keywords |
| Top menu (in order) | Special (quest), Build, Furniture, Decor, Power, Defense, Resources, Stores, Crafting, then DLC rows (Cages, Raider) and Creation Club | [data] FO4 data: FLST WorkshopMenuMain |
| Menu depth | form lists nest 2-3 deep: a top FLST (WorkshopMenu01*) holds a "general" filter keyword plus sub-FLSTs or filter keywords (WorkshopRecipeFilter*); Build > Wood > Prefabs/Floor/Wall/Roof/Stairs/Misc | [data] FO4 data: FLST WorkshopMenu01Build, WorkshopMenu01Build02Wood |
| How a recipe finds its tile | a COBJ's FNAM category keyword (one of 54 WorkshopRecipeFilter* in use) and its BNAM bench type | [data] FO4 data: COBJ FNAM / BNAM |
| Recipes by bench type | Furniture 143, Exterior 135, Settlement 76, Power 25, Decorations 21, Crafting 9, Interior-only 1, Wire 1 | [data] FO4 data: COBJ BNAM WorkshopWorkbenchType* |
| Snap metadata in data | object flags as actor values (WorkshopSnapStacks, WorkshopMustBeSnapped, WorkshopIgnoreNonRefOccupiedSnap) and keyword WorkshopMustBeSnapped; no distances or angles | [data] FO4 data: AVIF 24A006, 24A013, 249E73; KYWD WorkshopMustBeSnapped |
| Bounds overrides | per-object actor values WorkshopOverrideX/Y/ZBoundMin/Max and WorkshopOverrideXYBounds: the placement test uses adjusted bounds, not the mesh | [data] FO4 data: AVIF 249E6A-249F01, 249D41 |
| Placement restrictions | actor values WorkshopPlacementRestrictToDirtAV / RestrictToWaterAV / AllowWaterAV | [data] FO4 data: AVIF 2233CB-2233CD |
| Stat actor values | WorkshopRatingFood, Water, Safety, Power, Population, Happiness, Beds (missing) and their Total/Damage/Missing variants | [data] FO4 data: AVIF 127230-129157 |
| Snap range and angle | not in data | [ours] 1.5 m, 15 degrees (unchanged) |
| Rotate speed, grab distance, wheel step | not in data | [ours] 120 deg/s, 60-800 units, 20 units a notch (unchanged) |

## 1. Enter and exit
| Behavior | Fallout 4 | Source |
|---|---|---|
| Enter | Hold **V** (Change View) while inside the settlement's build area, or activate the workbench and choose Workshop | [doc] |
| Workbench activation | Activating the workbench opens **Transfer** (its container: the workshop inventory) | [doc] |
| Tap V | Tapping V only toggles 1st/3rd person; holding it enters workshop mode | [obs] |
| Exit | Tap V again, or Tab (back) at the top menu level, or Esc | [obs] |
| Leaving the area | Leaving the build area starts a **5 second** timer; re-enter or workshop mode closes | [doc] |
| Quicksave | Disabled while in workshop mode | [obs] |
| Camera | The player keeps walking freely (WASD, jump); the view widens and the HUD is replaced by the workshop menu | [obs] |

## 2. Menu layout and navigation
- Top of the screen, up to three levels: the **category row** (in order: Special, Build, Furniture, Decor, Power,
  Defense, Resources, Stores, Crafting; [data] FO4 data: FLST WorkshopMenuMain), a **sub-category row** (Build: Wood,
  Metal, Brick, Concrete, Warehouse, Barn, Vault, Scaffolding, Boxcars, Doors, Fences, Elevators, Ball track, Misc;
  [data] FO4 data: FLST WorkshopMenu01Build), sometimes a third row (Wood: Prefabs, Floor, Wall, Roof, Stairs, Misc;
  [data] FO4 data: FLST WorkshopMenu01Build02Wood), and the **item row** of tiles. A leaf such as Crafting sits directly
  in the top row. [data]
- Each tile names the object; the panel beside it lists the **components** it needs with **how many you have**
  (workbench + pack + linked supply), red when short, and a lock (perk, quest) when gated. [obs]
- A tile with a stored copy shows its count ("x3"); building it costs nothing and takes one out of the workshop
  inventory. [obs]
- Navigation: Left/Right moves along the current row, Up/Down or Enter/Tab moves between levels; mouse wheel and arrow
  keys work; Tab goes up a level and at the top exits. [obs]
- Bottom of the screen: the **size bar** and the settlement **stats** (Food, Water, Power, Defense, Beds, Happiness). [obs]

## 3. Highlight, select, place
- Aiming at a placed workshop object outlines it (green); its name and the actions (Move, Store/Scrap) show. [obs]
- Selecting a tile spawns the object held in front of you; it follows the crosshair at a distance and rests on the
  surface under it. Its outline is **green** when it can be built and **red** when it cannot (intersects, unsupported,
  outside the build area, too many objects, cannot afford). [doc]
- **E** places it (and the components are taken); the same tile stays selected so you can place again. [obs]
- **E** on a highlighted placed object grabs it (Move); **hold E** grabs everything connected to it. [obs]
- While held: **left / right mouse buttons** (held) turn it clockwise / counter-clockwise; the **mouse wheel** moves it
  nearer or farther; Ctrl changes the axis on some objects. [obs]
- **Tab** cancels: a moved object goes back where it was; a new one is not built. [obs]

## 4. Snapping and validity
- Structural pieces snap through **connect points** authored in their meshes: a floor edge to a floor edge, a wall to a
  floor edge, a roof to a wall top; the held piece jumps to the nearest compatible point within a short range. [doc]
  The range and angle tolerances are not published. [ours: 1.5 m, 15 degrees]
- Foundations and floors also snap to a world-aligned grid when nothing else is near. [obs]
- Ground clamp: objects rest on the ground or the surface under them; some may be raised on top of others. [obs]
- Invalid: intersecting other objects or terrain (beyond a small tolerance), unsupported floating, outside the build
  area, over the budget. [doc]

## 5. Store, scrap and the workshop inventory
- **Store** (R on a placed object that came from an item, such as dropped gear or a stored copy) puts it back into the
  workshop inventory as an item. [obs]
- **Scrap** (R, then confirm with E) removes a built object and refunds its components to the workbench; player-built
  objects refund their full build cost. [obs]
- Scrapping **world clutter** inside the build area (cars, debris, dead trees) gives fixed components; quest and
  persistent objects cannot be scrapped. [doc]
- Junk items (MISC with components) in the workbench or your pack are broken down automatically when a build needs a
  component; you can also drop junk and scrap it. [doc]
- The workbench container is the **workshop inventory**: everything stored there is used for building; supply lines
  share it between settlements. [doc]

## 6. Budget (size bar)
- Each object adds its triangle count and draw calls to the workbench's current values (actor values 348 and 34A); the
  maximums are 349 and 34B. [doc] The maximums are set **per workbench** in data, not globally: most benches
  1,000,000 / 1,000; 400,000 / 400 to 5,000,000 / 5,000; draws = triangles / 1,000 almost everywhere. [data] FO4
  data: REFR *WorkshopRef VMAD MaxTriangles / MaxDraws. (Public docs quoting "3,000,000 / 3,000" describe one bench,
  FO4 data: REFR 0250FE.)
- The world's own objects in the area are pre-counted, so a fresh settlement's bar is already partly full. [data] FO4
  data: REFR VMAD CurrentTriangles / CurrentDraws.
- The size bar shows the larger of the two fractions; building is refused when either is full. [doc]
- Scrapping or storing frees the budget. [doc]

## 7. Build area
- Each settlement has a fixed build area: one or more box primitives linked to the workbench (keyword
  WorkshopLinkedPrimitive), plus a border ref (WorkshopLinkedBuildAreaEdge). [data] It is drawn as a border while in
  workshop mode, and objects cannot be placed or moved outside it. [doc]
- Measured reach from the bench (29 settlements with a build area, farthest primitive corner, in units / metres):

  | Settlement bench | Primitives | Reach | Budget (tris / draws) |
  |---|---|---|---|
  | FO4 data: REFR 161F4B (SpectacleIslandWorkshopRef) | 9 | 14,075 / 201 m | 5,000,000 / 5,000 |
  | FO4 data: REFR 0250FE (SanctuaryWorkshopREF) | 5 | 8,408 / 120 m | 3,000,000 / 3,000 |
  | FO4 data: REFR 01D0E2 (StarlightDriveinWorkshopRef) | 5 | 6,667 / 95 m | 1,500,000 / 1,500 |
  | FO4 data: REFR 066EB6 (CastleWorkshopRef) | 4 | 6,230 / 89 m | 1,000,000 / 1,600 |
  | FO4 data: REFR 06F5C5 (AbernathyFarmWorkshop) | 1 | 5,475 / 78 m | 2,000,000 / 2,000 |
  | FO4 data: REFR 054BAE (RedRocketWorkshopREF) | 4 | 4,482 / 64 m | 1,000,000 / 1,000 |
  | FO4 data: REFR 1654D5 (SunshineTidingsWorkshopREF) | 9 | 4,396 / 63 m | 1,250,000 / 1,250 |
  | FO4 data: REFR 168945 (POICoastalCottageWorkshopRef) | 3 | 4,302 / 61 m (median) | 1,000,000 / 1,000 |
  | FO4 data: REFR 09B1AC (Farm01WorkshopRef) | 3 | 3,392 / 48 m | 1,000,000 / 1,000 |
  | FO4 data: REFR 0E0505 (CovenantWorkshopRef) | 4 | 3,162 / 45 m | 1,000,000 / 1,000 |
  | FO4 data: REFR 1654CF (JamaicaPlainWorkshopREF) | 3 | 2,815 / 40 m | 500,000 / 500 |
  | FO4 data: REFR 1F0711 (FensRaiderCampWorkshopRef) | 3 | 2,614 / 37 m (smallest) | 1,000,000 / 1,000 |

  The interior bench (FO4 data: REFR 141DF5) has no build-area primitive and 1,000,000 / 1,000. Unit: 1 m = 70 units
  as in Skyrim. "Reach" is our measure (a circle that holds every primitive); FO4's real areas are boxes, often
  L-shaped unions, so the true area is smaller than the circle.

## 8. Settlement stats
- Food, Water, Power, Defense, Beds, Happiness, computed from placed objects and settlers; low ratings raise the
  chance of an attack and lower happiness. [doc]

## What Skyrim cannot match (and what Hearthward does instead)
- **Connect points:** vanilla Skyrim meshes have no workshop snap points. Hearthward snaps by bounding boxes (edge
  snap, grid snap, surface rest) in src/ArrangeLive.inl.
- **Triangle/draw budget:** Skyrim has no per-object triangle or draw-call counters exposed. Since 0.35.1 Hearthward
  shows a **size bar** of pieces in the circle against a budget that scales with the circle like FO4's per-settlement
  budgets do (fWorkshopBudgetPerM 5 pieces per metre of radius [ours]: 60 at a fresh camp, 300 at a Keep). It is shown,
  never refused (W2 may weight pieces by size).
- **Box-shaped build areas:** FO4's areas are unions of box primitives. Hearthward keeps one circle around the camp or
  base centre (a base cannot span more than 2x2 cells, so the Keep stops at 60 m).
- **Outline shader:** Skyrim has no workshop outline pass; Hearthward uses effect shaders on the piece (edge glow) in
  green or red (iArrangeShaderOk/Bad).
- **Workshop camera:** there is no dedicated workshop camera; Hearthward switches to third person and back on exit.
- **Power and wiring, supply lines, settler assignment:** no equivalent; not planned.
- **Connected-structure grab (hold E):** planned later (milestone 3), by bounding-box adjacency.
- **The menu itself:** drawn with SKSE Menu Framework's HUD layer (needed for the workshop menu); without it the
  workshop falls back to notifications.

## Hearthward workshop: rules (Alex, 5 December 2026)
- The **Builder Workbench is the workshop.** E on it opens its storage (Transfer). Everything stored there is used to
  build; your pack is a fallback (bWorkshopUsePack). Scrap refunds go into it.
- The **build circle** is centred on the camp's centre (a base: the base's centre), never smaller than the camp's
  levelled ground plus 2 m. Radius by camp rank and base stage (Sites::BuildAreaAt):

  | Step | 0.35.0 | 0.35.1 [ours, scaled from FO4 data] |
  |---|---|---|
  | Camp (Camp Kit) | 10 m | 12 m |
  | Camp rank I | 12 m | 15 m |
  | Camp rank II | 14 m | 18 m |
  | Camp rank III | 18 m | 22 m |
  | Camp rank IV | 20 m | 26 m |
  | Camp rank V | 22 m | 30 m |
  | Base: Hearth | 25 m | 35 m (about FO4's smallest, 37 m) |
  | Base: Hall | 35 m | 42 m |
  | Base: Wings | 45 m | 50 m |
  | Base: Walls | 55 m | 56 m |
  | Base: Keep | 60 m | 60 m (FO4's median is 61 m; 60 m is the 2x2-cell limit of a base) |

  A camp stays smaller than any FO4 settlement (half the FO4 median at rank V); a founded base grows into FO4's
  common range of 37-70 m.

  Nothing is placed, set down or dropped outside it: the held piece goes red and cannot be confirmed.
- **Pack and redeploy:** packing the camp remembers every built piece in the circle (spot and turn relative to the
  camp) and moves container contents into the workbench storage. Pitching the camp again puts them back in the same
  layout. Founded bases stay where they are.

- **Menu order (0.35.1):** the top row follows FO4's order (FO4 data: FLST WorkshopMenuMain), mapped onto
  Hearthward's folders: Structures (Build), Furniture, Storage (FO4 nests containers under Furniture), Decor, Trophies
  (FO4 nests mounted creatures and display cases under Decor), Lighting (Power), Crafting, Lair (Special), Other.
  The second row stays the catalog category (Foundations, Walls and gates, Lights I...), the third the pieces.

## Hearthward controls (W1, 0.35.0; unchanged in 0.35.1)
| Action | Fallout 4 (PC) | Hearthward |
|---|---|---|
| Enter | hold V in the build area / workbench | hold V (iWorkshopKey, fWorkshopHoldSeconds 0.5) in the build circle, or E on a Builder Workbench (sneak + E: the bench's own crafting recipes) |
| Leave | V / Tab at the top / Esc | tap V, Tab at the top row, Esc; 5 s outside the circle (fWorkshopLeaveSeconds) |
| Menu | arrows, wheel, E/Enter, Tab | the same; left click picks, right click goes back |
| Build | E on a tile | E on a tile: a stored copy first (free), else materials from the workbench storage, then the pack; paid when set down |
| Move | E on a highlighted object | E on a highlighted piece (G still works) |
| Turn | hold LMB / RMB | hold LMB / RMB (fWorkshopTurnRate 120 deg/s, Shift a quarter) |
| Distance | wheel | wheel (Alt+wheel and Page Up/Down: height, as before) |
| Place / cancel | E / Tab | E / Tab |
| Store | R | R (into the stash: shown as "x N" on its tile) |
| Scrap | R + confirm | X, then E to confirm (full materials into the workbench storage) |
| Transfer | E on the workbench | T in the workshop (the workbench storage's container menu) |

## Milestones
| Milestone | Version | Fallout 4 features |
|---|---|---|
| W1 | 0.35.0 | Hold V / workbench to enter, tap V or Tab to exit, 5 s leave timeout; third-person view; top three-level menu (categories, sub-categories, tiles) with components and counts from workbench storage + pack, stored copies, locks; held piece green/red via the existing live placement; E place, LMB/RMB-hold rotate, wheel distance; aim highlight with E Move, R Store, R then E Scrap (full refund to the workbench); workbench = storage (Transfer); build circle by rank, strict; pack remembers the circle and contents, pitching redeploys; the crafting-menu building flow and the placement menus removed |
| W1.1 | 0.35.1 | FO4 data pass: radii rescaled from measured build areas, top row in FO4's order, size bar (shown only) |
| W2 | 0.36.0 | Size bar weighted by piece size, settlement stats panel (beds, food, drink, defense, happiness) feeding residents and raids, the circle drawn as a ring of markers, scrapping safe world clutter in the circle, junk and misc items scrapped into materials, redeploy fallback (a piece that cannot fit is stashed) |
| W3 | 0.37.0 | Grab connected pieces (hold E), floor/wall/foundation snapping by edges and grid closer to connect points, crafting stations in the circle drawing from the workbench storage (moved into your pack while the station's menu is open and back after) |
