// fgcompose2: like fgcompose without a texture donor, plus shape removal and cloning shapes from other NIFs.
// usage: fgcompose2 template.nif out.nif rootName tintPath r g b [-shape] [+newName=src.nif] [old=new] [@shape=verts.bin] [#shape:slot=path]
#include "NifFile.hpp"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
using namespace nifly;
int main(int c,char**v){
 if(c<8){fprintf(stderr,"usage\n");return 2;}
 NifFile t; if(t.Load(v[1])){fprintf(stderr,"load fail\n");return 1;}
 std::string root=v[3], tint=v[4]; float hr=atof(v[5]),hg=atof(v[6]),hb=atof(v[7]);
 auto* parent=t.FindBlockByName<NiNode>("BSFaceGenNiNodeSkinned"); if(!parent){fprintf(stderr,"no BSFaceGenNiNodeSkinned\n");return 1;}
 std::vector<std::string> args(v+8,v+c);
 for(auto& a:args){ if(a[0]=='-'){ auto* s=t.FindBlockByName<NiShape>(a.substr(1)); if(!s){fprintf(stderr,"no shape %s\n",a.c_str());return 3;} t.DeleteShape(s); printf("removed %s\n",a.c_str()+1);} }
 for(auto& a:args){ if(a[0]!='+') continue; auto e=a.find('='); std::string nn=a.substr(1,e-1), src=a.substr(e+1);
   NifFile s; if(s.Load(src)){fprintf(stderr,"load %s\n",src.c_str());return 1;}
   NiShape* best=nullptr; size_t nv=0; for(auto* sh:s.GetShapes()){ std::vector<Vector3> vv; s.GetVertsForShape(sh,vv); if(vv.size()>nv){nv=vv.size();best=sh;} }
   if(!best){fprintf(stderr,"no shapes in %s\n",src.c_str());return 1;}
   auto* cl=t.CloneShape(best,nn,&s); if(!cl){fprintf(stderr,"clone fail %s\n",nn.c_str());return 1;} t.SetParentNode(cl,parent);
   std::vector<std::string> bl; t.GetShapeBoneList(cl,bl); printf("cloned %s from %s (%zu verts, bones:",nn.c_str(),src.c_str(),nv); for(auto&b:bl)printf(" %s",b.c_str()); printf(")\n"); }
 std::map<std::string,std::string> ren, vb; std::vector<std::tuple<std::string,int,std::string>> slots;
 for(auto& a:args){ if(a[0]=='-'||a[0]=='+') continue; auto e=a.find('=');
   if(a[0]=='#'){ auto col=a.find(':'); slots.emplace_back(a.substr(1,col-1),atoi(a.substr(col+1,e-col-1).c_str()),a.substr(e+1)); }
   else if(a[0]=='@') vb[a.substr(1,e-1)]=a.substr(e+1); else ren[a.substr(0,e)]=a.substr(e+1); }
 for(auto& [o,n]:ren){ auto* s=t.FindBlockByName<NiShape>(o); if(!s){fprintf(stderr,"no shape %s\n",o.c_str());return 3;} t.RenameShape(s,n); }
 t.GetRootNode()->name.get()=root;
 for(auto* s:t.GetShapes()){
  std::string nm=s->name.get();
  auto* l=dynamic_cast<BSLightingShaderProperty*>(t.GetShader(s));
  if(l && l->GetShaderType()==6){ l->hairTintColor=Vector3(hr,hg,hb); }
  if(l && l->GetShaderType()==4){ t.SetTextureSlot(s,tint,6); }
  if(vb.count(nm)){ std::ifstream f(vb[nm],std::ios::binary); std::vector<Vector3> vv; Vector3 p; while(f.read((char*)&p,12)) vv.push_back(p);
    std::vector<Vector3> old; t.GetVertsForShape(s,old); if(old.size()!=vv.size()){fprintf(stderr,"vert count %s %zu vs %zu\n",nm.c_str(),old.size(),vv.size());return 4;}
    t.SetVertsForShape(s,vv); s->UpdateBounds(); double mx=0; for(size_t i=0;i<vv.size();i++){ double dd=(vv[i]-old[i]).length(); if(dd>mx) mx=dd;} printf("%s: %zu verts, max move %.3f\n",nm.c_str(),vv.size(),mx); }
 }
 for(auto& [sn,k,p]:slots){ auto* s=t.FindBlockByName<NiShape>(sn); if(s) t.SetTextureSlot(s,p,k); else {fprintf(stderr,"slot: no shape %s\n",sn.c_str());return 3;} }
 if(t.Save(v[2])){fprintf(stderr,"save fail\n");return 5;}
 for(auto* s:t.GetShapes()){ std::string tx; t.GetTextureSlot(s,tx,0); std::string t6; t.GetTextureSlot(s,t6,6); printf("  %s [%s] %s %s\n",s->name.get().c_str(),s->GetBlockName(),tx.c_str(),t6.c_str()); }
}
