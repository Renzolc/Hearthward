# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""Preview renderer for the HD totem: moderngl (EGL), tangent-space normal maps (the game's convention: stored tangent = dP/dv,
bitangent = dP/du; n = (-dh/du, -dh/dv, 1)), specular from the normal map's alpha, a sun with a shadow map, sky/ground ambient.
Textures: PNGs under the given roots (lower-case paths, .dds -> .png)."""
import os, sys, math
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import lib_hd as L
import moderngl
from PIL import Image
import nif

ROOTS = [os.path.join(HERE, 'work', 'pngroot'), '/workspace/hw-art/cat']
_ctx = None; _tex = {}

VS = '''#version 330
uniform mat4 mvp; uniform mat4 lvp;
in vec3 p; in vec3 n; in vec3 tu; in vec3 tv; in vec2 uv; in vec4 c;
out vec3 vn; out vec3 vtu; out vec3 vtv; out vec2 vuv; out vec4 vc; out vec3 wp; out vec4 lp;
void main(){ gl_Position = mvp*vec4(p,1); vn=n; vtu=tu; vtv=tv; vuv=uv; vc=c; wp=p; lp = lvp*vec4(p,1); }'''
FS = '''#version 330
uniform sampler2D tex; uniform sampler2D ntex; uniform sampler2D smap; uniform int hasNT; uniform int alphatest;
uniform vec3 sun; uniform vec3 eye; uniform float smres;
in vec3 vn; in vec3 vtu; in vec3 vtv; in vec2 vuv; in vec4 vc; in vec3 wp; in vec4 lp; out vec4 o;
void main(){
  vec4 t = texture(tex, vuv);
  if(alphatest==1 && t.a < 0.5) discard;
  vec3 N = normalize(vn);
  vec3 V = normalize(eye - wp);
  if(!gl_FrontFacing) N = -N;
  float spm = 0.15;
  if(hasNT==1){
    vec4 q = texture(ntex, vuv); vec3 tn = q.xyz*2.0-1.0; spm = q.a;
    vec3 B = vtu - N*dot(vtu,N); vec3 Tv = vtv - N*dot(vtv,N);
    if(length(B)>1e-5 && length(Tv)>1e-5){ N = normalize(tn.x*normalize(B) + tn.y*normalize(Tv) + tn.z*N); }
  }
  vec3 Ls = normalize(sun);
  float ndl = max(dot(N, Ls), 0.0);
  vec3 pc = lp.xyz/lp.w*0.5+0.5; float sh = 0.0;
  float bias = 0.0015;
  for(int x=-1;x<=1;x++) for(int y=-1;y<=1;y++){
    float d = texture(smap, pc.xy + vec2(x,y)/smres).r; sh += (pc.z - bias > d) ? 0.0 : 1.0; }
  sh /= 9.0; if(pc.x<0.0||pc.x>1.0||pc.y<0.0||pc.y>1.0||pc.z>1.0) sh = 1.0;
  vec3 H = normalize(Ls + V); float spec = pow(max(dot(N,H),0.0), 40.0) * spm * 0.9;
  vec3 sky = vec3(0.56,0.64,0.76), gnd = vec3(0.30,0.28,0.22);
  vec3 amb = mix(gnd, sky, N.z*0.5+0.5) * 0.55;
  vec3 fill = vec3(0.16,0.17,0.2) * max(dot(N, normalize(vec3(-0.6,0.3,0.4))),0.0);
  vec3 albedo = t.rgb*vc.rgb;
  vec3 col = albedo*(amb + fill + vec3(1.05,0.98,0.88)*1.25*ndl*sh) + vec3(1.0,0.96,0.9)*spec*sh;
  col = col/(1.0+col*0.35); col = pow(col, vec3(0.95));
  o = vec4(col, 1.0);
}'''
SVS = '''#version 330
uniform mat4 lvp; in vec3 p; void main(){ gl_Position = lvp*vec4(p,1); }'''
SFS = '''#version 330
void main(){ }'''


def ctx():
    global _ctx, prog, sprog
    if _ctx is None:
        _ctx = moderngl.create_standalone_context(backend='egl')
        prog = _ctx.program(vertex_shader=VS, fragment_shader=FS)
        sprog = _ctx.program(vertex_shader=SVS, fragment_shader=SFS)
    return _ctx


def texture(path, default=(150, 140, 130, 255)):
    c = ctx(); key = (path or '').lower().replace('/', '\\')
    if key in _tex: return _tex[key]
    p = None
    if key:
        k2 = key if key.startswith('textures\\') else 'textures\\' + key
        for root in ROOTS:
            cand = os.path.join(root, k2.replace('\\', '/'))[:-4] + '.png'
            if os.path.exists(cand): p = cand; break
    im = Image.open(p).convert('RGBA') if p else Image.new('RGBA', (4, 4), default)
    t = c.texture(im.size, 4, im.tobytes()); t.build_mipmaps(); t.filter = (moderngl.LINEAR_MIPMAP_LINEAR, moderngl.LINEAR)
    t.anisotropy = 16.0; t.repeat_x = t.repeat_y = True
    _tex[key] = (t, p is not None); return _tex[key]


def ground_mesh(S=900.0):
    V = np.array([[-S, -S, 0], [S, -S, 0], [S, S, 0], [-S, S, 0]], float)
    return dict(V=V, N=np.tile([0, 0, 1.0], (4, 1)), UV=np.array([[0, 0], [40, 0], [40, 40], [0, 40]], float), C=np.ones((4, 4)),
                T=np.array([[0, 1, 2], [0, 2, 3]]), tex=None, ntex=None, alpha=False)


_grass = None
def grass():
    global _grass
    if _grass is None:
        rng = np.random.default_rng(3); n = rng.normal(0, 1, (256, 256))
        import cv2
        n = cv2.GaussianBlur(n.astype(np.float32), (0, 0), 1.0)
        base = np.array([84, 98, 58], float)
        img = np.clip(base + n[..., None] * np.array([16, 18, 10]) * 2, 0, 255).astype('uint8')
        im = Image.fromarray(img).convert('RGBA'); c = ctx()
        t = c.texture(im.size, 4, im.tobytes()); t.build_mipmaps(); t.filter = (moderngl.LINEAR_MIPMAP_LINEAR, moderngl.LINEAR); t.repeat_x = t.repeat_y = True
        _grass = t
    return _grass


def load_parts(path, offset=(0, 0, 0)):
    out = []
    for m in nif.meshes(path):
        if m['V'] is None or len(m['T']) == 0: continue
        sh = m['sh']
        if sh.get('type') != 'BSLightingShaderProperty': continue
        tx = sh.get('tex') or ['', '']
        V = m['V'] + np.array(offset); N = m['N'] if m['N'] is not None else np.tile([0, 0, 1.0], (len(V), 1))
        af = m['alphaflags']
        out.append(dict(V=V, N=N, UV=m['UV'], C=m['C'], T=m['T'], tex=tx[0], ntex=tx[1] if len(tx) > 1 else '', alpha=bool(af and af[0] & 0x200)))
    return out


def look_at(eye, tgt, up=(0, 0, 1)):
    eye, tgt, up = map(lambda a: np.array(a, float), (eye, tgt, up))
    f = tgt - eye; f /= np.linalg.norm(f); s = np.cross(f, up); s /= np.linalg.norm(s); u = np.cross(s, f)
    M = np.eye(4); M[0, :3] = s; M[1, :3] = u; M[2, :3] = -f; M[:3, 3] = -M[:3, :3] @ eye
    return M


def persp(fov, asp, n, f):
    t = 1 / math.tan(math.radians(fov) / 2)
    return np.array([[t / asp, 0, 0, 0], [0, t, 0, 0], [0, 0, (f + n) / (n - f), 2 * f * n / (n - f)], [0, 0, -1, 0]])


def ortho(l, r, b, t, n, f):
    return np.array([[2 / (r - l), 0, 0, -(r + l) / (r - l)], [0, 2 / (t - b), 0, -(t + b) / (t - b)], [0, 0, -2 / (f - n), -(f + n) / (f - n)], [0, 0, 0, 1]])


def _vao(part):
    c = ctx()
    V = np.asarray(part['V'], float); N = np.asarray(part['N'], float); UV = np.asarray(part['UV'], float); T = np.asarray(part['T'], np.int64)
    tv, tu = L.tangents_fast(V, N, UV, T)
    data = np.hstack([V, N, tu, tv, UV, part['C']]).astype('f4')
    vbo = c.buffer(data.tobytes()); ibo = c.buffer(T.astype('i4').tobytes())
    vao = c.vertex_array(prog, [(vbo, '3f 3f 3f 3f 2f 4f', 'p', 'n', 'tu', 'tv', 'uv', 'c')], ibo)
    svao = c.vertex_array(sprog, [(vbo, '3f 48x 4x', 'p')], ibo) if False else c.vertex_array(sprog, [(vbo, '3f 60x', 'p')], ibo)
    return vao, svao


def render(parts, eye, tgt, size=(1200, 1500), fov=35, ssaa=2, sun=(0.55, -0.75, 0.62), ground=True, bg_top=(0.50, 0.60, 0.74), bg_bot=(0.80, 0.82, 0.84)):
    c = ctx(); W, H = size[0] * ssaa, size[1] * ssaa
    parts = list(parts) + ([ground_mesh()] if ground else [])
    built = [(p, *_vao(p)) for p in parts]
    allV = np.vstack([p['V'] for p in parts if p.get('tex') is not None or not ground])
    lo, hi = allV.min(0), allV.max(0); ctr = (lo + hi) / 2; rad = np.linalg.norm(hi - lo) / 2 + 5
    sd = np.array(sun, float); sd /= np.linalg.norm(sd)
    LV = look_at(ctr + sd * rad * 2, ctr, up=(0, 0, 1) if abs(sd[2]) < 0.95 else (0, 1, 0))
    LP = ortho(-rad, rad, -rad, rad, 0.1, rad * 4); LVP = LP @ LV
    SM = 4096
    dt = c.depth_texture((SM, SM)); sfbo = c.framebuffer(depth_attachment=dt); sfbo.use(); sfbo.clear(depth=1.0)
    c.enable(moderngl.DEPTH_TEST); c.disable(moderngl.CULL_FACE)
    sprog['lvp'].write(LVP.T.astype('f4').tobytes())
    for p, vao, svao in built:
        if p.get('tex') is None: continue
        svao.render()
    fbo = c.simple_framebuffer((W, H), components=4); fbo.use()
    # sky gradient
    fbo.clear(*bg_bot, 1.0)
    P = persp(fov, W / H, 2, 8000); Vw = look_at(eye, tgt)
    prog['mvp'].write((P @ Vw).T.astype('f4').tobytes()); prog['lvp'].write(LVP.T.astype('f4').tobytes())
    prog['sun'].value = tuple(sd); prog['eye'].value = tuple(map(float, eye)); prog['smres'].value = float(SM)
    dt.compare_func = ''; dt.use(2); prog['smap'].value = 2; prog['tex'].value = 0; prog['ntex'].value = 1
    for p, vao, svao in built:
        if p.get('tex') is None:
            grass().use(0); prog['hasNT'].value = 0; prog['alphatest'].value = 0
        else:
            t, ok = texture(p['tex']); t.use(0)
            nt, nok = texture(p['ntex'], (128, 128, 255, 40)); nt.use(1); prog['hasNT'].value = 1 if nok else 0
            prog['alphatest'].value = 1 if p['alpha'] else 0
        vao.render()
    img = Image.frombytes('RGBA', (W, H), fbo.read(components=4)).transpose(Image.FLIP_TOP_BOTTOM).convert('RGB')
    # replace the untouched background with a vertical sky gradient
    a = np.asarray(img, np.float32)
    bgc = np.array(bg_bot) * 255
    mask = (np.abs(a - bgc).sum(2) < 1.5)
    grad = np.linspace(0, 1, H)[:, None, None] * np.array(bg_bot) * 255 + (1 - np.linspace(0, 1, H))[:, None, None] * np.array(bg_top) * 255
    a = np.where(mask[..., None], grad * np.ones((1, W, 1)), a)
    fbo.release(); sfbo.release(); dt.release()
    for p, vao, svao in built: vao.release(); svao.release()
    return Image.fromarray(a.clip(0, 255).astype(np.uint8)).resize(size, Image.LANCZOS)
