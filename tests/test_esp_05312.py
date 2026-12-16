# Hearthward 0.53.12 checks (host only): the camp wolf as a real follower you can name (Hearthward - Quests.esp).
# SPDX-License-Identifier: GPL-3.0-or-later
import json
import struct
import zlib
from pathlib import Path
R = Path(__file__).resolve().parent.parent
esp = (R / 'esp' / 'Hearthward - Quests.esp').read_bytes()
hs = struct.unpack_from('<I', esp, 4)[0]
assert esp[:4] == b'TES4' and int.from_bytes(esp[8:12], 'little') & 0x200, 'ESL flag'
recs, parent = {}, {}
def subs(d):
    out, i = [], 0
    while i < len(d):
        t = d[i:i + 4].decode(); n = struct.unpack_from('<H', d, i + 4)[0]; out.append((t, d[i + 6:i + 6 + n])); i += 6 + n
    return out
hdr = subs(esp[24:24 + hs])
assert [v for t, v in hdr if t == 'MAST'] == [b'Skyrim.esm\0'], 'Skyrim.esm the only master'
def walk(o, end, par=None):
    while o < end:
        t = esp[o:o + 4]; s = struct.unpack_from('<I', esp, o + 4)[0]
        if t == b'GRUP':
            label, gt = struct.unpack_from('<Ii', esp, o + 8)
            walk(o + 24, o + s, label if gt == 7 else par); o += s; continue
        fl, fid = struct.unpack_from('<II', esp, o + 8); d = esp[o + 24:o + 24 + s]
        if fl & 0x40000:
            d = zlib.decompress(d[4:])
        recs[fid] = (t.decode(), subs(d)); parent[fid] = par; o += 24 + s
walk(24 + hs, len(esp))
own = [f for f in recs if f >> 24 == 1]
assert all(0x800 <= f & 0xFFFFFF <= 0xFFF for f in own) and len(own) <= 2048
assert struct.unpack_from('<fiI', dict(hdr)['HEDR'])[1] == len(recs), 'HEDR record count'
g = lambda fid, tag: [v for t, v in recs[fid][1] if t == tag]
WOLF, RACE = 0x01000901, 0x01000900
# the race: vanilla WolfRace, talkable, can open doors
t, _ = recs[RACE]; assert t == 'RACE'
assert g(RACE, 'EDID') == [b'HW_CampWolfRace\0']
fl = struct.unpack_from('<I', g(RACE, 'DATA')[0], 32)[0]
van = json.loads((R / 'esp' / 'wolfrace_vanilla.json').read_text())['subs']
vfl = struct.unpack_from('<I', bytes.fromhex([h for tt, h in van if tt == 'DATA'][0]), 32)[0]
assert fl == (vfl | 0x200000) & ~0x100000 and vfl & 0x100000 and not vfl & 0x200000, (hex(fl), hex(vfl))
assert len(recs[RACE][1]) == len(van) and [t for t, _ in recs[RACE][1]] == [t for t, _ in van]
assert b'skeleton.nif' in b''.join(g(RACE, 'ANAM'))
# the companion: HW_CampWolf's AI on the new race, essential, follower factions
t, _ = recs[WOLF]; assert t == 'NPC_' and g(WOLF, 'EDID') == [b'HW_CampWolfCompanion\0'] and g(WOLF, 'FULL') == [b'Camp Wolf\0']
assert struct.unpack('<I', g(WOLF, 'RNAM')[0])[0] == RACE
ai = g(WOLF, 'AIDT')[0]; assert ai[0] == 0 and ai[1] == 4 and ai[6] == 0 and struct.unpack_from('<III', ai, 8) == (0, 0, 0)
assert struct.unpack_from('<I', g(WOLF, 'ACBS')[0])[0] & 0x02, 'essential'
facs = [struct.unpack_from('<IB', v) for v in g(WOLF, 'SNAM')]
assert (0x05C84E, 0xFF) in facs and (0x05C84D, 0) in facs and (0x000DB1, 0) in facs and not any(f == 0x03E691 for f, _ in facs)
def conds(fid):
    return [(struct.unpack_from('<H', v, 8)[0], struct.unpack_from('<I', v, 12)[0], struct.unpack_from('<f', v, 4)[0], v[0] >> 5) for v in g(fid, 'CTDA')]
wolf_infos = [f for f in own if recs[f][0] == 'INFO' and (72, WOLF, 1.0, 0) in conds(f)]
assert len(wolf_infos) == 11, len(wolf_infos)
for f in wolf_infos:
    snd = struct.unpack_from('<I', g(f, 'TRDT')[0], 16)[0]
    assert snd in (0x10F685, 0x0E6532), (hex(f), hex(snd))  # NPCWolfBark / NPCWolfBreathe, no voice file
    assert not any(fn in (69, 426) for fn, *_ in conds(f)), hex(f)  # no dog race / voice condition left
    assert g(f, 'NAM1')[0].startswith(b'(The wolf')
# recruit: under "Follow me. I need your help.", no fragment, only while no other animal follows; refused otherwise
assert parent[0x01000910] == 0x0B0EE6 and parent[0x01000911] == 0x0B0EE6
assert not g(0x01000910, 'VMAD') and (74, 0x05C84A, 0.0, 0) in conds(0x01000910) and (74, 0x05C84A, 0.0, 1) in conds(0x01000911)
assert (71, 0x05C84E, 0.0, 0) in conds(0x01000910)
# clones of the vanilla dog companion INFOs keep their fragments
for fid, topic in ((0x01000912, 0x05C80C), (0x01000913, 0x060020), (0x01000914, 0x075083), (0x01000915, 0x075084), (0x01000916, 0x026E0E)):
    assert parent[fid] == topic and g(fid, 'VMAD'), hex(fid)
assert b'pDialogueFollower' in g(0x01000912, 'VMAD')[0]
# naming: a top-level player branch of our own quest; the line says goodbye (the window opens after the dialogue)
assert recs[0x01000903][0] == 'DLBR' and struct.unpack('<I', g(0x01000903, 'DNAM')[0])[0] == 1 and struct.unpack('<I', g(0x01000903, 'SNAM')[0])[0] == 0x01000904
assert struct.unpack('<I', g(0x01000903, 'QNAM')[0])[0] == 0x01000902 and recs[0x01000902][0] == 'QUST'
assert g(0x01000904, 'FULL') == [b"I'm going to give you a name.\0"] and struct.unpack('<I', g(0x01000904, 'BNAM')[0])[0] == 0x01000903
assert parent[0x01000917] == 0x01000904 and struct.unpack_from('<H', g(0x01000917, 'ENAM')[0])[0] & 1
assert dict(recs[0x01000905][1])['SNAM'] == b'HELO' and sum(1 for f in wolf_infos if parent[f] == 0x01000905) == 3
# the DLL
hl = (R / 'src' / 'HunterLedger.inl').read_text()
bc = (R / 'src' / 'Bundles.cpp').read_text()
mc = (R / 'src' / 'Menu.cpp').read_text()
assert 'kWolfMateNPC = 0x901' in hl and 'kWolfInfoRecruit = 0x910' in hl and 'kWolfInfoDismiss = 0x912' in hl and 'kWolfInfoName = 0x917' in hl
assert 'CallFollowerScript("SetAnimal", a_wolf)' in hl and 'CallFollowerScript("DismissAnimal", nullptr)' in hl and '"DialogueFollowerScript"sv' in hl
assert 'RE::TESNPC* WantedWolfBase()' in hl and 'auto* base = WantedWolfBase();' in hl
assert 'w->SetDisplayName(WolfDisplayName(), true);' in hl and 'g_hunter.wolfName.empty() ? std::string("Camp Wolf")' in hl
assert 'add.push_back(mine);' in hl and 'WolfMateTick(a_player);' in hl and '::HW::Menu::OpenWolfName(' in hl
uw = bc[bc.index('void UseWolf()'):bc.index('void UseWolf()') + 900]
assert uw.index('if (IsWolfMate(w))') < uw.index('FeedWolf();'), 'the talkable wolf is not toggled by activating it; the pup is still fed'
assert "OpenRecord('HWWN', 1)" in bc and "a_type == 'HWWN'" in bc and 'std::string   wolfName;' in bc and 'InitWolfMate();' in bc
assert 'WolfTopicEnd(info, RE::TESForm::LookupByID<RE::Actor>(who));' in bc
assert 'SKSEMenuFramework::AddWindow(RenderWolfName, true)' in mc and 'Bundles::NameWolf(' in mc
assert 'VERSION 0.53.12' in (R / 'CMakeLists.txt').read_text()
print(f'test_esp_05312: all passed ({len(wolf_infos)} wolf INFOs)')
