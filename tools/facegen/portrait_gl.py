import sys, numpy as np, render, glrender
from PIL import Image, ImageDraw
stem,out,label=sys.argv[1],sys.argv[2],sys.argv[3]
expo=float(sys.argv[4]) if len(sys.argv)>4 else 1.6
render.ROOTS[:0]=['/workspace/hw0520/elsa/mod/m','/workspace/hw0520/elsa/mod/xl'] if 'elsam' in stem else []
sh=render.load(stem)
for s in sh:
    if s['type']==4: s['tintarr']=np.load(sys.argv[5] if len(sys.argv)>5 else 'out/tint.npy')
a=glrender.render_gl(sh,W=600,H=760,yaw=0.0,expo=expo).crop((100,60,500,660))
b=glrender.render_gl(sh,W=600,H=760,yaw=-0.55,expo=expo).crop((100,60,500,660))
a.save(out.replace('.png','_front.png')); b.save(out.replace('.png','_34.png'))
tpl=Image.open('/workspace/hw0520/elsa/elsa_face_template.jpg').resize((400,600))
G=Image.new('RGB',(1200,640),(30,30,30))
for j,im in enumerate([tpl,a,b]): G.paste(im,(j*400,0))
d=ImageDraw.Draw(G); d.text((8,615),'Template',fill=(255,255,255)); d.text((408,615),label,fill=(255,255,255)); d.text((808,615),'three-quarter',fill=(255,255,255))
G.save(out)
