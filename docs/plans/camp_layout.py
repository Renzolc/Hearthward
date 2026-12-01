#!/usr/bin/env python3
"""Hunter's Camp compact layout — source of truth for diagrams and BundleLayouts.h coordinates.

Units: 70 = 1 metre. +Y is the back of the camp (away from the caster), +X is the caster's right,
z is height above the levelled ground, yaw is degrees (0 faces +Y after the camp heading is applied
the same way existing camps do).

Baseline footprint (piece origins): about 6.1 x 5.8 m, visual with extents about 7.5 x 7.0 m.
Later tiers grow modestly, mostly upward or against the shelter wall; archery row and lodge push
the visual footprint to about 10 x 8.5 m (still under 10 x 9).
"""
from __future__ import annotations
import json, math
from pathlib import Path
import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch, Rectangle, Circle, FancyArrowPatch, Polygon
from matplotlib.lines import Line2D

OUT = Path(__file__).resolve().parent
U = 70.0  # units per metre

# Approximate axis-aligned half-extents (units) for drawing only (not used by the DLL).
SIZE = {
    "lean-to": (110, 90), "lodge": (160, 120), "bedroll": (40, 80), "pelt": (50, 40),
    "fire": (45, 45), "pot": (25, 25), "spit": (30, 40), "stump": (30, 30),
    "tanning": (55, 70), "wood-s": (40, 30), "wood-m": (55, 40), "drying": (50, 90),
    "chop": (35, 25), "skull": (25, 20), "target": (30, 25), "kit": (25, 30),
    "board": (70, 20), "chest": (40, 30), "barrel": (25, 25), "lantern": (12, 12),
    "den": (45, 50), "table": (50, 35), "smoke": (45, 70), "scaffold": (50, 50),
    "rack": (20, 40), "plaque": (25, 10), "head": (25, 15), "hay": (35, 30),
    "post": (10, 10), "antler": (30, 20),
}

# (id, label, plugin, form_hex, x, y, z, yaw, scale, role, group, half_w, half_h, notes)
# group: "core" | "bed1" | "bed2" | "hide-lodge" | "hide-range" | "u0".."u5"
# hide-lodge: shown only when lodge is NOT built; hide-range when range is NOT built.

PIECES = [
    # ----- Baseline / Rank 0 (core) -----
    ("lean_cf", "Hide lean-to", "Campfire.esm", "000A91", 0, 185, 0, 180, 1.0, "hide-lodge", "core", "lean-to"),
    ("lean_st", "Stockade lean-to (fallback)", "Skyrim.esm", "054623", 0, 185, 90, 180, 1.0, "hide-lodge-alt", "core", "lean-to"),
    ("pelt_bed", "Bear pelt (bed)", "Skyrim.esm", "05C016", 0, 200, 1, 180, 0.75, "core", "core", "pelt"),
    ("bed", "Bedroll", "Skyrim.esm", "036ED3", 0, 205, 3, 180, 1.0, "core", "core", "bedroll"),
    ("fire", "Campfire", "Skyrim.esm", "035F4C", 10, -70, 0, 0, 0.60, "core", "core", "fire"),
    ("embers", "Fire embers (no Campfire)", "Skyrim.esm", "0CD824", 10, -70, 10, 0, 0.60, "core-alt-fire", "core", "fire"),
    ("pot", "Cook pot", "Skyrim.esm", "1010B3", 10, -108, -4, 0, 1.0, "core", "core", "pot"),
    ("spit", "Cooking spit", "Skyrim.esm", "1018E3", 10, -70, 0, 0, 1.0, "core", "core", "spit"),
    ("stump", "Stump seat", "Skyrim.esm", "0B7889", 120, -140, 0, 30, 0.50, "core", "core", "stump"),
    ("tan", "Tanning rack", "Skyrim.esm", "0727A1", -200, 30, 0, 70, 1.0, "core", "core", "tanning"),
    ("wood_s", "Small woodpile", "Skyrim.esm", "0185B6", -210, -80, 0, 120, 1.0, "core", "core", "wood-s"),
    ("dry", "Drying rack", "Renzo-Hearthward.esp", "000E14", 200, 20, -12, 270, 0.65, "core", "core", "drying"),
    ("pelt_dry", "Pelt on rack", "Skyrim.esm", "05C035", 200, 20, 70, 0, 0.50, "core", "core", "pelt"),
    ("wood_m", "Medium woodpile", "Skyrim.esm", "0185B5", 175, 150, 0, 195, 0.85, "core", "core", "wood-m"),
    ("chop", "Chopping block", "Skyrim.esm", "02F590", 145, 105, 0, 25, 1.0, "core", "core", "chop"),
    ("skull", "Deer skull", "Skyrim.esm", "073CC2", -145, 145, 0, 35, 1.0, "core", "core", "skull"),
    ("tgt_tri", "Archery tripod", "Skyrim.esm", "066AF4", 215, 170, 0, 240, 1.0, "hide-range", "core", "target"),
    ("tgt", "Archery target", "Skyrim.esm", "066AF6", 215, 170, 0, 240, 1.0, "hide-range", "core", "target"),
    ("kit", "Camp kit", "Renzo-Hearthward.esp", "000E10", -70, -195, 0, 340, 1.0, "core", "core", "kit"),
    ("fbed1", "Follower bedroll 1", "Skyrim.esm", "036ED3", -195, -155, 3, 50, 1.0, "bed1", "core", "bedroll"),
    ("fbed2", "Follower bedroll 2", "Skyrim.esm", "036ED3", 195, -155, 3, 310, 1.0, "bed2", "core", "bedroll"),

    # ----- Tier 0: Trophy Board -----
    ("board", "Trophy Board", "Renzo-Hearthward.esp", "000E64", -85, 150, 0, 200, 1.0, "u0", "u0", "board"),

    # ----- Tier I -----
    ("chest", "Hunter's Chest", "Renzo-Hearthward.esp", "000E66", -150, -200, 0, 10, 1.0, "u1-chest", "u1", "chest"),
    ("barrel", "Arrow barrel", "Skyrim.esm", "10C0E3", 95, -200, 0, 0, 1.0, "u1-arrows", "u1", "barrel"),
    ("crate_a", "Arrow crate", "Skyrim.esm", "07A603", 125, -200, 0, 15, 1.0, "u1-arrows", "u1", "chest"),
    ("lan1", "Lantern (lean-to)", "Skyrim.esm", "09151C", -55, 155, 90, 0, 1.0, "u1-lights", "u1", "lantern"),
    ("lan2", "Lantern (fire)", "Skyrim.esm", "09151C", 55, -95, 55, 0, 1.0, "u1-lights", "u1", "lantern"),
    ("den_hay", "Wolf den (hay)", "Skyrim.esm", "019B13", -120, 200, 0, 20, 0.80, "u1-den", "u1", "den"),
    ("den_pelt", "Wolf den (pelt)", "Skyrim.esm", "05C015", -120, 200, 1, 20, 0.70, "u1-den", "u1", "pelt"),

    # ----- Tier II -----
    ("fletch", "Fletching bench", "Renzo-Hearthward.esp", "000E67", -200, -45, 0, 70, 1.0, "u2-fletch", "u2", "table"),
    ("smoke", "Smoking rack", "Skyrim.esm", "0A56FD", 205, 95, -8, 270, 0.60, "u2-smoke", "u2", "smoke"),
    ("tan2", "Second tanning rack", "Skyrim.esm", "0727A1", -200, 115, 0, 80, 1.0, "u2-tan", "u2", "tanning"),

    # ----- Tier III -----
    ("lodge_cf", "Lodge tent (large hide)", "Campfire.esm", "000AF3", 0, 180, 0, 180, 1.0, "u3-lodge", "u3", "lodge"),
    ("lodge_st", "Lodge tent fallback", "Skyrim.esm", "0800DE", 0, 180, 0, 180, 0.85, "u3-lodge-alt", "u3", "lodge"),
    ("fbed3", "Third follower bedroll", "Skyrim.esm", "036ED3", 90, 215, 3, 200, 1.0, "u3-lodge", "u3", "bedroll"),
    ("tgt2_tri", "Range tripod 1", "Skyrim.esm", "066AF4", 250, 40, 0, 270, 1.0, "u3-range", "u3", "target"),
    ("tgt2", "Range target 1", "Skyrim.esm", "066AF6", 250, 40, 0, 270, 1.0, "u3-range", "u3", "target"),
    ("tgt3_tri", "Range tripod 2", "Skyrim.esm", "066AF4", 250, 110, 0, 270, 1.0, "u3-range", "u3", "target"),
    ("tgt3", "Range target 2", "Skyrim.esm", "066AF6", 250, 110, 0, 270, 1.0, "u3-range", "u3", "target"),
    ("tgt4_tri", "Range tripod 3", "Skyrim.esm", "066AF4", 250, 180, 0, 270, 1.0, "u3-range", "u3", "target"),
    ("tgt4", "Range target 3", "Skyrim.esm", "066AF6", 250, 180, 0, 270, 1.0, "u3-range", "u3", "target"),
    ("ring", "Stone fire ring", "Skyrim.esm", "02FDB2", 10, -70, 0, 0, 0.55, "u3-spit", "u3", "fire"),

    # ----- Tier IV -----
    ("post_a", "Lookout post A", "Skyrim.esm", "1083D7", 215, 215, 0, 0, 1.0, "u4-look", "u4", "post"),
    ("post_b", "Lookout post B", "Skyrim.esm", "1083D7", 250, 215, 0, 0, 1.0, "u4-look", "u4", "post"),
    ("post_c", "Lookout post C", "Skyrim.esm", "1083D7", 215, 245, 0, 0, 1.0, "u4-look", "u4", "post"),
    ("post_d", "Lookout post D", "Skyrim.esm", "1083D7", 250, 245, 0, 0, 1.0, "u4-look", "u4", "post"),
    ("plat", "Lookout platform", "Skyrim.esm", "0F6307", 232, 230, 140, 0, 0.55, "u4-look", "u4", "scaffold"),
    ("bowrack", "Bow rack", "Renzo-Hearthward.esp", "000E69", 80, 145, 0, 180, 1.0, "u4-rack", "u4", "rack"),
    ("plaque", "Sabre-cat plaque", "Skyrim.esm", "0D928D", 55, 155, 90, 180, 1.0, "u4-plaque", "u4", "plaque"),
    ("kennel", "Kennel hay", "Skyrim.esm", "05B198", 200, 215, 0, 30, 0.70, "u4-kennel", "u4", "hay"),

    # ----- Tier V -----
    ("head_w", "Mounted wolf", "Skyrim.esm", "0D9288", -70, 155, 100, 180, 1.0, "u5-wall", "u5", "head"),
    ("head_b", "Mounted bear", "Skyrim.esm", "0D9282", 0, 155, 115, 180, 1.0, "u5-wall", "u5", "head"),
    ("head_e", "Mounted elk", "Skyrim.esm", "0DD9E0", 70, 155, 100, 180, 1.0, "u5-wall", "u5", "head"),
    ("cot", "Apprentice cot", "Skyrim.esm", "036ED3", -155, 215, 3, 200, 1.0, "u5-cot", "u5", "bedroll"),
    ("antler", "Antler ridge", "Skyrim.esm", "073CC2", 0, 180, 200, 0, 1.15, "u5-crown", "u5", "antler"),
    ("banner", "Banner post", "Skyrim.esm", "1083D7", -40, 155, 0, 0, 1.0, "u5-crown", "u5", "post"),
]

# Upgrade bit -> group names that require it (and recipe label)
BITS = [
    (0, "Trophy Board", ["u0"]),
    (1, "Hunter's Chest", ["u1-chest"]),
    (2, "Arrow barrel", ["u1-arrows"]),
    (3, "Lanterns", ["u1-lights"]),
    (4, "Wolf den", ["u1-den"]),
    (5, "Fletching bench", ["u2-fletch"]),
    (6, "Smoking rack", ["u2-smoke"]),
    (7, "Second tanning rack", ["u2-tan"]),
    (8, "Lodge tent", ["u3-lodge", "u3-lodge-alt"]),
    (9, "Archery range", ["u3-range"]),
    (10, "Roasting spit / fire ring", ["u3-spit"]),
    (11, "Lookout platform", ["u4-look"]),
    (12, "Bow rack", ["u4-rack"]),
    (13, "Sabre-cat plaque", ["u4-plaque"]),
    (14, "Kennel", ["u4-kennel"]),
    (15, "Great trophy wall", ["u5-wall"]),
    (16, "Apprentice cot", ["u5-cot"]),
    (17, "Antler ridge", ["u5-crown"]),
]

# Rank required to *build* each bit
RANK_FOR_BIT = {0: 0, 1: 1, 2: 1, 3: 1, 4: 1, 5: 2, 6: 2, 7: 2, 8: 3, 9: 3, 10: 3, 11: 4, 12: 4, 13: 4, 14: 4, 15: 5, 16: 5, 17: 5}

TIER_UNTIL = {
    0: {0},
    1: {0, 1, 2, 3, 4},
    2: {0, 1, 2, 3, 4, 5, 6, 7},
    3: set(range(0, 11)),
    4: set(range(0, 15)),
    5: set(range(0, 18)),
}

TITLES = {
    0: "Tier 0 — Bare Camp + Trophy Board",
    1: "Tier I — Tracker's Camp",
    2: "Tier II — Skinner's Yard",
    3: "Tier III — Hunter's Lodge",
    4: "Tier IV — Master Hunter's Camp",
    5: "Tier V — Great Hunt Lodge",
}

COLORS = {
    "core": "#6b5344",
    "u0": "#c4a35a",
    "u1": "#3d7a5a",
    "u2": "#2f6f8f",
    "u3": "#8a4b2b",
    "u4": "#5a4a8a",
    "u5": "#8a2f3a",
}

# Footprint rectangles drawn on each plan (metres converted in plot)
# baseline box (origins + typical extents)
BASE_BOX = (-245, -220, 490, 455)  # x, y, w, h in units  → 7.0 x 6.5 m
MAX_BOX = (-245, -220, 700, 630)   # 10.0 x 9.0 m, drawn as a dashed limit on later tiers


def groups_for_mask(mask: set[int]) -> set[str]:
    g = {"core", "bed1", "bed2"}
    for bit, _name, groups in BITS:
        if bit in mask:
            g.update(groups)
    return g


def visible(piece, mask: set[int]) -> bool:
    _id, _lab, _p, _f, _x, _y, _z, _yaw, _sc, role, group, _sz = piece
    if role in ("hide-lodge", "hide-lodge-alt") and 8 in mask:
        return False
    if role == "hide-range" and 9 in mask:
        return False
    if role in ("core", "core-alt", "core-alt-fire", "bed1", "bed2", "hide-lodge", "hide-lodge-alt", "hide-range"):
        if role in ("hide-lodge", "hide-lodge-alt"):
            return 8 not in mask
        if role == "hide-range":
            return 9 not in mask
        return True
    # upgrades
    for bit, _n, groups in BITS:
        if role in groups or group in groups or role == group:
            return bit in mask
    return group in groups_for_mask(mask)


def bbox_of(pieces):
    xs, ys = [], []
    for p in pieces:
        *_a, x, y, z, yaw, sc, role, group, sz = p
        hw, hh = SIZE[sz]
        xs += [x - hw, x + hw]
        ys += [y - hh, y + hh]
    return min(xs), max(xs), min(ys), max(ys)


def draw_tier(tier: int, path: Path):
    mask = TIER_UNTIL[tier]
    fig, ax = plt.subplots(figsize=(10.5, 9.2), dpi=140)
    fig.patch.set_facecolor("#f4efe6")
    ax.set_facecolor("#e8e0d0")

    # limit box (10 x 9 m) and baseline box (7 x 6.5 m)
    ax.add_patch(Rectangle((-245, -220), 700, 630, fill=False, ls="--", lw=1.0, ec="#9a8f7e", zorder=0, label="10×9 m limit"))
    ax.add_patch(Rectangle((-245, -220), 490, 455, fill=False, ls=":", lw=1.2, ec="#6b5344", zorder=0))
    ax.text(-240, -228, "baseline 7.0 × 6.5 m", fontsize=7, color="#6b5344", ha="left", va="top")
    if tier >= 3:
        ax.text(455, 415, "10 × 9 m limit", fontsize=7, color="#9a8f7e", ha="right", va="bottom")

    # compass / axes: +Y back, +X right, entrance at -Y
    ax.annotate("BACK  (+Y)", xy=(0, 430 if tier >= 3 else 280), ha="center", va="bottom", fontsize=8, color="#555")
    ax.annotate("ENTRANCE  (−Y)", xy=(0, -250), ha="center", va="top", fontsize=8, color="#555")
    ax.annotate("LEFT (−X)", xy=(-260, 0), ha="right", va="center", fontsize=8, color="#555", rotation=90)
    rx = 270 if tier < 3 else 470
    ax.annotate("RIGHT (+X)", xy=(rx, 0), ha="left", va="center", fontsize=8, color="#555", rotation=90)

    shown = []
    for p in PIECES:
        if not visible(p, mask):
            continue
        pid, lab, plug, fid, x, y, z, yaw, sc, role, group, sz = p
        # skip fallbacks in the diagram (same slot)
        if role in ("core-alt", "core-alt-fire", "u3-lodge-alt", "hide-lodge-alt"):
            continue
        shown.append(p)
        hw, hh = SIZE[sz]
        color = COLORS.get(group, COLORS["core"])
        if group == "core" and role in ("hide-lodge", "hide-range"):
            color = COLORS["core"]
        # rotate a simple rectangle by yaw for a hint of facing
        a = math.radians(yaw)
        # draw axis-aligned for readability (yaw is annotated)
        rect = FancyBboxPatch((x - hw, y - hh), 2 * hw, 2 * hh,
                              boxstyle="round,pad=2,rounding_size=8",
                              facecolor=color, edgecolor="white", linewidth=0.8,
                              alpha=0.90, zorder=3)
        ax.add_patch(rect)
        # facing tick
        fx, fy = x + math.sin(a) * max(hw, 18), y + math.cos(a) * max(hh, 18)
        ax.plot([x, fx], [y, fy], color="white", lw=1.0, zorder=4)
        short = lab.replace(" (fallback)", "").replace(" (no Campfire)", "")
        # shorter labels
        short = (short.replace("Follower bedroll ", "F. bed ")
                      .replace("Archery ", "")
                      .replace("Range ", "R")
                      .replace("tripod ", "tri ")
                      .replace("target ", "tgt ")
                      .replace("Stockade lean-to", "Lean-to")
                      .replace("Hide lean-to", "Lean-to")
                      .replace("Lodge tent (large hide)", "Lodge tent")
                      .replace("Lookout ", "L. ")
                      .replace("Mounted ", "")
                      .replace("Second tanning rack", "Tanning 2")
                      .replace("Trophy Board", "Trophy Bd")
                      .replace("Hunter's Chest", "Chest")
                      .replace("Fletching bench", "Fletching")
                      .replace("Smoking rack", "Smoker")
                      .replace("Chopping block", "Chopping")
                      .replace("Medium woodpile", "Wood")
                      .replace("Small woodpile", "Wood")
                      .replace("Pelt on rack", "Pelt")
                      .replace("Bear pelt (bed)", "Pelt")
                      .replace("Wolf den (hay)", "Den")
                      .replace("Wolf den (pelt)", "")
                      .replace("Lantern (lean-to)", "Lantern")
                      .replace("Lantern (fire)", "Lantern")
                      .replace("Arrow crate", "")
                      .replace("Stone fire ring", "Fire ring")
                      .replace("Sabre-cat plaque", "Plaque")
                      .replace("Apprentice cot", "Apprentice")
                      .replace("Antler ridge", "Antlers")
                      .replace("Banner post", "Banner")
                      .replace("Third follower bedroll", "F. bed 3")
                      .replace("Kennel hay", "Kennel"))
        if not short:
            continue
        fs = 5.5 if len(short) > 14 else 6.2
        ax.text(x, y, short, ha="center", va="center", fontsize=fs, color="white",
                weight="bold", zorder=5, clip_on=True)

    xmin, xmax, ymin, ymax = bbox_of(shown)
    span_x = (xmax - xmin) / U
    span_y = (ymax - ymin) / U

    ax.set_aspect("equal")
    pad = 40
    # frame
    ax.set_xlim(-300, 320 if tier < 3 else 520)
    ax.set_ylim(-280, 310 if tier < 4 else 470)
    # metres grid
    ax.set_xticks([i * U for i in range(-4, 8)])
    ax.set_yticks([i * U for i in range(-4, 8)])
    ax.set_xticklabels([f"{i} m" for i in range(-4, 8)], fontsize=7)
    ax.set_yticklabels([f"{i} m" for i in range(-4, 8)], fontsize=7)
    ax.grid(True, which="major", color="#d7cbb8", lw=0.6, zorder=0)
    ax.axhline(0, color="#cbbca6", lw=0.8)
    ax.axvline(0, color="#cbbca6", lw=0.8)
    ax.set_xlabel("camp-local X (right of the caster)", fontsize=8)
    ax.set_ylabel("camp-local Y (back of the camp)", fontsize=8)
    ax.set_title(f"Hunter's Camp  ·  {TITLES[tier]}\n"
                 f"Occupied about {span_x:.1f} × {span_y:.1f} m  ·  70 units = 1 m  ·  facing ticks show yaw",
                 fontsize=12, pad=10, color="#2c241c")

    # legend
    handles = [Line2D([0], [0], marker="s", color="w", markerfacecolor=COLORS["core"], markersize=9, label="Baseline (always)")]
    names = {0: "Tier 0 Trophy Board", 1: "Tier I", 2: "Tier II", 3: "Tier III", 4: "Tier IV", 5: "Tier V"}
    for t in range(0, tier + 1):
        handles.append(Line2D([0], [0], marker="s", color="w", markerfacecolor=COLORS[f"u{t}"], markersize=9, label=names[t]))
    ax.legend(handles=handles, loc="upper left", fontsize=7, framealpha=0.92)

    fig.tight_layout()
    fig.savefig(path, dpi=140)
    plt.close(fig)
    return path, span_x, span_y


def write_json():
    data = {
        "units_per_metre": 70,
        "axes": "+Y is the back of the camp, +X is the caster's right, origin at the levelled centre",
        "baseline_box_units": {"x": -245, "y": -220, "w": 490, "h": 455, "metres": [7.0, 6.5]},
        "limit_box_units": {"x": -245, "y": -220, "w": 700, "h": 630, "metres": [10.0, 9.0]},
        "bits": [{"bit": b, "name": n, "rank": RANK_FOR_BIT[b], "groups": g} for b, n, g in BITS],
        "pieces": [
            {"id": i, "label": lab, "plugin": p, "form": f, "x": x, "y": y, "z": z, "yaw": yaw,
             "scale": sc, "role": role, "group": g, "size": sz}
            for i, lab, p, f, x, y, z, yaw, sc, role, g, sz in PIECES
        ],
    }
    (OUT / "camp_layout.json").write_text(json.dumps(data, indent=2))


def write_header_snippet():
    """C++ constexpr fragment matching BundleLayouts::kHunter style, for the prototype."""
    lines = ["// Generated by layout/camp_layout.py — keep coordinates in sync with the tier plans.",
             "// Compact Hunter's Camp (baseline origins ~6.1 x 5.8 m; visual ~7.5 x 7.0 m)."]
    (OUT / "kHunter_snippet.txt").write_text("\n".join(lines) + "\n")


if __name__ == "__main__":
    write_json()
    write_header_snippet()
    rows = []
    for t in range(6):
        p, sx, sy = draw_tier(t, OUT / f"tier-{t}-plan.png")
        rows.append((t, p.name, sx, sy))
        print(f"wrote {p}  occupied ~{sx:.2f} x {sy:.2f} m")
    # combined contact sheet
    fig, axes = plt.subplots(2, 3, figsize=(15, 10.2), dpi=130)
    fig.patch.set_facecolor("#f4efe6")
    for t, ax in enumerate(axes.ravel()):
        img = plt.imread(OUT / f"tier-{t}-plan.png")
        ax.imshow(img)
        ax.axis("off")
        ax.set_title(TITLES[t], fontsize=9, color="#2c241c")
    fig.suptitle("Hunter's Camp — compact upgrade tiers (top-down, 70 units = 1 m)", fontsize=13, color="#2c241c")
    fig.tight_layout()
    sheet = OUT / "tiers-0-5-sheet.png"
    fig.savefig(sheet, dpi=130)
    plt.close(fig)
    print(f"wrote {sheet}")
