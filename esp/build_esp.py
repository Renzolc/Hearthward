#!/usr/bin/env python3
"""Write Renzo-Hearthward.esp (M0) from scratch: ESL-flagged, master Skyrim.esm only.

Records (file-local IDs, index 01 = this plugin):
  0x800 MGEF HW_M0_SummonTestDomeEffect  Script archetype, self, fire-and-forget, no script attached
  0x801 SPEL HW_M0_SummonTestDome        lesser power that toggles the test lair (the DLL reacts)
  0x802 STAT HW_M0_TestDome              visual dome, mesh ruse\\necrosphere.nif (Tentapalooza.bsa, no collision)
"""
import struct, sys
from pathlib import Path

OWN = 0x01000000  # 1 master -> own records use index 01

def sub(tag, data):
    assert len(data) < 0x10000
    return tag.encode() + struct.pack('<H', len(data)) + data

def z(s):
    return s.encode('cp1252') + b'\0'

def record(tag, fid, subs, flags=0):
    body = b''.join(subs)
    return tag.encode() + struct.pack('<IIIIHH', len(body), flags, fid, 0, 44, 0) + body

def grup(label, recs):
    body = b''.join(recs)
    return b'GRUP' + struct.pack('<I4sIIHH', 24 + len(body), label.encode(), 0, 0, 0, 0) + body

def mgef():
    flags = 0x200 | 0x400 | 0x800 | 0x04000000      # no duration, no magnitude, no area, painless
    d = struct.pack('<IfIii', flags, 0.0, 0, -1, -1)   # flags, base cost, assoc item, skill, resist AV
    d += struct.pack('<HH', 0, 0)                      # counter effect count, pad
    d += struct.pack('<IfIIIIfff', 0, 0.0, 0, 0, 0, 0, 0.0, 0.0, 0.0)  # light, taper wt, hit/ench shader, min skill, area, cast time, taper curve, taper dur
    d += struct.pack('<f', 0.0)                        # second AV weight
    d += struct.pack('<Ii', 1, -1)                     # archetype 1 = Script, actor value none
    d += struct.pack('<II', 0, 0)                      # projectile, explosion
    d += struct.pack('<IIi', 1, 0, -1)                 # cast type fire&forget, delivery self, second AV none
    d += struct.pack('<III', 0, 0, 0)                  # casting art, hit art, impact data set
    d += struct.pack('<fIfI', 0.0, 0, 1.0, 0)          # skill usage mult, dual art, dual scale, enchant art
    d += struct.pack('<IIIII', 0, 0, 0, 0, 0)          # hit visuals, enchant visuals, equip ability, IMAD, perk
    d += struct.pack('<Iff', 1, 0.0, 0.0)              # sound level normal, AI score, AI delay
    assert len(d) == 152, len(d)
    return record('MGEF', OWN | 0x800, [
        sub('EDID', z('HW_M0_SummonTestDomeEffect')),
        sub('FULL', z('Raise Test Lair')),
        sub('DATA', d),
        sub('DNAM', z('Raises or dismisses the Hearthward M0 test lair.')),
    ])

def spel():
    spit = struct.pack('<IIIfIIffI', 0, 0x1, 3, 0.0, 1, 0, 0.0, 0.0, 0)  # cost 0, manual cost, lesser power, F&F, self
    return record('SPEL', OWN | 0x801, [
        sub('EDID', z('HW_M0_SummonTestDome')),
        sub('OBND', b'\0' * 12),
        sub('FULL', z('Hearthward: Test Lair (M0)')),
        sub('ETYP', struct.pack('<I', 0x00025BEE)),     # VoiceEquipSlot, like vanilla powers
        sub('DESC', z('M0 prototype. Raise the test lair here, or dismiss it.')),
        sub('SPIT', spit),
        sub('EFID', struct.pack('<I', OWN | 0x800)),
        sub('EFIT', struct.pack('<fII', 0.0, 0, 0)),
    ])

def stat():
    return record('STAT', OWN | 0x802, [
        sub('EDID', z('HW_M0_TestDome')),
        sub('OBND', struct.pack('<6h', -296, -296, -296, 296, 296, 296)),
        sub('MODL', z('ruse\\necrosphere.nif')),
        sub('DNAM', bytes.fromhex('0000b4420000000000000000')),  # max angle 90, no material
    ])

def tes4(nrec):
    hedr = struct.pack('<fiI', 1.71, nrec, 0x803)
    return record('TES4', 0, [
        sub('HEDR', hedr),
        sub('CNAM', z('Renzo')),
        sub('SNAM', z('Hearthward M0 prototype. Inspired by Tentapalooza.')),
        sub('MAST', z('Skyrim.esm')),
        sub('DATA', b'\0' * 8),
    ], flags=0x200)  # ESL

def main(out):
    recs = [('MGEF', [mgef()]), ('SPEL', [spel()]), ('STAT', [stat()])]
    data = tes4(3) + b''.join(grup(l, r) for l, r in recs)
    Path(out).write_bytes(data)
    print(f'wrote {out} ({len(data)} bytes)')

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'Renzo-Hearthward.esp')
