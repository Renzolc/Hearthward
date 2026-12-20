#!/usr/bin/env python3
"""Verify 5-layer progressive Runic Ward & Wayfarer NIFs, 5+5 real QUST records, 2 ACTI records, and ESL <= 2048."""
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

def nif_strings(path):
    data = path.read_bytes()
    nl = data.index(b'\n')
    off = nl + 1
    ver, end, uver, nblk = struct.unpack_from('<IBII', data, off); off += 13
    uver2 = struct.unpack_from('<I', data, off)[0]; off += 4
    for _ in range(3):
        ln = data[off]; off += 1 + ln
    ntypes = struct.unpack_from('<H', data, off)[0]; off += 2
    for _ in range(ntypes):
        ln = struct.unpack_from('<I', data, off)[0]; off += 4 + ln
    off += nblk * 2  # type indices
    off += nblk * 4  # block sizes
    nstr, _maxl = struct.unpack_from('<II', data, off); off += 8
    strs = []
    for _ in range(nstr):
        ln = struct.unpack_from('<I', data, off)[0]; off += 4
        strs.append(data[off:off+ln].decode('latin1'))
        off += ln
    return set(strs)

# 1. Check NIF tier & crown nodes
rw_s = nif_strings(ROOT / 'assets/meshes/Renzo/Hearthward/RunicWardTotem.nif')
wf_s = nif_strings(ROOT / 'assets/meshes/Renzo/Hearthward/WayfarerTotem.nif')
for k in range(1, 6):
    assert f'HW_RW_Tier_{k}' in rw_s, f'Missing HW_RW_Tier_{k} in RunicWardTotem.nif'
    assert f'HW_WF_Tier_{k}' in wf_s, f'Missing HW_WF_Tier_{k} in WayfarerTotem.nif'
for k in range(0, 6):
    assert f'HW_Crown_{k}' in rw_s, f'Missing HW_Crown_{k} in RunicWardTotem.nif'
    assert f'HW_Crown_{k}' in wf_s, f'Missing HW_Crown_{k} in WayfarerTotem.nif'

# 2. Check Hearthward.esp ESL flag, <= 2048 own forms, 10 QUSTs, 2 ACTIs
esp = (ROOT / 'esp/Hearthward.esp').read_bytes()
rec_size = struct.unpack_from('<I', esp, 4)[0]
flags = struct.unpack_from('<I', esp, 8)[0]
assert flags & 0x200, 'Hearthward.esp must be ESL-flagged'

own_fids = []
records = {}
def walk(pos, end):
    while pos < end:
        t = esp[pos:pos+4]
        sz = struct.unpack_from('<I', esp, pos+4)[0]
        if t == b'GRUP':
            walk(pos + 24, pos + sz)
            pos += sz
        else:
            fid = struct.unpack_from('<I', esp, pos+12)[0]
            body = esp[pos+24:pos+24+sz]
            if (fid >> 24) == 1:
                low = fid & 0xFFFFFF
                own_fids.append(low)
                # parse EDID
                edid = ''
                so = 0
                stages = []
                while so + 6 <= len(body):
                    st = body[so:so+4]
                    ssz = struct.unpack_from('<H', body, so+4)[0]
                    sd = body[so+6:so+6+ssz]
                    if st == b'EDID':
                        edid = sd.rstrip(b'\0').decode('latin1')
                    elif st == b'INDX' and t == b'QUST' and len(sd) >= 2:
                        stages.append(struct.unpack_from('<H', sd, 0)[0])
                    so += 6 + ssz
                records[low] = (t.decode(), edid, stages)
            pos += 24 + sz

walk(24 + rec_size, len(esp))
assert len(own_fids) <= 2048, f'ESL form limit exceeded: {len(own_fids)} > 2048'
assert len(own_fids) == len(set(own_fids)), 'Duplicate own FormIDs in Hearthward.esp'

expected_qusts = {
    0x803: 'HW_RunicQ1', 0x816: 'HW_RunicQ2', 0x826: 'HW_RunicQ3', 0x8AE: 'HW_RunicQ4', 0xDA5: 'HW_RunicQ5',
    0x9D4: 'HW_WayfarerQ1', 0x9D5: 'HW_WayfarerQ2', 0x9DA: 'HW_WayfarerQ3', 0x9DB: 'HW_WayfarerQ4', 0x9FB: 'HW_WayfarerQ5',
}
for fid, edid in expected_qusts.items():
    assert fid in records, f'Missing QUST 0x{fid:03X} ({edid})'
    rt, re_, stages = records[fid]
    assert rt == 'QUST' and re_ == edid, f'0x{fid:03X}: expected QUST {edid}, got {rt} {re_}'
    for st in (10, 20, 100):
        assert st in stages, f'{edid} missing stage {st} (has {stages})'

for fid, edid in [(0x9FC, 'HW_RunicWardTotemActi'), (0x9FE, 'HW_WayfarerTotemActi')]:
    assert fid in records and records[fid][0] == 'ACTI' and records[fid][1] == edid, f'Missing ACTI {edid}'

print(f'test_layered_totems: OK (ESL {len(own_fids)}/2048, 5+5 QUSTs, 2 ACTIs, 5-layer NIFs verified)')
