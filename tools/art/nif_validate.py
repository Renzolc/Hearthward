# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""0.44.1 (0.44.4: box collision) structural check of Hearthward's generated NIFs against the sizes the SSE format dictates (and the vanilla tower base's
own blocks): header, every block's size from the spec (not from the writer), the collision chain, the shapes' counts. A block whose
declared size differs from the spec size shifts every field after it: the game then reads garbage (0.44.0 crashed that way).
usage: nif_validate.py <dir> ..."""
import struct, sys, os, glob
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'preview'))
import nif

def check(path):
    p = []
    n = nif.parse(path); b = n['b']; B = n['blocks']; T = [t for t, _, _ in B]
    if n['bsver'] != 100: p.append(f"bsver {n['bsver']}")
    ok_types = {'BSFadeNode', 'BSXFlags', 'BSTriShape', 'BSLightingShaderProperty', 'BSShaderTextureSet', 'bhkCollisionObject', 'bhkRigidBody',
                'bhkListShape', 'bhkBoxShape', 'bhkConvexTransformShape', 'NiAlphaProperty', 'NiNode'}
    for t in set(T) - ok_types: p.append('unexpected block type ' + t)
    for i, (t, o, sz) in enumerate(B):
        if t == 'BSXFlags' and sz != 8: p.append(f'{i} BSXFlags size {sz}')
        if t == 'bhkCollisionObject' and sz != 10: p.append(f'{i} bhkCollisionObject size {sz}')
        if t == 'bhkRigidBody':
            if sz != 250: p.append(f'{i} bhkRigidBody size {sz} != 250')
            shp = struct.unpack_from('<i', b, o)[0]
            if not (0 <= shp < len(B) and T[shp] == 'bhkListShape'): p.append(f'{i} rigid body shape ref {shp}')
            # mass 0 (fixed): the float 0 at the vanilla offset; motion type 5, the tower base's static values
            if b[o + sz - 6 - 12 - 8: o + sz - 6 - 12] != bytes.fromhex('0501010000000300'): p.append(f'{i} rigid body motion/quality bytes')
        if t == 'bhkListShape':
            ns = struct.unpack_from('<I', b, o)[0]
            exp = 4 + 4 * ns + 4 + 24 + 4 + 4 * ns
            if sz != exp: p.append(f'{i} bhkListShape size {sz} != {exp}')
            subs = struct.unpack_from('<%di' % ns, b, o + 4)
            for s_ in subs:
                if not (0 <= s_ < len(B) and T[s_] == 'bhkConvexTransformShape'): p.append(f'{i} list sub-shape ref {s_}')
            nf = struct.unpack_from('<I', b, o + 4 + 4 * ns + 4 + 24)[0]
            if nf != ns: p.append(f'{i} list filter count {nf} != {ns}')
        if t == 'bhkConvexTransformShape':
            if sz != 84: p.append(f'{i} bhkConvexTransformShape size {sz} != 84')
            ch = struct.unpack_from('<i', b, o)[0]
            if not (0 <= ch < len(B) and T[ch] == 'bhkBoxShape'): p.append(f'{i} transform child ref {ch}')
            f = struct.unpack_from('<16f', b, o + 20)
            if any(abs(f[k]) > 1e-6 for k in (3, 7, 11, 15)): p.append(f'{i} transform w not 0')
        if t == 'bhkBoxShape':
            if sz != 32: p.append(f'{i} bhkBoxShape size {sz} != 32')
            r_ = struct.unpack_from('<f', b, o + 4)[0]; he = struct.unpack_from('<3f', b, o + 16)
            if not (0 < r_ <= 0.1 + 1e-6) or min(he) <= 0: p.append(f'{i} box radius {r_} / half extents {he}')
        if t == 'NiAlphaProperty' and sz != 15: p.append(f'{i} NiAlphaProperty size {sz}')
        if t == 'BSLightingShaderProperty':
            st = struct.unpack_from('<I', b, o)[0]
            if st == 0:
                if sz != 100:
                    p.append(f'{i} BSLightingShaderProperty(Default) size {sz} != 100')
                else:
                    import math
                    _, _, _, _, f1, f2, uo0, uo1, us0, us1, tset, er, eg, eb, em, clamp, alpha, refr, gloss, sr, sg, sb, sstr, le1, le2 = struct.unpack_from('<IiIiII2f2fi3ffIfff3ffff', b, o)
                    if not (0 <= tset < len(B) and T[tset] == 'BSShaderTextureSet'):
                        p.append(f'{i} BSLightingShaderProperty texset ref {tset}')
                    if clamp not in (0, 1, 2, 3):
                        p.append(f'{i} BSLightingShaderProperty invalid texture_clamp {clamp} (0x{clamp:08x})')
                    if not (0.0 <= alpha <= 1.0):
                        p.append(f'{i} BSLightingShaderProperty alpha {alpha}')
                    if not (0.0 <= refr <= 1.0):
                        p.append(f'{i} BSLightingShaderProperty refraction {refr}')
                    if not all(math.isfinite(x) for x in (uo0, uo1, us0, us1, er, eg, eb, em, alpha, refr, gloss, sr, sg, sb, sstr, le1, le2)):
                        p.append(f'{i} BSLightingShaderProperty non-finite float')
                    if (f2 & 0x40) and 0 <= tset < len(B) and T[tset] == 'BSShaderTextureSet':
                        to_o = B[tset][1]
                        nt = struct.unpack_from('<I', b, to_o)[0]; tp = to_o + 4; slots = []
                        for _ in range(nt):
                            ln = struct.unpack_from('<I', b, tp)[0]; tp += 4
                            slots.append(b[tp:tp + ln].decode('latin1')); tp += ln
                        if len(slots) <= 2 or not slots[2]:
                            p.append(f'{i} BSLightingShaderProperty SLSF2_Glow_Map set without glow texture in slot 2')
        if t == 'NiNode':   # 0.52.0 the Trophy Rack's slot nodes: NiAVObject (no properties in SSE) + children + effects
            r = nif.R(b, o); r.u('I'); ne = r.u('I'); r.o += 4 * ne; r.u('i'); r.u('I'); r.u('13f'); r.u('i')
            nc = r.u('I'); kids = struct.unpack_from('<%di' % nc, b, r.o) if nc else (); r.o += 4 * nc; nf = r.u('I'); r.o += 4 * nf
            if r.o - o != sz: p.append(f'{i} NiNode size {sz} != {r.o - o}')
            for k in kids:
                if not (0 <= k < len(B) and T[k] in ('BSTriShape', 'NiNode')): p.append(f'{i} NiNode child ref {k}')
    # root: BSFadeNode with the collision object (when there is one) in its collision slot
    r = nif.R(b, B[0][1]); r.u('I'); ne = r.u('I'); r.o += 4 * ne; r.u('i'); r.u('I'); r.u('13f'); coll = r.u('i')
    has_shape = 'bhkRigidBody' in T
    if has_shape and (coll < 0 or T[coll] != 'bhkCollisionObject'): p.append('root has no collision object')
    if not has_shape and coll != -1: p.append('root collision slot set with no shapes')
    # the trailing root list
    last = B[-1]
    if last[1] + last[2] + 4 + 4 * len(n['roots']) != len(b): p.append('file length / footer mismatch')
    return p, len(B)

if __name__ == '__main__':
    bad = 0
    for d in sys.argv[1:]:
        for f in sorted(glob.glob(os.path.join(d, '**', '*.nif'), recursive=True)):
            if os.path.basename(f).startswith('_ground') or os.path.basename(f) == 'HearthwardDome.nif': continue  # (the dome is a 0.4x effect mesh with its own blocks)
            pr, nb = check(f)
            bad += len(pr)
            print(('FAIL ' if pr else 'ok   ') + os.path.relpath(f, d) + f' ({nb} blocks)' + ''.join('\n   ' + x for x in pr))
    print('nif_validate:', bad, 'problem(s)')
    sys.exit(1 if bad else 0)
