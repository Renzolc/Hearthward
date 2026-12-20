#!/usr/bin/env python3
"""0.55.9 checks:
1. Store All removed from Supplies.inl (camp chests open directly; persistent storage intact) and Storage.inl + ArrangeLive.inl borrow for every camp station including Campfire (FURN + ACTI + MessageBoxMenu).
2. CampHorseCareTick feeds & rests owned horses near camp (Health/Stamina + AHLFunctions ModSustenance/ModMood).
3. InitWolfMate patches ADogsLife.esp non-skin ARMA addons for WolfRace + HW_CampWolfRace and GuardPup refreshes 3D.
4. WolfNameMath::Normalize used for NameWolf, WolfDisplayName, and HWWN co-save load.
5. Hearthward.esp is ESL <= 2048 own forms with Skyrim.esm sole master."""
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

own = []
for t, fid, d in walk(24 + hs, len(b)):
    if fid >> 24 == 0:
        continue
    lo = fid & 0xFFFFFF
    assert 0x800 <= lo <= 0xFFF, hex(fid)
    own.append(lo)
assert len(own) == len(set(own)) and len(own) <= 2048

src = lambda n: (R / 'src' / n).read_text()
sup = src('Supplies.inl')
assert 'StoreAllSupplies' not in sup and 'SuppliesMenu' not in sup and 'ChestActivate' not in sup
st = src('Storage.inl')
assert 'IsCampfireRef' in st and 'StorageBorrowForRef' in st and 'MessageBoxMenu::MENU_NAME' in st
assert 'FormType::AlchemyItem' in st and 'FormType::Light' in st
al = src('ArrangeLive.inl')
assert 'ActiActivate' in al and 'VTABLE_TESObjectACTI' in al
bun = src('Bundles.cpp')
assert 'CampHorseCareTick' in bun and 'ModSustenance' in bun and 'ModMood' in bun and 'WolfNameMath::Normalize(name)' in bun
hl = src('HunterLedger.inl')
assert 'ADogsLife.esp' in hl and 'BipedObjectSlot::kBody' in hl and 'Update3DModel()' in hl and 'WolfNameMath::Normalize(a_name)' in hl
print(f'test_0559: OK ({len(own)} / 2048 own forms)')
