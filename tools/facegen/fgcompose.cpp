// Compose a FaceGen geometry NIF: start from a CK-baked vanilla FaceGen NIF (same head parts / skinning), rename shapes,
// copy texture slots from a second CK FaceGen NIF, write new morphed vertex positions, set the hair colour and the facetint path.
// usage: fgcompose template.nif texdonor.nif out.nif rootName tintPath r g b  [shape=newName]... [@shape=verts.bin]...
#include "NifFile.hpp"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
using namespace nifly;
int main(int c,char**v){
 if(c<9){fprintf(stderr,"usage\n");return 2;}
 NifFile t,d; if(t.Load(v[1])||d.Load(v[2])){fprintf(stderr,"load fail\n");return 1;}
 std::string root=v[4], tint=v[5]; float hr=atof(v[6]),hg=atof(v[7]),hb=atof(v[8]);
 std::map<std::string,std::string> ren; std::map<std::string,std::string> vb;
 std::vector<std::tuple<std::string,int,std::string>> slots;
 for(int i=9;i<c;i++){ std::string a=v[i]; auto e=a.find('='); if(a[0]=='#'){ auto col=a.find(':'); slots.emplace_back(a.substr(1,col-1),atoi(a.substr(col+1,e-col-1).c_str()),a.substr(e+1)); continue; } if(a[0]=='@') vb[a.substr(1,e-1)]=a.substr(e+1); else ren[a.substr(0,e)]=a.substr(e+1); }
 for(auto& [o,n]:ren){ auto* s=t.FindBlockByName<NiShape>(o); if(!s){fprintf(stderr,"no shape %s\n",o.c_str());return 3;} t.RenameShape(s,n); }
 t.GetRootNode()->name.get()=root;
 for(auto* s:t.GetShapes()){
  std::string nm=s->name.get();
  if(auto* ds=d.FindBlockByName<NiShape>(nm)){ for(int k=0;k<9;k++){ std::string tx; d.GetTextureSlot(ds,tx,k); std::string cur; t.GetTextureSlot(s,cur,k); if(k!=6 || nm.rfind("FemaleHead",0)!=0) t.SetTextureSlot(s,tx,k);} }
  auto* l=dynamic_cast<BSLightingShaderProperty*>(t.GetShader(s));
  if(l && l->GetShaderType()==6){ l->hairTintColor=Vector3(hr,hg,hb); }
  if(l && l->GetShaderType()==4){ t.SetTextureSlot(s,tint,6); }
  if(vb.count(nm)){ std::ifstream f(vb[nm],std::ios::binary); std::vector<Vector3> vv; Vector3 p; while(f.read((char*)&p,12)) vv.push_back(p);
    std::vector<Vector3> old; t.GetVertsForShape(s,old); if(old.size()!=vv.size()){fprintf(stderr,"vert count %s %zu vs %zu\n",nm.c_str(),old.size(),vv.size());return 4;}
    t.SetVertsForShape(s,vv); s->UpdateBounds(); double mx=0; for(size_t i=0;i<vv.size();i++){ double dd=(vv[i]-old[i]).length(); if(dd>mx) mx=dd;} printf("%s: %zu verts, max move %.3f\n",nm.c_str(),vv.size(),mx); }
 }
 for(auto& [sn,k,p]:slots){ auto* s=t.FindBlockByName<NiShape>(sn); if(s) t.SetTextureSlot(s,p,k); }
 if(t.Save(v[3])){fprintf(stderr,"save fail\n");return 5;}
 for(auto* s:t.GetShapes()){ std::string tx; t.GetTextureSlot(s,tx,0); std::string t6; t.GetTextureSlot(s,t6,6); printf("  %s  %s %s\n",s->name.get().c_str(),tx.c_str(),t6.c_str()); }
}
