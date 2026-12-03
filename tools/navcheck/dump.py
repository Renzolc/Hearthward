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
#
# SPDX-License-Identifier: GPL-3.0-or-later
# Dump each lair's havok collision (floor, stairs, and every item whose NIF has a bhkCompressedMeshShape)
# as world triangles in the lair frame, plus checkpoints, for the native Recast harness.
import sys, os, json, struct, numpy as np
T=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path[:0]=[T, T+'/preview']; OUT=sys.argv[1] if len(sys.argv)>1 else '.'; NOST='--no-stairs' in sys.argv; sys.argv=['x']
import chm, layouts as Lm
CAT=os.path.join(os.environ.get('HW_ASSETS','/workspace/hw-art/cat'),'meshes')+'/'
def path_of(ed): return CAT+Lm.model_of(ed).replace('\\','/').lower()
out={}
for L in Lm.LAIRS:
    Lm.finish(L)
    pieces=[]
    for kind,lst in (('floor',L['floor']),('stair',[] if NOST else L.get('stairs',[]))):
        for f in lst: pieces.append((kind,f['ed'],dict(path=path_of(f['ed']),x=f['x'],y=f['y'],z=f.get('z',0.0),yaw=f['yaw'],scale=f['scale'])))
    items=[]
    for p in L['items']:
        if p.get('z') is None: continue
        items.append(dict(ed=p['ed'],role=p['role'],x=p['x'],y=p['y'],z=p['z'],solid=bool(p.get('solid'))))
        try:
            pieces.append(('item',p['ed'],dict(path=path_of(p['ed']),x=p['x'],y=p['y'],z=p['z'],yaw=p.get('yaw',0.0),scale=p.get('scale',1.0))))
        except Exception: pass
    tris=[]; used={'floor':0,'stair':0,'item':0}; skipped=[]
    for kind,ed,pc in pieces:
        try:
            if not os.path.exists(pc['path']): skipped.append(ed); continue
            t=chm.place(**pc)
            if len(t)==0: skipped.append(ed); continue
            tris.append(t); used[kind]+=1
        except Exception as e: skipped.append(ed)
    A=np.concatenate(tris).astype(np.float32)
    fn=os.path.join(OUT, L['id']+('-nostairs' if NOST else '')+'.tri'); open(fn,'wb').write(struct.pack('<I',len(A))+A.tobytes())
    out[L['id']]=dict(file=fn,tris=len(A),used=used,skipped=sorted(set(skipped)),entrance=list(L['entrance']),landing=list(L['landing']),
                      ground=-70.0,radius=L.get('radius'),items=items)
    print(L['id'],len(A),used,'skipped',len(set(skipped)))
json.dump(out,open(os.path.join(OUT,'lairs'+('-nostairs' if NOST else '')+'.json'),'w'),indent=1)
# checkpoints: cast spot (ground), top of the stairs, platform centre, and a 96-unit ring around each piece of
# furniture (150 for beds) at its own height
import math
for k,v in out.items():
    g=v['ground']; ex,ey=v['entrance']; lx,ly=v['landing'][:2]
    lines=[f"cast_spot {ex} {ey} {g-10} {g+10} 0", f"stair_landing {lx} {ly} -20 30 0", "platform_centre 0 0 -20 40 64"]
    if not NOST:
        for it in v['items']:
            if it['role'] in ('bed','bed2','builder','chest','cook','pedestal','station'):
                lines.append(f"{it['role']}:{it['ed'][:22]} {it['x']:.1f} {it['y']:.1f} {it['z']-24:.1f} {it['z']+40:.1f} {150 if it['role'].startswith('bed') else 96}")
    open(os.path.join(OUT,k+('-nostairs' if NOST else '')+'.chk'),'w').write('\n'.join(lines[:2] if NOST else lines)+'\n')
