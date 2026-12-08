# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""0.44.1 structural check of Hearthward's generated NIFs against the sizes the SSE format dictates (and the vanilla tower base's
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
                'bhkListShape', 'bhkConvexVerticesShape', 'NiAlphaProperty'}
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
                if not (0 <= s_ < len(B) and T[s_] == 'bhkConvexVerticesShape'): p.append(f'{i} list sub-shape ref {s_}')
            nf = struct.unpack_from('<I', b, o + 4 + 4 * ns + 4 + 24)[0]
            if nf != ns: p.append(f'{i} list filter count {nf} != {ns}')
        if t == 'bhkConvexVerticesShape':
            nv = struct.unpack_from('<I', b, o + 32)[0]
            npl = struct.unpack_from('<I', b, o + 36 + 16 * nv)[0]
            exp = 36 + 16 * nv + 4 + 16 * npl
            if sz != exp: p.append(f'{i} bhkConvexVerticesShape size {sz} != {exp}')
            if not (4 <= nv <= 120): p.append(f'{i} {nv} hull vertices')
            if npl < 4: p.append(f'{i} {npl} planes')
        if t == 'NiAlphaProperty' and sz != 15: p.append(f'{i} NiAlphaProperty size {sz}')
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
