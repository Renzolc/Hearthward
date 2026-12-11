"""FRTRI003 reader (Skyrim head-part morph .tri)."""
import struct, numpy as np
def read(path):
    b=open(path,'rb').read()
    assert b[:8]==b'FRTRI003',b[:8]
    (nv,npoly,nquad,_l2,_l3,nuv,flags,nmorph,nmod,nmodv,_a,_b,_c,_d)=struct.unpack('<14I',b[8:64])
    o=64
    v=np.frombuffer(b,np.float32,nv*3,o).reshape(nv,3); o+=nv*12
    o+=nmodv*12
    o+=npoly*12+nquad*16
    if nuv: o+=nuv*8; o+=npoly*12+nquad*16
    morphs={}
    for _ in range(nmorph):
        ln=struct.unpack('<I',b[o:o+4])[0]; o+=4; name=b[o:o+ln].rstrip(b'\0').decode(); o+=ln
        sc=struct.unpack('<f',b[o:o+4])[0]; o+=4
        d=np.frombuffer(b,np.int16,nv*3,o).reshape(nv,3).astype(np.float32)*sc; o+=nv*6
        morphs[name]=d
    mods={}
    for _ in range(nmod):
        ln=struct.unpack('<I',b[o:o+4])[0]; o+=4; name=b[o:o+ln].rstrip(b'\0').decode(); o+=ln
        cnt=struct.unpack('<I',b[o:o+4])[0]; o+=4
        idx=np.frombuffer(b,np.uint32,cnt,o); o+=cnt*4
        mods[name]=idx
    return v,morphs,mods
if __name__=='__main__':
    import sys
    v,m,md=read(sys.argv[1]); print(len(v),'verts'); print(' '.join(m.keys())); print('mods',list(md.keys())[:20])
