#!/usr/bin/env python3
# Renzo-Hearthward: measure the real mesh surfaces of the camp's preset pieces (0.36.3).
# Reads the vanilla NIFs from the game's Data folder (loose or BSA) and writes tools/piece_geometry.json.gz:
#   per model, its OBND-style bounds and a thinned cloud of points sampled over every triangle (units, model space).
# tests/test_preset_overlap.py checks the preset spots against that data, so the game is only needed to refresh it.
#   python3 tools/piece_geometry.py "<Skyrim SE>/Data"
import gzip, json, os, re, sys, tempfile
from pathlib import Path
import numpy as np

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(HERE)); sys.path.insert(0, str(HERE / 'preview'))
import assetcheck as A  # noqa: E402
import nif  # noqa: E402

# the base-only groups (halls, fences, walls, towers, keep) are huge and never share a spot with the camp
SKIP_LABELS = re.compile(r'hall\)|fence|Stake|wall|Stockade corner|tower|keep|Timber wall|gate', re.I)
OWN = {'Builder workbench': '_BYOH\\Furniture\\CraftingWorkbench01.nif'}
EXTRA = ['Clutter\\WoodFires\\Campfire01Off.nif', 'Clutter\\Pelts\\PeltFloor01.nif', 'Clutter\\Pelts\\PeltFloor02.nif',
         'Clutter\\Pelts\\PeltFloor03.nif']


def catalog_models():
    out = {}
    for line in (ROOT / 'src' / 'CatalogDefs.inl').read_text().splitlines():
        m = re.search(r'Piece\{ 0x[0-9A-Fa-f]+, "([^"]+)".*//\s*\S+ \((\w+)[^)]*\)\s*(\S+\.nif)\s*$', line)
        if m and not SKIP_LABELS.search(m.group(1)):
            out[m.group(1)] = m.group(3)
    for label, path in OWN.items():
        out[label] = path
    return out


def main(data_dir):
    data = Path(data_dir)
    archives = []
    for b in sorted(data.glob('*.bsa')):
        try:
            e = A.bsa_entries(b)
        except Exception:
            continue
        if e:
            archives.append((b.name, *e))

    def blob(path):
        k = ('meshes\\' + path if not path.lower().startswith('meshes\\') else path).lower().replace('/', '\\')
        p = data / k.replace('\\', '/')
        if p.exists():
            return p.read_bytes()
        for _name, f, af, files in archives:
            if k in files:
                size, o = files[k]
                return A.bsa_read(f, af, size, o)
        return None

    labels = catalog_models()
    models = sorted(set(labels.values()) | set(EXTRA))
    tmp = tempfile.mkdtemp()
    out = {}
    for m in models:
        b = blob(m)
        if not b:
            print('missing', m)
            continue
        p = os.path.join(tmp, 'x.nif')
        open(p, 'wb').write(b)
        ms = nif.meshes(p)
        pts = []
        for x in ms:
            V, T = x['V'], x['T']
            if len(T) == 0:
                pts.append(V)
                continue
            a, bb, c = V[T[:, 0]], V[T[:, 1]], V[T[:, 2]]
            pts.append(V)
            for u in np.linspace(0, 1, 6):
                for v in np.linspace(0, 1 - u, max(2, int(6 * (1 - u)) + 1)):
                    pts.append(a + (bb - a) * u + (c - a) * v)
        P = np.vstack(pts)
        cell = np.floor(P / 3.0).astype(np.int32)
        _, keep = np.unique(cell, axis=0, return_index=True)  # one point per 3-unit cell
        P = P[np.sort(keep)]
        out[m] = {'b': [round(float(v), 1) for v in list(P.min(0)) + list(P.max(0))],
                  'p': np.round(P).astype(int).ravel().tolist()}
        print(f'{m}: {len(P)} points')
    dest = HERE / 'piece_geometry.json.gz'
    with gzip.open(dest, 'wt', compresslevel=9) as f:
        json.dump({'labels': labels, 'models': out}, f, separators=(',', ':'), sort_keys=True)
    print('wrote', dest, dest.stat().st_size, 'bytes,', len(out), 'models')


if __name__ == '__main__':
    main(sys.argv[1])
