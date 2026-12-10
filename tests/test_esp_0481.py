#!/usr/bin/env python3
"""0.48.1: the well's skirt (STAT 0x869 in the ESL range, the NIF exists, no collision, a vanilla texture path, the catalog's
well extra points at it), the chopping block's and the spit's support levels agree with the measured mesh data, and the flush
audit (FlushTick, the Flush log lines and the max-gap summary) is wired into the tick and every spawn path."""
import gzip, json, re, struct, sys
from pathlib import Path
import numpy as np
R = Path(__file__).resolve().parent.parent
b = (R / 'esp' / 'Hearthward.esp').read_bytes()
assert struct.unpack_from('<I', b, 8)[0] & 0x200, 'ESL flag'
def walk(o, end):
    while o < end:
        t = b[o:o + 4]; sz = struct.unpack_from('<I', b, o + 4)[0]
        if t == b'GRUP':
            yield from walk(o + 24, o + sz); o += sz; continue
        yield t.decode(), struct.unpack_from('<I', b, o + 12)[0], b[o + 24:o + 24 + sz]; o += 24 + sz
def subs(d):
    i = 0
    while i < len(d):
        t = d[i:i + 4]; s = struct.unpack_from('<H', d, i + 4)[0]; yield t, d[i + 6:i + 6 + s]; i += 6 + s
hs = struct.unpack_from('<I', b, 4)[0]
byid = {}
for t, fid, d in walk(24 + hs, len(b)):
    if fid >> 24 != 0:
        byid[fid & 0xFFFFFF] = (t, list(subs(d)))
t, ss = byid[0x869]
assert t == 'STAT', t
sd = dict(ss)
assert sd[b'EDID'].rstrip(b'\0') == b'HW_WellSkirt'
assert sd[b'MODL'].rstrip(b'\0') == b'Renzo\\Hearthward\\WellSkirt.nif'
nif = R / 'assets' / 'meshes' / 'Renzo' / 'Hearthward' / 'WellSkirt.nif'
assert nif.exists()
raw = nif.read_bytes()
assert b'bhkCollisionObject' not in raw and b'bhkRigidBody' not in raw, 'the skirt has no collision'
assert b'architecture\\whiterun\\WRstonebase02.dds' in raw
cat = (R / 'src' / 'CatalogDefs.inl').read_text()
m = re.search(r'Piece\{ 0x80000E78, "Camp well".*?\{ Extra\{ (0x[0-9A-F]+), (-?\d+) \} \}', cat)
assert m and int(m.group(1), 16) == 0x80000869 and int(m.group(2)) == -222, m and m.groups()
assert '0x000869 | 0x80000000, -222' in (R / 'tools' / 'catalog_gen.py').read_text()
# the skirt starts under the well's plinth and goes 40-64 below its bottom (Skyking -34.2, vanilla -32)
sys.path.insert(0, str(R / 'tools' / 'preview'))
import nif as N
zs = []
for mesh in N.meshes(str(nif)):
    V = mesh['V']
    zs += list(np.array(V)[:, 2])
assert zs and -34.2 - 110 <= min(zs) <= -34.2 - 40 and max(zs) <= -10, (min(zs), max(zs))  # 40-110 under the plinth's bottom (0.49.1: 106)
# support levels agree with the measured meshes (tools/piece_geometry.json.gz)
geo = json.load(gzip.open(R / 'tools' / 'piece_geometry.json.gz'))
lab, mod = geo['labels'], geo['models']
def cells(label):
    pts = np.array(mod[lab[label]]['p']).reshape(-1, 3)
    q = pts[pts[:, 2] < pts[:, 2].min() + 30]
    c = {}
    for x, y, z in q:
        k = (int(x // 24), int(y // 24)); c[k] = min(c.get(k, 1e9), z)
    return np.array(list(c.values()))
cb = cells('Wood chopping block')
assert abs(np.median(cb) - -1.0) <= 1.5, np.median(cb)  # KnownMeshZ 0x07022E: -1
pts = np.array(mod[lab['Cooking pot']]['p']).reshape(-1, 3)
assert abs(pts[:, 2].min() - 0.0) < 0.5 and abs(pts[:, 2].max() - 105.2) < 1.0  # KnownMeshZ 0x068ADB: 0 .. 105.2
arr = (R / 'src' / 'Arrange.cpp').read_text()
assert '0x07022E' in arr and 'a_minZ = -1.0f' in arr and '0x068ADB' in arr
# the flush audit
st = (R / 'src' / 'Settle.inl').read_text()
for s in ('void FlushTick(', 'Flush audit: {} piece(s) on a surface', 'Flush: {} ({:08X}) {}', 'g_flushSessionMax'):
    assert s in st, s
assert 'FlushTick(now);' in arr
assert 'SpitSurfaceZ' in (R / 'src' / 'Pitch.inl').read_text() and 'GetLandHeight' in (R / 'src' / 'Foundation.inl').read_text()
import re as _re
_v = tuple(map(int, _re.search(r'VERSION (\d+)\.(\d+)\.(\d+)', (R / 'CMakeLists.txt').read_text()).groups()))
assert _v >= (0, 48, 1), _v
print('test_esp_0481 OK')
