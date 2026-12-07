#!/usr/bin/env python3
"""0.39.0: multi-runtime Address Library check for Renzo-Hearthward (static: no game needed).

Every Address Library ID the DLL can ask for is gathered as an (SE id, AE id) pair and looked up in each database given:
  1. Hearthward's own sources (src/, incl. the SkyBuild port): RELOCATION_ID / REL::RelocationID / REL::VariantID / REL::ID literals.
  2. CommonLibSSE-NG functions that are linked into the DLL: every RE:: / REL:: / SKSE:: code symbol in the linker map (lld-link /MAP), its body
     looked up in CommonLib's sources and headers.
  3. CommonLib header functions inlined into Hearthward code (no symbol left in the map): tools/used_functions.txt, as iddb_check.py.
  4. The VTABLE_ / RTTI_ arrays Hearthward names (Offsets_VTABLE.h / Offsets_RTTI.h).
A bare REL::ID(n) (one id for every runtime) is reported for review; an SE id of 0 (no SE address) is reported too.
usage: iddb_multi.py <linker.map> <CommonLibSSE-NG root> <SE version-1-5-97-0.bin> <AE versionlib ...bin>...
"""
import re, struct, subprocess, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent

def load_db(path):
    d = Path(path).read_bytes(); p = 0
    def rd(fmt):
        nonlocal p; v = struct.unpack_from('<' + fmt, d, p); p += struct.calcsize('<' + fmt); return v[0]
    fmt = rd('i')
    if fmt == 5:
        ver = [rd('I') for _ in range(4)]; p += 64
        rd('i'); rd('i'); count = rd('i')
        offs = struct.unpack_from(f'<{count}I', d, p)
        return ver, {i for i, o in enumerate(offs) if o}
    assert fmt in (1, 2), f'{path}: unexpected format {fmt}'
    ver = [rd('i') for _ in range(4)]; nlen = rd('i'); p += nlen
    psize = rd('i'); count = rd('i')
    ids = set(); prev_id = prev_off = 0
    for _ in range(count):
        t = rd('B'); lo, hi = t & 0xF, t >> 4
        i = {0: lambda: rd('Q'), 1: lambda: prev_id + 1, 2: lambda: prev_id + rd('B'), 3: lambda: prev_id - rd('B'), 4: lambda: prev_id + rd('H'),
             5: lambda: prev_id - rd('H'), 6: lambda: rd('H')}.get(lo, lambda: rd('I'))()
        tmp = prev_off // psize if hi & 8 else prev_off
        h = hi & 7
        o = {0: lambda: rd('Q'), 1: lambda: tmp + 1, 2: lambda: tmp + rd('B'), 3: lambda: tmp - rd('B'), 4: lambda: tmp + rd('H'),
             5: lambda: tmp - rd('H'), 6: lambda: rd('H')}.get(h, lambda: rd('I'))()
        if hi & 8: o *= psize
        ids.add(i); prev_id, prev_off = i, o
    return ver, ids

PAIR = re.compile(r'(?:RELOCATION_ID|REL::RelocationID|RelocationID|REL::VariantID|VariantID)\(\s*(\d+)\s*,\s*(\d+)')
AECHK = re.compile(r'(?:RELOCATION_ID|REL::RelocationID)\(\s*(\d+)\s*,\s*AE_CHECK\(\s*SKSE::RUNTIME_SSE_(\d+)_(\d+)_(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*\)')
BARE = re.compile(r'REL::ID\(\s*(?:static_cast<[^>]+>\()?\s*(\d+)')

def strip_comments(t):
    t = re.sub(r'/\*.*?\*/', '', t, flags=re.S)
    return re.sub(r'//[^\n]*', '', t)

def ids_in(text):
    t = strip_comments(text)
    ps = {(int(a), int(b)) for a, b in PAIR.findall(t)}
    for se, x, y, z, old, new in AECHK.findall(t):  # AE id depends on the AE version: (se, old) before x.y.z, (se, new) from it
        ps.add((int(se), ('<', (int(x), int(y), int(z)), int(old))))
        ps.add((int(se), ('>=', (int(x), int(y), int(z)), int(new))))
    return ps, {int(n) for n in BARE.findall(t)}, ('IsAE()' in t or 'IsSE()' in t or 'Relocate(' in t)

def bodies(files, cls, fn):
    pat = re.compile((r'\b' + re.escape(cls) + r'::' if cls else r'\b') + re.escape(fn) + r'\s*\(')
    out = []
    for f, txt in files:
        if cls and f.suffix == '.h' and not re.search(r'\b(class|struct)\s+' + re.escape(cls.split('::')[-1]) + r'\b', txt):
            continue
        for m in pat.finditer(txt):
            j = txt.find('{', m.end()); semi = txt.find(';', m.end())
            if j < 0 or (0 <= semi < j) or j - m.end() > 400: continue
            depth = 0
            for k in range(j, min(len(txt), j + 20000)):
                depth += txt[k] == '{'; depth -= txt[k] == '}'
                if depth == 0: out.append(txt[j:k + 1]); break
    return out

def main():
    mp, cl = Path(sys.argv[1]), Path(sys.argv[2])
    se_ver, se = load_db(sys.argv[3])
    aes = [load_db(p) for p in sys.argv[4:] if p != '-v']
    assert se_ver[:2] == [1, 5], se_ver
    print(f'SE {".".join(map(str, se_ver))}: {len(se)} ids; ' + '; '.join(f'AE {".".join(map(str, v))}: {len(s)} ids' for v, s in aes))
    clfiles = [(f, f.read_text(errors='ignore')) for f in list((cl / 'src').rglob('*.cpp')) + list((cl / 'include').rglob('*.h'))]
    pairs = {}   # (se, ae) -> where
    bare = {}    # n -> (where, guarded)
    def add(ps, bs, guarded, where):
        for p in ps: pairs.setdefault(p, where)
        for n in bs: bare.setdefault(n, (where, guarded))
    # 1. own sources
    for f in sorted((ROOT / 'src').rglob('*')):
        if f.suffix in ('.cpp', '.h', '.inl', '.hpp'):
            ps, bs, g = ids_in(f.read_text(errors='ignore'))
            add(ps, bs, g, str(f.relative_to(ROOT)))
    # 2. linked CommonLib symbols
    syms = set()
    for line in mp.read_text(errors='ignore').splitlines():
        parts = line.split()
        if len(parts) >= 4 and parts[0].startswith('0001:') and parts[1].startswith('?') and not parts[1].startswith(('?dtor$', '?catch$')):  # code only
            syms.add(parts[1])
    dem = subprocess.run(['llvm-undname'], input='\n'.join(sorted(syms)), capture_output=True, text=True).stdout
    names = set()
    for m in re.finditer(r'(?:^|\s|\*|&)((?:RE|REL|SKSE)::[\w:~<>]+?)\(', dem, re.M):
        q = re.sub(r'<[^<>]*>', '', m.group(1))
        names.add(q)
    nfn = 0
    for q in sorted(names):
        if '::' not in q: continue
        cls, fn = q.rsplit('::', 1)
        cls = cls.split('::', 1)[1] if cls.startswith(('RE::', 'REL::', 'SKSE::')) and cls.count('::') >= 1 else ''
        cls = cls.split('::')[-1] if cls else ''
        for b in bodies(clfiles, cls, fn):
            ps, bs, g = ids_in(b)
            if ps or bs: nfn += 1
            add(ps, bs, g, 'CommonLib ' + q)
    # 3. used_functions.txt (header inlines) and explicit AE ids
    for l in (HERE / 'used_functions.txt').read_text().splitlines():
        l = l.strip()
        if not l or l.startswith('#'): continue
        if l.startswith('ID '):
            n = int(l.split()[1]); hit = None
            for f, txt in clfiles + [(f, f.read_text(errors='ignore')) for f in (ROOT / 'src').rglob('*.*') if f.suffix in ('.cpp', '.h', '.inl')]:
                m = re.search(r'(?:RELOCATION_ID|RelocationID|VariantID)\(\s*(\d+)\s*,\s*' + str(n) + r'\b', txt)
                if m: hit = (int(m.group(1)), n); break
            if hit: add([hit], [], False, 'explicit ' + l)
            else: bare.setdefault(n, ('explicit ' + l + ' (no SE pair found)', False))
            continue
        cls, fn = l.rsplit('::', 1)
        for b in bodies(clfiles, cls, fn):
            ps, bs, g = ids_in(b); add(ps, bs, g, 'CommonLib ' + l)
    # 4. VTABLE_ / RTTI_ named by Hearthward
    own = '\n'.join(f.read_text(errors='ignore') for f in (ROOT / 'src').rglob('*.*') if f.suffix in ('.cpp', '.h', '.inl'))
    for hdr in ('Offsets_VTABLE.h', 'Offsets_RTTI.h'):
        t = (cl / 'include' / 'RE' / hdr).read_text(errors='ignore')
        for name, idx in set(re.findall(r'\b((?:VTABLE|RTTI)_\w+)\b(?:\s*\[\s*(\d+)\s*\])?', own)):
            m = re.search(r'\b' + name + r'\b\s*\{([^;]*)\};', t) or re.search(r'\b' + name + r'\s*\(([^;]*)\);', t)
            if m:
                entries = [(int(a), int(b)) for a, b in PAIR.findall(m.group(1))]
                use = [entries[int(idx)]] if idx and int(idx) < len(entries) else entries[:1]  # [n] as named, else the primary vtable
                add(use, [], False, hdr + f' {name}[{idx or 0}]')
    covered = {a[2] if isinstance(a, tuple) else a for _, a in pairs}
    bare = {n: w for n, w in bare.items() if not (w[0].startswith('explicit') and n in covered)}  # an explicit AE id found in a pair
    bad = []
    verbose = '-v' in sys.argv
    for (s, a), where in sorted(pairs.items(), key=lambda x: str(x[0][1])):
        miss = []
        if s == 0: miss.append('SE: no id (0)')
        elif s not in se: miss.append(f'SE {s}')
        for v, ids in aes:
            if isinstance(a, tuple):  # AE_CHECK half: only the AE versions it applies to
                op, at, n = a
                if (tuple(v[:3]) < at) != (op == '<'): continue
            else:
                n = a
            if n not in ids: miss.append(f'AE {".".join(map(str, v[:3]))} {n}')
        if miss: bad.append((s, a, where, miss))
        elif verbose: print(f'  ok ({s}, {a}) {where}')
    print(f'{len(pairs)} (SE, AE) id pairs from {nfn} linked CommonLib functions + Hearthward sources + used_functions.txt')
    for s, a, where, miss in bad:
        print(f'  MISSING ({s}, {a}) {where}: {", ".join(miss)}')
    for n, (where, g) in sorted(bare.items()):
        ins = 'SE' if n in se else '--', ' '.join('AE' if n in ids else '--' for _, ids in aes)
        print(f'  BARE REL::ID({n}) {where} [{ins[0]} | {ins[1]}]{" (runtime-branched body)" if g else ""}')
    print(f'RESULT: {len(bad)} pair(s) with a missing id, {len(bare)} bare id(s) to review')
    return 1 if bad else 0

if __name__ == '__main__':
    sys.exit(main())
