#!/usr/bin/env python3
"""Check the FOMOD of a Hearthward game archive: XML well-formed (and valid against a ModuleConfig schema when one is given),
then a dry run of the installer: for each option of each group, the files it would install (required files + that option's files),
every source must exist in the archive, and each option must end with exactly one SKSE/Plugins/Hearthward.dll.
usage: tools/fomod_check.py <Hearthward-x.y.z.zip> [ModuleConfig.xsd]"""
import sys, zipfile, itertools, posixpath
from lxml import etree

z = zipfile.ZipFile(sys.argv[1]); names = {n for n in z.namelist() if not n.endswith('/')}
cfg = etree.fromstring(z.read('fomod/ModuleConfig.xml')); etree.fromstring(z.read('fomod/info.xml'))
print('fomod/info.xml and fomod/ModuleConfig.xml are well-formed')
if len(sys.argv) > 2:
    sch = etree.XMLSchema(etree.parse(sys.argv[2]))
    if not sch.validate(cfg.getroottree()):
        print('SCHEMA ERRORS:', sch.error_log); sys.exit(1)
    print('ModuleConfig.xml is valid against', sys.argv[2])

def expand(lst):
    out = {}
    for e in lst:
        src, dst = e.get('source').replace('\\', '/'), e.get('destination', e.get('source')).replace('\\', '/')
        if e.tag == 'file':
            if src not in names: raise SystemExit(f'MISSING in archive: {src}')
            out[dst] = src
        else:
            hit = [n for n in names if n.startswith(src.rstrip('/') + '/')]
            if not hit: raise SystemExit(f'MISSING folder in archive: {src}')
            for n in hit: out[posixpath.join(dst, n[len(src.rstrip('/')) + 1:])] = n
    return out

req = expand(cfg.findall('requiredInstallFiles/*'))
groups = [(s.get('name'), g.get('name'), g.get('type'), g.findall('plugins/plugin'))
          for s in cfg.findall('installSteps/installStep') for g in s.findall('optionalFileGroups/group')]
for step, gname, gtype, plugins in groups:
    print(f'step "{step}" / group "{gname}" ({gtype}): {len(plugins)} options')
    for p in plugins:
        inst = dict(req); inst.update(expand(p.findall('files/*')))
        dll = [d for d in inst if d.lower() == 'skse/plugins/hearthward.dll']
        if any('hearthward.dll' in (f.get('source') or '').lower() for q in plugins for f in q.findall('files/*')):  # the game-version group
            assert len(dll) == 1, f'{p.get("name")}: {len(dll)} DLLs'
            print(f'  option "{p.get("name")}": {len(inst)} files, DLL <- {inst[dll[0]]}')
        else:  # 0.52.0: an add-on group (Elsa Wolfsong): its files exist in the archive; it installs no DLL of its own
            assert not dll, f'{p.get("name")}: an add-on option must not install the DLL'
            print(f'  option "{p.get("name")}": {len(inst) - len(req)} files of its own')
        assert 'Hearthward.esp' in inst
# everything in the archive (but the fomod folder) is installed by some option
every = set()
for step, gname, gtype, plugins in groups:
    for p in plugins: every |= set(expand(p.findall('files/*')).values())
left = names - set(req.values()) - every - {n for n in names if n.startswith('fomod/')}
print('archive files no option installs (manual-install extras):', sorted(left) or 'none')
print('DRY RUN OK')
