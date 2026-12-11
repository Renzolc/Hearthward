import numpy as np, render, face, bake, os, copy
from PIL import Image
bake.SL[2]=('JawUp','JawDown'); bake.SL[8]=('EyesMoveIn','EyesMoveOut'); bake.SL[10]=('BrowIn','BrowOut')
TM='/workspace/hw0520/elsa/render/z/textures/actors/character/character assets/tintmasks/'
def mask(n):
    return np.asarray(Image.open(TM+n).convert('L').resize((512,512))).astype(np.float32)/255.0
def compose_tint(qnam, layers):
    t=np.ones((512,512,3),np.float32)*np.array(qnam,np.float32)
    for m,col,a in layers:
        k=(mask(m)*a)[...,None]; t=t*(1-k)+np.array(col,np.float32)*k
    return t
EYE_TEX={'FemaleEyesHumanIceBlue':'eyesiceblue.dds','FemaleEyesHumanLightBlue':'eyeblue.dds','FemaleEyesHumanLightGrey':'eyelightgrey.dds','FemaleEyesHumanGrey':'eyegrey.dds'}
def build(cfg):
    w=bake.weights(cfg['nam9'],cfg['nama'])
    out=[]
    s,v=face.morph('head',w); s=dict(s); s.update(v=v,type=4,t0='textures/actors/character/female/femalehead.dds',tintarr=compose_tint(cfg['qnam'],cfg['tint']),alpha=0,name='FemaleHeadNord'); out.append(s)
    s,v=face.morph('eyes',w); s=dict(s); s.update(v=v,type=16,t0='textures/actors/character/eyes/'+EYE_TEX[cfg['eyes']],alpha=1,name=cfg['eyes']); out.append(s)
    s,v=face.morph('brows',w); s=dict(s); s.update(v=v,type=6,hair=cfg['browcol'],t0='textures/actors/character/femalebrows/femalebrow_%02d.dds'%cfg['brows'],alpha=1,name='brows'); out.append(s)
    s,v=face.morph('mouth',w); s=dict(s); s.update(v=v,name='mouth'); out.append(s)
    if cfg.get('hair'):
        for k in ('hair%02d'%cfg['hair'],'hairline%02d'%cfg['hair']):
            for x in render.load('raw/'+k):
                if x['nt']: x=dict(x); x.update(type=6,hair=cfg['haircol'],alpha=1); out.append(x)
    return out
def to_world(shapes):
    # raw parts are in head-part space; the facegen dumps used bone space. Shift both the same: use the head's frame as-is.
    return shapes
