import elsa, render, numpy as np, sys, json
from PIL import Image, ImageDraw
def portrait(cfg, W=600, H=760, yaw=0.0):
    im=render.render(elsa.build(cfg),W=W,H=H,yaw=yaw,bg=(0.45,0.45,0.44))
    return im
SK=(0.80,0.72,0.66)
def cfg(nam9, nama, **k):
    c=dict(nam9=np.array(nam9+[0]*(19-len(nam9)),np.float32),nama=np.array(nama,np.uint32),qnam=k.get('qnam',(0.86,0.80,0.75)),
        tint=k.get('tint',[('femaleheadnord_lips.dds',(0.78,0.52,0.50),0.45),('femalehead_cheeks.dds',(0.85,0.62,0.58),0.25),('femaleheaddirt_01.dds',(0.62,0.42,0.30),0.55)]),
        eyes=k.get('eyes','FemaleEyesHumanLightGrey'),brows=k.get('brows',7),browcol=k.get('browcol',(0.42,0.36,0.26)),hair=k.get('hair',2),haircol=k.get('haircol',(0.62,0.56,0.40)))
    return c
