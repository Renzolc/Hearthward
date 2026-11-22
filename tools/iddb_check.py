#!/usr/bin/env python3
"""Strict 1.7.104 Address Library check for Renzo-Hearthward.

1. PE check: SKSEPlugin_Version export, Address Library flag set, no fixed runtime list,
   no legacy SKSEPlugin_Query-only plugin.
2. ID check: every AE Address Library ID reachable from the CommonLibSSE-NG functions
   the plugin calls (tools/used_functions.txt) must exist in versionlib-1-7-104-0.bin.
usage: iddb_check.py <plugin.dll> <versionlib-1-7-104-0.bin> <CommonLibSSE-NG root>
"""
import re, struct, sys
from pathlib import Path

def pe_exports(b):
    pe = struct.unpack('<I', b[0x3c:0x40])[0]
    assert b[pe:pe+4] == b'PE\0\0', 'not a PE file'
    nsec = struct.unpack('<H', b[pe+6:pe+8])[0]; optsz = struct.unpack('<H', b[pe+20:pe+22])[0]; opt = pe+24
    dd = opt + (112 if struct.unpack('<H', b[opt:opt+2])[0] == 0x20b else 96)
    exp_rva = struct.unpack('<I', b[dd:dd+4])[0]
    secs = []
    for i in range(nsec):
        s = b[opt+optsz+40*i: opt+optsz+40*i+40]
        secs.append((struct.unpack('<I', s[12:16])[0], max(struct.unpack('<I', s[8:12])[0], struct.unpack('<I', s[16:20])[0]), struct.unpack('<I', s[20:24])[0]))
    def off(rva):
        for va, sz, rp in secs:
            if va <= rva < va+sz: return rva-va+rp
    e = off(exp_rva); nn = struct.unpack('<I', b[e+24:e+28])[0]; fa, na, oa = struct.unpack('<III', b[e+28:e+40])
    names = {}
    for i in range(nn):
        o = off(struct.unpack('<I', b[off(na)+4*i:off(na)+4*i+4])[0]); nm = b[o:b.index(b'\0', o)].decode()
        ordi = struct.unpack('<H', b[off(oa)+2*i:off(oa)+2*i+2])[0]
        names[nm] = off(struct.unpack('<I', b[off(fa)+4*ordi:off(fa)+4*ordi+4])[0])
    return names

def load_versionlib(path):
    d = Path(path).read_bytes(); p = 0
    def rd(fmt):
        nonlocal p; v = struct.unpack_from('<'+fmt, d, p); p += struct.calcsize('<'+fmt); return v[0]
    fmt = rd('i')
    if fmt == 5:  # dense table: offsets[id], 0 = absent
        ver = [rd('I') for _ in range(4)]; p += 64
        psize = rd('i'); dfmt = rd('i'); count = rd('i')
        offs = struct.unpack_from(f'<{count}I', d, p)
        return ver, {i for i, o in enumerate(offs) if o}
    assert fmt == 2, f'unexpected versionlib format {fmt}'
    ver = [rd('i') for _ in range(4)]; nlen = rd('i'); p += nlen
    psize = rd('i'); count = rd('i')
    ids = set(); prev_id = prev_off = 0
    for _ in range(count):
        t = rd('B'); lo, hi = t & 0xF, t >> 4
        if lo == 0: i = rd('Q')
        elif lo == 1: i = prev_id + 1
        elif lo == 2: i = prev_id + rd('B')
        elif lo == 3: i = prev_id - rd('B')
        elif lo == 4: i = prev_id + rd('H')
        elif lo == 5: i = prev_id - rd('H')
        elif lo == 6: i = rd('H')
        else: i = rd('I')
        tmp = prev_off // psize if hi & 8 else prev_off
        h = hi & 7
        if h == 0: o = rd('Q')
        elif h == 1: o = tmp + 1
        elif h == 2: o = tmp + rd('B')
        elif h == 3: o = tmp - rd('B')
        elif h == 4: o = tmp + rd('H')
        elif h == 5: o = tmp - rd('H')
        elif h == 6: o = rd('H')
        else: o = rd('I')
        if hi & 8: o *= psize
        ids.add(i); prev_id, prev_off = i, o
    return ver, ids

def function_bodies(root, qualified):
    cls, fn = qualified.rsplit('::', 1)
    pat = re.compile(r'\b' + re.escape(cls) + r'::' + re.escape(fn) + r'\s*\(')
    inline_pat = re.compile(r'\b' + re.escape(fn) + r'\s*\(\s*\)|\b' + re.escape(fn) + r'\s*\((?:[A-Za-z_][\w:<>,*& ]*\s+[\w]+[^;()]*)\)')
    bodies = []
    for f in list((root/'src').rglob('*.cpp')) + list((root/'include').rglob('*.h')):
        txt = f.read_text(errors='ignore')
        if f.suffix == '.h' and not re.search(r'\b(class|struct)\s+' + re.escape(cls) + r'\b', txt):
            continue
        for m in list(pat.finditer(txt)) + (list(inline_pat.finditer(txt)) if f.suffix == '.h' else []):
            j = txt.find('{', m.end()); semi = txt.find(';', m.end())
            if j < 0 or (0 <= semi < j): continue
            depth = 0
            for k in range(j, len(txt)):
                depth += txt[k] == '{'; depth -= txt[k] == '}'
                if depth == 0: bodies.append(txt[j:k+1]); break
    return bodies

def main():
    dll, vlib, root = Path(sys.argv[1]), sys.argv[2], Path(sys.argv[3])
    errors = []
    b = dll.read_bytes(); names = pe_exports(b)
    if 'SKSEPlugin_Version' not in names: errors.append('missing SKSEPlugin_Version')
    else:
        d = b[names['SKSEPlugin_Version']:names['SKSEPlugin_Version']+0x350]
        base = 4+4+256+256+252
        vi = struct.unpack('<I', d[base+4:base+8])[0]
        comp = [c for c in struct.unpack('<16I', d[base+8:base+72]) if c]
        print(f'versionIndependence={hex(vi)} addressLibrary={bool(vi & 1)} compatibleVersions={[hex(c) for c in comp]}')
        if not vi & 1: errors.append('Address Library flag not set')
        if any(c != 0x01000000 for c in comp): errors.append('fixed compatibleVersions present')
    if 'SKSEPlugin_Query' in names and 'SKSEPlugin_Version' not in names: errors.append('legacy SE-only plugin')

    ver, ids = load_versionlib(vlib)
    print(f'versionlib {".".join(map(str, ver))}: {len(ids)} IDs')
    if ver[:3] != [1, 7, 104]: errors.append(f'versionlib is {ver}, expected 1.7.104')
    used = [l.strip() for l in (Path(__file__).parent/'used_functions.txt').read_text().splitlines() if l.strip() and not l.startswith('#')]
    rel = re.compile(r'RELOCATION_ID\(\s*(\d+)\s*,\s*(\d+)\s*\)|REL::ID\(\s*(\d+)\s*\)')
    checked = {}
    for q in used:
        if q.startswith('ID '):  # explicit transitive / header-inline AE ID: "ID <n> <label>"
            _, n, *label = q.split()
            status = 'ok' if int(n) in ids else 'MISSING'
            print(f'  {" ".join(label)}: AE ID {n} {status}')
            if int(n) not in ids: errors.append(f'{" ".join(label)}: ID {n} missing from 1.7.104 Address Library')
            continue
        bodies = function_bodies(root, q)
        found = set()
        for body in bodies:
            for m in rel.finditer(body):
                found.add(int(m.group(2) or m.group(3)))
        checked[q] = found
        for i in sorted(found):
            status = 'ok' if i in ids else 'MISSING'
            print(f'  {q}: AE ID {i} {status}')
            if i not in ids: errors.append(f'{q}: ID {i} missing from 1.7.104 Address Library')
        if not found:
            print(f'  {q}: no Address Library ID (inline / virtual / member access)')
    if errors:
        raise SystemExit('STRICT 1.7.104 CHECK FAILED: ' + '; '.join(errors))
    print('STRICT 1.7.104 ADDRESS LIBRARY CHECK PASSED')

if __name__ == '__main__':
    main()
