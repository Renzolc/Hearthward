# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""Hunter's Totem HD redesign: shared helpers (array meshes, SDF meshing, box-projected UVs, DDS BC1/BC7 with mips)."""
import os, sys, math, struct
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
for p in (os.path.join(HERE, 'tools', 'art'), os.path.join(HERE, 'tools', 'preview')):
    if p not in sys.path: sys.path.insert(0, p)
sys.path.append(os.path.join(HERE, 'pylib'))
sys.path.append(os.path.join(HERE, 'pylib_extra'))  # pyfqmr (quadric decimation) for the slimmed game mesh
# Dec 17 2026 slim pass: marching-cubes parts are decimated to SDF_KEEP of their triangles (at least SDF_MIN); 1.0 = off
SDF_KEEP = 0.14
SDF_MIN = 600
import cv2
import foundation as F


def tangents_fast(V, N, UV, Tri):
    """foundation.tangents, vectorised (same maths: stored tangent = dP/dv, bitangent = dP/du)"""
    V = np.asarray(V, float); N = np.asarray(N, float); UV = np.asarray(UV, float); Tri = np.asarray(Tri, np.int64)
    a, b, c = Tri[:, 0], Tri[:, 1], Tri[:, 2]
    e1, e2 = V[b] - V[a], V[c] - V[a]; d1, d2 = UV[b] - UV[a], UV[c] - UV[a]
    det = d1[:, 0] * d2[:, 1] - d2[:, 0] * d1[:, 1]
    ok = np.abs(det) > 1e-12; det = np.where(ok, det, 1.0)
    dPdu = (e1 * d2[:, 1:2] - e2 * d1[:, 1:2]) / det[:, None]; dPdv = (e2 * d1[:, 0:1] - e1 * d2[:, 0:1]) / det[:, None]
    dPdu[~ok] = 0; dPdv[~ok] = 0
    tu = np.zeros_like(V); tv = np.zeros_like(V)
    for i in (a, b, c):
        np.add.at(tu, i, dPdu); np.add.at(tv, i, dPdv)
    def ortho(t):
        t = t - N * np.sum(t * N, 1)[:, None]
        l = np.linalg.norm(t, axis=1)[:, None]; l[l < 1e-9] = 1
        return t / l
    return ortho(tv), ortho(tu)


F.tangents = tangents_fast


class Mesh:
    """an array mesh F.trishape_bytes can write (V, N, UV, C, T as arrays)"""
    def __init__(self, name, tex, spec=True, alpha=False, double=False):
        self.name, self.tex, self.spec, self.alpha, self.double = name, tex, spec, alpha, double
        self.V = np.zeros((0, 3)); self.N = np.zeros((0, 3)); self.UV = np.zeros((0, 2)); self.C = np.zeros((0, 4))
        self.T = np.zeros((0, 3), np.int64)

    def add(self, V, N, UV, C, T):
        o = len(self.V); V = np.asarray(V, float)
        C = np.asarray(C, float)
        if C.ndim == 1: C = np.tile(C, (len(V), 1))
        self.V = np.vstack([self.V, V]); self.N = np.vstack([self.N, np.asarray(N, float)])
        self.UV = np.vstack([self.UV, np.asarray(UV, float)]); self.C = np.vstack([self.C, C])
        self.T = np.vstack([self.T, np.asarray(T, np.int64) + o])
        return o

    def extend(self, other):
        return self.add(other.V, other.N, other.UV, other.C, other.T)

    def tri_range(self):
        return len(self.T)


def vnormals(V, T):
    n = np.zeros_like(V)
    fn = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]])
    for i in range(3): np.add.at(n, T[:, i], fn)
    l = np.linalg.norm(n, axis=1)[:, None]; l[l < 1e-12] = 1
    return n / l


def grid_mesh(P, uv, wrap_u=False):
    """P: (rows, cols, 3) points, uv: (rows, cols, 2); quads between neighbours; normals from geometry"""
    r, c = P.shape[:2]
    idx = np.arange(r * c).reshape(r, c)
    a, b, d, e = idx[:-1, :-1], idx[:-1, 1:], idx[1:, :-1], idx[1:, 1:]
    T = np.concatenate([np.stack([a, d, b], -1).reshape(-1, 3), np.stack([b, d, e], -1).reshape(-1, 3)])
    V = P.reshape(-1, 3); UV = uv.reshape(-1, 2)
    return V, UV, T


def orient(V, T, N):
    """wind every triangle counter-clockwise seen from its vertex normals' side"""
    fn = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]])
    s = np.sum(fn * (N[T[:, 0]] + N[T[:, 1]] + N[T[:, 2]]), 1)
    T = T.copy(); flip = s < 0; T[flip] = T[flip][:, [0, 2, 1]]
    keep = np.linalg.norm(fn, axis=1) > 1e-10
    return T[keep]


def sdf_mesh(fn, lo, hi, step):
    """marching cubes of the signed distance fn(P) (negative inside) over the box lo..hi; normals = the SDF gradient"""
    from skimage import measure
    lo = np.array(lo, float); hi = np.array(hi, float)
    n = np.maximum(2, np.ceil((hi - lo) / step).astype(int) + 1)
    xs = [np.linspace(lo[i], lo[i] + step * (n[i] - 1), n[i]) for i in range(3)]
    X, Y, Z = np.meshgrid(*xs, indexing='ij')
    P = np.stack([X.ravel(), Y.ravel(), Z.ravel()], 1)
    D = np.concatenate([fn(P[i:i + 400000]) for i in range(0, len(P), 400000)]).reshape(X.shape)
    V, T, _, _ = measure.marching_cubes(D, 0.0, spacing=(step, step, step))
    V = V + lo
    if SDF_KEEP < 1.0 and len(T) > SDF_MIN:
        import pyfqmr
        s_ = pyfqmr.Simplify(); s_.setMesh(np.ascontiguousarray(V, np.float64), np.ascontiguousarray(T, np.int32))
        s_.simplify_mesh(target_count=int(max(SDF_MIN, len(T) * SDF_KEEP)), aggressiveness=5, preserve_border=True, verbose=False)
        V, T, _ = s_.getMesh(); V = np.asarray(V, float); T = np.asarray(T, np.int64)
    e = step * 0.25
    g = np.stack([fn(V + np.array(o)) - fn(V - np.array(o)) for o in ((e, 0, 0), (0, e, 0), (0, 0, e))], 1)
    N = g / np.maximum(np.linalg.norm(g, axis=1)[:, None], 1e-9)
    T = orient(V, T.astype(np.int64), N)
    return V, N, T


def box_uv(V, N, T, rects, lo, hi, local=None):
    """split vertices by each triangle's dominant axis and project: rects = {axis: (u0, v0, u1, v1)} atlas rects
    (axis 0 = x, 1 = y, 2 = z); lo/hi: the box mapped onto each rect (no tiling inside an atlas)."""
    L = V if local is None else local
    fn = np.cross(L[T[:, 1]] - L[T[:, 0]], L[T[:, 2]] - L[T[:, 0]])
    ax = np.argmax(np.abs(fn), 1)
    keys = T * 3 + ax[:, None]
    uniq, inv = np.unique(keys.ravel(), return_inverse=True)
    vi = uniq // 3; va = uniq % 3
    V2 = V[vi]; N2 = N[vi]; L2 = L[vi]
    lo = np.array(lo, float); hi = np.array(hi, float); ext = np.maximum(hi - lo, 1e-6)
    q = (L2 - lo) / ext
    UV = np.zeros((len(vi), 2))
    for a in range(3):
        m = va == a
        if not m.any(): continue
        u_ax, v_ax = {0: (1, 2), 1: (0, 2), 2: (0, 1)}[a]
        r = rects[a]
        UV[m, 0] = r[0] + (r[2] - r[0]) * q[m, u_ax]
        UV[m, 1] = r[1] + (r[3] - r[1]) * (1 - q[m, v_ax])
    return V2, N2, UV, inv.reshape(-1, 3), vi


# ---------------- DDS ----------------
def _mips(img):
    out = [img]
    while min(out[-1].shape[:2]) > 4:
        h, w = out[-1].shape[:2]
        out.append(cv2.resize(out[-1], (w // 2, h // 2), interpolation=cv2.INTER_AREA))
    return out


def write_dds(path, rgba, fmt='BC1', normal=False):
    """rgba: HxWx4 (or x3) 0..255; BC1 (legacy DXT1 header) or BC7 (DX10 header, DXGI 98); full mip chain to 4x4.
    normal: renormalise xyz in every mip"""
    import etcpak
    a = np.asarray(rgba, np.float32)
    if a.shape[2] == 3: a = np.dstack([a, np.full(a.shape[:2], 255, np.float32)])
    levels = _mips(a)
    data = b''
    for m in levels:
        if normal:
            n = m[..., :3] / 127.5 - 1; n /= np.maximum(np.linalg.norm(n, axis=2, keepdims=True), 1e-6)
            m = np.dstack([(n * 0.5 + 0.5) * 255, m[..., 3]])
        u8 = np.ascontiguousarray(np.clip(np.round(m), 0, 255).astype(np.uint8))
        h, w = u8.shape[:2]
        data += (etcpak.compress_bc1 if fmt == 'BC1' else etcpak.compress_bc7)(u8.tobytes(), w, h)
    h, w = a.shape[:2]
    lin = (w // 4) * (h // 4) * (8 if fmt == 'BC1' else 16)
    hdr = struct.pack('<4s', b'DDS ') + struct.pack('<7I', 124, 0xA1007, h, w, lin, 0, len(levels)) + b'\0' * 44
    if fmt == 'BC1':
        pf = struct.pack('<2I4s5I', 32, 0x4, b'DXT1', 0, 0, 0, 0, 0)
        hdr += pf + struct.pack('<5I', 0x401008, 0, 0, 0, 0)
    else:
        pf = struct.pack('<2I4s5I', 32, 0x4, b'DX10', 0, 0, 0, 0, 0)
        hdr += pf + struct.pack('<5I', 0x401008, 0, 0, 0, 0) + struct.pack('<5I', 98, 3, 0, 1, 0)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as f:
        f.write(hdr + data)
    return len(levels)


def read_dds(path):
    """level 0 as RGBA uint8 (checks / preview pngs read what ships)"""
    import texture2ddecoder as TD
    b = open(path, 'rb').read()
    h, w = struct.unpack_from('<II', b, 12); cc = b[84:88]
    off = 128 + (20 if cc == b'DX10' else 0)
    if cc == b'DXT1':
        raw = TD.decode_bc1(b[off:off + (w // 4) * (h // 4) * 8], w, h)
    else:
        raw = TD.decode_bc7(b[off:off + (w // 4) * (h // 4) * 16], w, h)
    a = np.frombuffer(raw, np.uint8).reshape(h, w, 4)
    return a[..., [2, 1, 0, 3]].copy()
