# Fallout 4 workshop: behavior spec and the Hearthward workshop plan

Status: written for 0.35.0 (December 2026). Clean room. Nothing here is decompiled or copied from Fallout 4: no
Bethesda code, scripts, data or assets went into Hearthward. Fallout 4 is **not installed** on the development machine,
so no game data (GMSTs, keywords, snap or budget values) could be read; every value below comes from public
documentation and is marked **[doc]** when a public page states it, **[obs]** when it is the commonly reported in-game
behavior (wikis, forum threads, videos), or **[ours]** when Hearthward picks a value because no public number exists.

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
- Top of the screen, three levels: **category row** (Structures, Furniture, Decorations, Power, Defense, Resources,
  Stores, Crafting, Special), a **sub-category row** (for Structures: Wood, Metal, Concrete, Floors, Walls...), and the
  **item row** of tiles. [obs]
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
  maximums are 349 and 34B. Common defaults: **3,000,000 triangles and 3,000 draws**. [doc]
- The size bar shows the larger of the two fractions; building is refused when either is full. [doc]
- Scrapping or storing frees the budget. [doc]

## 7. Build area
- Each settlement has a fixed build area (a linked bound around the workbench), drawn as a border while in workshop
  mode. Objects cannot be placed or moved outside it. [doc]

## 8. Settlement stats
- Food, Water, Power, Defense, Beds, Happiness, computed from placed objects and settlers; low ratings raise the
  chance of an attack and lower happiness. [doc]

## What Skyrim cannot match (and what Hearthward does instead)
- **Connect points:** vanilla Skyrim meshes have no workshop snap points. Hearthward snaps by bounding boxes (edge
  snap, grid snap, surface rest) in src/ArrangeLive.inl.
- **Triangle/draw budget:** Skyrim has no per-object triangle or draw-call counters exposed. Hearthward budgets by a
  per-piece size (from its bounds, 1-6 points) against a budget that grows with camp rank and base stage.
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

  | Step | Radius |
  |---|---|
  | Camp (Camp Kit) | 10 m |
  | Camp rank I | 12 m |
  | Camp rank II | 14 m |
  | Camp rank III | 18 m |
  | Camp rank IV | 20 m |
  | Camp rank V | 22 m |
  | Base: Hearth | 25 m |
  | Base: Hall | 35 m |
  | Base: Wings | 45 m |
  | Base: Walls | 55 m |
  | Base: Keep | 60 m |

  Nothing is placed, set down or dropped outside it: the held piece goes red and cannot be confirmed.
- **Pack and redeploy:** packing the camp remembers every built piece in the circle (spot and turn relative to the
  camp) and moves container contents into the workbench storage. Pitching the camp again puts them back in the same
  layout. Founded bases stay where they are.

## Hearthward controls (W1, 0.35.0)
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
| W2 | 0.36.0 | Size bar (piece-size budget), settlement stats panel (beds, food, drink, defense, happiness) feeding residents and raids, the circle drawn as a ring of markers, scrapping safe world clutter in the circle, junk and misc items scrapped into materials, redeploy fallback (a piece that cannot fit is stashed) |
| W3 | 0.37.0 | Grab connected pieces (hold E), floor/wall/foundation snapping by edges and grid closer to connect points, crafting stations in the circle drawing from the workbench storage (moved into your pack while the station's menu is open and back after) |
