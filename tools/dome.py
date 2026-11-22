"""Generate Hearthward's own barrier domes: one NIF per lair, shaped to that lair's floor outline, plus the
shared lattice texture. Everything here is our own geometry and our own texture (no third-party assets).

    /workspace/hw-art/venv/bin/python tools/dome.py   (needs HW_FORMS, like layouts.py)

Writes assets/meshes/Renzo/Hearthward/Dome<Theme>.nif and assets/textures/Renzo/Hearthward/DomeLattice.dds
(+ a PNG copy into HW_ASSETS for the preview renderer) and tools/domes.json (rim level, height per lair).
"""
import json, math, os, struct, sys
from pathlib import Path
import numpy as np

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'tools')); sys.path.insert(0, str(ROOT / 'tools' / 'preview'))
import layouts as LY  # noqa: E402

MESH_DIR = ROOT / 'assets' / 'meshes' / 'Renzo' / 'Hearthward'
TEX_DIR = ROOT / 'assets' / 'textures' / 'Renzo' / 'Hearthward'
TEX_GAME = r'textures\Renzo\Hearthward\DomeLattice.dds'

# ---------------------------------------------------------------------------------------------- texture
def lattice(n=256):
    """Tileable diamond lattice with soft glow, a faint fill and small node sparks (greyscale + alpha)."""
    v, u = np.mgrid[0:n, 0:n] / n
    def line(t, w):  # distance to the nearest integer, as a soft line
        d = np.abs(t - np.round(t)); return np.exp(-(d / w) ** 2)
    k = 2
    a = np.maximum(line((u + v) * k, 0.018), line((u - v) * k, 0.018))
    glow = np.maximum(line((u + v) * k, 0.07), line((u - v) * k, 0.07)) * 0.35
    nodes = line(u * k * 2, 0.03) * line(v * k * 2, 0.03)
    band = 0.10 + 0.04 * np.cos(2 * math.pi * v * 2)
    I = np.clip(band + glow + a * 0.85 + nodes * 0.6, 0, 1)
    return I

def write_dds(path, I):
    n = I.shape[0]; mips = []
    cur = I
    while True:
        mips.append(cur)
        if cur.shape[0] == 1: break
        cur = cur.reshape(cur.shape[0] // 2, 2, cur.shape[1] // 2, 2).mean((1, 3))
    hdr = struct.pack('<4sIIIIIII44x', b'DDS ', 124, 0x2100F, n, n, n * 4, 0, len(mips))
    pf = struct.pack('<IIIIIIII', 32, 0x41, 0, 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000)
    caps = struct.pack('<IIIII', 0x401008, 0, 0, 0, 0)
    body = b''
    for m in mips:
        g = (np.clip(m, 0, 1) * 255 + 0.5).astype(np.uint8)
        px = np.stack([g, g, g, g], -1)  # B,G,R,A
        body += px.tobytes()
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(hdr + pf + caps + body)

# ---------------------------------------------------------------------------------------------- geometry
def dome_geometry(L, height, n_th=120, n_ph=22, skirt=10.0):
    """Rings from the rim up to the apex. Horizontal shape follows the floor outline at every height."""
    degs = np.arange(n_th) * 360.0 / n_th
    rr = np.array([LY.outline_radius(L, d) for d in degs])
    V, C, UV = [], [], []
    per = float(np.sum(np.hypot(*np.diff(np.array([LY.polar(d, r) for d, r in zip(list(degs) + [degs[0]], list(rr) + [rr[0]])]), axis=0).T)))
    urep = max(4, round(per / 170.0))
    rings = [(-skirt, 0.0, 0.0)]  # (z, horizontal factor, phi)
    for j in range(n_ph):
        ph = (math.pi / 2) * j / n_ph
        rings.append((height * math.sin(ph), math.cos(ph), ph))
    for ri, (z, f, ph) in enumerate(rings):
        a = 0.0 if ri == 0 else 0.30 + 0.70 * (1 - math.sin(ph)) ** 1.6
        arc = (ph * (height + rr.mean()) / 2) / 170.0
        for k in range(n_th + 1):  # duplicate seam column for UVs
            kk = k % n_th
            x, y = LY.polar(degs[kk], rr[kk] * (f if ri else 1.0))
            V.append((x, y, z)); C.append((255, 255, 255, int(a * 255)))
            UV.append((k / n_th * urep, arc))
    apex = len(V); V.append((0, 0, height)); C.append((255, 255, 255, int(0.30 * 255))); UV.append((0.5, (math.pi / 2 * (height + rr.mean()) / 2) / 170.0))
    T = []
    W = n_th + 1
    for ri in range(len(rings) - 1):
        for k in range(n_th):
            a = ri * W + k; b = a + 1; c = a + W; d = c + 1
            T += [(a, b, d), (a, d, c)]
    top = (len(rings) - 1) * W
    for k in range(n_th):
        T.append((top + k, top + k + 1, apex))
    V = np.array(V, float); T = np.array(T, int)
    N = np.zeros_like(V)
    for t in T:
        n = np.cross(V[t[1]] - V[t[0]], V[t[2]] - V[t[0]]); N[t] += n
    N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)
    if np.mean(np.sum(N[:-1] * (V[:-1] - [0, 0, 0]), 1)) < 0:
        N = -N; T = T[:, ::-1]
    return V, T, np.array(UV, float), np.array(C, np.uint8), N

# ---------------------------------------------------------------------------------------------- NIF writer
def sized(s):
    b = s.encode('latin1'); return struct.pack('<I', len(b)) + b
def export_str(s):
    b = s.encode('latin1') + b'\0'; return struct.pack('<B', len(b)) + b

def write_nif(path, name, V, T, UV, C, N, rgb, emult=1.35):
    strings = [name, 'DomeShape']
    blocks = []  # (type, bytes)
    IDENT = (1, 0, 0, 0, 1, 0, 0, 0, 1)
    # 0 BSFadeNode
    node = struct.pack('<iIi', 0, 0, -1) + struct.pack('<I', 14) + struct.pack('<3f', 0, 0, 0) + struct.pack('<9f', *IDENT) + struct.pack('<f', 1.0) + struct.pack('<i', -1)
    node += struct.pack('<I', 1) + struct.pack('<i', 1) + struct.pack('<I', 0)
    blocks.append(('BSFadeNode', node))
    # 1 BSTriShape
    nv, nt = len(V), len(T)
    assert nv < 65536 and nt < 65536
    flags = 0x001 | 0x002 | 0x008 | 0x020 | 0x400
    vsize = 28
    desc = (vsize // 4) | (4 << 8) | (5 << 16) | (6 << 24) | (flags << 44)
    c = V.mean(0); rad = float(np.linalg.norm(V - c, axis=1).max())
    sh = struct.pack('<iIi', 1, 0, -1) + struct.pack('<I', 14) + struct.pack('<3f', 0, 0, 0) + struct.pack('<9f', *IDENT) + struct.pack('<f', 1.0) + struct.pack('<i', -1)
    sh += struct.pack('<4f', *c, rad) + struct.pack('<3i', -1, 2, 3) + struct.pack('<Q', desc)
    vb = bytearray()
    uvh = UV.astype(np.float16)
    nb = np.clip(np.round((N + 1) / 2 * 255), 0, 255).astype(np.uint8)
    for i in range(nv):
        vb += struct.pack('<3ff', *V[i], 0.0) + uvh[i].tobytes() + bytes((nb[i, 0], nb[i, 1], nb[i, 2], 0)) + bytes(C[i])
    tb = T.astype('<u2').tobytes()
    sh += struct.pack('<HHI', nt, nv, len(vb) + len(tb)) + bytes(vb) + tb + struct.pack('<I', 0)
    blocks.append(('BSTriShape', sh))
    # 2 BSEffectShaderProperty
    f1 = 0xC0000048   # ZBuffer test | soft effect | use falloff | vertex alpha
    f2 = 0x00000030   # double sided | vertex colours (no z-write)
    es = struct.pack('<iIi', -1, 0, -1) + struct.pack('<II', f1, f2) + struct.pack('<4f', 0, 0, 1, 1) + sized(TEX_GAME)
    es += struct.pack('<4B', 3, 255, 0, 0) + struct.pack('<4f', 1.0, 0.0, 0.45, 1.0)
    es += struct.pack('<4f', *rgb, 1.0) + struct.pack('<f', emult) + struct.pack('<f', 60.0) + sized('')
    blocks.append(('BSEffectShaderProperty', es))
    # 3 NiAlphaProperty (additive)
    ap = struct.pack('<iIi', -1, 0, -1) + struct.pack('<HB', 0x100D, 0)
    blocks.append(('NiAlphaProperty', ap))

    types = []
    for t, _ in blocks:
        if t not in types: types.append(t)
    out = bytearray(b'Gamebryo File Format, Version 20.2.0.7\n')
    out += struct.pack('<IBII', 0x14020007, 1, 12, len(blocks)) + struct.pack('<I', 100)
    out += export_str('Renzolc') + export_str('') + export_str('')
    out += struct.pack('<H', len(types)) + b''.join(sized(t) for t in types)
    out += b''.join(struct.pack('<H', types.index(t)) for t, _ in blocks)
    out += b''.join(struct.pack('<I', len(b)) for _, b in blocks)
    out += struct.pack('<II', len(strings), max(len(s) for s in strings)) + b''.join(sized(s) for s in strings)
    out += struct.pack('<I', 0)
    for _, b in blocks: out += b
    out += struct.pack('<Ii', 1, 0)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(bytes(out))

def main():
    I = lattice()
    write_dds(TEX_DIR / 'DomeLattice.dds', I)
    assets = Path(os.environ.get('HW_ASSETS', '/workspace/hw-art/cat'))
    from PIL import Image
    pp = assets / 'textures' / 'renzo' / 'hearthward' / 'domelattice.png'; pp.parent.mkdir(parents=True, exist_ok=True)
    g = (I * 255).astype(np.uint8); Image.fromarray(np.stack([g, g, g, g], -1), 'RGBA').save(pp)
    info = {}
    for L in LY.LAIRS:
        LY.finish(L)
        rmean = float(np.mean([LY.outline_radius(L, d) for d in range(0, 360, 3)]))
        H = float(np.clip(0.8 * rmean, 340.0, 470.0))
        V, T, UV, C, N = dome_geometry(L, H)
        p = MESH_DIR / f"Dome{L['id']}.nif"
        write_nif(p, f"HW_Dome{L['id']}", V, T, UV, C, N, L['dome_rgb'])
        # round-trip through our reader
        from preview import nif as NIF  # noqa
        ms = NIF.meshes(str(p))
        assert len(ms) == 1 and len(ms[0]['V']) == len(V) and ms[0]['sh'].get('end_ok'), 'NIF round-trip failed'
        info[L['id']] = dict(mesh=f"Renzo\\Hearthward\\Dome{L['id']}.nif", height=round(H, 1), rim=L['outline'][0],
                             edge_z=round(L['edge_z'], 1), lift=L['lift'], verts=len(V), tris=len(T), bytes=p.stat().st_size)
        print(L['id'], info[L['id']])
    (ROOT / 'tools' / 'domes.json').write_text(json.dumps(info, indent=1))

if __name__ == '__main__':
    main()
