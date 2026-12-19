#!/usr/bin/env python3
"""0.53.15 Elsa Wolfsong is a Breton with the Chae-Eun High Poly Female Preset look, built into Hearthward (no Renzo patch):
Hearthward - Quests.esp stays ESL with Skyrim.esm as its only master; her NPC_ (0x800) is BretonRace with her own head parts
(CLFM 0x8D0, TXST 0x8D1-0x8D2, HDPT 0x8D3-0x8D8), every own form still 0x800-0xFFF and no duplicate ids; every shape in her baked
FaceGen matches a head part EDID of her PNAM list or of a hair extra part (HNAM), and no extra shape (e.g. SMP Hair Auto colliders) is
baked in; her FaceGen hair, eye and brow textures and the TXST records point at the bundled textures/Renzo/Hearthward/Elsa files, which
exist; her head skin keeps the standard female head textures; her face tint is 1024x1024 uncompressed with a full mip chain; the FOMOD
ships textures/Renzo (which holds her textures) and the old appearance patch is retired."""
import struct, sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(R / 'esp'))
import build_quests_esp as Q

def subs(d):
    i = 0
    while i < len(d):
        t = d[i:i + 4]; s = struct.unpack_from('<H', d, i + 4)[0]; yield t, d[i + 6:i + 6 + s]; i += 6 + s

b = (R / 'esp' / 'Hearthward - Quests.esp').read_bytes()
hs = struct.unpack_from('<I', b, 4)[0]
assert struct.unpack_from('<I', b, 8)[0] & 0x200, 'ESL flag'
assert [sd.rstrip(b'\0').decode() for st, sd in subs(b[24:24 + hs]) if st == b'MAST'] == ['Skyrim.esm'], 'Skyrim.esm must be the only master'
recs = []
def walk(o, end):
    while o < end:
        t, sz = b[o:o + 4], struct.unpack_from('<I', b, o + 4)[0]
        if t == b'GRUP':
            walk(o + 24, o + sz); o += sz; continue
        recs.append((t.decode(), struct.unpack_from('<I', b, o + 12)[0], list(subs(b[o + 24:o + 24 + sz])))); o += 24 + sz
walk(24 + hs, len(b))
own = [r for r in recs if r[1] >> 24 == 1]
assert all(0x800 <= r[1] & 0xFFFFFF <= 0xFFF for r in own) and len({r[1] for r in own}) == len(own)
by = {(t, f): s for t, f, s in recs}
O = 0x01000000
look = {('CLFM', O | 0x8D0), ('TXST', O | 0x8D1), ('TXST', O | 0x8D2)} | {('HDPT', O | i) for i in range(0x8D3, 0x8D9)}
assert look <= set(by), sorted(hex(f) for _, f in look - set(by))
assert (Q.ELSA_HAIRCOL, Q.ELSA_BROW_TXST, Q.ELSA_EYE_TXST, Q.ELSA_HEAD, Q.ELSA_BROWS, Q.ELSA_EYES, Q.ELSA_HAIR_HL1, Q.ELSA_HAIR_HL2, Q.ELSA_HAIR) == \
       (0x8D0, 0x8D1, 0x8D2, 0x8D3, 0x8D4, 0x8D5, 0x8D6, 0x8D7, 0x8D8)

npc = by[('NPC_', O | 0x800)]
g = lambda t: [d for tt, d in npc if tt == t]
assert struct.unpack('<I', g(b'RNAM')[0])[0] == 0x013741, 'Elsa must be BretonRace'
assert struct.unpack('<f', g(b'NAM7')[0])[0] == 50.0
assert struct.unpack('<I', g(b'HCLF')[0])[0] == O | 0x8D0
assert struct.unpack('<I', g(b'VTCK')[0])[0] == O | 0x801 and struct.unpack('<I', g(b'DOFT')[0])[0] == O | 0x802
pnam = [struct.unpack('<I', d)[0] for d in g(b'PNAM')]
assert pnam == [0x05150F, O | 0x8D3, 0x0EC1B2, O | 0x8D8, O | 0x8D5, O | 0x8D4], [hex(x) for x in pnam]
assert all(abs(v - 217 / 255) < 0.01 or abs(v - 219 / 255) < 0.01 for v in struct.unpack('<3f', g(b'QNAM')[0]))

edid = lambda key: dict(by[key])[b'EDID'].rstrip(b'\0').decode()
names = {0x05150F: 'FemaleMouthHumanoidDefault', 0x0EC1B2: 'MarksFemaleHumanoid00NoGash'}
parts = set()
for f in pnam:
    if f >> 24 == 1:
        assert ('HDPT', f) in by, hex(f)
        parts.add(edid(('HDPT', f)))
        for tt, d in by[('HDPT', f)]:
            if tt == b'HNAM':
                h = struct.unpack('<I', d)[0]; assert ('HDPT', h) in by; parts.add(edid(('HDPT', h)))
    else:
        parts.add(names[f])
assert edid(('HDPT', O | 0x8D3)) == '00KLH_FemaleHeadBreton'
for hid in range(0x8D3, 0x8D9):
    hsubs = dict(by[('HDPT', O | hid)])
    assert not (hsubs[b'DATA'][0] & 0x01), f'HDPT {hex(hid)} must not be Playable'
for hid in (0x8D3, 0x8D4, 0x8D6, 0x8D7, 0x8D8):
    assert b'MODL' not in dict(by[('HDPT', O | hid)]), f'High-poly/hair HDPT {hex(hid)} must omit vanilla MODL'
assert b'NAM1' not in dict(by[('HDPT', O | 0x8D4)]), 'High-poly brow HDPT 0x8D4 (371 verts) must not bind vanilla 102-vert FemaleHeadBrows*.tri'
for key in (('TXST', O | 0x8D1), ('TXST', O | 0x8D2)):
    for tt, d in by[key]:
        if tt == b'TX00':
            rel = d.rstrip(b'\0').decode().replace('\\', '/')
            assert rel.lower().startswith('renzo/hearthward/elsa/'), rel
            assert (R / 'assets' / 'textures' / rel).is_file(), rel

# FaceGen
nif = (R / 'assets' / 'meshes' / 'actors' / 'character' / 'FaceGenData' / 'FaceGeom' / 'Hearthward - Quests.esp' / '00000800.nif').read_bytes()
nl = nif.index(b'\n'); p = nl + 1
_, _, _, nb, _ = struct.unpack_from('<IBIII', nif, p); p += 17
for _ in range(3): p += 1 + nif[p]
nt = struct.unpack_from('<H', nif, p)[0]; p += 2
types = []
for _ in range(nt):
    ln = struct.unpack_from('<I', nif, p)[0]; p += 4; types.append(nif[p:p + ln].decode()); p += ln
tidx = struct.unpack_from(f'<{nb}H', nif, p); p += 2 * nb
bsz = struct.unpack_from(f'<{nb}I', nif, p); p += 4 * nb
ns, _ = struct.unpack_from('<II', nif, p); p += 8
strings = []
for _ in range(ns):
    ln = struct.unpack_from('<I', nif, p)[0]; p += 4; strings.append(nif[p:p + ln].decode()); p += ln
ng = struct.unpack_from('<I', nif, p)[0]; p += 4 + 4 * ng
shapes, texs = [], []
for bi in range(nb):
    t = types[tidx[bi]]; blk = nif[p:p + bsz[bi]]; p += bsz[bi]
    if t in ('BSDynamicTriShape', 'BSTriShape'):
        shapes.append(strings[struct.unpack_from('<i', blk, 0)[0]])
    elif t == 'BSShaderTextureSet':
        n = struct.unpack_from('<I', blk, 0)[0]; tp = 4; row = []
        for _ in range(n):
            ln = struct.unpack_from('<I', blk, tp)[0]; tp += 4; row.append(blk[tp:tp + ln].decode()); tp += ln
        texs.append(row)
assert p + 8 == len(nif), 'FaceGen NIF does not parse to its end'
assert set(shapes) == {'FemaleMouthHumanoidDefault', '00KLH_FemaleHeadBreton', '00HairFemaleSGaura', '00HairLineFemaleSGaura',
                       '00HairlineFemaleSG', 'FemaleEyesHumanBlueStar', 'ALT1_HP_FemaleBrowsHuman03'}, shapes
for s in shapes:
    assert s in parts, f'FaceGen shape {s} has no matching head part {sorted(parts)}'
assert not any(s.startswith('SMPA_') for s in shapes)
flat = [t for row in texs for t in row if t]
bundled = sorted(t for t in flat if 'renzo\\hearthward\\elsa' in t.lower())
assert len(bundled) == 7, bundled
for t in flat:
    assert t.lower().startswith('textures\\'), t
    assert not any(k in t.lower() for k in ('sghairs', 'altfacialhair', 'eyebluestar', 'chargen', 'ks hairdo')), t
    rel = t[len('textures\\'):].replace('\\', '/')
    if 'renzo' in rel.lower():
        assert (R / 'assets' / 'textures' / rel).is_file(), t
head = [row for row in texs if any('facetint' in t.lower() for t in row)][0]
assert head[0].lower() == 'textures\\actors\\character\\female\\femalehead.dds', head
assert head[6].lower() == 'textures\\actors\\character\\facegendata\\facetint\\hearthward - quests.esp\\00000800.dds', head
files = sorted(x.name for x in (R / 'assets' / 'textures' / 'Renzo' / 'Hearthward' / 'Elsa').iterdir())
assert files == ['ElsaBrows.dds', 'ElsaBrows_n.dds', 'ElsaEyes.dds', 'ElsaHair.dds', 'ElsaHair_n.dds', 'ElsaHairline.dds', 'ElsaHairline_n.dds'], files

# face tint
d = (R / 'assets' / 'textures' / 'actors' / 'character' / 'FaceGenData' / 'FaceTint' / 'Hearthward - Quests.esp' / '00000800.dds').read_bytes()
assert d[:4] == b'DDS '
h, w = struct.unpack_from('<II', d, 12); mips = struct.unpack_from('<I', d, 28)[0]
assert (w, h) == (1024, 1024) and mips == 11, (w, h, mips)
assert struct.unpack_from('<I', d, 88)[0] == 32 and d[84:88] == b'\0\0\0\0', 'uncompressed 32-bit'
assert len(d) == 128 + sum(4 * max(1, w >> i) * max(1, h >> i) for i in range(mips))

fo = (R / 'tools' / 'fomod' / 'ModuleConfig.xml').read_text()
assert 'folder source="textures/Renzo" destination="textures/Renzo"' in fo
assert 'retired' in (R / 'esp' / 'build_appearance_esp.py').read_text()

# 0.53.18 regression: verify 00000800.nif NiSkinPartition blocks have no legacy LE has_vw/has_bi and no duplicate partition bones
_p = nif.index(b'\n') + 1
_, _, _, _nb, _ = struct.unpack_from('<IBIII', nif, _p); _p += 17
for _ in range(3): _p += 1 + nif[_p]
_nt = struct.unpack_from('<H', nif, _p)[0]; _p += 2
_types = []
for _ in range(_nt):
    _ln = struct.unpack_from('<I', nif, _p)[0]; _p += 4
    _types.append(nif[_p:_p+_ln].decode('ascii')); _p += _ln
_bti = struct.unpack_from(f'<{_nb}H', nif, _p); _p += 2 * _nb
_bsz = struct.unpack_from(f'<{_nb}I', nif, _p); _p += 4 * _nb
_ns, _ = struct.unpack_from('<II', nif, _p); _p += 8
for _ in range(_ns):
    _ln = struct.unpack_from('<I', nif, _p)[0]; _p += 4 + _ln
_ng = struct.unpack_from('<I', nif, _p)[0]; _p += 4 + 4 * _ng
_sp_cnt = 0
for _i in range(_nb):
    _blk = nif[_p:_p+_bsz[_i]]; _p += _bsz[_i]
    if _types[_bti[_i]] == 'NiSkinPartition':
        _sp_cnt += 1
        _nparts = struct.unpack_from('<I', _blk, 0)[0]
        _ds = struct.unpack_from('<I', _blk, 4)[0]
        _pp = 20 + _ds
        for _ in range(_nparts):
            _pnv, _pnt, _pnb, _pns, _pnbpv = struct.unpack_from('<5H', _blk, _pp); _pp += 10
            _pbones = struct.unpack_from(f'<{_pnb}H', _blk, _pp); _pp += 2 * _pnb
            assert len(_pbones) == len(set(_pbones)), f'Duplicate bone indices in NiSkinPartition {_i}: {_pbones}'
            _hv = _blk[_pp]; _pp += 1
            if _hv: _pp += 2 * _pnv
            _hvw = _blk[_pp]; _pp += 1
            assert _hvw == 0, f'Legacy LE has_vertex_weights=1 in SSE NiSkinPartition {_i}'
            _sls = struct.unpack_from(f'<{_pns}H', _blk, _pp); _pp += 2 * _pns
            _hf = _blk[_pp]; _pp += 1
            if _hf: _pp += 6 * _pnt if _pns == 0 else sum(2 * _s for _s in _sls)
            _hbi = _blk[_pp]; _pp += 1
            assert _hbi == 0, f'Legacy LE has_bone_indices=1 in SSE NiSkinPartition {_i}'
            _pp += 10 + 6 * _pnt
        assert _pp == len(_blk), f'NiSkinPartition {_i} trailing bytes'
assert _sp_cnt == 7, _sp_cnt

# 0.53.18 regression: verify ALL 100 Elsa .fuz files use valid Microsoft xWMAEncode XWMA (fmt=18, nBlockAlign=2230, dpds)
_fuz_dir = R / 'assets' / 'Sound' / 'Voice' / 'Hearthward - Quests.esp' / 'HW_ElsaVoice'
_fuz_files = sorted(_fuz_dir.glob('*.fuz'))
assert len(_fuz_files) == 100, f'Expected 100 Elsa .fuz files, got {len(_fuz_files)}'
for _fp in _fuz_files:
    _raw = _fp.read_bytes()
    assert _raw[:4] == b'FUZE', f'{_fp.name}: bad FUZE magic'
    _ver, _lip_sz = struct.unpack_from('<II', _raw, 4)
    _xwm = _raw[12 + _lip_sz:]
    assert _xwm[:4] == b'RIFF' and _xwm[8:12] == b'XWMA', f'{_fp.name}: not RIFF/XWMA'
    _fi = _xwm.index(b'fmt ')
    _fsz = struct.unpack_from('<I', _xwm, _fi + 4)[0]
    _tag, _ch, _sr, _br, _ba, _bps = struct.unpack_from('<HHIIHH', _xwm, _fi + 8)
    assert _fsz == 18 and _tag == 0x161 and _ch == 1 and _sr == 44100 and _ba == 2230, (
        f'{_fp.name}: invalid XWMA fmt (fsz={_fsz}, tag={hex(_tag)}, ch={_ch}, sr={_sr}, ba={_ba})'
    )
    assert b'dpds' in _xwm[:128], f'{_fp.name}: missing dpds chunk'

print(f'0.53.15 Elsa Breton look OK ({len(own)} own forms, {len(shapes)} FaceGen shapes matched, {len(bundled)} bundled texture slots)')
