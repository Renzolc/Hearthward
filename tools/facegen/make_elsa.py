import json, numpy as np, struct, sys, subprocess, os
import elsa, face, render, bake
from PIL import Image
CFG=dict(
 nam9=[-0.25,0.15,0.3,-0.6,-0.2,0.3,0.45,0.1,0.0,0.05,0.0,-0.1,0.0,0.25,-0.35,-0.35,0.0,0.1,0.0],
 nama=[2,0xFFFFFFFF,4,9], qnam=[0.80,0.76,0.70],
 tint=[['femaleheadnord_lips.dds',[0.82,0.52,0.50],0.40,0x1F],['femalehead_cheeks.dds',[0.88,0.64,0.56],0.28,0x1C]],
 eyes='FemaleEyesHumanIceBlue', brows=7, browcol=[0.40,0.34,0.26], hair=2, haircol=[0.56,0.52,0.42], hclf='HairColor04HoneyBlond', ftst='SkinHeadFemaleNordComplexion_Frekles')
def run(prefix, root, tintrel):
    c=dict(CFG); c['nam9']=np.array(c['nam9'],np.float32); c['nama']=np.array(c['nama'],np.uint32); c['tint']=[(m,col,a) for m,col,a,_ in CFG['tint']]
    w=bake.weights(c['nam9'],c['nama'])
    bins={}
    for part,nm in (('head','FemaleHeadNord'),('eyes','FemaleEyesHumanIceBlue'),('brows','FemaleBrowsHuman07'),('mouth','FemaleMouthHumanoidDefault')):
        s,v=face.morph(part,w); p='out/%s.bin'%part; v.astype(np.float32).tofile(p); bins[nm]=p
    for k,nm in (('hair02','HairFemaleNord02'),('hairline02','HairLineFemaleNord02')):
        s=[x for x in render.load('raw/'+k) if x['nt']][0]; p='out/%s.bin'%k; s['v'].astype(np.float32).tofile(p); bins[nm]=p
    # tint (facetint DDS, uncompressed BGRA with mips)
    t=elsa.compose_tint(c['qnam'],c['tint']); np.save('out/tint.npy',t)
    args=['./fgcompose','x/meshes/actors/character/facegendata/facegeom/skyrim.esm/00013364.nif','x/meshes/actors/character/facegendata/facegeom/skyrim.esm/0001339e.nif',prefix,root,tintrel]+['%.6f'%x for x in CFG['haircol']]+\
         ['FemaleEyesHumanYellow=FemaleEyesHumanIceBlue','FemaleBrowsHuman10=FemaleBrowsHuman07','#FemaleHeadNord:3=textures\\Actors\\Character\\Female\\FemaleHeadDetail_Frekles.dds']+['@%s=%s'%(k,v) for k,v in bins.items()]
    print(subprocess.run(args,capture_output=True,text=True).stdout)
def write_dds(path, rgb):
    im=Image.fromarray((np.clip(rgb,0,1)*255).astype(np.uint8)).convert('RGBA')
    mips=[]; w,h=im.size; cur=im
    while True:
        mips.append(cur); 
        if w==1 and h==1: break
        w=max(1,w//2); h=max(1,h//2); cur=im.resize((w,h),Image.LANCZOS)
    hdr=bytearray(128); hdr[0:4]=b'DDS '
    struct.pack_into('<IIIIIII',hdr,4,124,0x1|0x2|0x4|0x8|0x1000|0x20000,im.size[1],im.size[0],im.size[0]*4,0,len(mips))
    struct.pack_into('<II4sIIIII',hdr,76,32,0x41,b'\0\0\0\0',32,0x00FF0000,0x0000FF00,0x000000FF,0xFF000000)
    struct.pack_into('<I',hdr,108,0x1000|0x8|0x400000)
    with open(path,'wb') as f:
        f.write(hdr)
        for m in mips:
            a=np.asarray(m); f.write(a[...,[2,1,0,3]].tobytes())
if __name__=='__main__':
    run(sys.argv[1], sys.argv[2], sys.argv[3])
    write_dds(sys.argv[4], np.load('out/tint.npy'))
    json.dump(CFG,open('out/elsa_face.json','w'),indent=1)
# 0.52.0: hair swap (Renzo: no braid). Run after the main bake: replaces HairFemaleNord02 with the loose long HairFemaleNord18 + hairline.
#   fgcompose2 out/00000800_nord02.nif out/00000800.nif 00000800 <tint path> 0.82 0.66 0.39 -HairFemaleNord02 -HairLineFemaleNord02 \
#     "+HairFemaleNord18=<hair18.nif>" "+HairLineFemaleNord18=<hairline18.nif>"
