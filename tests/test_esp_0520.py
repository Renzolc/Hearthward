#!/usr/bin/env python3
"""0.52.0 Hearthward - Quests.esp (Elsa Wolfsong): one ESL plugin, Skyrim.esm the only master, every own form 0x800-0xFFF; her NPC is a
protected female Nord with her own voice type and four head parts; every vanilla follower / marriage DIAL it touches is an override with
the vanilla FormID and one cloned INFO per vanilla neutral-voice INFO, whose voice-type condition is replaced by "speaker is Elsa" (no
GetIsVoiceType left, the vanilla VMAD kept); every voiced line has its .fuz in assets/Sound; the optional appearance patch is one NPC_
override with the master order the FormIDs rely on; the DLL, FOMOD and README carry the feature."""
import struct, json, re, sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(R / 'esp'))

def parse(path):
    b = path.read_bytes()
    hs = struct.unpack_from('<I', b, 4)[0]
    assert struct.unpack_from('<I', b, 8)[0] & 0x200, 'ESL flag'
    def subs(d):
        i = 0
        while i < len(d):
            t = d[i:i + 4]; s = struct.unpack_from('<H', d, i + 4)[0]; yield t, d[i + 6:i + 6 + s]; i += 6 + s
    masters = [sd.rstrip(b'\0').decode() for st, sd in subs(b[24:24 + hs]) if st == b'MAST']
    recs = []  # (type, fid, flags, formversion, subs, parent GRUP label for INFO)
    def walk(o, end, parent=None):
        while o < end:
            t, sz = b[o:o + 4], struct.unpack_from('<I', b, o + 4)[0]
            if t == b'GRUP':
                gt = struct.unpack_from('<i', b, o + 12)[0]
                walk(o + 24, o + sz, struct.unpack_from('<I', b, o + 8)[0] if gt == 7 else parent); o += sz; continue
            recs.append((t.decode(), struct.unpack_from('<I', b, o + 12)[0], struct.unpack_from('<I', b, o + 8)[0], struct.unpack_from('<H', b, o + 20)[0],
                         list(subs(b[o + 24:o + 24 + sz])), parent)); o += 24 + sz
    walk(24 + hs, len(b))
    hedr = struct.unpack_from('<fiI', dict(subs(b[24:24 + hs]))[b'HEDR'])
    return masters, recs, hedr

masters, recs, hedr = parse(R / 'esp' / 'Hearthward - Quests.esp')
assert masters == ['Skyrim.esm'], masters
assert abs(hedr[0] - 1.70) < 1e-6 and hedr[1] == len(recs), (hedr, len(recs))
own = [r for r in recs if r[1] >> 24 == 1]
assert all(0x800 <= r[1] & 0xFFFFFF <= 0xFFF and r[3] == 44 for r in own)
assert len({r[1] for r in own}) == len(own) and len(own) <= 2048
by = {(r[0], r[1]): r for r in recs}
ELSA = 0x01000800
npc = by[('NPC_', ELSA)]; ns = npc[4]
g = lambda t: [d for tt, d in ns if tt == t]
acbs = struct.unpack_from('<I', g(b'ACBS')[0])[0]
assert acbs & 1 and acbs & 0x800, hex(acbs)  # female, protected
assert struct.unpack('<I', g(b'RNAM')[0])[0] == 0x013746 and struct.unpack('<I', g(b'VTCK')[0])[0] == 0x01000801
assert len(g(b'PNAM')) == 4 and len(g(b'NAM9')[0]) == 76 and len(g(b'NAMA')[0]) == 16
assert struct.unpack('<I', g(b'DOFT')[0])[0] == 0x01000802 and g(b'FULL')[0] == b'Elsa Wolfsong\0'
assert [struct.unpack('<I', d)[0] for d in g(b'PNAM')] == [0x040228, 0x0E4DA1, 0x0EAA75, 0x0EC1B2]  # ice-blue eyes, brows 7, Nord hair 18, marks
vt = by[('VTYP', 0x01000801)][4]; assert dict(vt)[b'DNAM'] in (b'\x03', b'\x02')  # female (0.53.0: 02, no default dialogue; tests/test_esp_0530.py)
q = by[('QUST', 0x01000803)][4]; assert struct.unpack_from('<H', dict(q)[b'DNAM'])[0] & 1, 'start game enabled'
# DIALs
dials = {r[1]: r for r in recs if r[0] == 'DIAL'}
infos = [r for r in recs if r[0] == 'INFO']
assert all(r[5] in dials for r in infos), 'every INFO sits under a DIAL of this plugin'
vanilla = json.loads((R / 'esp' / 'quests_vanilla.json').read_text())
assert {int(k, 16) for k in vanilla} == {f for f in dials if f < 0x01000000}
n_clone = 0
for k, e in vanilla.items():
    is_elsa = lambda r: any(tt == b'CTDA' and struct.unpack_from('<H', d, 8)[0] == 72 and struct.unpack_from('<I', d, 12)[0] == ELSA for tt, d in r[4])
    kids = [r for r in infos if r[5] == int(k, 16) and is_elsa(r)]  # 0.53.12: the camp wolf's INFOs share some of these topics
    assert len(kids) == len(e['infos']), k
    for kid, t in zip(sorted(kids, key=lambda r: r[1]), e['infos']):
        n_clone += 1
        cts = [d for tt, d in kid[4] if tt == b'CTDA']
        assert not any(struct.unpack_from('<H', d, 8)[0] == 426 for d in cts), f'voice-type condition left in {k}'
        assert sum(1 for d in cts if struct.unpack_from('<H', d, 8)[0] == 72 and struct.unpack_from('<I', d, 12)[0] == ELSA) == 1, k
        assert [tt for tt, _ in kid[4] if tt == b'VMAD'] == ['VMAD'.encode()] * (1 if any(s == 'VMAD' for s, _ in t['subs']) else 0)
        for tt, d in kid[4]:
            if tt == b'TRDT': assert struct.unpack_from('<I', d, 16)[0] == 0
for fid, d in dials.items():
    if fid < 0x01000000:
        assert d[2] == 0 and any(tt == b'QNAM' for tt, _ in d[4])
assert n_clone == 40, n_clone
# her own topics
for fid, sub_, n in ((0x805, b'CUST', 4), (0x806, b'HELO', 3), (0x807, b'IDLE', 6), (0x808, b'ATCK', 6), (0x809, b'HIT_', 3)):
    d = dials[0x01000000 | fid]; assert dict(d[4])[b'SNAM'] == sub_
    kids = [r for r in infos if r[5] == d[1]]; assert len(kids) >= n, (hex(fid), len(kids))
lesson = [r for r in infos if r[5] == 0x01000805]
for i, r in enumerate(sorted(lesson, key=lambda r: r[1])):  # line n is chosen by HW_ElsaLine == n
    c = [d for tt, d in r[4] if tt == b'CTDA' and struct.unpack_from('<H', d, 8)[0] == 74][0]
    assert struct.unpack_from('<I', c, 12)[0] == 0x01000804 and struct.unpack_from('<f', c, 4)[0] == i + 1
# every voiced INFO has its .fuz
vdir = R / 'assets' / 'Sound' / 'Voice' / 'Hearthward - Quests.esp' / 'HW_ElsaVoice'
fuz = sorted(p.name for p in vdir.glob('*.fuz')); assert len(fuz) >= 50, len(fuz)
# 0.53.12: the camp wolf's lines play a vanilla wolf sound (TRDT sound) instead of a voice file
voiced = [r for r in infos if any(tt == b'NAM1' for tt, _ in r[4]) and all(struct.unpack_from('<I', d, 16)[0] == 0 for tt, d in r[4] if tt == b'TRDT')]
assert len(voiced) == len(fuz) and len(voiced) >= 50
for r in voiced:
    assert any(re.fullmatch(r'.*_%08x_1\.fuz' % (r[1] & 0xFFF | 0), n, re.I) or n.lower().endswith('_%08x_1.fuz' % (r[1] & 0xFFFFFF)) for n in fuz), hex(r[1])
for p in vdir.glob('*.fuz'):
    h = p.read_bytes()[:4]; assert h == b'FUZE', p.name
# the appearance patch

import build_appearance_esp as A
Path('/tmp/hwa_check.esp').write_bytes(A.build())
am, arecs, ah = parse(Path('/tmp/hwa_check.esp'))
assert am == ['Skyrim.esm', 'Hearthward - Quests.esp', 'High Poly Head.esm', 'SGEyebrows.esp', "KS Hairdo's.esp"], am
assert len(arecs) == 1 and arecs[0][0] == 'NPC_' and arecs[0][1] == ELSA
parts = [struct.unpack('<I', d)[0] for tt, d in arecs[0][4] if tt == b'PNAM']
assert parts == [0x02000A06, 0x00040228, 0x03000814, 0x000EC1B2, 0x0401F3FF], [hex(p) for p in parts]
# the plugin, DLL, FOMOD and docs carry it
src = lambda n: (R / n).read_text()
assert 'kQuestsPlugin = "Hearthward - Quests.esp"' in src('src/HunterLedger.inl') and '0x019809' in src('src/HunterLedger.inl')
assert 'ElsaInstalled' in src('src/Menu.cpp')
fo = src('tools/fomod/ModuleConfig.xml'); assert 'Hearthward - Quests.esp' in fo and 'folder source="Sound"' in fo
for n in ('tools/package.sh', 'tools/package_nexus.sh'): assert 'Hearthward - Quests.esp' in src(n), n
rd = src('README.md'); assert "Elsa Wolfsong's appearance" in rd and 'Malin' in rd and 'PotentialMarriageFaction' in rd
cl = src('CHANGELOG.md'); assert cl.index('## 0.52.0') < cl.index('## 0.51.0') and 'Alex' not in cl
print(f'0.52.0 Quests OK ({len(own)} own forms, {n_clone} cloned INFOs, {len(voiced)} voiced lines)')
