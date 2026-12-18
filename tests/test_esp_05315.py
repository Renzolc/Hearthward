#!/usr/bin/env python3
"""0.53.15: Elsa Wolfsong expanded dialogue (recruit under HW_ElsaDialogue bypassing DialogueFavorGeneric's VoicesFollowerAll filter,
camp trade, Let's talk branch with 5 TCLT sub-topics, goodbyes, random greetings/idles/combat banter, 100 voiced .fuz files,
SEQ/Hearthward - Quests.seq) and camp wolf HW_CampWolfNamed global gating "I'm going to give you a name."."""
import json, struct, sys
from pathlib import Path

R = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(R / 'esp'))
import build_quests_esp as Q

b = (R / 'esp' / 'Hearthward - Quests.esp').read_bytes()
hs = struct.unpack_from('<I', b, 4)[0]
assert struct.unpack_from('<I', b, 8)[0] & 0x200, 'ESL flag'

def subs(d):
    i = 0
    while i < len(d):
        t = d[i:i + 4].decode(); s = struct.unpack_from('<H', d, i + 4)[0]
        yield t, d[i + 6:i + 6 + s]; i += 6 + s

recs, parent = {}, {}
def walk(o, end, p=None):
    while o < end:
        t, sz = b[o:o + 4], struct.unpack_from('<I', b, o + 4)[0]
        if t == b'GRUP':
            gt = struct.unpack_from('<i', b, o + 12)[0]
            walk(o + 24, o + sz, struct.unpack_from('<I', b, o + 8)[0] if gt == 7 else p); o += sz; continue
        fid = struct.unpack_from('<I', b, o + 12)[0]
        recs[fid] = (t.decode(), list(subs(b[o + 24:o + 24 + sz])))
        if t == b'INFO': parent[fid] = p
        o += 24 + sz
walk(24 + hs, len(b))

g = lambda f, t: [d for tt, d in recs[f][1] if tt == t]
ctdas = lambda f: [struct.unpack('<B3sfHHIIIIi', d) for d in g(f, 'CTDA')]

# 1. Elsa's new branches & topics
for br, st in ((0x01000860, 0x01000861), (0x01000862, 0x01000863), (0x01000864, 0x01000865)):
    assert recs[br][0] == 'DLBR'
    assert struct.unpack('<I', g(br, 'QNAM')[0])[0] == 0x01000803
    assert struct.unpack('<I', g(br, 'SNAM')[0])[0] == st
    assert struct.unpack('<I', g(st, 'BNAM')[0])[0] == br

# Recruit INFOs 0x890 (PlayerFollowerCount == 0) and 0x891 (PlayerFollowerCount >= 1)
assert parent[0x01000890] == 0x01000861 and parent[0x01000891] == 0x01000861
assert any(c[3] == 74 and c[5] == 0x0BCC98 and (c[0] >> 5) == 0 and c[2] == 0.0 for c in ctdas(0x01000890))
assert any(c[3] == 74 and c[5] == 0x0BCC98 and (c[0] >> 5) == 3 and c[2] == 1.0 for c in ctdas(0x01000891))

# Camp trade INFO 0x892 (Goodbye flag + cf(0) + pf(1))
assert parent[0x01000892] == 0x01000863
assert struct.unpack_from('<H', g(0x01000892, 'ENAM')[0])[0] & 1

# Talk intro 0x893 has 5 TCLT links to 0x866..0x86A
tclts = [struct.unpack('<I', d)[0] for d in g(0x01000893, 'TCLT')]
assert tclts == [0x01000866, 0x01000867, 0x01000868, 0x01000869, 0x0100086A], [hex(x) for x in tclts]

# Goodbye topic 0x86B (GBYE, 6 lines) and expanded Hello (12), Idle (17), Attack (10), Hit (6)
assert dict(recs[0x0100086B][1])['SNAM'] == b'GBYE'
for did, expected in ((0x0100086B, 6), (0x01000806, 12), (0x01000807, 17), (0x01000808, 10), (0x01000809, 6)):
    cnt = sum(1 for f, p in parent.items() if p == did)
    assert cnt == expected, (hex(did), cnt, expected)

# 2. Every voiced job has its exact .fuz file
_, jobs = Q.build()
assert len(jobs) == 100, len(jobs)
vdir = R / 'assets' / 'Sound' / 'Voice' / 'Hearthward - Quests.esp' / 'HW_ElsaVoice'
for j in jobs:
    fp = vdir / f"{j['stem']}_{j['fid']}_{j['n']}.fuz"
    assert fp.exists(), fp.name
    assert fp.read_bytes()[:4] == b'FUZE', fp.name

# 3. SEQ file covers both Start Game Enabled quests
seq = (R / 'assets' / 'SEQ' / 'Hearthward - Quests.seq').read_bytes()
assert struct.unpack('<2I', seq) == (0x01000803, 0x01000902)
assert 'folder source="SEQ"' in (R / 'tools' / 'fomod' / 'ModuleConfig.xml').read_text()

# 4. Camp wolf naming global HW_CampWolfNamed (0x906) gates W_INFO_NAME (0x917)
assert recs[0x01000906][0] == 'GLOB' and g(0x01000906, 'EDID') == [b'HW_CampWolfNamed\0']
assert any(c[3] == 74 and c[5] == 0x01000906 and (c[0] >> 5) == 0 and c[2] == 0.0 for c in ctdas(0x01000917))

# 5. DLL hooks
hl = (R / 'src' / 'HunterLedger.inl').read_text()
assert 'kWolfNamedGlob = 0x906' in hl and 'SyncWolfNamedGlob()' in hl
assert 'kElsaInfoRecruit = 0x890' in hl and 'CallFollowerScript("SetFollower", a_speaker)' in hl
assert 'kElsaInfoCampTrade = 0x892' in hl and 'ElsaTick(a_player)' in hl
print('test_esp_05315: all passed (100 voiced .fuz, SEQ, Elsa dialogue & wolf naming fix)')
