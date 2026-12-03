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
#
# SPDX-License-Identifier: GPL-3.0-or-later
"""Decode bhkCompressedMeshShapeData (SSE) into collision triangles in game units."""
import os, sys, struct, numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import nif
HS = 69.99124
def quat_mat(x,y,z,w):
    return np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],[2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],[2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]])
def tris(path):
    n=nif.parse(path); b=n['b']; out=[]
    for t,o,sz in n['blocks']:
        if t!='bhkCompressedMeshShapeData': continue
        r=nif.R(b,o)
        bpi,bpwi,mwi,mi=r.u('4I'); err=r.u('f'); bmin=r.u('4f'); bmax=r.u('4f'); wt,mt=r.u('2B')
        for _ in range(3):
            k=r.u('I'); r.o+=4*k
        k=r.u('I'); r.o+=8*k
        r.u('I')
        k=r.u('I'); T=[]
        for _ in range(k):
            tr=r.u('4f'); q=r.u('4f'); T.append((np.array(tr[:3]),quat_mat(*q)))
        k=r.u('I'); BV=np.array([r.u('4f') for _ in range(k)]).reshape(-1,4)[:, :3] if k else np.zeros((0,3))
        k=r.u('I')
        for _ in range(k):
            a,b2,c=r.u('3H'); r.u('I'); r.u('H'); out.append(BV[[a,b2,c]])
        k=r.u('I')
        for _ in range(k):
            tr=np.array(r.u('4f')[:3]); r.u('I'); r.u('H'); ti=r.u('H')
            nv=r.u('I'); V=np.array(r.u('%dH'%nv) if nv>1 else [r.u('H')]*nv,float).reshape(-1,3)*err+tr
            ni=r.u('I'); I=list(r.u('%dH'%ni)) if ni>1 else ([r.u('H')] if ni else [])
            ns=r.u('I'); S=list(r.u('%dH'%ns)) if ns>1 else ([r.u('H')] if ns else [])
            nw=r.u('I'); r.o+=2*nw
            if ti<len(T) and ti!=0xFFFF:
                tt,R=T[ti]; V=V@R.T+tt
            p=0
            for s in S:
                for j in range(s-2):
                    out.append(V[[I[p+j+1],I[p+j],I[p+j+2]]] if j&1 else V[[I[p+j],I[p+j+1],I[p+j+2]]])
                p+=s
            for j in range(p,len(I)-2,3):
                out.append(V[[I[j],I[j+1],I[j+2]]])
    return np.array(out)*HS if out else np.zeros((0,3,3))
if __name__=='__main__':
    for p in sys.argv[1:]:
        T=tris(p); v=T.reshape(-1,3)
        print(p.split('/')[-1], len(T), 'min', v.min(0).round(0), 'max', v.max(0).round(0))
