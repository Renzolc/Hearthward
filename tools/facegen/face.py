import numpy as np, tri, render, bake, os
A=bake.A
PARTS={ # name -> (mesh dump, race tri, chargen tri)
 'head':('raw/femalehead','femaleheadraces.tri','femaleheadchargen.tri'),
 'eyes':('raw/eyes',None,'eyesfemalechargen.tri'),
 'brows':('raw/brows','faceparts/femaleheadbrowsrace.tri','faceparts/femaleheadbrowschargen.tri'),
 'mouth':('raw/mouth',None,'mouth/mouthhumanfchargen.tri'),
}
_c={}
def tris(p):
    if p is None: return {}
    if p not in _c: _c[p]=tri.read(os.path.join(A,p))[1]
    return _c[p]
def morph(part,w):
    dump,rt,ct=PARTS[part]
    s=render.load(dump); s=[x for x in s if x['nt']][0]
    v=s['v'].copy(); cm=tris(ct); rm=tris(rt)
    for k,x in w.items():
        if k.startswith('R_'):
            if k[2:] in rm: v+=rm[k[2:]]*x
        elif k in cm: v+=cm[k]*x
    return s,v
