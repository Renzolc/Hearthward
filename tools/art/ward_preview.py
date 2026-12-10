# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""0.49.0 offline previews and checks of the ward (no game): an approximation of Skyrim's BSEffectShader (additive
SRC_ALPHA/ONE, z-test on, z-write off, falloff, vertex alpha, Soft_Effect against the scene depth, single- or double-sided)
over the medium Flagstone foundation on levelled ground with rolling terrain past it.

  ward_preview.py shots <asset root> <out dir>      previews (outside, inside, grazing, ripple sequence, old vs new)
  ward_preview.py check <asset root> <old root> <out json>   z-fighting sweep and temporal stability, old dome vs new ward
"""
import json, math, os, struct, sys
import numpy as np, moderngl
from PIL import Image, ImageDraw, ImageFilter
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'preview'))
import nif

FR, TOP = 696.0, 86.0                 # medium foundation radius; its top over the levelled ground
WARD_R = FR + 60.0                    # 0.49.0: the bubble's radius (clear of the timber band at R+4)
NEAR, FAR = 15.0, 60000.0             # Skyrim's fNearDistance 15
AZURE = (0.35, 0.65, 1.00)  # the default bench colour (Ward Colors: Azure)
PALE = tuple(c + (1.0 - c) * 0.35 for c in AZURE)  # the DLL shows the chosen colour 35% toward white (pale)

VS = '''#version 330
uniform mat4 mvp; uniform mat4 model; uniform mat3 nmat; in vec3 p; in vec3 n; in vec2 uv; in vec4 c;
out vec3 vn; out vec2 vuv; out vec4 vc; out vec3 wp;
void main(){ vec4 w = model*vec4(p,1); wp=w.xyz; gl_Position=mvp*w; vn=nmat*n; vuv=uv; vc=c; }'''
FX_FS = '''#version 330
uniform sampler2D tex; uniform sampler2D sdepth; uniform vec3 eye; uniform vec3 emis; uniform float emult; uniform vec4 fall;
uniform int useFall; uniform int useSoft; uniform float soft; uniform vec2 uvoff; uniform vec2 uvscale; uniform float matA;
uniform vec3 matC; uniform float near; uniform float far; uniform int depthOut;
in vec3 vn; in vec2 vuv; in vec4 vc; in vec3 wp; out vec4 o;
float lin(float d){ float z=d*2.0-1.0; return 2.0*near*far/(far+near-z*(far-near)); }
void main(){
  vec4 t = texture(tex, vuv*uvscale + uvoff);
  float op = 1.0;
  if(useFall==1){ float c = abs(dot(normalize(vn), normalize(eye-wp)));
    float k = clamp((c-fall.y)/(fall.x-fall.y),0.0,1.0); op = mix(fall.w, fall.z, k); }
  float fl = lin(gl_FragCoord.z), sl = lin(texelFetch(sdepth, ivec2(gl_FragCoord.xy), 0).r);
  float s = useSoft==1 ? clamp((sl-fl)/soft,0.0,1.0) : 1.0;
  float a = t.a*vc.a*op*s*matA;
  if(depthOut==1){ o = vec4(fl, a, sl-fl, 1.0); return; }
  o = vec4(t.rgb*emis*matC*emult*a, 1.0);
}'''
OP_FS = '''#version 330
uniform vec3 col; uniform vec3 sun; uniform int ground; in vec3 vn; in vec2 vuv; in vec4 vc; in vec3 wp; out vec4 o;
float h(vec2 p){ return fract(sin(dot(p, vec2(12.9898,78.233)))*43758.5453); }
void main(){ vec3 c = col;
  if(ground==1){ float r=length(wp.xy); vec2 g=floor(wp.xy/48.0);
    vec3 grass = mix(vec3(0.16,0.20,0.11), vec3(0.22,0.25,0.14), h(g));
    vec3 dirt = vec3(0.30,0.26,0.20)*(0.9+0.2*h(floor(wp.xy/70.0)));
    c = mix(dirt, grass, smoothstep(%RF%+260.0, %RF%+420.0, r)); }
  float l = 0.35 + 0.65*max(dot(normalize(vn), normalize(sun)), 0.0);
  o = vec4(c*l*vc.rgb, 1.0); }'''.replace('%RF%', str(FR))
SKY_VS = '''#version 330
in vec2 p; out vec2 q; void main(){ q=p; gl_Position=vec4(p,0.9999,1); }'''
SKY_FS = '''#version 330
in vec2 q; out vec4 o; void main(){ o = vec4(mix(vec3(0.42,0.46,0.52), vec3(0.10,0.16,0.30), clamp(q.y*0.8+0.4,0.0,1.0)),1); }'''


def persp(fov, asp, jx=0.0, jy=0.0, w=1, h=1):
    t = 1 / math.tan(math.radians(fov) / 2)
    m = np.array([[t / asp, 0, 0, 0], [0, t, 0, 0], [0, 0, (FAR + NEAR) / (NEAR - FAR), 2 * FAR * NEAR / (NEAR - FAR)], [0, 0, -1, 0]], 'f8')
    m[0, 2] += 2 * jx / w; m[1, 2] += 2 * jy / h   # sub-pixel jitter (as an upscaler's camera jitter)
    return m


def look(eye, at, up=(0, 0, 1)):
    eye, at, up = (np.array(v, float) for v in (eye, at, up))
    f = at - eye; f /= np.linalg.norm(f); s = np.cross(f, up); s /= np.linalg.norm(s); u = np.cross(s, f)
    m = np.eye(4); m[0, :3], m[1, :3], m[2, :3] = s, u, -f; m[:3, 3] = -m[:3, :3] @ eye
    return m


def dds(path):
    b = open(path, 'rb').read()
    h, w = struct.unpack_from('<II', b, 12)
    return np.frombuffer(b, np.uint8, h * w * 4, 128).reshape(h, w, 4)[..., [2, 1, 0, 3]]


def shapes_of(path):
    n = nif.parse(path); out = {}
    for i, (t, o, sz) in enumerate(n['blocks']):
        if t == 'BSTriShape':
            av, V, T, sh, al, desc, UV, N, C = nif.trishape(n, i, nif.R(n['b'], o))
            out[av['name']] = dict(V=V, T=T, UV=UV, N=N, C=C, sh=sh)
    return out


def terrain(n=160, ext=4200.0):
    xs = np.linspace(-ext, ext, n)
    X, Y = np.meshgrid(xs, xs)
    r = np.hypot(X, Y)
    rough = 46 * np.sin(X / 610 + 0.7) * np.cos(Y / 530 - 0.4) + 22 * np.sin((X + Y) / 260) + 9 * np.cos(X / 97 - Y / 131)
    Z = -TOP + np.clip((r - (FR + 380)) / 500, 0, 1) * rough
    V = np.stack([X.ravel(), Y.ravel(), Z.ravel()], 1)
    gz = np.gradient(Z, xs, xs)
    N = np.stack([-gz[1].ravel(), -gz[0].ravel(), np.ones(n * n)], 1); N /= np.linalg.norm(N, axis=1, keepdims=True)
    T = []
    for j in range(n - 1):
        for i in range(n - 1):
            a = j * n + i; T += [(a, a + 1, a + n), (a + 1, a + n + 1, a + n)]
    return V, np.array(T), N


class Scene:
    def __init__(self, root, size, old_root=None):
        self.ctx = moderngl.create_standalone_context()
        self.size = size
        c = self.ctx
        self.fx = c.program(vertex_shader=VS, fragment_shader=FX_FS)
        self.op = c.program(vertex_shader=VS, fragment_shader=OP_FS)
        self.sky = c.vertex_array(c.program(vertex_shader=SKY_VS, fragment_shader=SKY_FS), [(c.buffer(np.array([-1, -1, 3, -1, -1, 3], 'f4')), '2f', 'p')])
        self.opaque = []
        V, T, N = terrain()
        self.opaque.append((self._vao(self.op, V, N, np.zeros((len(V), 2)), np.ones((len(V), 4)), T), (1, 1, 1), 1))
        here = os.path.join(HERE, '..', '..', 'assets', 'meshes', 'Renzo', 'Hearthward', 'Foundation', 'HWFoundationMediumFlagstone.nif')
        for m in nif.meshes(here):
            src = (m['sh'].get('tex') or [''])[0].lower() if m['sh'].get('type') == 'BSLightingShaderProperty' else ''
            col = (0.36, 0.25, 0.15) if 'wood' in src else (0.42, 0.41, 0.39)
            if 'slate' in src:
                col = (0.38, 0.38, 0.40)
            N_ = m['N'] if m['N'] is not None else np.tile([0, 0, 1.0], (len(m['V']), 1))
            self.opaque.append((self._vao(self.op, m['V'], N_, m['UV'], np.ones((len(m['V']), 4)), m['T']), col, 0))
        self.tex = {}
        self.ward = self._load(root, 'new')
        self.old = self._load(old_root, 'old') if old_root else None
        w, h = size
        self.dtex = c.depth_texture(size)
        self.dfbo = c.framebuffer(depth_attachment=self.dtex)
        self.ctex = c.texture(size, 4, dtype='f4')
        self.fbo = c.framebuffer(color_attachments=[self.ctex], depth_attachment=c.depth_renderbuffer(size))
        self.dbuf = c.texture(size, 4, dtype='f4')
        self.dfx = c.framebuffer(color_attachments=[self.dbuf], depth_attachment=c.depth_renderbuffer(size))

    def _vao(self, prog, V, N, UV, C, T):
        data = np.hstack([V, N, UV, C]).astype('f4')
        return self.ctx.vertex_array(prog, [(self.ctx.buffer(data), '3f 3f 2f 4f', 'p', 'n', 'uv', 'c')], self.ctx.buffer(np.asarray(T, 'i4')), skip_errors=True)

    def _load(self, root, kind):
        path = os.path.join(root, 'meshes', 'Renzo', 'Hearthward', 'HearthwardDome.nif')
        out = {}
        for name, s in shapes_of(path).items():
            src = s['sh']['src'].replace('\\', '/')
            key = (root, src)
            if key not in self.tex:
                img = dds(os.path.join(root, src))
                t = self.ctx.texture((img.shape[1], img.shape[0]), 4, np.ascontiguousarray(img).tobytes())
                t.build_mipmaps(); t.filter = (moderngl.LINEAR_MIPMAP_LINEAR, moderngl.LINEAR); t.anisotropy = 8.0
                t.repeat_x = t.repeat_y = s['sh']['clamp'] == 3
                self.tex[key] = t
            out[name] = dict(vao=self._vao(self.fx, s['V'], s['N'], s['UV'], s['C'], s['T']), sh=s['sh'], tex=self.tex[key], V=s['V'])
        return out

    # -------- drawing
    def draw_opaque(self, mvp, eye):
        for vao, col, ground in self.opaque:
            p = self.op
            p['mvp'].write(mvp.T.astype('f4').copy()); p['model'].write(np.eye(4, dtype='f4')); p['nmat'].write(np.eye(3, dtype='f4'))
            p['col'].value = col; p['sun'].value = (0.35, -0.55, 0.75); p['ground'].value = ground
            vao.render()

    def layers(self, which, t, ripples=(), colour=PALE, alpha=1.0):
        """(name, model matrix, mat alpha, uv offset, uv scale, colour) for every drawn shape; the same rules as the DLL"""
        L = []
        if which == 'old':
            s = FR / 296.0                                   # 0.37.3-0.48.2: radius = the foundation's
            M = np.diag([s, s, s, 1.0])
            breathe = 0.96 + 0.04 * math.sin(t * 0.7)
            for nm, sp in (('HW_DomeShell', 0.004), ('HW_DomeShellIn', 0.004), ('HW_DomeAurora', -0.012)):
                L.append((nm, M, alpha * breathe, ((sp * t) % 1.0, 0.0), (1.0, 1.0), (0.35, 0.65, 1.0)))
            return L
        s = WARD_R / 296.0
        M = np.diag([s, s, s, 1.0])
        L.append(('HW_WardShell', M, alpha, (0, 0), (1, 1), colour))
        L.append(('HW_WardShellIn', M, alpha, (0, 0), (1, 1), colour))
        zg = (-TOP + 3.0) / s                                 # the ring's height: the ground under the rim, 3 up
        f = math.sqrt(max(0.0, 1.0 - (zg / 296.0) ** 2))
        B = np.diag([f, f, f, 1.0]); B[2, 3] = zg
        L.append(('HW_WardRing', M @ B, alpha, (0, 0), (1, 1), colour))
        L.append(('HW_WardWisps', M @ B, alpha, (0.0, (-0.03 * t) % 1.0), (1, 1), colour))
        for k, (d, age) in enumerate(ripples):
            a, sc, col = ripple_state(age, colour)
            if a <= 0:
                continue
            Rm = np.eye(4); Rm[:3, :3] = basis(d)
            L.append((f'HW_WardRipple{k}Patch', M @ Rm, alpha * a, (0.5 - 0.5 * sc, 0.5 - 0.5 * sc), (sc, sc), col))
        return L

    def draw_fx(self, which, mvp, eye, t, ripples=(), depth_out=False, only=None, colour=PALE):
        shp = self.ward if which == 'new' else self.old
        p = self.fx
        self.dtex.use(1); p['sdepth'].value = 1
        p['near'].value = NEAR; p['far'].value = FAR; p['depthOut'].value = 1 if depth_out else 0
        for nm, M, a, off, sc, col in self.layers(which, t, ripples, colour):
            if only and nm != only:
                continue
            s = shp[nm]; sh = s['sh']
            p['mvp'].write(mvp.T.astype('f4').copy()); p['model'].write(M.T.astype('f4').copy())
            p['nmat'].write(np.ascontiguousarray(M[:3, :3] / np.cbrt(abs(np.linalg.det(M[:3, :3])))).T.astype('f4').copy())
            p['eye'].value = tuple(eye); p['emis'].value = (1.0, 1.0, 1.0); p['emult'].value = sh['emult']
            p['fall'].value = sh['falloff']; p['useFall'].value = 1 if sh['f1'] & 0x40 else 0
            p['useSoft'].value = 1 if sh['f1'] & 0x40000000 else 0; p['soft'].value = max(sh['soft'], 0.01)
            p['uvoff'].value = off; p['uvscale'].value = sc; p['matA'].value = a; p['matC'].value = col
            s['tex'].use(0); p['tex'].value = 0
            (self.ctx.disable if sh['f2'] & 0x10 else self.ctx.enable)(moderngl.CULL_FACE)
            s['vao'].render()
        self.ctx.disable(moderngl.CULL_FACE)

    def frame(self, which, eye, at, t=0.0, ripples=(), fov=65, jitter=(0.0, 0.0), fx_only=False, colour=PALE):
        c = self.ctx; w, h = self.size
        mvp = persp(fov, w / h, jitter[0], jitter[1], w, h) @ look(eye, at)
        c.enable(moderngl.DEPTH_TEST); c.disable(moderngl.BLEND); c.depth_mask = True
        self.dfbo.use(); self.dfbo.clear(depth=1.0); self.draw_opaque(mvp, eye)
        self.fbo.use(); self.fbo.clear(0, 0, 0, 1, depth=1.0)
        if not fx_only:
            c.disable(moderngl.DEPTH_TEST); self.sky.render(); c.enable(moderngl.DEPTH_TEST)
            self.draw_opaque(mvp, eye)
        else:
            c.color_mask = (False, False, False, False); self.draw_opaque(mvp, eye); c.color_mask = (True, True, True, True)
        c.enable(moderngl.BLEND); c.blend_func = moderngl.ONE, moderngl.ONE; c.depth_mask = False
        self.draw_fx(which, mvp, eye, t, ripples, colour=colour)
        c.depth_mask = True; c.disable(moderngl.BLEND)
        img = np.frombuffer(self.ctex.read(), 'f4').reshape(h, w, 4)[::-1, :, :3].copy()
        return img

    def depth_layers(self, which, eye, at, fov=65, t=0.0):
        """per shape: the nearest visible fragment's linear depth, its alpha and its distance in front of the scene"""
        c = self.ctx; w, h = self.size
        mvp = persp(fov, w / h) @ look(eye, at)
        c.enable(moderngl.DEPTH_TEST); c.disable(moderngl.BLEND); c.depth_mask = True
        self.dfbo.use(); self.dfbo.clear(depth=1.0); self.draw_opaque(mvp, eye)
        out = {}
        for nm, *_ in self.layers(which, t):
            self.dfx.use(); self.dfx.clear(-1, 0, 0, 0, depth=1.0)
            self.draw_fx(which, mvp, eye, t, depth_out=True, only=nm)
            out[nm] = np.frombuffer(self.dbuf.read(), 'f4').reshape(h, w, 4)[::-1].copy()
        return out


def basis(d):
    d = np.asarray(d, float); d /= np.linalg.norm(d)
    up = np.array([0, 0, 1.0]) if abs(d[2]) < 0.95 else np.array([0, 1.0, 0])
    y = np.cross(up, d); y /= np.linalg.norm(y); z = np.cross(d, y)
    return np.stack([d, y, z], 1)   # columns: the cap's +x goes to d


def ripple_state(age, colour=PALE):
    """the DLL's ripple curve (WardFx.cpp RippleCurve): flare in 60 ms, the hex patch opens from a third of its size
    over 0.35 s, fades out by 1.0 s"""
    if age < 0 or age >= 1.0:
        return 0.0, 1.0, colour
    rise = min(1.0, age / 0.06); rise = rise * rise * (3 - 2 * rise)
    fade = (1.0 - age) ** 1.6
    k = min(1.0, age / 0.35); open_ = 1 - (1 - k) ** 3
    sc = 3.0 - 2.0 * open_                                    # uv scale 3 -> 1 (the patch grows to full size)
    w = 0.45 * (1.0 - min(1.0, age / 0.25))
    col = tuple(c + (1.0 - c) * w for c in colour)
    return rise * fade, sc, col


def tonemap(img, bloom=True):
    x = img.copy()
    if bloom:
        hi = np.clip(x - 0.6, 0, None)
        im = Image.fromarray(np.clip(hi / 2.0 * 255, 0, 255).astype(np.uint8))
        b = np.asarray(im.filter(ImageFilter.GaussianBlur(radius=max(2, x.shape[1] // 160)))).astype(float) / 255 * 2.0
        x = x + 0.6 * b
    y = 1.0 - np.exp(-1.15 * x)
    return Image.fromarray(np.clip(y ** (1 / 1.1) * 255, 0, 255).astype(np.uint8))


VIEWS = {
    'outside': dict(eye=(-1700, -1250, 330), at=(0, 0, 90), fov=60),
    'inside': dict(eye=(-160, -260, 110), at=(520, 420, 520), fov=85),
    'ring_close': dict(eye=(-1050, -820, 40), at=(-520, -420, -90), fov=55),
    'grazing': dict(eye=(-1260, -820, -66), at=(900, -380, -40), fov=60),
    'grazing_high': dict(eye=(-160, -1900, 900), at=(0, 400, 650), fov=55),
}


def shots(root, out, old_root=None):
    os.makedirs(out, exist_ok=True)
    W, H = 1600, 900
    S = Scene(root, (W * 2, H * 2), old_root)
    paths = []

    def save(img, name, label):
        im = tonemap(img).resize((W, H), Image.LANCZOS)
        d = ImageDraw.Draw(im); d.rectangle((0, 0, W, 34), fill=(0, 0, 0)); d.text((12, 10), label, fill=(235, 235, 235))
        p = os.path.join(out, name); im.save(p); paths.append(p)
        return im

    for v, cfg in VIEWS.items():
        save(S.frame('new', cfg['eye'], cfg['at'], t=3.0, fov=cfg['fov']), f'ward-0490-{v}.png',
             f'Hearthward 0.49.0 ward, {v} (medium Flagstone foundation, radius {WARD_R:.0f})')
    for v in ('outside', 'inside'):   # night: the scene darker, the ward at its night gain (DayNight::DomeGain 1.5)
        cfg = VIEWS[v]
        base = S.frame('new', cfg['eye'], cfg['at'], t=3.0, fov=cfg['fov'], ripples=[]) - S.frame('new', cfg['eye'], cfg['at'], t=3.0, fov=cfg['fov'], fx_only=True)
        fx = S.frame('new', cfg['eye'], cfg['at'], t=3.0, fov=cfg['fov'], fx_only=True)
        save(0.22 * base * np.array([0.7, 0.8, 1.1]) + 1.5 * fx, f'ward-0490-{v}-night.png', f'Hearthward 0.49.0 ward, {v}, night')
    # ripple sequence, outside: a hit on the side facing the camera, at about chest height
    eye, at = np.array(VIEWS['outside']['eye'], float), VIEWS['outside']['at']
    d = eye.copy(); d[2] = 0; d /= np.linalg.norm(d); d = d * math.cos(0.30); d[2] = math.sin(0.30)
    d2 = np.array([-0.2, -1.0, 0.0]); d2 /= np.linalg.norm(d2); d2 = d2 * math.cos(0.15); d2[2] = math.sin(0.15)
    tiles = []
    for age in (0.03, 0.12, 0.30, 0.55, 0.85):
        img = S.frame('new', eye, at, t=3.0, ripples=[(d, age), (d2, age + 0.35)], fov=VIEWS['outside']['fov'])
        tiles.append((age, tonemap(img).resize((W // 2, H // 2), Image.LANCZOS)))
    # inside ripple (an arrow hitting from outside, seen from the camp)
    din = np.array([520, 420, 250.0]) - np.array([0, 0, 0.0]); din /= np.linalg.norm(din)
    inside_hit = S.frame('new', VIEWS['inside']['eye'], VIEWS['inside']['at'], t=3.0, ripples=[(din, 0.14)], fov=VIEWS['inside']['fov'])
    save(inside_hit, 'ward-0490-ripple-inside.png', 'Hearthward 0.49.0 ward: a hit seen from inside (0.14 s after impact)')
    sheet = Image.new('RGB', (W // 2 * 3, H // 2 * 2 + 40), (10, 10, 14)); dr = ImageDraw.Draw(sheet)
    dr.text((10, 12), 'Hearthward 0.49.0 ripple on contact: hex patch flares at the impact point and fades within 1 s (two hits 0.35 s apart)', fill=(230, 230, 230))
    for i, (age, im) in enumerate(tiles):
        x, y = (i % 3) * (W // 2), (i // 3) * (H // 2) + 40
        sheet.paste(im, (x, y)); dr.text((x + 8, y + 8), f'first hit +{age:.2f} s', fill=(240, 240, 240))
    rest = tonemap(S.frame('new', eye, at, t=3.0, fov=VIEWS['outside']['fov'])).resize((W // 2, H // 2), Image.LANCZOS)
    sheet.paste(rest, (2 * (W // 2), H // 2 + 40)); dr.text((2 * (W // 2) + 8, H // 2 + 48), 'resting (no hits)', fill=(240, 240, 240))
    p = os.path.join(out, 'ward-0490-ripple-sequence.png'); sheet.save(p); paths.append(p)
    # old vs new, same camera
    if old_root:
        a = tonemap(S.frame('old', eye, at, t=3.0, fov=VIEWS['outside']['fov'])).resize((W // 2, H // 2), Image.LANCZOS)
        b = tonemap(S.frame('new', eye, at, t=3.0, fov=VIEWS['outside']['fov'])).resize((W // 2, H // 2), Image.LANCZOS)
        ai = tonemap(S.frame('old', VIEWS['inside']['eye'], VIEWS['inside']['at'], t=3.0, fov=VIEWS['inside']['fov'])).resize((W // 2, H // 2), Image.LANCZOS)
        bi = tonemap(S.frame('new', VIEWS['inside']['eye'], VIEWS['inside']['at'], t=3.0, fov=VIEWS['inside']['fov'])).resize((W // 2, H // 2), Image.LANCZOS)
        cmp_ = Image.new('RGB', (W, H + 40), (10, 10, 14)); dr = ImageDraw.Draw(cmp_)
        dr.text((10, 12), 'left: 0.48.2 ward bubble (hex shell + coplanar inward hex shell + double-sided aurora, scrolling)   right: 0.49.0', fill=(230, 230, 230))
        cmp_.paste(a, (0, 40)); cmp_.paste(b, (W // 2, 40)); cmp_.paste(ai, (0, 40 + H // 2)); cmp_.paste(bi, (W // 2, 40 + H // 2))
        p = os.path.join(out, 'ward-0490-old-vs-new.png'); cmp_.save(p); paths.append(p)
    print(json.dumps(paths, indent=1))
    return paths


def check(root, old_root, out_json):
    """1. z-fighting sweep: 24 azimuths x 4 heights (incl. grazing at the ground and inside), every effect shape's nearest
    fragment vs the scene depth and vs every other effect shape; a fragment is at risk when it is visible (alpha > 1/255)
    and within 4x the D24 depth step of the other surface (z^2 / (near * 2^24)).
    2. temporal stability: 32 frames at 60 fps, a slow strafe with sub-pixel camera jitter (an upscaler's), effect light
    only; frame-to-frame change and the error of a blended in-between frame (what a frame generator has to guess), relative
    to the mean effect light."""
    W, H = 480, 270
    S = Scene(root, (W, H), old_root)
    res = {'zfight': {}, 'temporal': {}}
    for which in ('old', 'new'):
        risk = {}; tot = {}
        for az in range(0, 360, 15):
            for (dist, z, tz) in ((2600, 420, 120), (1500, -60, -40), (WARD_R * 0.9, -70, -40), (200, 110, 260)):
                a = math.radians(az)
                eye = (dist * math.cos(a), dist * math.sin(a), z)
                at = (0, 0, tz) if dist > 300 else (900 * math.cos(a + 2.2), 900 * math.sin(a + 2.2), tz)
                L = S.depth_layers(which, eye, at, fov=65)
                names = list(L)
                for i, n1 in enumerate(names):
                    d1 = L[n1]; vis = (d1[..., 0] > 0) & (d1[..., 1] > 1 / 255)
                    eps = 4 * d1[..., 0] ** 2 / (NEAR * 2 ** 24)
                    k = f'{n1} vs scene'
                    tot[k] = tot.get(k, 0) + int(vis.sum())
                    risk[k] = risk.get(k, 0) + int((vis & (np.abs(d1[..., 2]) < eps)).sum())
                    for n2 in names[i + 1:]:
                        d2 = L[n2]; both = vis & (d2[..., 0] > 0) & (d2[..., 1] > 1 / 255)
                        k = f'{n1} vs {n2}'
                        tot[k] = tot.get(k, 0) + int(both.sum())
                        risk[k] = risk.get(k, 0) + int((both & (np.abs(d1[..., 0] - d2[..., 0]) < eps)).sum())
        res['zfight'][which] = {k: {'visible_px': tot[k], 'within_4_depth_steps': risk[k]} for k in tot}
    # 2. temporal: what an upscaler's history (DLSS) and a frame generator (lsfg-vk) see. Neither has motion vectors or depth
    # for an effect shader with z-write off, so both move the dome's light with the scene behind it. Each pixel of frame t is
    # reprojected into t-1 and t+1 through the scene depth (the background's own motion); the error is what the dome adds
    # that does not follow that motion: history error |E_t - E_{t-1}(reproj)| and in-between error
    # |E_t - (E_{t-1}(reproj) + E_{t+1}(reproj)) / 2|, relative to the mean dome light, over pixels where the dome is lit.
    hal = [((i * 0.5698) % 1 - 0.5, (i * 0.7549) % 1 - 0.5) for i in range(1, 64)]
    S.ctx.release()
    S = Scene(root, (960, 540), old_root)
    w, h = S.size
    def cam(eye, at, j):
        return persp(65, w / h, j[0], j[1], w, h) @ look(eye, at)
    def depth_world(mvp):
        d = np.frombuffer(S.dtex.read(), 'f4').reshape(h, w)[::-1]
        ys, xs = np.mgrid[0:h, 0:w]
        ndc = np.stack([(xs + 0.5) / w * 2 - 1, 1 - (ys + 0.5) / h * 2, d * 2 - 1, np.ones_like(d)], -1)
        Wp = ndc @ np.linalg.inv(mvp).T
        return Wp[..., :3] / Wp[..., 3:4], d < 1.0
    def sample(img, mvp, P):
        q = np.concatenate([P, np.ones(P.shape[:2] + (1,))], -1) @ mvp.T
        x = (q[..., 0] / q[..., 3] + 1) / 2 * w - 0.5; y = (1 - q[..., 1] / q[..., 3]) / 2 * h - 0.5
        x0 = np.clip(np.floor(x).astype(int), 0, w - 2); y0 = np.clip(np.floor(y).astype(int), 0, h - 2)
        fx = np.clip(x - x0, 0, 1); fy = np.clip(y - y0, 0, 1)
        return (img[y0, x0] * (1 - fx) * (1 - fy) + img[y0, x0 + 1] * fx * (1 - fy) + img[y0 + 1, x0] * (1 - fx) * fy + img[y0 + 1, x0 + 1] * fx * fy)
    for which in ('old', 'new'):
        for view, (eye0, at0, vel) in {'outside, strafing': ((-1700, -1250, 330), (0, 0, 90), (90, -70, 0)),
                                       'outside, standing': ((-1700, -1250, 330), (0, 0, 90), (0, 0, 0)),
                                       'inside, walking': ((-160, -260, 110), (520, 420, 520), (60, -45, 0)),
                                       'inside, standing': ((-160, -260, 110), (520, 420, 520), (0, 0, 0))}.items():
            E, M, P = [], [], []
            for f in range(12):
                tt = 3.0 + f / 60.0
                off = np.array(vel, float) * f / 60.0
                e_, a_ = np.array(eye0, float) + off, np.array(at0, float) + off
                E.append(S.frame(which, e_, a_, t=tt, fov=65, jitter=hal[f], fx_only=True).mean(2))
                m = cam(e_, a_, hal[f]); M.append(m); P.append(depth_world(m)[0])
            hist, mid, n = 0.0, 0.0, 0
            for f in range(1, 11):
                lit = E[f] > 0.02
                prev = sample(E[f - 1], M[f - 1], P[f]); nxt = sample(E[f + 1], M[f + 1], P[f])
                hist += np.abs(E[f] - prev)[lit].sum(); mid += np.abs(E[f] - 0.5 * (prev + nxt))[lit].sum(); n += lit.sum()
            mean = np.mean([e[e > 0.02].mean() for e in E[1:11]])
            # fine detail in the dome's own light (what aliases and crawls): |E - blur(E)| at 1.5 px, over lit pixels
            hf = []
            for e in E[1:11]:
                k = np.exp(-0.5 * (np.arange(-5, 6) / 1.5) ** 2); k /= k.sum()
                b = np.apply_along_axis(lambda r: np.convolve(r, k, 'same'), 1, e)
                b = np.apply_along_axis(lambda r: np.convolve(r, k, 'same'), 0, b)
                lit = e > 0.02; hf.append(np.abs(e - b)[lit].mean() / e[lit].mean())
            res['temporal'][f'{which} {view}'] = {'history_error': round(float(hist / n / mean), 4), 'in_between_error': round(float(mid / n / mean), 4),
                                                  'fine_detail': round(float(np.mean(hf)), 4)}
    json.dump(res, open(out_json, 'w'), indent=1)
    print(json.dumps(res, indent=1))
    return res


if __name__ == '__main__':
    if sys.argv[1] == 'shots':
        shots(sys.argv[2], sys.argv[3], sys.argv[4] if len(sys.argv) > 4 else None)
    else:
        check(sys.argv[2], sys.argv[3], sys.argv[4])
