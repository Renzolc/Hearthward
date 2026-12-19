# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""AAA HD builder for Hearthward's three custom Nordic camp props:
  1. assets/meshes/Renzo/Hearthward/MissiveBoard.nif    (front facing +Y, 180 deg flipped from 0.53.18)
  2. assets/meshes/Renzo/Hearthward/CampfireHearth.nif  (148u outer x ~96u open inner pit x 22u rim)
  3. assets/meshes/Renzo/Hearthward/HitchingPost.nif    (56u wide x 36u deep x 113u tall)

Converts PBR GLB assets (Color + ORM + NormalGL) into Skyrim SE BSTriShape NIFs with:
  - 2048x2048 BC1 diffuse textures calibrated for Skyrim / Community Shaders (dark weathered Nordic albedo)
  - 2048x2048 BC7 (DX10) normal maps with DirectX tangent-space Y and matte roughness-derived specular in alpha
  - Tuned BSLightingShaderProperty (glossiness=28.0, specular_strength=0.55) to eliminate plastic glare
  - Proven 250-byte bhkRigidBody + bhkBoxShape collision via tools/art/havok_boxes.py
"""
import io, json, math, os, struct, sys
import numpy as np
import cv2
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
for p in (HERE, os.path.join(HERE, 'totem_hd'), '/workspace/hw-totem-redesign/pylib'):
    if p not in sys.path:
        sys.path.insert(0, p)

import foundation as F
import havok_boxes as HB
import lib_hd as L


class Mesh:
    """Array mesh compatible with foundation.write, with per-mesh glossiness & specular strength."""
    def __init__(self, name, tex, spec=True, alpha=False, double=False, gloss=28.0, spec_str=0.55):
        self.name, self.tex, self.spec, self.alpha, self.double = name, tex, spec, alpha, double
        self.gloss, self.spec_str = gloss, spec_str
        self.V = np.zeros((0, 3), float)
        self.N = np.zeros((0, 3), float)
        self.UV = np.zeros((0, 2), float)
        self.C = np.zeros((0, 4), float)
        self.T = np.zeros((0, 3), np.int64)


# Patch foundation.shader_bytes to respect per-mesh glossiness & specular strength
_orig_shader_bytes = F.shader_bytes
def _tuned_shader_bytes(m, texset_ref):
    b = bytearray(_orig_shader_bytes(m, texset_ref))
    gloss = getattr(m, 'gloss', 80.0)
    spec_str = getattr(m, 'spec_str', 1.0)
    struct.pack_into('<f', b, 72, float(gloss))
    struct.pack_into('<f', b, 88, float(spec_str))
    return bytes(b)
F.shader_bytes = _tuned_shader_bytes


def load_glb(path):
    d = open(path, 'rb').read()
    clen, _ = struct.unpack_from('<I4s', d, 12)
    j = json.loads(d[20:20 + clen].decode('utf-8'))
    b = d[20 + clen + 8:]
    p = j['meshes'][0]['primitives'][0]

    def get_acc(idx):
        acc = j['accessors'][idx]
        bv = j['bufferViews'][acc['bufferView']]
        off = bv.get('byteOffset', 0) + acc.get('byteOffset', 0)
        ct = {5121: np.uint8, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}[acc['componentType']]
        nc = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4}[acc['type']]
        arr = np.frombuffer(b[off:off + acc['count'] * nc * np.dtype(ct).itemsize], dtype=ct)
        return arr.reshape(acc['count'], nc).copy() if nc > 1 else arr.copy()

    V_gl = get_acc(p['attributes']['POSITION']).astype(np.float64)
    N_gl = get_acc(p['attributes']['NORMAL']).astype(np.float64)
    UV = get_acc(p['attributes']['TEXCOORD_0']).astype(np.float64)
    T = get_acc(p['indices']).reshape(-1, 3).astype(np.int64)

    imgs = []
    for img in j.get('images', []):
        bv = j['bufferViews'][img['bufferView']]
        raw = b[bv.get('byteOffset', 0):bv.get('byteOffset', 0) + bv['byteLength']]
        imgs.append(np.asarray(Image.open(io.BytesIO(raw)).convert('RGB')))
    return V_gl, N_gl, UV, T, imgs


def transform_mesh(V_gl, N_gl, T, yaw_deg, target_size, uniform_xy=False):
    """Convert glTF Y-up to Skyrim Z-up, rotate by yaw_deg around Z, scale to target_size (W, D, H) or (None, None, H),
    center X/Y at 0, rest bottom at Z=0."""
    # glTF (x, y, z) -> Skyrim (x, -z, y)
    V = np.stack([V_gl[:, 0], -V_gl[:, 2], V_gl[:, 1]], 1)
    N = np.stack([N_gl[:, 0], -N_gl[:, 2], N_gl[:, 1]], 1)

    r = math.radians(yaw_deg)
    c, s = math.cos(r), math.sin(r)
    V = np.stack([V[:, 0] * c - V[:, 1] * s, V[:, 0] * s + V[:, 1] * c, V[:, 2]], 1)
    N = np.stack([N[:, 0] * c - N[:, 1] * s, N[:, 0] * s + N[:, 1] * c, N[:, 2]], 1)

    # Center X/Y and zero Z
    cx = 0.5 * (V[:, 0].min() + V[:, 0].max())
    cy = 0.5 * (V[:, 1].min() + V[:, 1].max())
    V[:, 0] -= cx
    V[:, 1] -= cy
    V[:, 2] -= V[:, 2].min()

    cur_w = V[:, 0].max() - V[:, 0].min()
    cur_d = V[:, 1].max() - V[:, 1].min()
    cur_h = V[:, 2].max() - V[:, 2].min()

    tw, td, th = target_size
    sz = th / cur_h
    if uniform_xy:
        sxy = tw / max(cur_w, cur_d)
        sx = sy = sxy
    else:
        sx = (tw / cur_w) if tw is not None else sz
        sy = (td / cur_d) if td is not None else sz

    V[:, 0] *= sx
    V[:, 1] *= sy
    V[:, 2] *= sz

    # Transform normals by inverse-transpose of scale
    N[:, 0] /= sx
    N[:, 1] /= sy
    N[:, 2] /= sz
    N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-12)

    # Verify winding matches vertex normals
    fn = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]])
    keep = np.linalg.norm(fn, axis=1) > 1e-9
    T = T[keep]
    fn = fn[keep]
    vn = N[T[:, 0]] + N[T[:, 1]] + N[T[:, 2]]
    flip = np.sum(fn * vn, axis=1) < 0
    T[flip] = T[flip][:, [0, 2, 1]]
    return V, N, T


def bake_textures(imgs, tex_base, out_tex_dir, png_dir=None, size=2048, albedo_scale=0.84, gamma=1.08,
                  dielectric_spec_max=34.0, metal_spec_max=125.0):
    """Bake 2048x2048 BC1 diffuse + BC7 normal/specular DDS from glTF Color, ORM, NormalGL."""
    col = cv2.resize(imgs[0], (size, size), interpolation=cv2.INTER_AREA).astype(np.float32)
    orm = cv2.resize(imgs[1], (size, size), interpolation=cv2.INTER_AREA).astype(np.float32) / 255.0
    nrm = cv2.resize(imgs[2], (size, size), interpolation=cv2.INTER_AREA).astype(np.float32)

    ao = orm[..., 0:1]
    rough = orm[..., 1]
    metal = orm[..., 2]

    # Grounded dark Skyrim albedo: gentle gamma + AO + scale so bright Community Shaders sunlight never blows it out
    col_01 = np.clip(col / 255.0, 0.0, 1.0)
    col_01 = (col_01 ** gamma) * (0.72 + 0.28 * ao) * albedo_scale
    if tex_base == 'CampfireHearth':
        # Subtle multi-scale granite/soot grain to break up any projection streaks on the stones
        rng_s = np.random.default_rng(4201)
        g1 = cv2.resize(rng_s.normal(0, 1, (128, 128)).astype(np.float32), (size, size), interpolation=cv2.INTER_CUBIC)
        g2 = cv2.resize(rng_s.normal(0, 1, (512, 512)).astype(np.float32), (size, size), interpolation=cv2.INTER_LINEAR)
        grain = (0.65 * g1 + 0.35 * g2)[..., None]
        col_01 = np.clip(col_01 * (1.0 + 0.11 * grain), 0.0, 1.0)
    diff_u8 = np.clip(np.round(col_01 * 255.0), 0, 255).astype(np.uint8)

    # Normal map: glTF is OpenGL (+Y up); Skyrim SE BSTriShape uses DirectX (-Y up) -> flip G channel
    nrm_dx = nrm.copy()
    nrm_dx[..., 1] = 255.0 - nrm_dx[..., 1]
    # Renormalize
    nv = nrm_dx / 127.5 - 1.0
    nv /= np.maximum(np.linalg.norm(nv, axis=2, keepdims=True), 1e-6)
    nrm_u8 = np.clip(np.round((nv * 0.5 + 0.5) * 255.0), 0, 255).astype(np.uint8)

    # Specular mask in alpha channel (BC7 DX10):
    # Rough wood/stone/shingles/parchment/rope stay ultra-matte (10..34 / 255); forged iron gets 65..125 / 255.
    spec_d = np.clip((1.0 - rough) * (dielectric_spec_max * 1.15), 10.0, dielectric_spec_max)
    spec_m = np.clip(58.0 + (1.0 - rough) * (metal_spec_max - 58.0), 62.0, metal_spec_max)
    spec = spec_d * (1.0 - metal) + spec_m * metal
    spec_u8 = np.clip(np.round(spec), 8, 140).astype(np.uint8)
    nrm_rgba = np.dstack([nrm_u8, spec_u8])

    os.makedirs(out_tex_dir, exist_ok=True)
    d_path = os.path.join(out_tex_dir, f'{tex_base}.dds')
    n_path = os.path.join(out_tex_dir, f'{tex_base}_n.dds')
    L.write_dds(d_path, diff_u8, fmt='BC1', normal=False)
    L.write_dds(n_path, nrm_rgba, fmt='BC7', normal=True)

    if png_dir:
        os.makedirs(png_dir, exist_ok=True)
        Image.fromarray(diff_u8).save(os.path.join(png_dir, f'{tex_base.lower()}.png'))
        Image.fromarray(nrm_rgba).save(os.path.join(png_dir, f'{tex_base.lower()}_n.png'))

    return d_path, n_path, dict(
        diff_mean=diff_u8.mean((0, 1)).round(1).tolist(),
        spec_mean=float(spec_u8.mean()),
        spec_p95=float(np.percentile(spec_u8, 95)),
    )



def _make_ash_bed_mesh(tex_rel, gloss=18.0, spec_str=0.25):
    """Low, organically uneven dark wood-ash and charred coal bed sitting cleanly in the open pit (r <= 49, z = 2.8..5.0)."""
    rng = np.random.default_rng(7711)
    nr, nt = 16, 48
    rs = np.linspace(0.5, 49.0, nr + 1)
    ths = np.linspace(0.0, 2.0 * math.pi, nt + 1)
    RR, TT = np.meshgrid(rs, ths, indexing='ij')
    X = RR * np.cos(TT)
    Y = RR * np.sin(TT)
    # Subtle natural ash mounding toward center + irregular coal bumps
    Z = 3.2 + 1.6 * np.exp(-(RR / 26.0) ** 2)
    Z += 0.35 * np.sin(X * 0.19 + 0.4) * np.cos(Y * 0.21 - 0.3)
    Z += 0.22 * np.sin(X * 0.47 - Y * 0.38)
    # Taper edge smoothly into inner stone wall
    edge = np.clip((49.0 - RR) / 6.0, 0.0, 1.0)
    Z = 2.5 + (Z - 2.5) * edge
    # Wrap seam cleanly
    Z[:, -1] = Z[:, 0]
    P = np.stack([X, Y, Z], -1)
    U = (X / 98.0) + 0.5
    Vv = (Y / 98.0) + 0.5
    UV = np.stack([U, Vv], -1)
    V, UVf, T = L.grid_mesh(P, UV)
    N = L.vnormals(V, T)
    # Ensure upward normals
    N[N[:, 2] < 0] *= -1
    T = L.orient(V, T, N)
    m = Mesh('CampfireAshBed', tex=tex_rel, spec=True, alpha=False, double=False, gloss=gloss, spec_str=spec_str)
    m.V, m.N, m.UV, m.T = V, N, UVf, T
    m.C = np.ones((len(V), 4), float)
    return m


def _bake_ash_textures(out_tex_dir, png_dir=None, size=1024):
    """Gritty dark wood ash, charred black coal chunks, and subtle deep-orange ember flecks."""
    rng = np.random.default_rng(9012)
    # Multi-scale ash/soot noise
    def fbm(scales):
        acc = np.zeros((size, size), np.float32)
        wsum = 0.0
        for s, w in scales:
            n = rng.normal(0, 1, (s, s)).astype(np.float32)
            acc += cv2.resize(n, (size, size), interpolation=cv2.INTER_CUBIC) * w
            wsum += w
        return acc / max(wsum, 1e-6)

    n_ash = fbm([(8, 1.0), (24, 0.7), (64, 0.5), (192, 0.35), (512, 0.25)])
    n_coal = fbm([(32, 0.6), (96, 1.0), (256, 0.7)])
    # Radial soot darkening toward center
    yy, xx = np.mgrid[0:size, 0:size].astype(np.float32)
    rr = np.hypot((xx - size * 0.5) / (size * 0.5), (yy - size * 0.5) / (size * 0.5))

    # Base dark charcoal/wood-ash palette
    base = np.zeros((size, size, 3), np.float32)
    t = np.clip(0.5 + 0.28 * n_ash, 0.0, 1.0)
    # Dark ash gray (34..68)
    ash_c = 28.0 + t * 38.0
    base[..., 0] = ash_c * 1.02
    base[..., 1] = ash_c * 0.99
    base[..., 2] = ash_c * 0.96

    # Charred coal chunks (darker black lumps)
    coal_mask = np.clip((n_coal - 0.15) * 3.0, 0.0, 1.0)
    base *= (1.0 - 0.55 * coal_mask[..., None])

    # Subtle deep glowing ember cracks near center (very restrained so it looks natural unlit OR lit)
    ember_zone = np.clip(1.0 - rr * 1.35, 0.0, 1.0)
    ember_mask = np.clip((n_coal * -1.0 - 0.65) * 5.0, 0.0, 1.0) * ember_zone
    base[..., 0] = np.clip(base[..., 0] + ember_mask * 125.0, 0, 255)
    base[..., 1] = np.clip(base[..., 1] + ember_mask * 34.0, 0, 255)
    base[..., 2] = np.clip(base[..., 2] + ember_mask * 6.0, 0, 255)

    diff_u8 = np.clip(np.round(base), 0, 255).astype(np.uint8)

    # Height -> DirectX normal map + ultra-matte specular alpha (10..20 / 255)
    hgt = n_ash * 0.6 + coal_mask * 1.8
    dy, dx = np.gradient(hgt * 2.2)
    n = np.dstack([-dx, dy, np.ones_like(hgt)])
    n /= np.maximum(np.linalg.norm(n, axis=2, keepdims=True), 1e-6)
    nrm_u8 = np.clip(np.round((n * 0.5 + 0.5) * 255.0), 0, 255).astype(np.uint8)
    spec_u8 = np.clip(np.round(12.0 + coal_mask * 10.0), 8, 26).astype(np.uint8)
    nrm_rgba = np.dstack([nrm_u8, spec_u8])

    d_path = os.path.join(out_tex_dir, 'CampfireAsh.dds')
    n_path = os.path.join(out_tex_dir, 'CampfireAsh_n.dds')
    L.write_dds(d_path, diff_u8, fmt='BC1', normal=False)
    L.write_dds(n_path, nrm_rgba, fmt='BC7', normal=True)
    if png_dir:
        Image.fromarray(diff_u8).save(os.path.join(png_dir, 'campfireash.png'))
        Image.fromarray(nrm_rgba).save(os.path.join(png_dir, 'campfireash_n.png'))
    return (r'textures\Renzo\Hearthward\CampfireAsh.dds', r'textures\Renzo\Hearthward\CampfireAsh_n.dds')


def collision_missive(lo, hi):
    """Compact Havok box collision for MissiveBoard (plinth, post, board body, roof)."""
    x0, y0, z0 = lo
    x1, y1, z1 = hi
    return [
        HB.aabb((-16.0, -14.0, 0.0), (16.0, 14.0, 36.0), HB.M_STONE),
        HB.aabb((-8.0, -8.0, 34.0), (8.0, 8.0, 56.0), HB.M_WOOD),
        HB.aabb((x0 * 0.85, y0 * 0.55, 52.0), (x1 * 0.85, y1 * 0.55, 114.0), HB.M_WOOD),
        HB.aabb((x0, y0, 112.0), (x1, y1, z1), HB.M_WOOD),
    ]


def collision_campfire(lo, hi):
    """12 perimeter ring boxes leaving the ~96u open center pit unobstructed + 1 low flat ash floor box."""
    boxes = []
    n = 12
    r_mid = 61.5
    seg_w = 2.0 * math.pi * r_mid / n * 0.96
    thick = 24.0
    h = float(hi[2])
    for i in range(n):
        th = 2.0 * math.pi * i / n
        cx, cy = r_mid * math.cos(th), r_mid * math.sin(th)
        boxes.append(HB.Box((cx, cy, h * 0.5), (thick * 0.5, seg_w * 0.5, h * 0.5), HB.M_STONE, rz=th))
    boxes.append(HB.aabb((-44.0, -44.0, 0.0), (44.0, 44.0, 3.5), HB.M_STONE))
    return boxes


def collision_hitch(lo, hi):
    """3 clean Havok boxes for HitchingPost (stone plinth, upright post, crossbar)."""
    x0, y0, z0 = lo
    x1, y1, z1 = hi
    return [
        HB.aabb((-17.0, -17.0, 0.0), (17.0, 17.0, 26.0), HB.M_STONE),
        HB.aabb((-7.0, -7.0, 24.0), (7.0, 7.0, z1), HB.M_WOOD),
        HB.aabb((x0, -8.0, 74.0), (x1, 8.0, 90.0), HB.M_WOOD),
    ]


PROPS = [
    dict(
        key='missive',
        glb='missive.glb',
        nif='MissiveBoard.nif',
        root='MissiveBoard',
        shape='MissiveBoardHD',
        tex='MissiveBoard',
        yaw_deg=90.0,           # +X front -> +Y front (exact 180 deg flip from 0.53.18's -Y!)
        target_size=(68.0, 38.0, 136.0),
        uniform_xy=False,
        albedo_scale=0.86,
        gamma=1.06,
        dielectric_spec_max=32.0,
        metal_spec_max=115.0,
        gloss=26.0,
        spec_str=0.50,
        coll_fn=collision_missive,
    ),
    dict(
        key='campfire',
        glb='campfire.glb',
        nif='CampfireHearth.nif',
        root='CampfireHearth',
        shape='CampfireHearthHD',
        tex='CampfireHearth',
        yaw_deg=0.0,
        target_size=(148.0, 148.0, 22.0),
        uniform_xy=True,
        albedo_scale=0.76,      # dark charcoal Nordic stone — never blown out in bright sun
        gamma=1.12,
        dielectric_spec_max=26.0,
        metal_spec_max=105.0,
        gloss=22.0,
        spec_str=0.45,
        coll_fn=collision_campfire,
    ),
    dict(
        key='hitch',
        glb='hitch.glb',
        nif='HitchingPost.nif',
        root='HitchingPost',
        shape='HitchingPostHD',
        tex='HitchingPost',
        yaw_deg=-90.0,          # +X front -> -Y front (crossbar along X, horse snout facing -Y)
        target_size=(56.0, 32.0, 113.0),
        uniform_xy=False,
        albedo_scale=0.84,
        gamma=1.08,
        dielectric_spec_max=32.0,
        metal_spec_max=120.0,
        gloss=26.0,
        spec_str=0.52,
        coll_fn=collision_hitch,
    ),
]


def build_all(glb_dir='/workspace/hearthward-custom-previews/glb', assets_root=None, png_root='/tmp/hw-camp-png'):
    if assets_root is None:
        assets_root = os.path.join(HERE, '..', '..', 'assets')
    mesh_dir = os.path.join(assets_root, 'meshes', 'Renzo', 'Hearthward')
    tex_dir = os.path.join(assets_root, 'textures', 'Renzo', 'Hearthward')
    png_tex_dir = os.path.join(png_root, 'textures', 'renzo', 'hearthward') if png_root else None

    bounds_out = {}
    for cfg in PROPS:
        glb_path = os.path.join(glb_dir, cfg['glb'])
        V_gl, N_gl, UV, T, imgs = load_glb(glb_path)
        V, N, T = transform_mesh(V_gl, N_gl, T, cfg['yaw_deg'], cfg['target_size'], cfg['uniform_xy'])

        d_path, n_path, tinfo = bake_textures(
            imgs, cfg['tex'], tex_dir, png_tex_dir, size=2048,
            albedo_scale=cfg['albedo_scale'], gamma=cfg['gamma'],
            dielectric_spec_max=cfg['dielectric_spec_max'],
            metal_spec_max=cfg['metal_spec_max'],
        )

        tex_rel = ('textures\\Renzo\\Hearthward\\' + cfg['tex'] + '.dds', 'textures\\Renzo\\Hearthward\\' + cfg['tex'] + '_n.dds')
        m = Mesh(cfg['shape'], tex=tex_rel, spec=True, alpha=False, double=False,
                 gloss=cfg['gloss'], spec_str=cfg['spec_str'])
        m.V, m.N, m.UV, m.T = V, N, UV, T
        m.C = np.ones((len(V), 4), float)

        lo, hi = V.min(0), V.max(0)
        boxes = cfg['coll_fn'](lo, hi)
        nif_path = os.path.join(mesh_dir, cfg['nif'])
        meshes_out = [m]
        if cfg['key'] == 'campfire':
            ash_tex = _bake_ash_textures(tex_dir, png_tex_dir, size=1024)
            meshes_out.append(_make_ash_bed_mesh(ash_tex))
        F.write(nif_path, cfg['root'], meshes_out, boxes)

        obnd = [int(math.floor(lo[0])), int(math.floor(lo[1])), int(math.floor(lo[2])),
                int(math.ceil(hi[0])), int(math.ceil(hi[1])), int(math.ceil(hi[2]))]
        bounds_out[cfg['nif']] = obnd
        print(f"{cfg['nif']}: {len(V)} verts, {len(T)} tris, {len(boxes)} boxes, "
              f"OBND={obnd}, size={os.path.getsize(nif_path)//1024}KB, tex={tinfo}")
    return bounds_out


if __name__ == '__main__':
    glb_dir = sys.argv[1] if len(sys.argv) > 1 else '/workspace/hearthward-custom-previews/glb'
    assets_root = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, '..', '..', 'assets')
    png_root = sys.argv[3] if len(sys.argv) > 3 else '/tmp/hw-camp-png'
    build_all(glb_dir, assets_root, png_root)
