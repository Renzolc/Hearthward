# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""Preview of Hearthward's own dome (approximation of the effect shader: additive, falloff, vertex alpha, tint).
usage: dome_preview.py <asset root from dome.py> <out dir>"""
import math, os, struct, sys
import numpy as np, moderngl
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'preview'))
import nif

TINTS = {'Restoration': (1.0, 0.66, 0.0), 'Alteration': (0.55, 0.95, 1.0), 'Conjuration': (0.50, 0.05, 1.0), 'Dwemer': (0.95, 0.36, 0.04)}
VS = '''#version 330
uniform mat4 mvp; in vec3 p; in vec3 n; in vec2 uv; in vec4 c;
out vec3 vn; out vec2 vuv; out vec4 vc; out vec3 wp;
void main(){ wp=p; gl_Position=mvp*vec4(p,1); vn=n; vuv=uv; vc=c; }'''
FS = '''#version 330
uniform sampler2D tex; uniform vec3 eye; uniform vec4 emis; uniform float emult; uniform vec4 fall; uniform int useFall; uniform vec2 uvoff; uniform float fade;
in vec3 vn; in vec2 vuv; in vec4 vc; in vec3 wp; out vec4 o;
void main(){
  vec4 t = texture(tex, vuv + uvoff);
  float op = 1.0;
  if(useFall==1){ float c = abs(dot(normalize(vn), normalize(eye-wp)));
    float k = clamp((fall.x - c)/(fall.x - fall.y), 0.0, 1.0); op = mix(fall.z, fall.w, k); }
  float a = t.a*vc.a*op*fade;
  o = vec4(t.rgb*emis.rgb*emult*a, 1.0);
}'''
BG_VS = '''#version 330
in vec2 p; out vec2 q; void main(){ q=p; gl_Position=vec4(p,0.999,1); }'''
GROUND_FS = '''#version 330
in vec3 wp; out vec4 o; uniform vec4 tint;
float h(vec2 p){ return fract(sin(dot(p, vec2(12.9898,78.233)))*43758.5453); }
void main(){ float d = length(wp.xy); vec2 g = floor(wp.xy/40.0);
  vec3 grass = mix(vec3(0.13,0.17,0.10), vec3(0.18,0.21,0.13), h(g));
  vec3 floorc = vec3(0.30,0.27,0.24)*(0.85+0.3*h(floor(wp.xy/90.0)));
  vec3 col = d < 255.0 ? floorc : grass;
  col += tint.rgb * 0.22 * exp(-pow((d-296.0)/60.0, 2.0));   // light the dome spills on the ground
  col += tint.rgb * 0.06 * clamp(1.0 - d/296.0, 0.0, 1.0);
  o = vec4(col,1); }'''
GROUND_VS = '''#version 330
uniform mat4 mvp; in vec3 p; out vec3 wp; void main(){ wp=p; gl_Position=mvp*vec4(p,1); }'''


def dds(path):
    b = open(path, 'rb').read()
    h, w = struct.unpack_from('<II', b, 12)
    a = np.frombuffer(b, np.uint8, h * w * 4, 128).reshape(h, w, 4)[..., [2, 1, 0, 3]]
    return a


def persp(fov, asp, n, f):
    t = 1 / math.tan(math.radians(fov) / 2)
    return np.array([[t / asp, 0, 0, 0], [0, t, 0, 0], [0, 0, (f + n) / (n - f), 2 * f * n / (n - f)], [0, 0, -1, 0]], 'f4')


def look(eye, at, up=(0, 0, 1)):
    eye, at, up = (np.array(v, float) for v in (eye, at, up))
    f = at - eye; f /= np.linalg.norm(f); s = np.cross(f, up); s /= np.linalg.norm(s); u = np.cross(s, f)
    m = np.eye(4, dtype='f4'); m[0, :3], m[1, :3], m[2, :3] = s, u, -f
    m[:3, 3] = -m[:3, :3] @ eye
    return m


def render(root, tint, eye, at, size=(1280, 720), t=0.0, fade=1.0, fov=60):
    ctx = moderngl.create_standalone_context()
    fbo = ctx.simple_framebuffer(size, components=4); fbo.use(); fbo.clear(0.0, 0.0, 0.0, 1.0, depth=1.0)
    ctx.enable(moderngl.DEPTH_TEST)
    # sky
    sky = ctx.program(vertex_shader=BG_VS, fragment_shader='''#version 330
in vec2 q; out vec4 o; float h(vec2 p){ return fract(sin(dot(p, vec2(12.9898,78.233)))*43758.5453); }
void main(){ vec3 c = mix(vec3(0.30,0.26,0.32), vec3(0.06,0.09,0.20), clamp(q.y*0.9+0.45,0.0,1.0));
 float s = step(0.9975, h(floor(gl_FragCoord.xy/2.0))); o = vec4(c + s*0.8, 1); }''')
    ctx.vertex_array(sky, [(ctx.buffer(np.array([-1, -1, 3, -1, -1, 3], 'f4')), '2f', 'p')]).render()
    mvp = persp(fov, size[0] / size[1], 5, 20000) @ look(eye, at)
    # ground
    g = ctx.program(vertex_shader=GROUND_VS, fragment_shader=GROUND_FS)
    g['mvp'].write(mvp.T.copy()); g['tint'].value = (*tint, 1)
    G = 8000
    ctx.vertex_array(g, [(ctx.buffer(np.array([-G, -G, 0, G, -G, 0, G, G, 0, -G, -G, 0, G, G, 0, -G, G, 0], 'f4')), '3f', 'p')]).render()
    # dome: additive, depth test against the ground, no depth write
    p = ctx.program(vertex_shader=VS, fragment_shader=FS)
    p['mvp'].write(mvp.T.copy()); p['eye'].value = tuple(eye); p['fade'].value = fade
    ctx.enable(moderngl.BLEND); ctx.blend_func = moderngl.ONE, moderngl.ONE; ctx.depth_mask = False
    n = nif.parse(os.path.join(root, 'meshes/Renzo/Hearthward/HearthwardDome.nif'))
    speeds = {'HW_DomeShell': (0.004, 0.0), 'HW_DomeShellIn': (0.004, 0.0), 'HW_DomeAurora': (-0.012, 0.0), 'HW_DomeRunes': (0.003, 0.0), 'HW_DomeRing': (-0.003, 0.0)}
    texcache = {}
    for i, (ty, o_, sz) in enumerate(n['blocks']):
        if ty != 'BSTriShape':
            continue
        _, r = nif.block(n, i)
        av, V, T, sh, al, desc, UV, N, C = nif.trishape(n, i, r)
        src = sh['src'].replace('\\', '/')
        if src not in texcache:
            img = dds(os.path.join(root, src))
            tx = ctx.texture((img.shape[1], img.shape[0]), 4, np.ascontiguousarray(img).tobytes())
            tx.build_mipmaps(); tx.repeat_x = tx.repeat_y = True
            tx.filter = (moderngl.LINEAR_MIPMAP_LINEAR, moderngl.LINEAR)
            texcache[src] = tx
        V = V + np.array([0, 0, 0])  # sphere centre on the ground (floor edge level)
        data = np.hstack([V, N if N is not None else np.zeros_like(V), UV, C]).astype('f4')
        vao = ctx.vertex_array(p, [(ctx.buffer(data), '3f 3f 2f 4f', 'p', 'n', 'uv', 'c')], ctx.buffer(T.astype('i4')))
        texcache[src].use(0); p['tex'].value = 0
        p['emis'].value = (*tint, 1); p['emult'].value = sh['emult']
        p['fall'].value = sh['falloff']; p['useFall'].value = 1 if sh['f1'] & 0x40 else 0
        sp = speeds.get(av['name'], (0, 0)); p['uvoff'].value = (sp[0] * t, sp[1] * t)
        (ctx.disable if sh['f2'] & 0x10 else ctx.enable)(moderngl.CULL_FACE)  # single-sided layers cull back faces (CCW front, as vanilla)
        vao.render()
    img = Image.frombytes('RGBA', size, fbo.read(components=4)).transpose(Image.FLIP_TOP_BOTTOM).convert('RGB')
    ctx.release()
    return img


def main(root, out):
    os.makedirs(out, exist_ok=True)
    shots = []
    for k, tint in TINTS.items():
        im = render(root, tint, eye=(-820, -760, 260), at=(0, 0, 90), t=30)
        im.save(os.path.join(out, f'dome-{k}-outside.png')); shots.append((k, im))
    inside = render(root, TINTS['Alteration'], eye=(-120, -60, 120), at=(250, 180, 170), t=30, fov=75)
    inside.save(os.path.join(out, 'dome-Alteration-inside.png'))
    fades = [render(root, TINTS['Restoration'], eye=(-820, -760, 260), at=(0, 0, 90), t=30, fade=f, size=(640, 360)) for f in (0.15, 0.5, 1.0)]
    # contact sheet
    W, H = 640, 360
    sheet = Image.new('RGB', (W * 3, H * 3 + 60), (12, 12, 16)); d = ImageDraw.Draw(sheet)
    for i, (k, im) in enumerate(shots[:3] + [('Dwemer', shots[3][1])]):
        pass
    tiles = [(k, im.resize((W, H))) for k, im in shots] + [('Alteration, inside', inside.resize((W, H)))] + \
            [(f'fade-in {int(f * 100)}%', im) for f, im in zip((0.15, 0.5, 1.0), fades)]
    for i, (k, im) in enumerate(tiles[:9]):
        x, y = (i % 3) * W, (i // 3) * H + 60
        sheet.paste(im, (x, y)); d.text((x + 10, y + 10), k, fill=(230, 230, 230))
    d.text((10, 20), "Hearthward 0.16.1 lair dome: Hearthward's own mesh and textures (hex shell with fresnel rim, aurora layer, rune band, rune ring), per-lair tint", fill=(230, 230, 230))
    sheet.save(os.path.join(out, 'dome-sheet.png'))


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
