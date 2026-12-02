# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""Minimal SSE NIF writer (20.2.0.7, user 12, BSVER 100): one BSFadeNode with BSTriShape children, each with a
BSEffectShaderProperty and an NiAlphaProperty. Enough for Hearthward's own effect meshes (no third-party data)."""
import struct
import numpy as np


def _f16(a):
    return np.asarray(a, np.float32).astype(np.float16)


class Shape:
    def __init__(self, name, V, N, UV, C, T, tex, f1, f2, falloff=(1.0, 0.0, 1.0, 1.0), emissive=(1, 1, 1, 1),
                 emult=1.0, alpha_flags=0x100D, soft=100.0, clamp=3, grey=''):
        self.name, self.V, self.N, self.UV, self.C, self.T = name, np.asarray(V, np.float32), np.asarray(N, np.float32), \
            np.asarray(UV, np.float32), np.asarray(C, np.float32), np.asarray(T, np.uint16)
        self.tex, self.f1, self.f2, self.falloff, self.emissive, self.emult = tex, f1, f2, falloff, emissive, emult
        self.alpha_flags, self.soft, self.clamp, self.grey = alpha_flags, soft, clamp, grey


def _avobj(name_idx, flags, n_extra_refs=(), ctrl=-1, scale=1.0):
    out = struct.pack('<II', name_idx, len(n_extra_refs)) + b''.join(struct.pack('<i', r) for r in n_extra_refs)
    out += struct.pack('<iI3f9ffi', ctrl, flags, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, scale, -1)  # no collision
    return out


def _sized(s):
    b = s.encode('latin1')
    return struct.pack('<I', len(b)) + b


def _short(s):
    b = s.encode('latin1') + b'\0'
    return struct.pack('<B', len(b)) + b


def trishape_bytes(sh, name_idx, shader_ref, alpha_ref):
    nv, nt = len(sh.V), len(sh.T)
    flags = 0x01 | 0x02 | 0x08 | 0x20          # vertex, UVs, normals, colours (no tangents)
    vsize = 28                                  # pos 12 + unused W 4 | uv half2 4 | normal 3+1 | colour 4
    desc = (vsize // 4) | (4 << 8) | (5 << 16) | (6 << 24) | (flags << 44)
    r = float(np.max(np.linalg.norm(sh.V, axis=1))) * 1.001
    head = _avobj(name_idx, 0x0008000E)
    head += struct.pack('<4f', 0, 0, 0, r) + struct.pack('<iii', -1, shader_ref, alpha_ref)
    vb = np.zeros((nv, vsize), np.uint8)
    pos = np.zeros((nv, 4), np.float32); pos[:, :3] = sh.V
    vb[:, 0:16] = pos.view(np.uint8).reshape(nv, 16)
    vb[:, 16:20] = _f16(sh.UV).view(np.uint8).reshape(nv, 4)
    n = np.clip(np.round((sh.N + 1.0) * 0.5 * 255.0), 0, 255).astype(np.uint8)
    vb[:, 20:23] = n; vb[:, 23] = 128
    vb[:, 24:28] = np.clip(np.round(sh.C * 255.0), 0, 255).astype(np.uint8)
    data = vb.tobytes() + sh.T.astype('<u2').tobytes()
    head += struct.pack('<QHHI', desc, nt, nv, len(data))
    # SSE (BSVER 100) BSTriShape ends with Particle Data Size (uint32, 0 = none). 0.16.1 left it out, so the engine
    # read the next block 4 bytes early and crashed loading the BSEffectShaderProperty (0.16.2 fix).
    return head + data + struct.pack('<I', 0)


def effect_bytes(sh):
    out = struct.pack('<IIi', 0xFFFFFFFF, 0, -1)  # no name, no extra data, no controller
    out += struct.pack('<II4f', sh.f1, sh.f2, 0.0, 0.0, 1.0, 1.0)
    out += _sized(sh.tex) + struct.pack('<4B', sh.clamp, 255, 0, 0)
    out += struct.pack('<4f', *sh.falloff) + struct.pack('<4f', *sh.emissive) + struct.pack('<ff', sh.emult, sh.soft)
    out += _sized(sh.grey)
    return out


def alpha_bytes(sh):
    return struct.pack('<IIiHB', 0xFFFFFFFF, 0, -1, sh.alpha_flags, 0)


def write(path, root_name, shapes):
    strings = [root_name, 'BSX'] + [s.name for s in shapes]
    types = ['BSFadeNode', 'BSXFlags', 'BSTriShape', 'BSEffectShaderProperty', 'NiAlphaProperty']
    blocks = []  # (type index, bytes)
    n = len(shapes)
    kids = [2 + 3 * i for i in range(n)]
    root = _avobj(0, 0x0008000E, n_extra_refs=(1,))
    root += struct.pack('<I', n) + b''.join(struct.pack('<i', k) for k in kids) + struct.pack('<I', 0)
    blocks.append((0, root))
    blocks.append((1, struct.pack('<II', 1, 0)))  # BSX: no flags needed for a static effect mesh
    for i, sh in enumerate(shapes):
        base = 2 + 3 * i
        blocks.append((2, trishape_bytes(sh, 2 + i, base + 1, base + 2)))
        blocks.append((3, effect_bytes(sh)))
        blocks.append((4, alpha_bytes(sh)))
    out = b'Gamebryo File Format, Version 20.2.0.7\n'
    out += struct.pack('<IBII', 0x14020007, 1, 12, len(blocks)) + struct.pack('<I', 100)
    out += _short('Renzo') + _short('') + _short('')
    out += struct.pack('<H', len(types)) + b''.join(_sized(t) for t in types)
    out += b''.join(struct.pack('<H', t) for t, _ in blocks) + b''.join(struct.pack('<I', len(d)) for _, d in blocks)
    out += struct.pack('<II', len(strings), max(len(s) for s in strings)) + b''.join(_sized(s) for s in strings)
    out += struct.pack('<I', 0)
    out += b''.join(d for _, d in blocks)
    out += struct.pack('<Ii', 1, 0)
    with open(path, 'wb') as f:
        f.write(out)
