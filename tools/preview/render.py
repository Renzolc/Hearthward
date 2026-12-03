"""Headless textured preview renderer for Skyrim NIF scenes (moderngl / EGL)."""
import os, math, numpy as np
try:
    import moderngl  # only needed to draw; bounds/collision tools (walkcheck, navcheck) run without it
except ImportError:
    moderngl = None
from PIL import Image
import nif
ROOT = os.environ.get('HW_ASSETS', '/workspace/hw-art/cat')  # extracted meshes + png textures (not in repo)
_ctx = None; _mesh = {}; _tex = {}
VS = '''#version 330
uniform mat4 mvp; uniform mat4 model;
in vec3 p; in vec3 n; in vec2 uv; in vec4 c;
out vec3 vn; out vec2 vuv; out vec4 vc; out vec3 wp;
void main(){ vec4 w = model*vec4(p,1); wp=w.xyz; gl_Position = mvp*w; vn = mat3(model)*n; vuv=uv; vc=c; }'''
FS = '''#version 330
uniform sampler2D tex; uniform int mode; uniform float athr; uniform vec3 sun; uniform vec4 tint; uniform int hasN;
uniform int night; uniform vec3 amb; uniform vec3 moonc; uniform int npl; uniform vec4 plp[16]; uniform vec3 plc[16];
in vec3 vn; in vec2 vuv; in vec4 vc; in vec3 wp; out vec4 o;
void main(){
  vec4 t = texture(tex, vuv);
  if(mode==3){ o = vec4(tint.rgb*t.rgb*vc.rgb, t.a*vc.a*tint.a); return; }
  if(mode==1 && t.a < athr) discard;
  vec3 N = normalize(gl_FrontFacing ? vn : -vn);
  float l = hasN==1 ? max(dot(N, normalize(sun)),0.0) : 0.6;
  vec3 col = t.rgb*vc.rgb*(0.42 + 0.75*l);
  if(night==1){  // site previews: moonlight + ambient + soft point lights (no shadows)
    vec3 li = amb + moonc*l;
    for(int i=0;i<npl;i++){ vec3 d = plp[i].xyz - wp; float r = length(d); float k = clamp(1.0 - r/plp[i].w, 0.0, 1.0);
      li += plc[i]*k*k*(0.35 + 0.65*max(dot(N, d/max(r,1.0)), 0.0)); }
    col = t.rgb*vc.rgb*li;
  }
  o = vec4(col, mode==2 ? t.a*vc.a : 1.0);
}'''
def ctx():
    global _ctx, prog
    if _ctx is None:
        _ctx = moderngl.create_standalone_context(backend='egl')
        prog = _ctx.program(vertex_shader=VS, fragment_shader=FS)
    return _ctx
def texture(path):
    c = ctx()
    key = (path or '').lower().replace('/', '\\')
    if key in _tex: return _tex[key]
    p = None
    if key:
        if not key.startswith('textures\\'): key2 = 'textures\\' + key
        else: key2 = key
        cand = os.path.join(ROOT, key2.replace('\\', '/'))[:-4] + '.png'
        if os.path.exists(cand): p = cand
    if p: im = Image.open(p).convert('RGBA')
    else: im = Image.new('RGBA', (4, 4), (150, 140, 130, 255))
    t = c.texture(im.size, 4, im.tobytes()); t.build_mipmaps(); t.filter = (moderngl.LINEAR_MIPMAP_LINEAR, moderngl.LINEAR)
    t.repeat_x = t.repeat_y = True
    _tex[key] = t; return t
def _ground():
    c = ctx(); S = 3000.0
    V = np.array([[-S, -S, 0], [S, -S, 0], [S, S, 0], [-S, S, 0]], float)
    data = np.hstack([V, np.tile([0, 0, 1], (4, 1)), np.array([[0, 0], [30, 0], [30, 30], [0, 30]]), np.ones((4, 4))]).astype('f4')
    rng = np.random.default_rng(7); n = rng.normal(0, 1, (128, 128)); from PIL import ImageFilter
    base = np.array([88, 104, 58], float)
    img = np.clip(base + n[..., None] * np.array([14, 16, 10]), 0, 255).astype('uint8')
    im = Image.fromarray(img).filter(ImageFilter.GaussianBlur(0.8)).convert('RGBA')
    t = c.texture(im.size, 4, im.tobytes()); t.build_mipmaps(); t.repeat_x = t.repeat_y = True
    t.filter = (moderngl.LINEAR_MIPMAP_LINEAR, moderngl.LINEAR)
    vbo = c.buffer(data.tobytes()); ibo = c.buffer(np.array([0, 1, 2, 0, 2, 3], 'i4').tobytes())
    vao = c.vertex_array(prog, [(vbo, '3f 3f 2f 4f', 'p', 'n', 'uv', 'c')], ibo)
    return [dict(vao=vao, tex=t, mode=0, tint=(1, 1, 1, 1), athr=0.5, hasN=1, bmin=V.min(0), bmax=V.max(0))]
def mesh(model):
    key = model.lower().replace('/', '\\')
    if key in _mesh: return _mesh[key]
    if key == '__ground__':
        _mesh[key] = _ground(); return _mesh[key]
    p = model if os.path.isabs(model) else os.path.join(ROOT, 'meshes', key.replace('\\', '/'))
    parts = []
    if os.path.exists(p):
        for m in nif.meshes(p):
            sh = m['sh']; V = m['V']; T = m['T']
            if V is None or len(T) == 0: continue
            if sh.get('type') == 'BSEffectShaderProperty':
                mode = 3; tex = sh.get('src')
                em = sh.get('emissive', (1, 1, 1, 1)); tint = (em[0] * sh.get('emult', 1), em[1] * sh.get('emult', 1), em[2] * sh.get('emult', 1), 1.0)
            elif sh.get('type') == 'BSLightingShaderProperty':
                tex = sh['tex'][0] if sh.get('tex') else ''; tint = (1, 1, 1, 1); mode = 0
                af = m['alphaflags']
                if af:
                    if af[0] & 0x200: mode = 1
                    elif af[0] & 1: mode = 2
            else:
                continue
            N = m['N'] if m['N'] is not None else np.zeros_like(V)
            data = np.hstack([V, N, m['UV'], m['C']]).astype('f4')
            c = ctx()
            vbo = c.buffer(data.tobytes()); ibo = c.buffer(T.astype('i4').tobytes())
            vao = c.vertex_array(prog, [(vbo, '3f 3f 2f 4f', 'p', 'n', 'uv', 'c')], ibo)
            parts.append(dict(vao=vao, tex=texture(tex), mode=mode, tint=tint, athr=(m['alphaflags'][1] / 255 if m['alphaflags'] else 0.5),
                              hasN=1 if m['N'] is not None else 0, bmin=V.min(0), bmax=V.max(0)))
    _mesh[key] = parts; return parts
def model_matrix(pos, yaw_deg, scale, pitch=0.0, roll=0.0):
    # Skyrim: positive Z angle turns clockwise seen from above.
    a = math.radians(-yaw_deg)
    Rz = np.array([[math.cos(a), -math.sin(a), 0], [math.sin(a), math.cos(a), 0], [0, 0, 1]])
    M = np.eye(4); M[:3, :3] = Rz * scale; M[:3, 3] = pos
    return M
def look_at(eye, tgt, up=(0, 0, 1)):
    eye, tgt, up = map(np.array, (eye, tgt, up))
    f = tgt - eye; f = f / np.linalg.norm(f); s = np.cross(f, up); s /= np.linalg.norm(s); u = np.cross(s, f)
    M = np.eye(4); M[0, :3] = s; M[1, :3] = u; M[2, :3] = -f; M[:3, 3] = -M[:3, :3] @ eye
    return M
def persp(fov, asp, n, f):
    t = 1 / math.tan(math.radians(fov) / 2)
    return np.array([[t / asp, 0, 0, 0], [0, t, 0, 0], [0, 0, (f + n) / (n - f), 2 * f * n / (n - f)], [0, 0, -1, 0]])
def ortho(half_w, half_h, n, f):
    return np.array([[1 / half_w, 0, 0, 0], [0, 1 / half_h, 0, 0], [0, 0, -2 / (f - n), -(f + n) / (f - n)], [0, 0, 0, 1]])
def render(scene, view, size=(1200, 900), ssaa=2, bg=(0.55, 0.62, 0.70), sun=(0.4, -0.5, 0.75)):
    """scene: list of dict(model, pos, yaw, scale, [tint]); view: (proj, viewmatrix)."""
    c = ctx(); W, H = size[0] * ssaa, size[1] * ssaa
    fbo = c.simple_framebuffer((W, H), components=4, samples=0); fbo.use(); fbo.clear(*bg, 1.0)
    c.enable(moderngl.DEPTH_TEST); c.disable(moderngl.CULL_FACE)
    P, Vw = view; VP = P @ Vw
    prog['sun'].value = tuple(sun); prog['tex'].value = 0
    draws = []
    for it in scene:
        M = it.get('M')
        if M is None: M = model_matrix(it['pos'], it.get('yaw', 0), it.get('scale', 1))
        for part in mesh(it['model']):
            draws.append((part, M, it))
    for passmode in (0, 1, 2, 3):
        if passmode >= 2:
            c.enable(moderngl.BLEND); c.depth_mask = False
            c.blend_func = (moderngl.SRC_ALPHA, moderngl.ONE) if passmode == 3 else (moderngl.SRC_ALPHA, moderngl.ONE_MINUS_SRC_ALPHA)
        else:
            c.disable(moderngl.BLEND); c.depth_mask = True
        for part, M, it in draws:
            if part['mode'] != passmode: continue
            prog['mvp'].write((VP).T.astype('f4').tobytes()); prog['model'].write(M.T.astype('f4').tobytes())
            prog['mode'].value = part['mode']; prog['athr'].value = part['athr']; prog['hasN'].value = part['hasN']
            prog['tint'].value = tuple(it.get('tint', part['tint']))
            part['tex'].use(0); part['vao'].render()
    c.depth_mask = True; c.disable(moderngl.BLEND)
    img = Image.frombytes('RGBA', (W, H), fbo.read(components=4)).transpose(Image.FLIP_TOP_BOTTOM)
    fbo.release()
    return img.resize(size, Image.LANCZOS).convert('RGB')
def bounds(model):
    ps = mesh(model)
    if not ps: return None
    return np.min([p['bmin'] for p in ps], 0), np.max([p['bmax'] for p in ps], 0)
