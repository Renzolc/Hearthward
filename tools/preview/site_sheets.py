# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""Preview sheets of every Hearthward lair and camp in the style of the dome sheet (tools/art/dome_preview.py):
night sky, moonlight, soft fire/lair lights, the lair's own tinted dome, base vs fully upgraded, labelled plan.
usage: site_sheets.py <out dir> [site ...]    (HW_ASSETS = extracted game meshes + png textures)"""
import math, os, struct, sys
import numpy as np, moderngl
from PIL import Image, ImageDraw, ImageFont
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import render, nif
import site_scene as SS
import sites_data as SD

REPO = SS.R
SKY_VS = '''#version 330
in vec2 p; out vec2 q; void main(){ q=p; gl_Position=vec4(p,0.9999,1); }'''
SKY_FS = '''#version 330
in vec2 q; out vec4 o; uniform float lift; float h(vec2 p){ return fract(sin(dot(p, vec2(12.9898,78.233)))*43758.5453); }
void main(){ vec3 c = mix(vec3(0.30,0.26,0.32), vec3(0.06,0.09,0.20), clamp(q.y*0.9+0.45+lift,0.0,1.0));
 float s = step(0.9975, h(floor(gl_FragCoord.xy/2.0))); o = vec4(c + s*0.8, 1); }'''
GROUND_VS = '''#version 330
uniform mat4 mvp; in vec3 p; out vec3 wp; void main(){ wp=p; gl_Position=mvp*vec4(p,1); }'''
GROUND_FS = '''#version 330
in vec3 wp; out vec4 o; uniform vec4 tint; uniform float rad; uniform int lair; uniform float gain; uniform int npl; uniform vec4 plp[16]; uniform vec3 plc[16];
float h(vec2 p){ return fract(sin(dot(p, vec2(12.9898,78.233)))*43758.5453); }
void main(){ float d = length(wp.xy); vec2 g = floor(wp.xy/40.0);
  vec3 col = mix(vec3(0.13,0.17,0.10), vec3(0.18,0.21,0.13), h(g));
  if(lair==0) col = mix(col, vec3(0.24,0.21,0.16)*(0.85+0.3*h(floor(wp.xy/60.0))), smoothstep(rad, rad*0.6, d));  // levelled, trodden camp ground
  vec3 li = vec3(1.0);
  for(int i=0;i<npl;i++){ float r = length(plp[i].xyz - wp); float k = clamp(1.0 - r/plp[i].w, 0.0, 1.0); li += plc[i]*k*k*0.9; }
  col *= li*gain;
  if(lair==1){ col += tint.rgb * 0.22 * exp(-pow((d-rad)/60.0, 2.0)); col += tint.rgb * 0.05 * clamp(1.0 - d/rad, 0.0, 1.0); }
  o = vec4(col,1); }'''
DOME_VS = '''#version 330
uniform mat4 mvp; uniform mat4 model; in vec3 p; in vec3 n; in vec2 uv; in vec4 c;
out vec3 vn; out vec2 vuv; out vec4 vc; out vec3 wp;
void main(){ vec4 w = model*vec4(p,1); wp=w.xyz; gl_Position=mvp*w; vn=mat3(model)*n; vuv=uv; vc=c; }'''
DOME_FS = '''#version 330
uniform sampler2D tex; uniform vec3 eye; uniform vec4 emis; uniform float emult; uniform vec4 fall; uniform int useFall; uniform vec2 uvoff; uniform float fade; uniform int ortho; uniform vec3 vdir;
in vec3 vn; in vec2 vuv; in vec4 vc; in vec3 wp; out vec4 o;
void main(){
  vec4 t = texture(tex, vuv + uvoff);
  float op = 1.0;
  if(useFall==1){ vec3 v = ortho==1 ? -vdir : normalize(eye-wp); float c = abs(dot(normalize(vn), v));
    float k = clamp((fall.x - c)/(fall.x - fall.y), 0.0, 1.0); op = mix(fall.z, fall.w, k); }
  float a = t.a*vc.a*op*fade;
  o = vec4(t.rgb*emis.rgb*emult*a, 1.0);
}'''
_P = {}
FONTP = '/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf'
FONTB = '/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'


def font(sz, bold=False):
    try:
        return ImageFont.truetype(FONTB if bold else FONTP, sz)
    except Exception:
        return ImageFont.load_default(size=sz)


def progs():
    if not _P:
        c = render.ctx()
        _P['sky'] = c.program(vertex_shader=SKY_VS, fragment_shader=SKY_FS)
        _P['ground'] = c.program(vertex_shader=GROUND_VS, fragment_shader=GROUND_FS)
        _P['dome'] = c.program(vertex_shader=DOME_VS, fragment_shader=DOME_FS)
        _P['skyvao'] = c.vertex_array(_P['sky'], [(c.buffer(np.array([-1, -1, 3, -1, -1, 3], 'f4')), '2f', 'p')])
        G = 9000
        _P['gvao'] = c.vertex_array(_P['ground'], [(c.buffer(np.array([-G, -G, 0, G, -G, 0, G, G, 0, -G, -G, 0, G, G, 0, -G, G, 0], 'f4')), '3f', 'p')])
    return _P


def dds(path):
    b = open(path, 'rb').read()
    h, w = struct.unpack_from('<II', b, 12)
    return np.frombuffer(b, np.uint8, h * w * 4, 128).reshape(h, w, 4)[..., [2, 1, 0, 3]]


_DOME = []


def dome_parts():
    if _DOME:
        return _DOME
    c = render.ctx(); P = progs()['dome']
    root = str(REPO / 'assets')
    n = nif.parse(os.path.join(root, 'meshes/Renzo/Hearthward/HearthwardDome.nif'))
    tc = {}
    for i, (ty, _o, _s) in enumerate(n['blocks']):
        if ty != 'BSTriShape':
            continue
        _, r = nif.block(n, i)
        av, V, T, sh, al, desc, UV, N, C = nif.trishape(n, i, r)
        if av['name'] not in ('HW_WardShell', 'HW_WardShellIn'):
            continue   # 0.49.0: the rune ring (placed on the ground by the DLL) and the hidden ripples are not drawn here
        src = sh['src'].replace('\\', '/')
        if src not in tc:
            img = dds(os.path.join(root, src))
            tx = c.texture((img.shape[1], img.shape[0]), 4, np.ascontiguousarray(img).tobytes())
            tx.build_mipmaps(); tx.repeat_x = tx.repeat_y = True; tx.filter = (moderngl.LINEAR_MIPMAP_LINEAR, moderngl.LINEAR)
            tc[src] = tx
        data = np.hstack([V, N if N is not None else np.zeros_like(V), UV, C]).astype('f4')
        vao = c.vertex_array(P, [(c.buffer(data), '3f 3f 2f 4f', 'p', 'n', 'uv', 'c')], c.buffer(T.astype('i4')))
        _DOME.append(dict(vao=vao, tex=tc[src], name=av['name'], emult=sh['emult'], fall=sh['falloff'], usefall=1 if sh['f1'] & 0x40 else 0))
    return _DOME


SPEED = {}   # 0.49.0: the ward shell does not scroll
LIGHT_RGB = {'fire': (1.0, 0.55, 0.22)}


def light_list(sc, tint):
    out = []
    for x, y, z, kind in sc['lights']:
        if kind == 'fire':
            out.append(((x, y, z), 380.0, tuple(v * 0.9 for v in LIGHT_RGB['fire'])))
        elif kind.startswith('HW_Light'):
            out.append(((x, y, z), 460.0, tuple(0.16 + 0.22 * v for v in tint)))
        elif 'Roost' in kind or kind == 'red':
            out.append(((x, y, z), 400.0, (0.8, 0.12, 0.12)))
        else:
            out.append(((x, y, z), 420.0, (0.9, 0.7, 0.45)))
    return out[:16]


def set_lights(p, L):
    p['npl'].value = len(L)
    if L:
        pl = [(*pos, r) for pos, r, c in L] + [(0, 0, -9e4, 1)] * (16 - len(L))
        pc = [c for pos, r, c in L] + [(0, 0, 0)] * (16 - len(L))
        p['plp'].value = pl; p['plc'].value = pc


def draw(sc, tier_fade, view, size, eye=None, ortho=False, vdir=(0, 0, -1), ssaa=2, plan=False):
    c = render.ctx(); P = progs(); meta = sc['meta']; tint = meta['tint']
    W, H = size[0] * ssaa, size[1] * ssaa
    fbo = c.simple_framebuffer((W, H), components=4); fbo.use(); fbo.clear(0, 0, 0, 1, depth=1.0)
    c.enable(moderngl.DEPTH_TEST); c.disable(moderngl.CULL_FACE); c.disable(moderngl.BLEND); c.depth_mask = True
    if not ortho:
        P['sky']['lift'].value = 0.0
        P['skyvao'].render()
    Pm, Vm = view; VP = Pm @ Vm
    L = light_list(sc, tint)
    g = P['ground']
    g['mvp'].write(VP.T.astype('f4').tobytes()); g['tint'].value = (*tint, 1); g['rad'].value = float(meta['radius'])
    g['lair'].value = 1 if meta['lair'] else 0; g['gain'].value = 1.25 if plan else 1.0
    set_lights(g, L)
    M = np.eye(4); M[2, 3] = meta['ground'] - 0.5
    gw = (VP @ M)
    g['mvp'].write(gw.T.astype('f4').tobytes())
    P['gvao'].render()
    # meshes
    rp = render.prog
    rp['night'].value = 1; rp['sun'].value = (0.35, -0.45, 0.82); rp['tex'].value = 0
    k = 1.7 if plan else 1.0
    rp['amb'].value = (0.16 * k, 0.18 * k, 0.26 * k); rp['moonc'].value = (0.38 * k, 0.42 * k, 0.56 * k)
    Lm = L + ([((0, 0, meta.get('dome_z', 0) + 120), meta['radius'] * 1.3, tuple(0.14 * v for v in tint))] if meta['lair'] else [])
    set_lights(rp, Lm[:16])
    draws = []
    for it in sc['items']:
        if not it['model']:
            continue
        Mi = render.model_matrix(it['pos'], it.get('yaw', 0), it.get('scale', 1))
        for part in render.mesh(it['model']):
            draws.append((part, Mi))
    for pm in (0, 1, 2, 3):
        if pm >= 2:
            c.enable(moderngl.BLEND); c.depth_mask = False
            c.blend_func = (moderngl.SRC_ALPHA, moderngl.ONE) if pm == 3 else (moderngl.SRC_ALPHA, moderngl.ONE_MINUS_SRC_ALPHA)
        for part, Mi in draws:
            if part['mode'] != pm or pm == 3:  # vanilla effect cards (steam, glow planes) are not drawn
                continue
            rp['mvp'].write(VP.T.astype('f4').tobytes()); rp['model'].write(Mi.T.astype('f4').tobytes())
            rp['mode'].value = part['mode']; rp['athr'].value = part['athr']; rp['hasN'].value = part['hasN']
            rp['tint'].value = tuple(part['tint'])
            part['tex'].use(0); part['vao'].render()
    rp['night'].value = 0
    # dome (lairs): additive, depth-tested, no depth write
    if meta['lair'] and tier_fade > 0:
        d = P['dome']
        Md = np.eye(4); Md[:3, :3] *= meta['dome_scale']; Md[2, 3] = meta['dome_z']
        d['mvp'].write(VP.T.astype('f4').tobytes()); d['model'].write(Md.T.astype('f4').tobytes())
        d['eye'].value = tuple(eye if eye is not None else (0, 0, 5000)); d['fade'].value = tier_fade
        d['ortho'].value = 1 if ortho else 0; d['vdir'].value = tuple(vdir)
        c.enable(moderngl.BLEND); c.blend_func = (moderngl.ONE, moderngl.ONE); c.depth_mask = False
        for part in dome_parts():
            if plan and part['name'] in ('HW_DomeAurora',):
                continue
            part['tex'].use(0); d['tex'].value = 0
            d['emis'].value = (*tint, 1); d['emult'].value = part['emult'] * (0.6 if plan else 1.0)
            d['fall'].value = part['fall']; d['useFall'].value = part['usefall']
            d['uvoff'].value = (SPEED.get(part['name'], 0) * 30, 0.0)
            part['vao'].render()
    c.depth_mask = True; c.disable(moderngl.BLEND)
    img = Image.frombytes('RGBA', (W, H), fbo.read(components=4)).transpose(Image.FLIP_TOP_BOTTOM)
    fbo.release()
    return img.resize(size, Image.LANCZOS).convert('RGB')


def project(VP, size, p):
    v = VP @ np.array([p[0], p[1], p[2], 1.0])
    if v[3] <= 0:
        return None
    x, y = v[0] / v[3], v[1] / v[3]
    return ((x * 0.5 + 0.5) * size[0], (1 - (y * 0.5 + 0.5)) * size[1])


# ---------------------------------------------------------------------------------------------------------------
# What to label: stations, beds, chests, builders, companion, buff sources.
PRETTY = {'AlchemyWorkbench': 'Alchemy Lab', 'EnchantingWorkbench': 'Arcane Enchanter', 'CraftingAlchemyWorkbench': 'Alchemy Lab', 'CraftingBlacksmithAnvil': 'Anvil', 'CraftingBlacksmithArmorWorkbench': 'Armour Workbench',
          'CraftingBlacksmithSharpeningWheel': 'Grindstone', 'CraftingCookingFireSpit': 'Cooking Spit', 'CraftingEnchantingWorkbench': 'Arcane Enchanter', 'CraftingSmelterMarker': 'Smelter', 'CraftingSmelterMarker1': 'Smelter',
          'CraftingSmithingArmorTable': 'Armour Workbench', 'CraftingSmithingSharpeningWheel': 'Grindstone', 'CraftingTanningRackMarker': 'Tanning Rack',
          'CraftingSmithingForge': 'Forge', 'CraftingSmelter': 'Smelter', 'CraftingCookingPotSm': 'Cooking Pot', 'DLC2StaffEnchanter': 'Staff Enchanter', 'CombatDummy01': 'Training dummy'}
AV = {'AttackDamageMult': 'attack dmg %', 'BlockMod': 'block', 'DamageResist': 'armour', 'StaminaRateMult': 'stamina regen %',
      'MagickaRateMult': 'magicka regen %', 'HealRateMult': 'health regen %', 'OneHandedMod': 'one-handed', 'TwoHandedMod': 'two-handed',
      'HeavyArmorMod': 'heavy armour', 'LightArmorMod': 'light armour', 'MarksmanMod': 'archery', 'RestorationMod': 'Restoration',
      'AlterationMod': 'Alteration', 'ConjurationMod': 'Conjuration', 'IllusionMod': 'Illusion', 'SneakMod': 'Sneak', 'SmithingMod': 'Smithing',
      'LockpickingMod': 'Lockpicking', 'PickpocketMod': 'Pickpocket', 'SpeechcraftMod': 'Speech', 'CarryWeight': 'carry weight',
      'SpeedMult': 'speed %', 'ResistDisease': 'resist disease %', 'PoisonResist': 'resist poison %', 'ResistFire': 'resist fire %',
      'ResistFrost': 'resist frost %', 'ResistShock': 'resist shock %', 'ResistMagic': 'resist magic %', 'RestorationPM': 'Restoration cost -%',
      'AlterationPM': 'Alteration cost -%', 'ConjurationPM': 'Conjuration cost -%', 'Health': 'health', 'Magicka': 'magicka'}


def buffs(lst):
    return ', '.join(f"{n} +{v} {AV.get(a, a)}" for n, a, v in lst)


DETAIL = {'HW_HitchPost': 'Travel: move the caravan', 'HW_BloodChalice': 'Drink', 'CombatDummy01': 'Steel and Sinew hits'}
ROLE_LABEL = {'kBed': 'Bed', 'kCook': 'Cooking', 'kChest': 'Storage', 'kBuilder': 'Builder', 'kShrine': 'Centre shrine',
              'kPedestal': 'Centre shrine', 'kFollowerBed': 'Follower bed', 'kStation': 'Station', 'kStone': 'Standing stone'}
HUNTER = {
    'HW_TrophyBoard': ("Trophy Board", "Hunter's Ledger: rank I-V buffs, upgrades and quests"),
    'HW_HunterChest': ("Hunter's Chest", 'site storage (rank I)'),
    'HW_FletchingBench': ('Fletching Bench', 'craft arrows (rank II)'),
    'HW_DryingRack': ('Drying Rack', 'jerky / dried meat'),
    'HW_HunterBowRack': ('Bow Rack', 'display (rank IV)'),
    'HW_CampKit_Hunter': ('Camp kit', 'pack up / build upgrades'),
    'CraftingTanningRackMarker': ('Tanning Rack', 'vanilla station'),
    'CraftingCookingPotSm': ('Cooking Pot', 'vanilla cooking'),
    'FishRack02': ('Smokehouse rack', 'rank II'),
}


def labels_for(key, sc, tier):
    """[(world xyz, short label, detail, kind)] kind: station / buff / companion / bed / builder / storage."""
    out = []
    seen = set()
    s = SD.site(key) if key != 'Hunter' else None
    st_names = {d['edid']: d for d in (s['stations'] if s else [])}
    if s and s.get('chest'):
        st_names[s['chest']['edid']] = dict(s['chest'], verb='site chest')
    for it in sc['items']:
        x, y, z = it['pos']
        top = z + 60
        ed = it['ed']
        if key == 'Hunter':
            if ed in HUNTER and (ed, round(x), round(y)) not in seen:
                n, dtl = HUNTER[ed]
                out.append(((x, y, top), n, dtl, 'buff' if ed == 'HW_TrophyBoard' else 'station'))
                seen.add((ed, round(x), round(y)))
            elif it['role'] == 'kBed':
                out.append(((x, y, top), 'Bedroll', "sleep here: Skinner's Rest buff (scales with rank)", 'buff'))
            continue
        if it['src'] == 'site':
            if it['tag'] == 'board':
                out.append(((x, y, top), s['board']['name'], f"{s['short']} board: rank I-V buffs, upgrades, quests", 'buff'))
            elif ed in st_names:
                dd = st_names[ed]
                out.append(((x, y, top), dd['name'], dd.get('verb', ''), 'station'))
            else:
                eff = it.get('effect')
                if eff and eff[0] == 'upbuff' and it['tag'] not in seen:
                    bl = buffs(eff[2])
                    out.append(((x, y, top), it['tag'], 'buff: ' + bl, 'buff'))
                    seen.add(it['tag'])
                elif eff and eff[0] in ('prov', 'heal_followers', 'chest', 'trade', 'lover') and it['tag'] not in seen:
                    what = {'prov': 'daily provisions', 'heal_followers': 'heals followers', 'chest': 'site chest', 'trade': 'trader',
                            'lover': "Lover's Comfort on sleep"}[eff[0]]
                    out.append(((x, y, top), it['tag'], what, 'station'))
                    seen.add(it['tag'])
            continue
        r = it['role']
        if r in ('kBed',) and 'bed' not in seen:
            out.append(((x, y, top), 'Bed', 'sleep 6 h+: ' + SS.OWN.get(s['base_buff'] & 0xFFFFFF, {}).get('full', 'rest buff') + ' (24 h)', 'buff'))
            seen.add('bed')
        elif r == 'kBuilder' and 'builder' not in seen:
            nm = SS.OWN.get(it.get('id', 0), {}).get('full') if False else None
            out.append(((x, y, top), 'Builder' if key in SS.LAIRS else 'Camp kit', 'lair recipes / pack up' if key in SS.LAIRS else 'pack up', 'builder'))
            seen.add('builder')
        elif r in ('kShrine', 'kPedestal') and 'shrine' not in seen:
            out.append(((x, y, top + 40), 'Centre shrine', 'blessing (your deity)', 'buff'))
            seen.add('shrine')
        elif r == 'kChest' or ed == 'HW_LairStorageRef':
            if 'chest' not in seen:
                out.append(((x, y, top), 'Storage', 'lair chest' if key in SS.LAIRS else 'camp storage', 'storage'))
                seen.add('chest')
        elif r == 'kCook' and 'cook' not in seen:
            out.append(((x, y, top), 'Cooking', 'cooking station', 'station'))
            seen.add('cook')
        elif r == 'kStation' and ed not in seen:
            nm = SS.OWNED.get(ed, (0, {}))[1].get('full') or PRETTY.get(ed) or ed.replace('Crafting', '').replace('Marker', '')
            out.append(((x, y, top), nm, DETAIL.get(ed, 'station'), 'station'))
            seen.add(ed)
    # companion
    if key == 'Hunter':
        if tier >= 3:
            out.append(((-120, 200, 60), 'Wolf companion', 'Pack Bond quest; lives at the Wolf den', 'companion'))
        if tier >= 5:
            out.append(((-155, 215, 60), 'Apprentice', 'young hunter at the Apprentice cot (rank V)', 'companion'))
    elif tier >= 5:
        c = s['companion']
        if c.get('home'):
            hx, hy = c['home']
            out.append(((hx, hy, sc['fz'](hx, hy) + 90), c['name'], 'companion spot (quest 5)' + (', heals you' if c.get('heals') else ''), 'companion'))
    return out


KIND_COL = {'station': (120, 200, 255), 'buff': (255, 210, 90), 'companion': (255, 120, 140), 'builder': (170, 255, 170),
            'storage': (210, 190, 255), 'bed': (255, 210, 90)}


def pin(d, xy, n, col, f):
    x, y = xy
    d.ellipse([x - 11, y - 11, x + 11, y + 11], fill=(15, 15, 22, 230), outline=(*col, 255), width=2)
    t = str(n); w = d.textlength(t, font=f)
    d.text((x - w / 2, y - 8), t, fill=(*col, 255), font=f)


def views(sc):
    m = sc['meta']; R = m['radius']
    if m['lair']:
        eye = np.array([R * 0.85, -R * 1.95, R * 1.3 + 60]); tgt = np.array([0, 0, 30.0])
    else:
        eye = np.array([R * 0.9, -R * 1.9, R * 0.95]); tgt = np.array([0, 20, 20.0])
    return eye, tgt


def render_site(key, out_dir):
    sc0, sc5 = SS.scene(key, 0), SS.scene(key, 5)
    m = sc5['meta']; tint = m['tint']; tc = tuple(int(255 * min(1, 0.35 + 0.75 * v)) for v in tint)
    eye, tgt = views(sc5)
    SZ = (1000, 620)
    Pm = render.persp(46, SZ[0] / SZ[1], 20, 20000); Vm = render.look_at(eye, tgt)
    shots = []
    for sc in (sc0, sc5):
        shots.append(draw(sc, 1.0, (Pm, Vm), SZ, eye=eye))
    # plan
    PL = 1000
    Rp = max(m['radius'] + 130, 420)
    Po = render.ortho(Rp, Rp, -4000, 4000); Vo = render.look_at((0, 0, 2000), (0, 0, 0), (0, 1, 0))
    plan = draw(sc5, 0.55, (Po, Vo), (PL, PL), ortho=True, plan=True)
    labs = labels_for(key, sc5, 5)
    labs0 = labels_for(key, sc0, 0)
    # sheet
    Wd = 2000; top = 86
    sheet = Image.new('RGB', (Wd, top + SZ[1] + 34 + PL + 10), (12, 12, 16))
    d = ImageDraw.Draw(sheet, 'RGBA')
    s = SD.site(key) if key != 'Hunter' else None
    d.rectangle([20, 22, 52, 54], fill=tc)
    d.text((66, 14), m['title'], fill=(235, 235, 240), font=font(30, True))
    sub = ('Lair' if m['lair'] else 'Camp') + (f" - {s['short']} ranks I-V, 12 upgrades, 5 quests" if s else " - base camp, Trophy Board ranks I-V, 20 upgrades")
    sub += '   |   real Hearthward layout data and game meshes; night preview' + (', lair dome in its own tint' if m['lair'] else ' (camps have no dome)')
    d.text((66, 54), sub, fill=(190, 190, 200), font=font(17))
    tiers = s['tiers'] if s else ['Bare Camp + Trophy Board', "Tracker's Camp", "Skinner's Yard", "Hunter's Lodge", "Master Hunter's Camp", 'Great Hunt Lodge']
    fp = font(15, True)
    for i, (im, lab, L) in enumerate(((shots[0], f"Tier 0 - {tiers[0]} (no upgrades built)", labs0), (shots[1], f"Tier V - {tiers[5]} (every upgrade built)", labs))):
        x0 = i * SZ[0]
        sheet.paste(im, (x0, top))
        VP = Pm @ Vm
        for n, (p, nm, dtl, kind) in enumerate(labs, 1):
            if L is labs0 and not any(abs(q[0][0] - p[0]) < 1 and abs(q[0][1] - p[1]) < 1 and q[1] == nm for q in labs0):
                continue
            xy = project(VP, SZ, p)
            if xy and 0 < xy[0] < SZ[0] and 0 < xy[1] < SZ[1]:
                pin(d, (xy[0] + x0, xy[1] + top), n, KIND_COL[kind], fp)
        d.rectangle([x0, top + SZ[1], x0 + SZ[0], top + SZ[1] + 34], fill=(20, 20, 28))
        d.text((x0 + 12, top + SZ[1] + 7), lab, fill=(225, 225, 230), font=font(17))
    y2 = top + SZ[1] + 34
    # plan with pins
    Pd = ImageDraw.Draw(plan, 'RGBA')
    VPo = Po @ Vo
    if not m['lair']:
        rr = m['radius'] / Rp * PL / 2
        Pd.ellipse([PL / 2 - rr, PL / 2 - rr, PL / 2 + rr, PL / 2 + rr], outline=(*tc, 150), width=2)
        Pd.text((PL / 2 - rr + 8, PL / 2 + 4), 'cleared camp ground', fill=(*tc, 220), font=font(13))
    for n, (p, nm, dtl, kind) in enumerate(labs, 1):
        xy = project(VPo, (PL, PL), p)
        if xy:
            pin(Pd, xy, n, KIND_COL[kind], fp)
    if m['lair']:
        ex, ey = project(VPo, (PL, PL), (0, m['entrance'], 0))
        Pd.polygon([(ex, ey - 12), (ex - 10, ey + 8), (ex + 10, ey + 8)], fill=(80, 230, 80, 255))
        Pd.text((ex + 14, ey - 6), 'you arrive', fill=(220, 255, 220), font=font(14))
    sb = 100 / Rp * PL / 2  # 100 units ~ 1.4 m
    Pd.line([20, PL - 24, 20 + sb * 3.5, PL - 24], fill=(230, 230, 230), width=3)
    Pd.text((24, PL - 46), '5 m', fill=(230, 230, 230), font=font(14))
    Pd.text((14, 10), 'Top-down, tier V (pins = legend numbers)', fill=(230, 230, 235), font=font(17, True))
    sheet.paste(plan, (0, y2 + 10))
    # legend
    x = PL + 30; y = y2 + 20
    d.text((x, y), 'Key stations, companion and buff sources', fill=(235, 235, 240), font=font(20, True)); y += 34
    fl, fs = font(16, True), font(14)
    for n, (p, nm, dtl, kind) in enumerate(labs, 1):
        pin(d, (x + 12, y + 10), n, KIND_COL[kind], fp)
        d.text((x + 34, y), nm, fill=(*KIND_COL[kind], 255), font=fl)
        x2 = x + 34 + d.textlength(nm, font=fl) + 10
        while dtl and x2 + d.textlength(dtl, font=fs) > Wd - 12:
            dtl = dtl[:-2].rstrip(' ,') + '…'
        d.text((x2, y + 2), dtl, fill=(200, 200, 205), font=fs)
        y += 26
    y += 8
    d.text((x, y), 'colours: ', fill=(200, 200, 205), font=fs)
    xx = x + 64
    for k2, lab2 in (('buff', 'buff source'), ('station', 'station'), ('companion', 'companion'), ('builder', 'builder'), ('storage', 'storage')):
        d.ellipse([xx, y + 3, xx + 12, y + 15], fill=(*KIND_COL[k2], 255)); d.text((xx + 16, y), lab2, fill=(200, 200, 205), font=fs)
        xx += 30 + d.textlength(lab2, font=fs)
    y += 34
    if s:
        d.text((x, y), f"{s['board']['name']} ranks ({s['short']})", fill=(235, 235, 240), font=font(18, True)); y += 28
        for i, rb in enumerate(s['rank_buffs']):
            d.text((x, y), f"{'I II III IV V'.split()[i]:>3}  " + buffs(rb), fill=(205, 205, 210), font=fs); y += 21
        y += 10
        d.text((x, y), 'Upgrades by rank', fill=(235, 235, 240), font=font(18, True)); y += 28
        for rk in range(1, 6):
            names = [u['name'] for u in s['upgrades'] if u['rank'] == rk]
            d.text((x, y), f"{'I II III IV V'.split()[rk - 1]:>3}  " + ', '.join(names), fill=(205, 205, 210), font=fs); y += 21
        y += 10
        d.text((x, y), 'Tiers: ' + ' > '.join(tiers), fill=(170, 170, 180), font=fs); y += 21
    else:
        d.text((x, y), 'Hunter upgrades by rank (Trophy Board)', fill=(235, 235, 240), font=font(18, True)); y += 28
        for rk in range(0, 6):
            names = [b['name'] for b in SS.CAMP_LAYOUT['bits'] if b['rank'] == rk]
            if names:
                txt = f"{rk if rk else 'base':>4}  " + ', '.join(names)
                while txt:
                    cut = txt[:96]
                    if len(txt) > 96:
                        cut = cut[:cut.rfind(', ') + 1]
                    d.text((x, y), cut, fill=(205, 205, 210), font=fs); y += 21; txt = '      ' + txt[len(cut):].lstrip() if len(txt) > len(cut) else ''
    y = max(y + 12, y2 + PL - 60)
    d.text((x, y), 'Approximations: fires, smoke, steam and lights are soft glows only (no FX/effect meshes, no shadows);', fill=(150, 150, 160), font=font(13))
    d.text((x, y + 18), 'animated/skinned meshes (the companion, mannequin figures) are shown as pins only.', fill=(150, 150, 160), font=font(13))
    os.makedirs(out_dir, exist_ok=True)
    p = os.path.join(out_dir, f"{SS.ORDER.index(key) + 1}-{key}.png")
    sheet.save(p)
    return p, shots[1], m


def contact(out_dir, tiles):
    W, H = 500, 310
    sheet = Image.new('RGB', (W * 4, 70 + (H + 30) * 2), (12, 12, 16)); d = ImageDraw.Draw(sheet)
    d.text((14, 12), 'Hearthward - every camp and lair, fully upgraded (tier V)', fill=(235, 235, 240), font=font(26, True))
    d.text((14, 44), "Hunter's Camp plus the seven Site Ledger sites; lairs in their own dome tint; real layout data and game meshes", fill=(185, 185, 195), font=font(15))
    for i, (key, im, m) in enumerate(tiles):
        x, y = (i % 4) * W, 70 + (i // 4) * (H + 30)
        sheet.paste(im.resize((W, H), Image.LANCZOS), (x, y))
        tc = tuple(int(255 * min(1, 0.35 + 0.75 * v)) for v in m['tint'])
        d.rectangle([x + 8, y + H + 9, x + 20, y + H + 21], fill=tc)
        d.text((x + 28, y + H + 6), m['title'] + ('  (lair)' if m['lair'] else '  (camp)'), fill=(225, 225, 230), font=font(15))
    p = os.path.join(out_dir, '0-overview.png')
    sheet.save(p)
    return p


if __name__ == '__main__':
    out = sys.argv[1]
    keys = sys.argv[2:] or SS.ORDER
    tiles = []
    for k in keys:
        p, im, m = render_site(k, out)
        print('wrote', p)
        tiles.append((k, im, m))
    if len(tiles) == len(SS.ORDER):
        print('wrote', contact(out, tiles))
