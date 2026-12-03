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
"""Collision height maps from decoded havok triangles."""
import os, numpy as np, math, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cmsd
G=4.0; HALF=760.0
_cache={}
def tris_of(path):
    if path not in _cache: _cache[path]=cmsd.tris(path)
    return _cache[path]
def raster(T, Z):
    n=Z.shape[0]
    for t in T:
        (x0,y0),(x1,y1)=t[:,:2].min(0),t[:,:2].max(0)
        c0=max(int((x0+HALF)/G),0); c1=min(int((x1+HALF)/G)+1,n-1)
        r0=max(int((y0+HALF)/G),0); r1=min(int((y1+HALF)/G)+1,n-1)
        a,b,c=t; v0=b[:2]-a[:2]; v1=c[:2]-a[:2]; d=v0[0]*v1[1]-v1[0]*v0[1]
        if abs(d)<1e-6: continue
        xs=np.arange(c0,c1+1)*G-HALF+G/2; ys=np.arange(r0,r1+1)*G-HALF+G/2
        X,Y=np.meshgrid(xs,ys); px=X-a[0]; py=Y-a[1]
        u=(px*v1[1]-v1[0]*py)/d; v=(v0[0]*py-px*v0[1])/d
        m=(u>=-1e-3)&(v>=-1e-3)&(u+v<=1+1e-3)
        if not m.any(): continue
        z=a[2]+u*(b[2]-a[2])+v*(c[2]-a[2])
        sub=Z[r0:r1+1,c0:c1+1]
        sub[m]=np.fmax(sub[m],z[m])
def place(path, x=0,y=0,z=0,yaw=0,scale=1.0):
    T=tris_of(path)*scale
    a=math.radians(yaw); R=np.array([[math.cos(a),math.sin(a),0],[-math.sin(a),math.cos(a),0],[0,0,1]])
    return T@R.T+np.array([x,y,z])
def heightmap(pieces):
    n=int(2*HALF/G); Z=np.full((n,n),np.nan)
    for p in pieces: raster(place(**p),Z)
    return Z
def cell(x,y): return int((y+HALF)/G), int((x+HALF)/G)
