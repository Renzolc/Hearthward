#!/usr/bin/env python3
"""Check every vanilla layout piece against the real masters: the record exists in that master,
its EDID matches and it's a placeable bound object. Usage: verify_ids.py <Data dir>"""
import re, struct, sys, zlib
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent
D = Path(sys.argv[1])
rows = re.findall(r'\{ "([^"]+)", 0x([0-9A-F]{6}), [^}]*Role::(\w+), Opt::\w+, (?:true|false), "([^"]+)" \}', (ROOT / 'src/Layouts.h').read_text())
need = {}
for p, i, _, e in rows:
    if p != 'Renzo-Hearthward.esp':
        need.setdefault(p, {})[int(i, 16)] = e
# centre shrine choices (kDeities): any activator with that ID (names checked by hand; EDIDs not in the table)
for name, p, i in re.findall(r'\{ "[^"]+", "([^"]+)", "([^"]+)", 0x([0-9A-F]{6}), (?:true|false), ', (ROOT / 'src/Layouts.h').read_text()):
    need.setdefault(p, {}).setdefault(int(i, 16), None)
BOUND = {b'STAT', b'MSTT', b'FURN', b'ACTI', b'LIGH', b'CONT', b'MISC'}
bad = 0
for plug, ids in need.items():
    if not (D / plug).exists():
        print(f'MISSING plugin {plug}'); bad += 1; continue
    b = (D / plug).read_bytes(); found = {}
    # a plugin's own records carry its master count as the load-order byte
    nmast = 0; o = 24; hsz = struct.unpack_from('<I', b, 4)[0]
    while o < 24 + hsz:
        t = b[o:o+4]; n = struct.unpack_from('<H', b, o+4)[0]
        nmast += t == b'MAST'; o += 6 + n
    def walk(off, end):
        while off < end:
            if b[off:off+4] == b'GRUP':
                sz = struct.unpack_from('<I', b, off+4)[0]; walk(off+24, off+sz); off += sz; continue
            t = b[off:off+4]; sz, fl, fid = struct.unpack_from('<III', b, off+4)
            if fid >> 24 == nmast and fid & 0xFFFFFF in ids:
                d = b[off+24:off+24+sz]
                if fl & 0x40000: d = zlib.decompress(d[4:])
                found[fid & 0xFFFFFF] = (t, d[6:6+struct.unpack_from('<H', d, 4)[0]-1].decode('latin1') if d[:4] == b'EDID' else '')
            off += 24 + sz
    walk(24 + struct.unpack_from('<I', b, 4)[0], len(b))
    for i, e in sorted(ids.items()):
        t, ed = found.get(i, (None, None)); ok = t in BOUND and (e is None or ed == e) and (e is not None or t == b'ACTI'); bad += not ok
        print(f'{"OK " if ok else "BAD"} {plug} {i:06X} {t} {ed} (expected {e})')
print('BAD', bad); sys.exit(1 if bad else 0)
