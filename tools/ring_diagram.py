#!/usr/bin/env python3
# Hearthward 0.53.3 (0.53.4: outdoor pieces only): builds tests/test_ring_slot.cpp against src/RingSlotMath.h and draws the camp's outer ring, top-down, for each
# foundation size (docs/ring_layout.png). The fixed spots are src/Slots.inl's groups that are not on the ring (radii as
# src/Foundation.inl TotemPieceR; base structures, the ward bubble and the fire's pieces left out, as in the DLL).
# SPDX-License-Identifier: GPL-3.0-or-later
import json, math, os, re, subprocess, sys
from pathlib import Path
R = Path(__file__).resolve().parents[1]
SKIP = {'ward bubble', 'cooking', 'fire pit', 'well', 'hitching post', 'halls', 'fence', 'stakes', 'walls', 'gate', 'towers', 'keep'}
def piece_r(n):
    if n == 'halls': return 560
    if n == 'planters': return 170
    if n == 'lights': return 40
    if n in ('seats', 'decor', 'totem'): return 70
    if n in ('chopping block', 'training dummy'): return 60
    return 110
def groups():
    t = (R / 'src/Slots.inl').read_text()
    t = t[t.index('const std::vector<SlotGroup>& SlotGroups()'):]
    t = t[:t.index('    return g;')]
    out = []
    for m in re.finditer(r'^\s*\{ "([a-z \']+)", "[^"]*", \{[^}]*\}, (\{.*?\}|SlotRing\([^)]*\)) \},', t, re.M | re.S):
        spots = [tuple(float(v) for v in s.split(',')[:2]) for s in re.findall(r'\{ (-?\d+, -?\d+)(?:, -?\d+)? \}', m.group(2))]
        out.append((m.group(1), spots))
    return out
def ring_groups():
    h = (R / 'src/RingSlotMath.h').read_text()
    return re.findall(r'\{ "([a-z ]+)", (-?[\d.]+)f, ([\d.]+)f \}', h)
def main():
    ring = {g for g, _, _ in ring_groups()}
    gs = groups()
    fixed = [(x, y, piece_r(n), n) for n, sp in gs if n not in SKIP and n not in ring for x, y in sp]
    inc = R / 'tests/ring_fixed.inc'
    inc.write_text(''.join(f'    {{ {x:.0f}.0f, {y:.0f}.0f, {r:.0f}.0f }},  // {n}\n' for x, y, r, n in fixed))
    cxx = os.environ.get('CXX') or next((c for c in ('clang++', 'g++', '/usr/bin/clang++-19') if subprocess.run(['which', c], capture_output=True).returncode == 0), 'clang++-19')
    exe = '/tmp/hw_test_ring_slot'
    subprocess.run([cxx, '-std=c++20', '-O1', '-Wall', '-o', exe, str(R / 'tests/test_ring_slot.cpp')], check=True)
    p = subprocess.run([exe], capture_output=True, text=True)
    sys.stderr.write(p.stderr)
    data = json.loads(p.stdout)
    if len(sys.argv) > 1:
        draw(data, fixed, Path(sys.argv[1]))
    print(json.dumps(data, indent=1))
    return p.returncode
def draw(data, fixed, out):
    import matplotlib
    matplotlib.use('Agg')
    import matplotlib.pyplot as plt
    from matplotlib.patches import Circle, Rectangle, Polygon
    names = {'wayshrine': 'Camp wayshrine', 'missive board': 'Missive board', 'chopping block': 'Chopping block', 'woodpile': 'Firewood', 'drying rack': 'Drying rack',
             'tanning rack': 'Tanning rack', 'smelter': 'Smelter', 'anvil': 'Anvil', 'smithing workbench': 'Smithing bench', 'grindstone': 'Grindstone',
             'training dummy': 'Training dummy', 'weapon rack': 'Weapon rack', 'bow rack': 'Bow rack', 'fletching bench': 'Fletching bench'}
    fig, axs = plt.subplots(1, 3, figsize=(33, 11.5))
    for ax, d, title in zip(axs, data, ('Small foundation (6.2 m)', 'Medium foundation (9.9 m)', 'Large foundation (14.9 m)')):
        Rr = d['R']
        lim = Rr + 900
        ax.set_xlim(-lim, lim); ax.set_ylim(-lim, lim); ax.set_aspect('equal'); ax.axis('off')
        ax.set_title(title, fontsize=14, weight='bold')
        ax.add_patch(Circle((0, 0), Rr + 4, color='#c8b48a', ec='#6b5532', lw=2, zorder=1))
        ax.text(0, 0, 'FOUNDATION\n(tent, bedroll, fire,\nchest, workbench)', ha='center', va='center', fontsize=8, color='#4a3a20', zorder=5)
        side, foot = d['side'], d['foot']
        ax.add_patch(Rectangle((-side, -foot), 2 * side, foot - Rr + 10, color='#8a6d45', zorder=2))
        ax.text(0, -(foot + Rr) / 2, 'steps', ha='center', va='center', fontsize=7, color='white', zorder=6)
        a1, a2 = math.radians(180 - 32), math.radians(180 + 32)
        far = lim * 1.5
        ax.add_patch(Polygon([(0, 0), (far * math.sin(a1), far * math.cos(a1)), (far * math.sin(a2), far * math.cos(a2))], color='#9fd39f', alpha=0.25, zorder=0))
        ax.text(0, -lim + 120, 'approach kept clear (+/-32 deg)', ha='center', fontsize=8, color='#2f6b2f')
        for (x, y, r), lab in zip(d['stairPieces'], ('Well', 'Hitching post')):
            ax.add_patch(Circle((x, y), r, color='#7fa7c9', alpha=0.8, zorder=3)); ax.text(x, y, lab, ha='center', va='center', fontsize=7, zorder=6)
        tx, ty, tdeg = d['totem'][:3]
        # 0.53.10: the totem on the ground just north of the foundation, on its stepped round dais (285 across; upper step 190; the skulls on
        # the footing's ledge to the left, the candles and their glow to the right)
        ax.add_patch(Circle((tx, ty), 142.5, color='#8c8c84', ec='#4a4a44', lw=1.5, zorder=4))
        ax.add_patch(Circle((tx, ty), 95, color='#a3a39a', ec='#4a4a44', lw=1.0, zorder=4))
        ax.add_patch(Circle((tx, ty), 40, color='#b5462e', zorder=5))
        for dx, dy, c in ((-114, -10, '#e8dcc0'), (-106, 46, '#e8dcc0'), (114, -22, '#f2c14e'), (106, 40, '#f2c14e')):
            ax.add_patch(Circle((tx + dx, ty + dy), 16, color=c, ec='#555', lw=0.8, zorder=5))
        ax.add_patch(Circle((tx + 112, ty - 8), 70, color='#ffcf66', alpha=0.18, zorder=3))
        ax.annotate('', xy=(tx, ty - 170), xytext=(tx, ty - 45), arrowprops=dict(arrowstyle='->', color='#b5462e', lw=2), zorder=6)
        ax.text(tx, ty + 150, "Hunter's Totem on its dais\njust north of the foundation, %.0f deg, faces the centre" % tdeg, ha='center', va='bottom', fontsize=9.5, weight='bold', zorder=6)
        bx, by, bdeg = d['board']
        ax.add_patch(Rectangle((bx - 15, by - 96), 30, 192, color='#6b4a2b', zorder=4))
        ax.annotate('', xy=(bx + 130, by), xytext=(bx + 20, by), arrowprops=dict(arrowstyle='->', color='#6b4a2b', lw=2), zorder=6)
        ax.text(bx + 30, by - 120, "Missive Board\nwest edge, %.0f deg,\nfaces the centre" % bdeg, ha='left', va='top', fontsize=9, weight='bold', zorder=6)
        for x, y, r, n in fixed:
            if math.hypot(x, y) - r > Rr + 4 and math.hypot(x, y) < lim:
                ax.add_patch(Circle((x, y), r, color='#bbbbbb', alpha=0.5, zorder=2))
                ax.text(x, y, n, ha='center', va='center', fontsize=7.5, color='#444', zorder=3)
        for p in d['ring']:
            col = '#3f7d3f' if p['ok'] else '#d62728'
            ax.add_patch(Circle((p['x'], p['y']), p['half'], color=col, alpha=0.85, zorder=4))
            ax.text(p['x'], p['y'], '%s\n%.0f deg' % (names.get(p['g'], p['g']), p['deg']), ha='center', va='center', fontsize=8.5, color='white', zorder=6)
        ax.annotate('back', (0, lim - 80), ha='center', fontsize=9)
    fig.suptitle('Hearthward 0.53.10 camp: outer ring (outdoor ground pieces), the totem on the ground just north of the foundation, the Missive Board on the west edge (top-down, stairs at the bottom = 180; angles clockwise from the back = north = 0)', fontsize=15)
    fig.tight_layout(rect=(0, 0, 1, 0.95))
    fig.savefig(out, dpi=110)
if __name__ == '__main__':
    sys.exit(main())
