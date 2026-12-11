"""OpenGL (EGL/llvmpipe) portrait renderer for FaceGen NIF dumps: 4x supersampled, alpha-tested + blended hair (two passes),
soft key/fill/rim lighting. Same framing as render.py."""
import moderngl, numpy as np, render
from PIL import Image
VS='''#version 330
uniform mat3 R; uniform vec3 C; uniform vec2 S; uniform float off;
in vec3 p; in vec3 n; in vec2 uv; out vec3 N; out vec2 UV; out vec3 P;
void main(){ vec3 d=R*(p-C); N=R*n; UV=uv; P=d; gl_Position=vec4(d.x*S.x, -off+d.z*S.y, -d.y*0.01, 1.0); }'''
FS='''#version 330
uniform sampler2D T0; uniform sampler2D T6; uniform sampler2D T3;
uniform int kind; uniform vec3 tint; uniform float expo; uniform float athr; uniform int pass_; uniform float detm; uniform vec3 warm;
in vec3 N; in vec2 UV; in vec3 P; out vec4 o;
void main(){
  vec4 px=texture(T0,UV); vec3 c=px.rgb; float a=px.a;
  if(kind==4){ c=c*texture(T6,UV).rgb*2.0; if(detm>0.0){ c*=mix(vec3(1.0),texture(T3,UV).rgb/detm,0.55);} c=c*expo*warm; a=1.0; }
  if(kind==6){ c=clamp(c*tint*2.0,0.0,1.0); }
  if(pass_==0 && a<athr) discard;
  if(pass_==1 && (a>=athr || a<0.04)) discard;
  vec3 nn=normalize(N); if(!gl_FrontFacing && kind==6) nn=-nn;
  vec3 K=normalize(vec3(0.45,0.85,0.55)); vec3 F=normalize(vec3(-0.6,0.8,0.1));
  float key=clamp((dot(nn,K)+0.35)/1.35,0.0,1.0); float fill=clamp((dot(nn,F)+0.5)/1.5,0.0,1.0);
  float rim=pow(1.0-abs(nn.y),3.0)*0.10;
  float L=0.30+0.62*key+0.22*fill;
  vec3 col=c*L*vec3(1.03,1.0,0.96)+rim*vec3(1.0,0.97,0.92);
  if(kind==6){ float h=pow(max(dot(normalize(K+vec3(0,1,0)),nn),0.0),24.0)*0.12; col+=h; }
  o=vec4(clamp(col,0.0,1.0), pass_==1? a : 1.0);
}'''
_ctx=None
def ctx():
    global _ctx
    if _ctx is None: _ctx=moderngl.create_standalone_context(backend='egl')
    return _ctx
_tx={}
def gtex(arr):
    k=id(arr)
    if k not in _tx:
        a=(np.clip(arr,0,1)*255).astype(np.uint8)
        if a.shape[2]==3: a=np.concatenate([a,np.full(a.shape[:2]+(1,),255,np.uint8)],2)
        t=ctx().texture((a.shape[1],a.shape[0]),4,np.ascontiguousarray(a).tobytes()); t.build_mipmaps(); t.filter=(moderngl.LINEAR_MIPMAP_LINEAR,moderngl.LINEAR); t.repeat_x=t.repeat_y=True
        _tx[k]=(t,arr)
    return _tx[k][0]
def render_gl(shapes, W=640, H=800, bg=(0.42,0.42,0.41), yaw=0.0, ss=3, expo=1.6, warm=(1.06,1.0,0.93), hide=('collider','collision')):
    g=ctx(); shapes=[s for s in shapes if s['nt'] and s['type']!=-1 and not any(k in s['name'].lower() for k in hide)]
    head=[s for s in shapes if s['type']==4] or shapes; hv=np.concatenate([s['v'] for s in head])
    c=(hv.min(0)+hv.max(0))/2; ext=hv.max(0)-hv.min(0)
    cy,sy=np.cos(yaw),np.sin(yaw); R=np.array([[cy,sy,0],[-sy,cy,0],[0,0,1]],np.float32)
    scale=H/(ext[2]*1.55)
    fbo=g.simple_framebuffer((W*ss,H*ss),components=4); fbo.use(); g.clear(*bg,1.0); g.enable(moderngl.DEPTH_TEST)
    prog=g.program(vertex_shader=VS,fragment_shader=FS)
    prog['R'].write(R.T.astype('f4').tobytes()); prog['C'].value=tuple(map(float,c)); prog['S'].value=(2*scale/W,2*scale/H); prog['off'].value=0.04
    white=np.ones((4,4,4),np.float32)
    items=[]
    for s in shapes:
        buf=np.concatenate([s['v'],s['n'],s['uv']],1).astype('f4')
        vbo=g.buffer(buf.tobytes()); ibo=g.buffer(s['t'].astype('u4').tobytes())
        vao=g.vertex_array(prog,[(vbo,'3f 3f 2f','p','n','uv')],ibo)
        T0=render.tex(s['t0']); T0=white if T0 is None else T0
        kind=4 if s['type']==4 else (6 if s['type']==6 else 0)
        T6=s.get('tintarr') if kind==4 else None; T6=white if T6 is None else T6
        T3=render.tex(s['t3']) if (kind==4 and s.get('t3') and 'frekles' in s['t3'].lower()) else None
        detm=float(T3[...,:3].mean()) if T3 is not None else 0.0; T3=white if T3 is None else T3
        athr=(s.get('athr',128)/255.0) if s.get('alpha') else 0.0
        if kind==6: athr=max(athr,0.5)
        items.append((s,vao,kind,T0,T6,T3,detm,athr))
    def draw(pass_):
        for s,vao,kind,T0,T6,T3,detm,athr in items:
            if pass_==1 and kind not in (6,): continue
            gtex(T0).use(0); gtex(T6).use(1); gtex(T3).use(2)
            prog['T0'].value=0; prog['T6'].value=1; prog['T3'].value=2
            prog['kind'].value=kind; prog['tint'].value=tuple(map(float,s['hair'])); prog['expo'].value=expo; prog['warm'].value=warm
            prog['athr'].value=athr if pass_==0 else athr; prog['pass_'].value=pass_; prog['detm'].value=detm
            vao.render()
    g.disable(moderngl.CULL_FACE); g.disable(moderngl.BLEND); draw(0)
    g.enable(moderngl.BLEND); g.blend_func=(moderngl.SRC_ALPHA,moderngl.ONE_MINUS_SRC_ALPHA); g.depth_mask=False; draw(1); g.depth_mask=True; g.disable(moderngl.BLEND)
    img=np.frombuffer(fbo.read(components=3),np.uint8).reshape(H*ss,W*ss,3)[::-1]
    for s,vao,*_ in items: vao.release()
    return Image.fromarray(img).resize((W,H),Image.LANCZOS)
