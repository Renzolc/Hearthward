"""Minimal read-only SSE NIF (20.2.0.7, BSVER 100) geometry reader."""
import struct, numpy as np
NODES = {'NiNode','BSFadeNode','BSLeafAnimNode','BSMultiBoundNode','BSOrderedNode','BSValueNode','BSBlastNode',
         'BSDamageStage','BSTreeNode','NiSwitchNode','NiBillboardNode','NiLODNode','BSMasterParticleSystem','NiBone'}
LEGACY = {'NiTriShape','NiTriStrips'}
TRIS = {'BSTriShape','BSSubIndexTriShape','BSMeshLODTriShape','BSDynamicTriShape'}
class R:
    def __init__(s,b,o=0): s.b=b; s.o=o
    def u(s,f):
        v=struct.unpack_from('<'+f,s.b,s.o); s.o+=struct.calcsize('<'+f); return v if len(v)>1 else v[0]
    def sstr(s):
        n=s.u('I'); v=s.b[s.o:s.o+n].decode('latin1'); s.o+=n; return v
    def estr(s):
        n=s.u('B'); v=s.b[s.o:s.o+n].rstrip(b'\0').decode('latin1'); s.o+=n; return v
def parse(path):
    b=open(path,'rb').read(); r=R(b); r.o=b.index(b'\n')+1
    ver,end,user,nb=r.u('IBII'); bsver=r.u('I'); author=r.estr(); r.estr(); r.estr()
    if bsver>=103: r.estr()
    nt=r.u('H'); types=[r.sstr() for _ in range(nt)]
    idx=[r.u('H') for _ in range(nb)]; sizes=[r.u('I') for _ in range(nb)]
    ns,_mx=r.u('II'); strings=[r.sstr() for _ in range(ns)]; ng=r.u('I'); r.o+=4*ng
    blocks=[]; o=r.o
    for i in range(nb):
        blocks.append((types[idx[i]&0x7FFF], o, sizes[i])); o+=sizes[i]
    nr=struct.unpack_from('<I',b,o)[0]; roots=list(struct.unpack_from('<%di'%nr,b,o+4))
    return dict(b=b,blocks=blocks,strings=strings,roots=roots,bsver=bsver,types=types)
def avobj(r,S):
    name=r.u('I'); ne=r.u('I'); r.o+=4*ne; ctrl=r.u('i'); flags=r.u('I')
    t=np.array(r.u('3f')); R_=np.array(r.u('9f')).reshape(3,3); sc=r.u('f'); coll=r.u('i')
    return dict(name=S[name] if name<len(S) else '',flags=flags,t=t,R=R_,s=sc)
def block(n,i):
    t,o,sz=n['blocks'][i]; return t,R(n['b'],o)
def texset(n,i):
    if i<0: return []
    t,r=block(n,i)
    if t!='BSShaderTextureSet': return []
    k=r.u('I'); return [r.sstr() for _ in range(k)]
def shader(n,i):
    if i<0: return {}
    t,r=block(n,i); S=n['strings']
    d=dict(type=t)
    if t=='BSLightingShaderProperty':
        d['stype']=r.u('I'); name=r.u('I'); ne=r.u('I'); r.o+=4*ne; r.u('i')
        d['f1'],d['f2']=r.u('II'); r.u('4f'); d['tex']=texset(n,r.u('i'))
    elif t=='BSEffectShaderProperty':
        name=r.u('I'); ne=r.u('I'); r.o+=4*ne; r.u('i')
        d['f1'],d['f2']=r.u('II'); d['uv']=r.u('4f'); d['src']=r.sstr()
        d['clamp'],d['light'],d['envlod'],d['unk']=r.u('4B'); d['falloff']=r.u('4f')
        d['emissive']=r.u('4f'); d['emult']=r.u('f'); d['soft']=r.u('f'); d['grey']=r.sstr()
        d['end_ok']=(r.o==n['blocks'][i][1]+n['blocks'][i][2])
    return d
def trishape(n,i,r):
    av=avobj(r,n['strings']); r.u('4f'); skin,sh,al=r.u('3i'); desc=r.u('Q')
    nt,nv=r.u('HH'); ds=r.u('I'); flags=desc>>44; vs=(desc&0xF)*4
    V=None; T=None; UV=N=C=None
    if ds:
        raw=n['b'][r.o:r.o+nv*vs]; r.o+=nv*vs
        a=np.frombuffer(raw,np.uint8).reshape(nv,vs)
        V=a[:,:12].copy().view('<f4').reshape(nv,3).astype(float)  # SSE: always float positions
        uo=((desc>>8)&0xF)*4; no=((desc>>16)&0xF)*4; co=((desc>>24)&0xF)*4
        UV=a[:,uo:uo+4].copy().view('<f2').reshape(nv,2).astype(float) if flags&0x2 else np.zeros((nv,2))
        N=(a[:,no:no+3].astype(float)/255*2-1) if flags&0x8 else None
        C=(a[:,co:co+4].astype(float)/255) if flags&0x20 else np.ones((nv,4))
        T=np.frombuffer(n['b'][r.o:r.o+nt*6],'<u2').reshape(nt,3).astype(int); r.o+=nt*6
    if n['bsver']==100 and n['blocks'][i][0]=='BSTriShape':
        pds=r.u('I'); av['particle_size']=pds
        av['end_ok']=(pds==0 and r.o==n['blocks'][i][1]+n['blocks'][i][2])
    return av,V,T,shader(n,sh),al,desc,UV,N,C
def alphaprop(n,i):
    if i<0: return None
    t,r=block(n,i)
    if t!='NiAlphaProperty': return None
    name=r.u('I'); ne=r.u('I'); r.o+=4*ne; r.u('i'); return r.u('HB')
def trishapedata(n, i):
    t, r = block(n, i)
    if t != 'NiTriShapeData': return None, None, None, None, None
    r.u('i'); nv = r.u('H'); r.u('BB'); hv = r.u('B')
    V = np.array(r.u('%df' % (3 * nv))).reshape(nv, 3) if hv else None
    vf = r.u('H'); r.u('I'); hn = r.u('B'); N = None
    if hn:
        N = np.array(r.u('%df' % (3 * nv))).reshape(nv, 3)
        if vf & 4096: r.o += 24 * nv
    r.u('4f'); hc = r.u('B'); C = np.ones((nv, 4))
    if hc: C = np.array(r.u('%df' % (4 * nv))).reshape(nv, 4)
    nuv = vf & 63; UV = np.zeros((nv, 2))
    if nuv: UV = np.array(r.u('%df' % (2 * nv))).reshape(nv, 2); r.o += 8 * nv * (nuv - 1)
    r.u('H'); r.u('i'); ntri = r.u('H'); r.u('I'); ht = r.u('B')
    T = np.array(r.u('%dH' % (3 * ntri))).reshape(ntri, 3).astype(int) if ht and ntri else np.zeros((0, 3), int)
    if V is None or nv == 0: return None, None, None, None, None
    return V, T, UV, N, C
def meshes(path):
    """yield (V_world, T, shaderdict, name) for every BSTriShape under the root."""
    n=parse(path); out=[]
    def walk(i,M,t,s):
        if i<0: return
        typ,r=block(n,i)
        if typ in NODES:
            av=avobj(r,n['strings'])
            if av['flags']&1: return  # hidden
            # compose: world = s*(R @ v) + t  (column-vector, NIF stores R row-major as parent<-child)
            Rn=M@av['R']; tn=t+s*(M@av['t']); sn=s*av['s']
            k=r.u('I'); ch=r.u('%di'%k) if k else ()
            if isinstance(ch,int): ch=(ch,)
            for c in ch: walk(c,Rn,tn,sn)
        elif typ in LEGACY and typ == 'NiTriShape':
            av = avobj(r, n['strings']); data, skin = r.u('ii')
            nm = r.u('I'); r.o += 4 * nm + 4 * nm; r.u('i'); r.u('B'); sh, al = r.u('ii')
            if av['flags'] & 1 or data < 0: return
            V, T, UV, N, C = trishapedata(n, data)
            if V is None: return
            Rn=M@av['R']; tn=t+s*(M@av['t']); sn=s*av['s']
            W=(sn*(Rn@V.T)).T+tn
            Nw=(Rn@N.T).T if N is not None else None
            out.append(dict(V=W,T=T,sh=shader(n,sh),name=av['name'],alpha=al>=0,UV=UV,N=Nw,C=C,alphaflags=alphaprop(n,al)))
        elif typ in TRIS:
            av,V,T,sh,al,desc,UV,N,C=trishape(n,i,r)
            if V is None or av['flags']&1: return
            Rn=M@av['R']; tn=t+s*(M@av['t']); sn=s*av['s']
            W=(sn*(Rn@V.T)).T+tn
            Nw=(Rn@N.T).T if N is not None else None
            out.append(dict(V=W,T=T,sh=sh,name=av['name'],alpha=al>=0,UV=UV,N=Nw,C=C,alphaflags=alphaprop(n,al)))
    for rt in n['roots']: walk(rt,np.eye(3),np.zeros(3),1.0)
    return out
