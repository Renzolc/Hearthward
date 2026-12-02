# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""Scenes of every Hearthward lair and camp (base and fully upgraded) from the real layout data:
src/Layouts.h (lairs), src/BundleLayouts.h (camps, Hunter upgrade bits), esp/sites_data.py + esp/sites_placed.json
(Site Ledger upgrades), the built plugin (our own records' models) and the forms cache (vanilla/mod models)."""
import json, math, os, re, struct, sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(R / 'esp'))
import sites_data as SD

FORMS = json.load(open(os.environ.get('HW_FORMS', '/workspace/hw-forms-cache.json')))
BYID = {(f['f'].lower(), int(f['id'], 16) & 0xFFFFFF): f for f in FORMS}
BYED = {}
for f in FORMS:
    if f.get('ed'):
        BYED.setdefault(f['ed'], f)
IDS = json.load(open(R / 'esp' / 'sites_ids.json'))
PLACED = json.load(open(R / 'esp' / 'sites_placed.json'))
CAMP_LAYOUT = json.load(open(R / 'docs' / 'plans' / 'camp_layout.json'))


def esp_records(path):
    """{local id: dict(t, ed, full, m)} for the (uncompressed, flat) records of our plugin."""
    b = open(path, 'rb').read()
    out = {}
    o = 0

    def walk(o, end):
        while o < end:
            t = b[o:o + 4].decode('latin1')
            sz = struct.unpack_from('<I', b, o + 4)[0]
            if t == 'GRUP':
                walk(o + 24, o + sz)
                o += sz
                continue
            flags, fid = struct.unpack_from('<II', b, o + 8)
            d = dict(t=t)
            p = o + 24
            if not flags & 0x40000:
                e = p + sz
                while p < e:
                    st = b[p:p + 4].decode('latin1')
                    ss = struct.unpack_from('<H', b, p + 4)[0]
                    v = b[p + 6:p + 6 + ss]
                    if st == 'EDID':
                        d['ed'] = v.rstrip(b'\0').decode('latin1')
                    elif st == 'MODL':
                        d['m'] = v.rstrip(b'\0').decode('latin1')
                    elif st == 'FULL':
                        d['full'] = v.rstrip(b'\0').decode('latin1', 'replace')
                    p += 6 + ss
            out[fid & 0xFFFFFF] = d
            o += 24 + sz
    # header record
    hsz = struct.unpack_from('<I', b, 4)[0]
    walk(24 + hsz, len(b))
    return out


OWN = esp_records(R / 'esp' / 'Renzo-Hearthward.esp')
OWNED = {d['ed']: (i, d) for i, d in OWN.items() if d.get('ed')}


CAMPFIRE_MODELS = {  # Campfire.esm is not in the forms cache; MODL read from Campfire.esm on the desktop
    '_Camp_Tent_SmallHideStatic': r'campfire\_camp_smallhidetent_cutthroughinterior.nif',
    '_Camp_Tent_LargeHideStatic': r'campfire\_camp_largehidetent_cutthroughinterior.nif',
    '_Camp_Tent_LargeLeatherStatic': r'campfire\_camp_largeleathertent_cutthroughinterior.nif',
}


def model_of_ref(plugin, fid, ed):
    if ed in CAMPFIRE_MODELS:
        return CAMPFIRE_MODELS[ed]
    if plugin.lower() == 'renzo-hearthward.esp':
        d = OWN.get(fid) or {}
        return d.get('m', '')
    f = BYID.get((plugin.lower(), fid))
    if f and f.get('m'):
        return f['m']
    f = BYED.get(ed)
    return (f or {}).get('m', '')


def model_of_ed(ed):
    if ed in OWNED:
        return OWNED[ed][1].get('m', '')
    e = IDS.get(ed)
    if e and e.get('m'):
        return e['m']
    f = BYED.get(ed)
    return (f or {}).get('m', '')


ITEM = re.compile(r'\{ "([^"]+)", (0x[0-9A-Fa-f]+|k\w+), ([-\d.]+)f, ([-\d.]+)f, ([-\d.]+)f, ([-\d.]+)f, ([-\d.]+)f, Role::(\w+), Opt::(\w+), (true|false), "([^"]+)" \}')
LAYOUTS = (R / 'src' / 'Layouts.h').read_text()
BL = (R / 'src' / 'BundleLayouts.h').read_text()
CONST = {m.group(1): int(m.group(2), 16) for m in re.finditer(r'constexpr RE::FormID (k\w+) = 0x([0-9A-Fa-f]+);', BL)}


def parse_block(text, name):
    m = re.search(r'inline constexpr (?:Item|Piece) ' + name + r'\[\] = \{(.*?)\n    \};', text, re.S)
    out = []
    for line in m.group(1).split('\n'):
        mm = ITEM.search(line)
        if not mm:
            continue
        p, i, x, y, z, yaw, sc, role, opt, optional, ed = mm.groups()
        fid = int(i, 16) if i.startswith('0x') else CONST[i]
        rest = line[mm.end():]
        m2 = re.match(r'\s*\}?\s*,\s*(true|false)(?:\s*,\s*(-?\d+)\s*,\s*(-?\d+))?', rest)
        alt = bool(m2 and m2.group(1) == 'true')
        up = int(m2.group(2)) if m2 and m2.group(2) else -1
        hide = int(m2.group(3)) if m2 and m2.group(3) else -1
        out.append(dict(plugin=p, id=fid, ed=ed, x=float(x), y=float(y), z=float(z), yaw=float(yaw), s=float(sc), role=role, opt=opt,
                        alt=alt, up=up, hide=hide, model=model_of_ref(p, fid, ed)))
    return out


LAIRS = {}
for m in re.finditer(r'\{ "(\w+)", "([^"]+)", 0x\w+, 0x(\w+), "([^"]+)", 0x\w+, ([-\d.]+)f, ([-\d.]+)f, ([-\d.]+)f, ([-\d.]+)f, ([-\d.]+)f, ([-\d.]+)f, ([-\d.]+)f, ([-\d.]+)f, ([-\d.]+)f, "([^"]+)"', LAYOUTS):
    k = m.group(1)
    LAIRS[k] = dict(name=m.group(2), buff=m.group(4), dome_z=float(m.group(5)), dome_scale=float(m.group(6)),
                    tint=(float(m.group(7)), float(m.group(8)), float(m.group(9))), lift=float(m.group(10)), rim=float(m.group(11)),
                    clear=float(m.group(12)), entrance=float(m.group(13)), chest=m.group(14))
TITLES = {'Hunter': "Hunter's Camp"}
CAMP_TINT = {'Hunter': (1.0, 0.62, 0.25), 'War': (0.95, 0.30, 0.18), 'Roost': (0.80, 0.08, 0.15), 'Caravan': (1.0, 0.80, 0.35)}
CAMP_BLOCK = {'Hunter': 'kHunter', 'War': 'kWar', 'Roost': 'kRoost', 'Caravan': 'kCaravan'}
CAMP_CLEAR = {'Hunter': 330, 'War': 540, 'Roost': 500, 'Caravan': 560}
ORDER = ['Hunter', 'Restoration', 'Alteration', 'Conjuration', 'Dwemer', 'War', 'Roost', 'Caravan']


def hunter_rank(bit):
    for b in CAMP_LAYOUT['bits']:
        if b['bit'] == bit:
            return b['rank']
    return 5


def base_pieces(key, tier):
    """Existing lair/camp pieces. Hunter: upgrade pieces with rank <= tier (rank of each bit from camp_layout.json)."""
    if key in LAIRS:
        items = parse_block(LAYOUTS, 'k' + key)
    else:
        items = parse_block(BL, CAMP_BLOCK[key])
    out, prev_ok = [], False
    for it in items:
        if key == 'Hunter':
            built = {b['bit'] for b in CAMP_LAYOUT['bits'] if b['rank'] <= tier} if tier >= 0 else set()
            if it['up'] >= 0 and it['up'] not in built:
                continue
            if it['hide'] >= 0 and it['hide'] in built:
                continue
        if it['alt']:
            # fallback for the entry before it: only used when the first one is missing (it is not, in the full setup)
            continue
        out.append(it)
    return out


def floor_z_fn(key, items):
    """z of the floor top at (x, y) for a lair (heights of the real floor meshes), ground 0 for camps."""
    if key not in LAIRS:
        return lambda x, y: 0.0
    import numpy as np
    import hmap
    HALF, RES = 760.0, 4.0
    n = int(2 * HALF / RES)
    Z = np.full((n, n), np.nan)
    for f in items:
        if f['role'] != 'kFloor' or not f['model']:
            continue
        z = hmap.heightmap(f['model'], f['s'], f['yaw'], half=HALF, res=RES) + f['z']
        if f['x'] or f['y']:
            z = np.roll(np.roll(z, int(round(f['y'] / RES)), 0), int(round(f['x'] / RES)), 1)
        Z = np.fmax(Z, z)
    ground = LAIRS[key]['dome_z'] - LAIRS[key]['lift']

    def fz(x, y):
        r, c = int((y + HALF) / RES), int((x + HALF) / RES)
        if 0 <= r < n and 0 <= c < n and not np.isnan(Z[r, c]):
            return float(Z[r, c])
        return ground
    return fz


def site_upgrades(key, tier):
    s = SD.site(key)
    out = []
    bx, by = PLACED.get(f"{key}/board/0", (s['board']['at']['x'], s['board']['at']['y']))
    out.append(dict(s['board']['at'], x=bx, y=by, tag='board', rank=0, name=s['board']['name']))
    for u in s['upgrades']:
        if u['rank'] > tier:
            continue
        for i, p in enumerate(u['pieces']):
            x, y = PLACED.get(f"{key}/{u['name']}/{i}", (p['x'], p['y']))
            out.append(dict(p, x=x, y=y, tag=u['name'], rank=u['rank'], effect=u['effect'], name=u['name']))
    return out


def scene(key, tier):
    """dict(items=[dict(model, pos, yaw, scale, ed, label, kind)], dome=..., lights=[...], meta)."""
    base = base_pieces(key, tier if key == 'Hunter' else 5)
    fz = floor_z_fn(key, base)
    items, lights = [], []
    for it in base:
        if it['role'] == 'kLight':
            lights.append((it['x'], it['y'], it['z'], it['ed']))
            continue
        if it['ed'].startswith('FX'):
            lights.append((it['x'], it['y'], it['z'] + 20, 'fire'))
            continue
        m = it['model']
        if it['ed'] == 'HW_LairStorageRef' and key in LAIRS:
            m = LAIRS[key]['chest']
        items.append(dict(model=m, pos=(it['x'], it['y'], it['z']), yaw=it['yaw'], scale=it['s'], ed=it['ed'], role=it['role'],
                          up=it['up'], src='layout'))
        if 'Campfire' in it['ed'] or 'FirePit' in it['ed'] or 'Brazier' in it['ed']:
            lights.append((it['x'], it['y'], it['z'] + 30, 'fire'))
    if key != 'Hunter':
        for p in site_upgrades(key, tier):
            z = p['z'] if p['z'] is not None else fz(p['x'], p['y'])
            m = model_of_ed(p['ed'])
            items.append(dict(model=m, pos=(p['x'], p['y'], z), yaw=p['yaw'], scale=p.get('s', 1.0), ed=p['ed'], role='site',
                              tag=p['tag'], rank=p['rank'], name=p['name'], effect=p.get('effect'), src='site'))
            if 'Brazier' in p['ed'] or 'Candle' in p['ed'] or 'Lantern' in p['ed']:
                lights.append((p['x'], p['y'], z + 40, 'fire'))
    lair = LAIRS.get(key)
    meta = dict(key=key, title=lair['name'] if lair else (TITLES.get(key) or SD.site(key)['title']),
                tint=lair['tint'] if lair else CAMP_TINT[key], lair=bool(lair))
    if lair:
        meta.update(dome_z=lair['dome_z'], dome_scale=lair['dome_scale'], ground=lair['dome_z'] - lair['lift'], radius=lair['rim'],
                    entrance=lair['entrance'])
    else:
        meta.update(ground=0.0, radius=CAMP_CLEAR[key])
    return dict(items=items, lights=lights, meta=meta, fz=fz)


if __name__ == '__main__':
    need = set()
    for k in ORDER:
        for t in (0, 5):
            sc = scene(k, t)
            miss = [i['ed'] for i in sc['items'] if not i['model']]
            print(k, t, len(sc['items']), 'items', len(sc['lights']), 'lights', 'no model:', miss)
            need |= {i['model'] for i in sc['items'] if i['model']}
    root = os.environ.get('HW_ASSETS', '/workspace/hw-art/cat')
    have = [m for m in need if os.path.exists(os.path.join(root, 'meshes', m.lower().replace('\\', '/')))]
    print(len(need), 'models,', len(have), 'in the asset cache')
    open('/workspace/hearthward-design/previews/work/missing.txt', 'w').write('\n'.join(sorted(set(need) - set(have))) + '\n')
