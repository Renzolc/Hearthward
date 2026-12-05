# House interiors (plan only — not in 0.33.1)

**Decision (Dec 5, 2026):** houses will have interior cells. This document is the design and implementation
plan. **Do not implement it in the current version.** Exterior camp and base building, family move-in, and
style-to-add-on conversion ship first. Interiors follow in a later sequence of versions once the exterior
house gate is in play.

## 1. What an interior is

A founded base whose house is complete (a hall as the roofed shell, walls on every side, a door, and beds —
see 0.33.1's move-in rule) should, later, open into a private interior cell: a real room you can walk, sleep,
and furnish, not only an exterior shell. The exterior door (the gate-role piece, later a dedicated door piece)
teleports you in; an interior door teleports you back out to that same door's threshold.

Beds that count for spouse and children should, once interiors exist, be the beds placed *inside* the cell
(with a fallback to exterior beds until the player has furnished the interior). Followers can keep using
exterior or interior beds; that is a later call.

## 2. Shell strategy: a few prebuilt empties, not one modular cell

**Use a small set of prebuilt empty interior shells**, in a few sizes, not a single modular cell whose walls
are placed at runtime.

Reasons:

- Navmesh, room bounds, portals and lighting boxes are reliable when authored once per shell. A runtime-modular
  cell (walls snapped into a blank CELL) would need generated or patched navmesh, room bounds and portals for
  every unique layout, which is several versions of work and easy to get wrong in SKSE.
- Exterior building already lets the player compose the *outside*. The interior can be a chosen shell whose
  *furnishings* are player-placed (the same catalog: beds, tables, lights, stations, add-ons). That matches
  "every part is yours to customize" without inventing a second construction kit for walls.
- A few sizes cover the house stages we already have: a small hall (Hall), a winged house (Wings), a larger
  house (Walls / Keep). Three shells, maybe four if a keep tower needs its own floor, are enough.

Each shell is an empty interior CELL in Renzo-Hearthward.esp (or a small cluster of cells if a later keep needs
an upper floor), with:

- a navmesh covering the floor;
- a default lighting template and a few unreserved room-bound boxes so added lights do not leak;
- a door marker (XMarkerHeading) for arrival;
- no pre-placed furniture of the player's (an unlit hearth or a default lantern is acceptable).

The player picks a shell size when the house first qualifies (or the game picks from the current base stage).
Changing size later is a migrate-furnishings problem (see §6).

A fully modular "place every interior wall" cell remains a possible *later* expansion, after the prebuilt
shells have shipped and saves already have furnishings to move. It is not the first interior milestone.

## 3. The door pair and a moving marker

- The exterior door (first: the base's gate-role piece; later a dedicated door furniture piece) has an activate
  hook. Activating it (or a prompt on it) teleports the player to the interior arrival marker.
- The interior door (a persistent REFR in the shell cell) teleports the player back to a marker just outside
  the exterior door, facing away from the house, at the door piece's current world position and heading.
- **The exterior marker must move with the door piece.** If the player rearranges the gate/door, or the base
  is packed and refounded elsewhere, both the arrival-out marker and the linked door's destination are
  updated to the piece's new transform (on set-down, on pack, on found, on load). Do not leave a stale
  teleport into empty ground or a previous campsite.
- If the door piece is stored or scrapped, the interior stays saved but cannot be entered until a door is
  placed again. The exit still works (drop the player at the base center if no door exists).
- Fast travel / map: the base location already exists for founded homes; interiors do not need their own map
  marker. Leaving the cell always returns to the current door.

Implementation sketch: a persistent XMarkerHeading in the holding cell or at the base, moved with the door
piece; an activate hook on the door / gate form (or a small ACTI overlay); `MoveTo` the interior marker;
on the way out, `MoveTo` the (updated) exterior marker. Same pattern as other SKSE door pairs; no compile-time
linked door records that would freeze a world position into the esp.

## 4. Furnishings saved per base; several saved bases

Interior placed pieces use the same arrange / stash system (`HWA1`, catalog pieces, kit recipes). Each base
has its own interior stash and standing-piece list, keyed by base instance id (the same id already used for
exterior ownership).

- A player with more than one saved base has more than one interior: entering door A always loads base A's
  shell and furnishings, never base B's.
- Packing up or abandoning a base: prompt to store interior furnishings into that base's stash (or the
  shared stash, clearly labelled). Do not delete them. Founding a new house at a new spot can restore the
  stash into the new shell (or a size-compatible one).
- The co-save record should be a new chunk (for example `HWH1`) or an extension of the base record, versioned
  so older saves load with empty interiors and no loss of exterior data.

## 5. Navmesh, lighting, room bounds

- **Navmesh:** authored in each shell. Residents who live in the house should sandbox and sleep on that mesh
  once move-in is pointed at interior beds (a later version, after the shells exist). Do not try to regenerate
  a navmesh at runtime for the first interiors milestone. If a later modular-wall expansion happens, use the
  existing runtime navmesh work only if it already covers interior cells safely; otherwise keep prebuilt meshes.
- **Lighting:** a default template per shell (warm hall, cooler stone, etc.). Player-placed lights from the
  catalog work as they do outside. Keep room bounds in the shell so a light in the hall does not flood the
  wings. Extra lights the player adds should stay inside their room bound; if that proves unreliable, document
  it and prefer fewer, larger rooms in the first shells.
- **Room bounds and portals:** author them with the shells. Test with the door closed/open and with the
  player standing at the threshold. Sky cells / windows are optional decoration, not required for milestone 1.

## 6. Beds and the family gate (later)

0.33.1's fully-built-house rule counts the **exterior** hall / walls / door and the existing `bedWanted`
slots (double bed for a spouse, child beds for children). That stays until interiors ship.

Once interiors exist:

- Prefer interior beds for the resident gate and for where spouse and children actually sleep.
- If the interior has no beds yet, keep accepting qualifying exterior beds so nobody is evicted and a new
  move-in is not blocked the moment the cell is added.
- Do not evict anyone already living at the base when interiors are introduced.

## 7. Save compatibility

- Old saves (no interior record): on first load of a version that has shells, no cell is created until the
  house qualifies and the player opens the door (or opts in). Exterior state is unchanged. Family already
  living there stays.
- New record version must load on older co-saves (missing chunk = empty interior).
- ESL flag only; new CELL / REFR / XMarker ids from the free pool, recorded in the usual id maps. New
  interior cells do not add masters.
- Door-piece form can stay a vanilla or existing Hearthward form for the first hook; a dedicated door can
  come in a later version without invalidating the marker move.

## 8. Estimated versions

This is a sequence, not one drop:

| Version | Work | Ships? |
|---|---|---|
| 0.33.1 (current) | Plan only. Exterior house gate for spouse and children. | Plan in this file. |
| Next (shells + door) | Three empty shells in the esp, door activate hook, moving exterior marker, enter/exit, empty furnishings list in the co-save. No resident AI change. | Yes, a playable empty room. |
| Next + 1 | Place / arrange / stash interior catalog pieces, saved per base, several bases. Lights in the shells. | Yes. |
| Next + 2 | Point resident beds and sandbox at the interior when beds exist; keep the eviction-safe fallback. Hunt / sleep blessings that should work "at home" also apply inside the cell. | Yes. |
| Later, optional | A fourth keep shell or upper floor; dedicated door pieces; a modular interior-wall experiment only if the prebuilt shells prove too tight. | Optional. |

Estimate: **three versions** to a house you can enter, furnish, and have family sleep in; a fourth if a keep
floor or dedicated doors are wanted. Modular interior walls are **not** in that count.

## 9. Risks

- Teleporting to a marker that was not moved with the door (the main bug to test: move the door, enter, exit,
  pack up, found elsewhere, enter again).
- Navmesh or room-bound mistakes in a shell (test followers and children walking to beds).
- Stash keyed wrong across two bases (furnishings appearing in the other house).
- Dawnguard / lighting-template oddities: prefer vanilla lighting templates already in Skyrim.esm.

## 10. Out of scope for the first interior drop

- Rendering the exterior interior-walls from the inside (no 3D cutaway of the player's exterior layout).
- Multi-floor keeps, basements, and player-built interior walls.
- Shops or staff interiors.
- Changing how raids work on the exterior (raid-on-a-family-base already follows from residents living there).
