"""Tiny software renderer for FaceGen NIF dumps (nifdump): front portrait, texture-mapped, lambert + rim light."""
import json, sys, os, numpy as np
from PIL import Image
ROOTS=['/workspace/hw0520/elsa/render/y','/workspace/hw0520/elsa/render/x','/workspace/hw0520/elsa/render/extra']
_tc={}
SKIN_EXPOSURE=1.0
def tex(path):
    if not path: return None
    p=path.lower().replace('\\','/')
    if not p.startswith('textures/'): p='textures/'+p
    if p in _tc: return _tc[p]
    for r in ROOTS:
        f=os.path.join(r,p)
        if os.path.exists(f):
            im=Image.open(f); im.load(); a=np.asarray(im.convert('RGBA')).astype(np.float32)/255.0
            _tc[p]=a; return a
    print('missing tex',p,file=sys.stderr); _tc[p]=None; return None
def load(stem):
    meta=json.load(open(stem+'.json')); b=open(stem+'.bin','rb').read(); out=[]
    for s in meta:
        nv,nt,o=s['nv'],s['nt'],s['off']
        v=np.frombuffer(b,np.float32,nv*3,o).reshape(nv,3); o+=nv*12
        uv=np.frombuffer(b,np.float32,nv*2,o).reshape(nv,2); o+=nv*8
        n=np.frombuffer(b,np.float32,nv*3,o).reshape(nv,3); o+=nv*12
        t=np.frombuffer(b,np.uint32,nt*3,o).reshape(nt,3)
        s.update(v=v,uv=uv,n=n,t=t); out.append(s)
    return out
def render(shapes, W=640, H=800, bg=(0.16,0.17,0.19), yaw=0.0, skip=()):
    shapes=[s for s in shapes if s['nt'] and not any(k in s['name'].lower() for k in skip) and 'collider' not in s['name'].lower() and 'collision' not in s['name'].lower() and not s['name'].endswith('HL')]
    allv=np.concatenate([s['v'] for s in shapes])
    head=[s for s in shapes if s['type']==4] or shapes
    hv=np.concatenate([s['v'] for s in head])
    c=(hv.min(0)+hv.max(0))/2; ext=(hv.max(0)-hv.min(0))
    cy,sy=np.cos(yaw),np.sin(yaw)
    def xf(v):
        d=v-c; x=d[:,0]*cy+d[:,1]*sy; y=-d[:,0]*sy+d[:,1]*cy; return np.stack([x,y,d[:,2]],1)
    scale=H/(ext[2]*1.55); 
    img=np.zeros((H,W,3),np.float32); img[:]=bg; zb=np.full((H,W),-1e9,np.float32)
    L=np.array([0.35,0.75,0.55]); L/=np.linalg.norm(L)
    order=sorted(shapes,key=lambda s:(s.get('alpha',0), s['type']==6))  # opaque first, then alpha (hair last)
    for s in order:
        v=xf(s['v']); n=xf(s['n']+c); n/=np.linalg.norm(n,axis=1,keepdims=True)+1e-9
        sx=W/2+v[:,0]*scale; sy_=H*0.52-v[:,2]*scale; sz=v[:,1]
        T=tex(s['t0']); tint=None
        if s['type']==4 and s.get('tintarr') is not None: tint=s['tintarr']
        elif s['type']==4 and s['t6']: tint=tex(s['t6'])
        col=np.array(s['hair']) if s['type']==6 else None
        alpha=s['alpha']
        for (a,b_,c_) in s['t']:
            x0,y0,x1,y1,x2,y2=sx[a],sy_[a],sx[b_],sy_[b_],sx[c_],sy_[c_]
            den=(y1-y2)*(x0-x2)+(x2-x1)*(y0-y2)
            if abs(den)<1e-9: continue
            minx=max(int(np.floor(min(x0,x1,x2))),0); maxx=min(int(np.ceil(max(x0,x1,x2))),W-1)
            miny=max(int(np.floor(min(y0,y1,y2))),0); maxy=min(int(np.ceil(max(y0,y1,y2))),H-1)
            if minx>maxx or miny>maxy: continue
            X,Y=np.meshgrid(np.arange(minx,maxx+1)+0.5,np.arange(miny,maxy+1)+0.5)
            w0=((y1-y2)*(X-x2)+(x2-x1)*(Y-y2))/den; w1=((y2-y0)*(X-x2)+(x0-x2)*(Y-y2))/den; w2=1-w0-w1
            m=(w0>=0)&(w1>=0)&(w2>=0)
            if not m.any(): continue
            z=w0*sz[a]+w1*sz[b_]+w2*sz[c_]
            sub=zb[miny:maxy+1,minx:maxx+1]; m&=z>sub
            if not m.any(): continue
            u=w0*s['uv'][a,0]+w1*s['uv'][b_,0]+w2*s['uv'][c_,0]; vv=w0*s['uv'][a,1]+w1*s['uv'][b_,1]+w2*s['uv'][c_,1]
            nn=w0[...,None]*n[a]+w1[...,None]*n[b_]+w2[...,None]*n[c_]; nn/=np.linalg.norm(nn,axis=-1,keepdims=True)+1e-9
            if T is not None:
                th,tw=T.shape[:2]; ui=(np.mod(u,1)*tw).astype(int)%tw; vi=(np.mod(vv,1)*th).astype(int)%th; px=T[vi,ui]
            else: px=np.ones(u.shape+(4,),np.float32)*0.7
            rgb=px[...,:3].copy(); A=px[...,3]
            if tint is not None:
                th,tw=tint.shape[:2]; ti=tint[(np.mod(vv,1)*th).astype(int)%th,(np.mod(u,1)*tw).astype(int)%tw][...,:3]
                rgb=np.clip(rgb*ti*2.0,0,1)
            if s['type']==4 and s.get('t3') and 'frekles' in s['t3'].lower():
                D=tex(s['t3']); th,tw=D.shape[:2]; dd=D[(np.mod(vv,1)*th).astype(int)%th,(np.mod(u,1)*tw).astype(int)%tw][...,:3]; rgb=np.clip(rgb*(1+(dd/D[...,:3].mean((0,1))-1)*0.6),0,1)
            if col is not None: rgb=np.clip(rgb*col*2.0,0,1)
            if s['type']==4: rgb=np.clip(rgb*SKIN_EXPOSURE,0,1)
            lam=np.clip((nn*L).sum(-1),0,1)*0.75+0.32
            rim=np.clip(1-np.abs(nn[...,1]),0,1)**3*0.08
            rgb=np.clip(rgb*lam[...,None]+rim[...,None],0,1)
            if alpha:
                m&=A>0.35
                if not m.any(): continue
            dst=img[miny:maxy+1,minx:maxx+1]
            if alpha and s['type']==6:
                a_=np.clip(A,0,1)[...,None]; blend=dst*(1-a_)+rgb*a_; dst[m]=blend[m]
            else: dst[m]=rgb[m]
            sub[m]=z[m]
    return Image.fromarray((np.clip(img,0,1)**(1/1.1)*255).astype(np.uint8))
if __name__=='__main__':
    sh=load(sys.argv[1]); im=render(sh, yaw=float(sys.argv[3]) if len(sys.argv)>3 else 0.0); im.save(sys.argv[2])
