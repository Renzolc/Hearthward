# Hearthward 0.53.11 checks (host only): the camp wolf has its own record, HW_CampWolf (0xC4F), without EncWolf's aggro radius.
# SPDX-License-Identifier: GPL-3.0-or-later
import struct
import zlib
from pathlib import Path
R = Path(__file__).resolve().parent.parent
hl = (R / 'src' / 'HunterLedger.inl').read_text()
bc = (R / 'src' / 'Bundles.cpp').read_text()
fk = (R / 'src' / 'Folk.inl').read_text()
esp = (R / 'esp' / 'Hearthward.esp').read_bytes()
flags = int.from_bytes(esp[8:12], 'little')
assert esp[:4] == b'TES4' and flags & 0x200, hex(flags)
assert b'Skyrim.esm' in esp[:400] and b'Update.esm' not in esp[:400]
recs = {}
def walk(o, end):
    while o < end:
        t = esp[o:o + 4]; s = struct.unpack_from('<I', esp, o + 4)[0]
        if t == b'GRUP':
            walk(o + 24, o + s); o += s; continue
        fl, fid = struct.unpack_from('<II', esp, o + 8); d = esp[o + 24:o + 24 + s]
        if fl & 0x40000:
            d = zlib.decompress(d[4:])
        recs[fid] = (t, d); o += 24 + s
walk(24 + struct.unpack_from('<I', esp, 4)[0], len(esp))
own = [f for f in recs if f >> 24 == 1]
assert all(0x800 <= f & 0xFFFFFF <= 0xFFF for f in own) and len(own) <= 2048
t, d = recs[0x01000C4F]
assert t == b'NPC_', t
subs = []
i = 0
while i < len(d):
    tag = d[i:i + 4].decode(); n = struct.unpack_from('<H', d, i + 4)[0]; subs.append((tag, d[i + 6:i + 6 + n])); i += 6 + n
sd = dict(subs)
assert sd['EDID'] == b'HW_CampWolf\0' and sd['RNAM'] == bytes.fromhex('0a320100')  # WolfRace, as EncWolf
acbs = struct.unpack_from('<I', sd['ACBS'])[0]
assert acbs & 0x02 and not acbs & 0x08, hex(acbs)  # essential, does not respawn
ai = sd['AIDT']
assert ai[0] == 0 and ai[1] == 4 and ai[5] == 1 and ai[6] == 0, ai.hex()  # unaggressive, foolhardy, helps allies, NO aggro radius
assert struct.unpack_from('<III', ai, 8) == (0, 0, 0)
facs = [struct.unpack_from('<I', v)[0] for k, v in subs if k == 'SNAM']
assert facs == [0x000DB1, 0x05A1A4, 0x0D25A6, 0x0D263E], [hex(f) for f in facs]  # PlayerFaction, DunPlayerAllyFaction, friends
for bad in (0x000013, 0x02E893, 0x03E093, 0x03E691):  # Creature, Predator, SprigganPredator, Wolf
    assert bad not in facs
# the DLL places HW_CampWolf, swaps an older save's EncWolf camp wolf, and stops a fight only with you or a follower
assert 'constexpr RE::FormID kCampWolf = 0xC4F;' in hl and 'RE::Actor* SwapToCampWolf(RE::Actor* a_old)' in hl
assert 'player->PlaceObjectAtMe(CampWolfBase(), true);' in hl and 'PlaceObjectAtMe(f.encWolf' not in hl
assert 'PlaceObjectAtMe(CampWolfBase(), false);' in bc and 'RE::TESNPC*  CampWolfBase();' in bc
assert '{ "Hearthward.esp", 0xC4F }, "Night Wolf"' in fk
gp = hl[hl.index('void GuardPup(RE::Actor* a_pup, bool a_scan)'):hl.index('// 0.52.0: the Ledger runs at the Hunter')]
assert 'a_pup = SwapToCampWolf(a_pup);' in gp and 'FightsUs(a_pup, tgt)' in gp and 'kAngryWithPlayer' in gp
assert '"SetRelationshipRank"' in gp and 'kDunPlayerAllyFaction' in gp and 'kConfidence, 4.0f' in gp
assert 's_logs < 20' in gp  # no more once-a-second log lines
assert 'VERSION 0.53.11' in (R / 'CMakeLists.txt').read_text()
print('test_esp_05311: all passed')
