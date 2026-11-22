#!/usr/bin/env python3
"""Check every vanilla layout piece against the real masters: the record exists in that master,
its EDID matches and it's a placeable bound object. Usage: verify_ids.py <Data dir>"""
import re, struct, sys, zlib
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent
D = Path(sys.argv[1])
rows = re.findall(r'\{ "([^"]+)", 0x([0-9A-F]{6}), [^}]*Role::(\w+), "([^"]+)" \}', (ROOT / 'src/Layouts.h').read_text())
need = {}
for p, i, _, e in rows:
    if p != 'Renzo-Hearthward.esp':
        need.setdefault(p, {})[int(i, 16)] = e
BOUND = {b'STAT', b'MSTT', b'FURN', b'ACTI', b'LIGH', b'CONT', b'MISC'}
bad = 0
for plug, ids in need.items():
    b = (D / plug).read_bytes(); found = {}
    def walk(off, end):
        while off < end:
            if b[off:off+4] == b'GRUP':
                sz = struct.unpack_from('<I', b, off+4)[0]; walk(off+24, off+sz); off += sz; continue
            t = b[off:off+4]; sz, fl, fid = struct.unpack_from('<III', b, off+4)
            if fid >> 24 == 0 and fid & 0xFFFFFF in ids:
                d = b[off+24:off+24+sz]
                if fl & 0x40000: d = zlib.decompress(d[4:])
                found[fid & 0xFFFFFF] = (t, d[6:6+struct.unpack_from('<H', d, 4)[0]-1].decode('latin1') if d[:4] == b'EDID' else '')
            off += 24 + sz
    walk(24 + struct.unpack_from('<I', b, 4)[0], len(b))
    for i, e in sorted(ids.items()):
        t, ed = found.get(i, (None, None)); ok = t in BOUND and ed == e; bad += not ok
        print(f'{"OK " if ok else "BAD"} {plug} {i:06X} {t} {ed} (expected {e})')
print('BAD', bad); sys.exit(1 if bad else 0)
