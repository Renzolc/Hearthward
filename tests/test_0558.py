#!/usr/bin/env python3
"""0.55.8 checks:
1. HW_CampDogBed STAT exists in Hearthward.esp (<= 2048 own forms, Skyrim.esm sole master) and Arrange.cpp swaps ACTI dog beds to STAT.
2. KeepWolfNearCamp anchors wolf idle on Dog bed with kMovementBlocked.
3. EnsureWolfHorsePeace handles AHorsesLife.esl + .esp and aborts horse -> wolf combat as well as wolf -> horse.
4. Tanning rack outer-ring yaw is 54 deg (marker facing camp) and FoundReseat checks yaw."""
import struct
from pathlib import Path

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
masters = [sd.rstrip(b'\0').decode() for st, sd in subs(b[24:24 + hs]) if st == b'MAST']
assert masters == ['Skyrim.esm'], masters

recs, own = {}, []
for t, fid, d in walk(24 + hs, len(b)):
    if fid >> 24 == 0:
        continue
    lo = fid & 0xFFFFFF
    assert 0x800 <= lo <= 0xFFF, hex(fid)
    own.append(lo)
    ss = list(subs(d))
    e = next((sd.rstrip(b'\0').decode() for st, sd in ss if st == b'EDID'), '')
    recs[(t, e)] = (fid, ss)

assert len(own) == len(set(own)) and len(own) <= 2048, (len(own), len(set(own)))
assert ('STAT', 'HW_CampDogBed') in recs, 'missing STAT HW_CampDogBed'

src = lambda n: (R / 'src' / n).read_text()
arr = src('Arrange.cpp')
assert 'kCampDogBedStat' in arr and 'SwapActiDogBeds()' in arr and 'bedStat->SetModel(m)' in arr
hl = src('HunterLedger.inl')
assert 'EnsureWolfHorsePeace(a_wolf)' in hl and '"AHorsesLife.esl"' in hl and 'highActorHandles' in hl
assert 'kMovementBlocked' in hl and 'kWolfBedLeash' in hl
assert '{ "tanning rack", "outer ring (ENE 54°)", { "Tanning rack" }, { { 647, 470, 54 } } }' in src('Slots.inl')
assert 'yawOff' in src('Foundation.inl')
print(f'test_0558: OK ({len(own)} / 2048 own forms)')
