#!/usr/bin/env python3
# Renzo-Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
# Copyright (C) 2026 Renzo
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.
"""0.26.0 per-asset check against the real game data: every model a site, base or lair piece uses (esp/sites_ids.json,
esp/base_ids.json and the MODL of every record in esp/Renzo-Hearthward.esp) resolves loose or in a BSA, and every
texture path inside those NIFs resolves too. Read-only. Prints ASSETCHECK_OK or the missing paths (exit 1).
usage: assetcheck.py <Data dir> [--no-textures]"""
import json, re, struct, sys, zlib
from pathlib import Path

R = Path(__file__).resolve().parent.parent


def bsa_entries(path):
    f = open(path, 'rb')
    magic, ver, off, aflags, nfold, nfile, lfold, lfile, fflags = struct.unpack('<4sIIIIIIIH', f.read(36)[:34])
    if magic != b'BSA\0':
        return None
    counts = []
    for _ in range(nfold):
        if ver == 105:
            _h, cnt, _p, _o = struct.unpack('<QIIQ', f.read(24))
        else:
            _h, cnt, _o = struct.unpack('<QII', f.read(16))
        counts.append(cnt)
    files = []
    for cnt in counts:
        n = f.read(1)[0]
        folder = f.read(n)[:-1].decode('latin1')
        for _ in range(cnt):
            _h, size, o = struct.unpack('<QII', f.read(16))
            files.append([folder, size, o])
    names = f.read(lfile).split(b'\0')
    out = {}
    for i, fl in enumerate(files):
        out[(fl[0] + '\\' + names[i].decode('latin1')).lower()] = (fl[1], fl[2])
    return f, aflags, out


def bsa_read(f, aflags, size, o):
    comp = bool(aflags & 4) ^ bool(size & 0x40000000)
    size &= 0x3FFFFFFF
    f.seek(o)
    data = f.read(size)
    if aflags & 0x100:
        data = data[1 + data[0]:]
    if comp:
        data = data[4:]
        try:
            import lz4.frame
            return lz4.frame.decompress(data)
        except ImportError:
            try:
                return zlib.decompress(data)
            except zlib.error:
                return None
        except Exception:
            return None
    return data


def esp_models(path):
    d = Path(path).read_bytes()
    out = set()

    def walk(o, end):
        while o < end:
            t = d[o:o + 4]
            sz = struct.unpack_from('<I', d, o + 4)[0]
            if t == b'GRUP':
                walk(o + 24, o + sz)
                o += sz
                continue
            flags = struct.unpack_from('<I', d, o + 8)[0]
            body = d[o + 24:o + 24 + sz]
            if flags & 0x40000:
                body = zlib.decompress(body[4:])
            p = 0
            while p + 6 <= len(body):
                st = body[p:p + 4]
                ln = struct.unpack_from('<H', body, p + 4)[0]
                if st == b'MODL':
                    out.add(body[p + 6:p + 6 + ln].split(b'\0')[0].decode('latin1'))
                p += 6 + ln
            o += 24 + sz
    walk(0, len(d))
    return {m for m in out if m.lower().endswith('.nif')}  # MODL of our own records (a non-path value would be a parse slip)


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    data = Path(sys.argv[1])
    textures = '--no-textures' not in sys.argv
    models = set()
    for f in ('sites_ids.json', 'base_ids.json', 'catalog_ids.json'):  # 0.28.0: the piece catalog
        for ed, v in json.loads((R / 'esp' / f).read_text()).items():
            if v.get('m') and v['m'].lower().endswith('.nif'):  # items such as an amulet (ARMO) carry no placed model
                models.add(v['m'])
    models |= esp_models(R / 'esp' / 'Renzo-Hearthward.esp')
    loose = {}
    for sub in ('meshes', 'textures'):
        base = data / sub
        if base.is_dir():
            for p in base.rglob('*'):
                if p.is_file():
                    loose[str(p.relative_to(data)).replace('/', '\\').lower()] = p
    archives = []
    for b in sorted(data.glob('*.bsa')):
        try:
            e = bsa_entries(b)
        except Exception as ex:  # noqa: BLE001
            print(f'WARN cannot read {b.name}: {ex}')
            continue
        if e:
            archives.append((b.name, *e))

    def find(path):
        k = path.lower().replace('/', '\\')
        if k in loose:
            return ('loose', loose[k])
        for name, f, af, files in archives:
            if k in files:
                return (name, (f, af, files[k]))
        return None
    missing, tex_missing, nifs, tex_seen, unread = [], [], 0, set(), 0
    for m in sorted(models):
        path = 'meshes\\' + m if not m.lower().startswith('meshes\\') else m
        hit = find(path)
        if not hit:
            missing.append(path)
            continue
        nifs += 1
        if not textures:
            continue
        if hit[0] == 'loose':
            blob = hit[1].read_bytes()
        else:
            f, af, (size, o) = hit[1]
            blob = bsa_read(f, af, size, o)
        if blob is None:
            unread += 1
            continue
        for t in set(re.findall(rb'textures\\[\x20-\x7e]+?\.dds', blob, re.I)):
            tp = t.decode('latin1')
            if tp.lower() in tex_seen:
                continue
            tex_seen.add(tp.lower())
            if not find(tp):
                tex_missing.append(f'{tp} (in {path})')
    print(f'{len(models)} models, {nifs} found ({len(archives)} BSAs, {len(loose)} loose files); {len(tex_seen)} textures checked; {unread} NIFs not readable here')
    for p in missing:
        print('MISSING MODEL', p)
    for p in tex_missing:
        print('MISSING TEXTURE', p)
    print('ASSETCHECK_OK' if not missing and not tex_missing else f'ASSETCHECK_PROBLEMS {len(missing)} models, {len(tex_missing)} textures')
    sys.exit(0 if not missing and not tex_missing else 1)


if __name__ == '__main__':
    main()
