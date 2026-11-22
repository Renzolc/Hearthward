#!/usr/bin/env python3
"""Read-only BSA (v104/v105) lister/extractor. usage: bsa.py list <bsa> <regex> | bsa.py extract <bsa> <regex> <outdir>"""
import re, struct, sys, os, zlib
def entries(path):
    f = open(path, 'rb'); h = f.read(36)
    magic, ver, off, aflags, nfold, nfile, lfold, lfile, fflags = struct.unpack('<4sIIIIIIIH', h[:34])
    recs = []
    for _ in range(nfold):
        if ver == 105:
            hsh, cnt, _p, o = struct.unpack('<QIIQ', f.read(24))
        else:
            hsh, cnt, o = struct.unpack('<QII', f.read(16))
        recs.append(cnt)
    files = []
    for cnt in recs:
        n = f.read(1)[0]; folder = f.read(n)[:-1].decode('latin1')
        for _ in range(cnt):
            hsh, size, o = struct.unpack('<QII', f.read(16)); files.append([folder, size, o])
    names = f.read(lfile).split(b'\0')
    for i, fl in enumerate(files):
        fl.append(names[i].decode('latin1'))
    return f, aflags, ver, files
def read(f, aflags, ver, fl):
    folder, size, o, name = fl
    comp = bool(aflags & 4) ^ bool(size & 0x40000000); size &= 0x3FFFFFFF
    f.seek(o); data = f.read(size)
    if aflags & 0x100:
        n = data[0]; data = data[1 + n:]
    if comp:
        orig = struct.unpack('<I', data[:4])[0]; data = data[4:]
        if ver == 105:
            import lz4.frame; data = lz4.frame.decompress(data)
        else:
            data = zlib.decompress(data)
    return data
if __name__ == '__main__':
    cmd, bsa, rx = sys.argv[1:4]
    f, af, ver, files = entries(bsa)
    r = re.compile(rx, re.I)
    for fl in files:
        p = fl[0] + '\\' + fl[3]
        if r.search(p):
            if cmd == 'list':
                print(p)
            else:
                out = os.path.join(sys.argv[4], p.replace('\\', '/').lower())
                os.makedirs(os.path.dirname(out), exist_ok=True)
                open(out, 'wb').write(read(f, af, ver, fl))

def extract_list(bsas, listfile, outdir):
    want = {l.strip().lower().replace('/', '\\') for l in open(listfile) if l.strip()}
    got = set()
    for bsa in bsas:
        f, af, ver, files = entries(bsa)
        for fl in files:
            p = (fl[0] + '\\' + fl[3]).lower()
            if p in want and p not in got:
                out = os.path.join(outdir, p.replace('\\', '/'))
                os.makedirs(os.path.dirname(out), exist_ok=True)
                open(out, 'wb').write(read(f, af, ver, fl)); got.add(p)
    for p in sorted(want - got):
        print('MISSING', p)
    print('extracted', len(got), 'of', len(want))
