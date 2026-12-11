// Dump every shape of a NIF (global-space verts, uvs, tris, normals, texture slots, shader colors, alpha) to a simple binary+json for the renderer.
#include "NifFile.hpp"
#include <cstdio>
#include <cstdlib>
#include <fstream>
using namespace nifly;
static std::string fx(std::string a){for(auto&c:a) if(c=='\\') c='/'; return a;}
static MatTransform global(NifFile& n, NiAVObject* o){ MatTransform t=o->GetTransformToParent(); NiNode* p=n.GetParentNode(o); while(p){ t=p->GetTransformToParent().ComposeTransforms(t); p=n.GetParentNode(p);} return t; }
int main(int c,char**v){ NifFile n; if(n.Load(v[1])){fprintf(stderr,"load fail\n");return 1;}
 std::ofstream bin(std::string(v[2])+".bin",std::ios::binary); FILE* js=fopen((std::string(v[2])+".json").c_str(),"w"); fprintf(js,"[");
 bool first=true;
 for(auto*s:n.GetShapes()){ std::vector<Vector3> vv; n.GetVertsForShape(s,vv); std::vector<Triangle> t; s->GetTriangles(t); std::vector<Vector2> uv; n.GetUvsForShape(s,uv);
  const std::vector<Vector3>* nr=n.GetNormalsForShape(s);
  MatTransform g=global(n,s);
  // skinned: CK FaceGen shapes are in skin space; use global-to-skin inverse if present
  MatTransform gs; bool sk=n.GetShapeTransformGlobalToSkin(s,gs);
  bool raw=getenv("RAW")!=nullptr; MatTransform xf = raw ? MatTransform() : g;
  if(sk && !raw){ std::vector<std::string> bones; n.GetShapeBoneList(s,bones); int bi=-1; for(size_t i=0;i<bones.size();i++) if(bones[i]=="NPC Head [Head]") bi=(int)i; if(bi<0&&!bones.empty()) bi=0;
    if(bi>=0){ MatTransform sb,bg; n.GetShapeTransformSkinToBone(s,bi,sb); n.GetNodeTransformToGlobal(bones[bi],bg); xf=bg.ComposeTransforms(sb);} else xf=gs.InverseTransform(); }
  std::string t0,t1,t2,t3,t6; n.GetTextureSlot(s,t3,3); n.GetTextureSlot(s,t0,0); n.GetTextureSlot(s,t1,1); n.GetTextureSlot(s,t2,2); n.GetTextureSlot(s,t6,6);
  auto* sh=n.GetShader(s); auto* l=dynamic_cast<BSLightingShaderProperty*>(sh);
  long off=bin.tellp();
  for(auto& p:vv){ Vector3 q=xf.ApplyTransform(p); bin.write((char*)&q,12);} 
  for(size_t i=0;i<vv.size();i++){ Vector2 u=i<uv.size()?uv[i]:Vector2(); bin.write((char*)&u,8);} 
  for(size_t i=0;i<vv.size();i++){ Vector3 q=(nr&&i<nr->size())?xf.ApplyTransformToDir((*nr)[i]):Vector3(0,0,1); bin.write((char*)&q,12);} 
  for(auto& tr:t){ uint32_t a[3]={tr.p1,tr.p2,tr.p3}; bin.write((char*)a,12);} 
  auto* ap=n.GetAlphaProperty(s);
  fprintf(js,"%s{\"name\":\"%s\",\"nv\":%zu,\"nt\":%zu,\"off\":%ld,\"t0\":\"%s\",\"t1\":\"%s\",\"t2\":\"%s\",\"t6\":\"%s\",\"t3\":\"%s\",\"type\":%d,\"skin\":[%f,%f,%f],\"hair\":[%f,%f,%f],\"alpha\":%d,\"aflags\":%d,\"athr\":%d,\"skinned\":%d,\"f2\":%u}\n",first?"":",",s->name.get().c_str(),vv.size(),t.size(),off,fx(t0).c_str(),fx(t1).c_str(),fx(t2).c_str(),fx(t6).c_str(),fx(t3).c_str(),
    l?(int)l->GetShaderType():-1,l?l->skinTintColor.x:0,l?l->skinTintColor.y:0,l?l->skinTintColor.z:0,l?l->hairTintColor.x:0,l?l->hairTintColor.y:0,l?l->hairTintColor.z:0,ap?1:0,ap?ap->flags:0,ap?ap->threshold:0,sk?1:0,l?l->shaderFlags2:0);
  first=false; }
 fprintf(js,"]\n"); fclose(js); }
