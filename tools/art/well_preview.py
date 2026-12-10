# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""0.49.1 offline previews of the camp well's footing and the Builder Workbench's height (no game, flat-shaded).
Left: 0.49.0 (the well on the highest of five rays with the square skirt, the bench lifted by the audit). Right: 0.49.1.

  well_preview.py <well nif (Skyking's farm well)> <bench nif> <old skirt nif> <new asset root> <out dir>

The ground is the levelled camp (flat to the foundation's radius + 380) and then the natural land: flat, rising 14 degrees or falling
14 degrees outward. The well stands where the camp puts it: 6 units outside the stair cheek, its octagonal plinth 181.5 across the flats.
"""
import math, os, sys
import numpy as np, moderngl
from PIL import Image, ImageDraw
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import ward_preview as W

FR, TOP = 696.0, 86.0
LEVEL = FR + 380.0
SIDE = 104.0 + 26.0        # the medium stairs' half-width + the cheek
FOOT = FR + 4 + 20 + 320   # the stairs' foot from the centre (Plinth::FootDist)
LAT = SIDE + 181.5 + 6.0   # the well's offset from the stairs' middle (0.48.2)
BACK = 40.0
BOUND_MIN = -32.0          # HW_CampWell OBND z min: the ref origin stands 32 over its ground
MAX_EMBED = 28.0           # src/WellMath.h

VS = W.VS
FS = '''#version 330
uniform vec3 col; uniform vec3 sun; uniform int ground; uniform float fr; in vec3 vn; in vec2 vuv; in vec4 vc; in vec3 wp; out vec4 o;
float h(vec2 p){ return fract(sin(dot(p, vec2(12.9898,78.233)))*43758.5453); }
void main(){ vec3 c = col;
  if(ground==1){ float r=length(wp.xy); vec2 g=floor(wp.xy/48.0);
    vec3 grass = mix(vec3(0.16,0.20,0.11), vec3(0.22,0.25,0.14), h(g));
    vec3 dirt = vec3(0.30,0.26,0.20)*(0.9+0.2*h(floor(wp.xy/70.0)));
    c = mix(dirt, grass, smoothstep(fr+260.0, fr+420.0, r)); }
  float l = 0.30 + 0.70*max(dot(normalize(vn), normalize(sun)), 0.0);
  o = vec4(c*l*vc.rgb, 1.0); }'''


def land(x, y, tilt):
    """levelled to LEVEL, then the natural land rising (tilt > 0) or falling outward at tan(tilt)"""
    r = math.hypot(x, y)
    w = min(1.0, max(0.0, (r - LEVEL) / 120.0)); w = w * w * (3 - 2 * w)
    return w * math.tan(math.radians(tilt)) * max(0.0, r - LEVEL)


def ground_mesh(tilt, ext=1700.0, n=170):
    xs = np.linspace(-ext, ext, n)
    P = np.array([[x, y, land(x, y, tilt)] for y in xs for x in xs])
    N = np.zeros_like(P); N[:, 2] = 1
    for i in range(n):
        for j in range(n):
            k = i * n + j
            dx = (land(P[k, 0] + 8, P[k, 1], tilt) - land(P[k, 0] - 8, P[k, 1], tilt)) / 16
            dy = (land(P[k, 0], P[k, 1] + 8, tilt) - land(P[k, 0], P[k, 1] - 8, tilt)) / 16
            v = np.array([-dx, -dy, 1.0]); N[k] = v / np.linalg.norm(v)
    T = []
    for i in range(n - 1):
        for j in range(n - 1):
            a = i * n + j; T += [(a, a + 1, a + n), (a + 1, a + n + 1, a + n)]
    return P, N, np.array(T)


def shapes(path):
    s = W.shapes_of(path)
    for v in s.values():  # bake each shape's node transform
        pass
    n = W.nif.parse(path); out = {}
    for i, (t, o, sz) in enumerate(n['blocks']):
        if t == 'BSTriShape':
            av, V, T, sh, al, desc, UV, N, C = W.nif.trishape(n, i, W.nif.R(n['b'], o))
            Rm, tr, sc = av['R'], av['t'], av['s']
            out[av['name']] = dict(V=V @ Rm.T * sc + tr, T=T, N=N @ Rm.T if N is not None else None)
    return out


class R:
    def __init__(self, size=(1024, 576)):
        self.size = size
        self.c = moderngl.create_standalone_context()
        self.prog = self.c.program(vertex_shader=VS, fragment_shader=FS)
        self.col = self.c.texture(size, 4, dtype='f1'); self.dep = self.c.depth_renderbuffer(size)
        self.fbo = self.c.framebuffer([self.col], self.dep)
        self.items = []

    def add(self, V, N, T, colour, model=np.eye(4), ground=0, vc=None):
        n = len(V)
        data = np.hstack([V, N, np.zeros((n, 2)), np.ones((n, 4)) if vc is None else vc]).astype('f4')
        vao = self.c.vertex_array(self.prog, [(self.c.buffer(data), '3f 3f 2f 4f', 'p', 'n', 'uv', 'c')], self.c.buffer(np.asarray(T, 'i4').ravel()), skip_errors=True)
        self.items.append((vao, colour, np.array(model, 'f4'), ground))

    def render(self, eye, at, fov=55):
        w, h = self.size
        self.fbo.use(); self.fbo.clear(0.42, 0.50, 0.62, 1.0, depth=1.0)
        self.c.enable(moderngl.DEPTH_TEST); self.c.enable(moderngl.CULL_FACE)
        mvp = W.persp(fov, w / h) @ W.look(eye, at)
        for vao, colour, model, ground in self.items:
            self.prog['mvp'].write(mvp.T.astype('f4').tobytes())
            self.prog['model'].write(model.T.tobytes()); self.prog['nmat'].write(np.eye(3, dtype='f4').tobytes())
            self.prog['col'].value = colour; self.prog['sun'].value = (0.4, -0.5, 0.8); self.prog['ground'].value = ground; self.prog['fr'].value = FR
            vao.render()
        img = np.frombuffer(self.fbo.read(components=3), 'u1').reshape(h, w, 3)[::-1]
        return Image.fromarray(img.copy())


def mat(tx, ty, tz, yaw=0.0, s=1.0):
    c, sn = math.cos(yaw), math.sin(yaw)
    m = np.eye(4); m[:3, :3] = np.array([[c, -sn, 0], [sn, c, 0], [0, 0, 1]]) * s; m[:3, 3] = (tx, ty, tz); return m


STONE, TIMBER, WOOD, METAL = (0.55, 0.54, 0.52), (0.45, 0.31, 0.19), (0.40, 0.29, 0.18), (0.25, 0.25, 0.27)
COLS = {'Base': (0.50, 0.49, 0.47), 'Well Walls': (0.56, 0.55, 0.52), 'Beams Base': WOOD, 'Wood': WOOD, 'Metal': METAL, 'Rope': (0.55, 0.47, 0.32)}


def well_spot(tilt):
    """where the camp puts the well (centre of its ref) and the two heights: the highest of five rays (0.48.2) and the lowest of 17 (0.49.1)"""
    x, y = -(LAT) , FOOT - BACK
    # stairs run +y; the well is on the viewer's left looking in from outside: -x here (any side shows the same)
    def zs(offs):
        return [land(x + ox, y + oy, tilt) for ox, oy in offs]
    k = 0.6 * 181.5
    five = [(0, 0), (k, k), (-k, k), (k, -k), (-k, -k)]
    ring = [(0, 0)] + [(0.92 * 181.5 * math.cos(i * math.pi / 8), 0.92 * 181.5 * math.sin(i * math.pi / 8)) for i in range(16)]
    hi5 = max(zs(five)); z17 = zs(ring); lo, hi = min(z17), max(z17)
    base = max(lo, max(lo, hi) - MAX_EMBED)
    return x, y, hi5, base, lo, hi


def build(tilt, well_nif, skirt_nif, which, found):
    """which: 'old' (0.49.0) or 'new' (0.49.1)"""
    r = R()
    P, N, T = ground_mesh(tilt)
    r.add(P, N, T, (1, 1, 1), ground=1)
    for nm, s in found.items():
        r.add(s['V'], s['N'], s['T'], TIMBER if nm == 'Timber' else STONE, mat(0, 0, TOP))
    x, y, hi5, base, lo, hi = well_spot(tilt)
    z = (hi5 if which == 'old' else base) - BOUND_MIN
    for nm, s in well_nif.items():
        r.add(s['V'], s['N'], s['T'], COLS.get(nm, STONE), mat(x, y, z))
    for nm, s in skirt_nif.items():
        r.add(s['V'], s['N'], s['T'], (0.62, 0.55, 0.45), mat(x, y, z))
    return r, (x, y, z), dict(hi5=hi5, base=base, lo=lo, hi=hi)


def sheet(imgs, labels, path, title):
    w, h = imgs[0].size
    out = Image.new('RGB', (w * len(imgs), h + 26), (12, 12, 16)); d = ImageDraw.Draw(out)
    d.text((8, 6), title, fill=(235, 235, 235))
    for i, (im, lb) in enumerate(zip(imgs, labels)):
        out.paste(im, (i * w, 26)); d.text((i * w + 8, 32), lb, fill=(255, 255, 160))
    out.save(path)


def main(well_p, bench_p, oldskirt_p, root, out):
    os.makedirs(out, exist_ok=True)
    well = shapes(well_p)
    old_sk = shapes(oldskirt_p)
    new_sk = shapes(os.path.join(root, 'meshes/Renzo/Hearthward/WellSkirt.nif'))
    found = shapes(os.path.join(root, 'meshes/Renzo/Hearthward/Foundation/HWFoundationMediumFlagstone.nif'))
    found = {k: v for k, v in found.items() if k in ('Timber', 'Fieldstone', 'Floor')}
    paths = []
    for tilt, nm in ((0.0, 'flat'), (14.0, 'rising'), (-14.0, 'falling')):
        views = {}
        info = None
        for which, sk in (('old', old_sk), ('new', new_sk)):
            r, pos, info = build(tilt, well, sk, which, found)
            x, y, z = pos
            shots = {
                '3q': ((x - 700, y - 560, z + 330), (x, y, z + 40)),
                'low': ((x - 560, y + 40, max(land(x - 560, y + 40, tilt) + 40, z - 60)), (x, y, z + 10)),   # a low camera on the ground, looking along it
                'cheek': ((x + 300, y - 620, z + 250), (x + 120, y - 60, z + 20)),
                'top': ((x - 30, y - 60, z + 1150), (x, y, z)),
            }
            for k, (e, a) in shots.items():
                views.setdefault(k, []).append(r.render(e, a))
            del r
        for k, v in views.items():
            p = os.path.join(out, f'well-0491-{nm}-{k}.png')
            sheet(v, ['0.49.0: highest of 5 rays + square skirt', '0.49.1: lowest ground + octagonal skirt'], p,
                  f'camp well, {nm} ground ({"levelled camp, then" if tilt else ""} natural land {tilt:+.0f} deg outward), view {k}; plinth over lowest ground: old {info["hi5"] - info["lo"]:.0f}, new {info["base"] - info["lo"]:.0f}; high side embedded: new {info["hi"] - info["base"]:.0f}')
            paths.append(p)
    # the bench: low angle, old (audit-raised by 34) and new
    bench = shapes(bench_p)
    imgs = []
    for lift in (34.0, 0.0):
        r = R()
        r.add(np.array([[-900, -900, 0], [900, -900, 0], [900, 900, 0], [-900, 900, 0]], float), np.tile([0, 0, 1.0], (4, 1)), [(0, 1, 2), (0, 2, 3)], (0.45, 0.43, 0.40))
        for nm, s in bench.items():
            if nm == 'Decals':
                continue
            r.add(s['V'], s['N'], s['T'], (0.46, 0.33, 0.20), mat(0, 0, lift, 0.0))
        imgs.append(r.render((-260, -300, 40), (10, 5, 40), fov=50)); del r
    p = os.path.join(out, 'bench-0491-low-angle.png')
    sheet(imgs, ['0.49.0: bench on the floor, then raised 34 by the flush audit (bound -34, mesh 0)', '0.49.1: bench legs on the floor (support level 0)'], p, 'Builder Workbench, low angle, on the foundation floor')
    paths.append(p)
    print('\n'.join(paths))


if __name__ == '__main__':
    main(*sys.argv[1:6])
