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
# Top-down evidence image: collision height (grey), generated navmesh reachable from outside (green),
# disconnected islands (red), baseline-only ground (light), checkpoints (blue ok / magenta fail).
import sys, struct, json, numpy as np, matplotlib; matplotlib.use('Agg'); import matplotlib.pyplot as plt
from matplotlib.collections import PolyCollection
import os
L=sys.argv[1]; NM=os.path.basename(L); out=sys.argv[2]; res=sys.argv[3] if len(sys.argv)>3 else ''
d=open(L+'.tri','rb').read(); n=struct.unpack('<I',d[:4])[0]; A=np.frombuffer(d[4:],np.float32).reshape(n,3,3)
V=[];F=[];S=[]
for l in open(L+'.obj'):
    p=l.split()
    if p[0]=='v': V.append([float(x) for x in p[1:4]])
    elif p[0]=='f': F.append([int(x)-1 for x in p[1:4]]); S.append(int(p[5]))
V=np.array(V); F=np.array(F); S=np.array(S)
fig,ax=plt.subplots(1,2,figsize=(16,8))
for k,a in enumerate(ax):
    N=np.cross(A[:,1]-A[:,0],A[:,2]-A[:,0]); up=N[:,2]>0
    zs=A[up].mean(1)[:,2]; o=np.argsort(zs)
    a.add_collection(PolyCollection(A[up][o][:,:,:2],array=zs[o],cmap='Greys_r',edgecolors='none',alpha=.55 if k==0 else .25))
    T=V[F]; c=T.mean(1); near=np.hypot(c[:,0],c[:,1])<760
    gen=near&(np.abs(c[:,2]+70)>3)
    cols=np.where(S[near]==1,'#2ca02c','#d62728')
    a.add_collection(PolyCollection(T[near][:,:,:2],facecolors=[(0,0,0,0)]*near.sum() if k==0 else cols, edgecolors=cols, linewidths=.5, alpha=.9 if k else .7))
    a.set_xlim(-720,720); a.set_ylim(-720,720); a.set_aspect('equal')
    for line in open(L+'.chk'):
        nm,x,y,*_=line.split(); a.plot(float(x),float(y),'o',ms=6,mfc='none',mec='blue')
    a.set_title(f"{NM}: " + ("collision + navmesh edges" if k==0 else "navmesh: green = connected to outside ground, red = island"))
fig.suptitle(f"Hearthward 0.16.4 offline navmesh check ({NM}) - SkyBuild/Recast generation on the lair's real havok collision\n{res}", fontsize=10)
plt.tight_layout(); plt.savefig(out,dpi=90)
