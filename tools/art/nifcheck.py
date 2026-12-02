# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""Strict structural check of an SSE NIF written by nifwrite.py: every block must parse to exactly its size in the
header (the engine reads blocks back to back, so one missing field shifts every block after it).
usage: nifcheck.py <nif> ...   exit 1 on any problem"""
import os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'preview'))
import nif


def check(path):
    n = nif.parse(path)
    probs = []
    if n['bsver'] != 100:
        probs.append(f"BSVER {n['bsver']} (SSE is 100)")
    S = n['strings']
    for i, (t, o, sz) in enumerate(n['blocks']):
        r = nif.R(n['b'], o)
        end = o + sz
        if t in ('BSFadeNode', 'NiNode'):
            av = nif.avobj(r, S); k = r.u('I'); r.o += 4 * k; e = r.u('I'); r.o += 4 * e
        elif t == 'BSXFlags':
            r.u('Ii')
        elif t == 'NiAlphaProperty':
            r.u('I'); ne = r.u('I'); r.o += 4 * ne; r.u('i'); r.u('HB')
        elif t == 'BSEffectShaderProperty':
            if not nif.shader(n, i).get('end_ok'):
                probs.append(f'block {i} {t}: size mismatch')
            continue
        elif t == 'BSTriShape':
            av = nif.trishape(n, i, r)[0]
            if not av.get('end_ok'):
                probs.append(f"block {i} {t} '{av['name']}': size mismatch (particle data size {av.get('particle_size')})")
            continue
        else:
            probs.append(f'block {i}: unexpected type {t}')
            continue
        if r.o != end:
            probs.append(f'block {i} {t}: parsed {r.o - o} of {sz} bytes')
    # string indices in range
    for i, (t, o, sz) in enumerate(n['blocks']):
        if t in ('BSFadeNode', 'NiNode', 'BSTriShape', 'BSXFlags'):
            si = struct.unpack_from('<I', n['b'], o)[0]
            if si != 0xFFFFFFFF and si >= len(S):
                probs.append(f'block {i} {t}: name string index {si} out of range')
    end = n['blocks'][-1][1] + n['blocks'][-1][2]
    if len(n['b']) != end + 4 + 4 * len(n['roots']):
        probs.append('footer/file length mismatch')
    return probs


if __name__ == '__main__':
    bad = 0
    for p in sys.argv[1:]:
        pr = check(p)
        print(f"{p}: {'OK' if not pr else str(len(pr)) + ' problem(s)'}")
        for x in pr:
            print('   ', x)
        bad += len(pr)
    sys.exit(1 if bad else 0)
