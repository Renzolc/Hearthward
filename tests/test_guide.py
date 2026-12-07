#!/usr/bin/env python3
"""0.37.2: the furniture tiers, the Noble gate and the Camper's Guide agree with the catalog and each other."""
import json, re, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'esp'))
import guide_data as G
import build_menu_records as M

src = (ROOT / 'src' / 'CatalogDefs.inl').read_text()
pieces = {}
for m in re.finditer(r'Piece\{ 0x([0-9A-Fa-f]+), "([^"]+)", (\d+), \{ (.*?) \}, \{', src):
    cost = [(int(a, 16), int(b)) for a, b in re.findall(r'Cost\{ 0x([0-9A-Fa-f]+), (\d+) \}', m.group(4))]
    pieces[m.group(2)] = (int(m.group(1), 16), int(m.group(3)), cost)
fails = []

def value(label):
    return sum(M.MATS.get(i, (5, 1.0))[0] * n for i, n in pieces[label][2])

for fam, labs in G.TIERS.items():
    for l in labs:
        if l not in pieces:
            fails.append(f'{fam}: {l} is not a catalog piece')
    if all(l in pieces for l in labs):
        v = [value(l) for l in labs]
        if not all(v[i] < v[i + 1] for i in range(3)):
            fails.append(f'{fam}: a higher tier must cost more: {v}')
        for t, l in enumerate(labs):
            if M.TIER_OF.get(l) != t:
                fails.append(f'{l}: tier {M.TIER_OF.get(l)} != {t}')
for l in G.EXTRA_COMMON:
    if l not in pieces:
        fails.append(f'{l} is not a catalog piece')
noble = [labs[3] for labs in G.TIERS.values()]
for l in noble:
    if M.GATE_OF.get(l) != 'noble':
        fails.append(f'{l} must be gated by noble')
if [l for l, k in M.GATE_OF.items() if k == 'noble'] and set(l for l, k in M.GATE_OF.items() if k == 'noble') != set(noble):
    fails.append('the noble gate holds more than the Noble tier')
# bed ids match src/FurnTiers.h
h = (ROOT / 'src' / 'FurnTiers.h').read_text()
for lab, t in zip(G.TIERS['beds'], range(4)):
    if f'{{ 0x{pieces[lab][0]:06X}, {t} }}' not in h:
        fails.append(f'FurnTiers.h kBeds lacks {lab} {pieces[lab][0]:06X} tier {t}')
# the guide
ctx = {'folder_names': M.FOLDER_NAMES, 'foundations': M.FOUNDATIONS, 'gates': M.GATES, 'gate_of': M.GATE_OF, 'ward_colours': M.WARD_COLOURS,
       'noble_did': M.GATES['noble'][4], 'found_sizes': [20, 28, 40]}
pg = G.pages(ctx)
if not 8 <= len(pg) <= 16:
    fails.append(f'{len(pg)} pages')
text = '\n[pagebreak]\n'.join(pg)
for need in ['Set up Camp', 'Foundations', 'Rough', 'Common', 'Fine', 'Noble', 'Well Rested', 'Backspace', 'Unlockables']:
    if need not in text:
        fails.append(f'the guide never says {need!r}')
for l in noble:
    if l not in text:
        fails.append(f'the guide lacks {l}')
if len(text.encode()) > 60000:
    fails.append('the guide is too long for one subrecord')
print('guide: %d pages, %d chars' % (len(pg), len(text)))
if fails:
    print('FAIL:\n  ' + '\n  '.join(fails))
    sys.exit(1)
print('guide: ok')
