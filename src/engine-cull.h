#pragma once
#include <cstring>
#include <cmath>
#include <algorithm>
struct CullFrustum {float left,right,top,bottom,nearZ,farZ;unsigned ortho;};
static_assert(sizeof(CullFrustum)==28,"Engine frustum layout");
inline bool ExpandWorldFrustum(const CullFrustum& input,float slope,CullFrustum& output){
 for(float v:{input.left,input.right,input.top,input.bottom,input.nearZ,input.farZ})if(!std::isfinite(v))return false;
 float span=std::fabs(input.top-input.bottom);
 if(input.ortho||span<1.10f||span>1.20f||input.nearZ<4.9f||input.nearZ>40||input.farZ<=input.nearZ||!std::isfinite(slope)||slope<0.1f||slope>20)return false;
 output=input;output.left=std::min(input.left,-slope);output.right=std::max(input.right,slope);
 output.bottom=std::min(input.bottom,-slope);output.top=std::max(input.top,slope);
 return true;
}
// Track only expansions performed on a verified world NiCamera. Comparing the
// camera AND complete frustum prevents pointer reuse or a shadow/reflection
// update from inheriting an earlier world's culling override. Fixed storage,
// no allocations in the draw traversal. Used per rendering thread.
class ExpandedWorldFrusta {
 struct Entry {void* process=nullptr;void* camera=nullptr;CullFrustum frustum{};};
 Entry entries[16]{};unsigned next=0;
public:
 void forget(void* process){for(auto& e:entries)if(e.process==process)e={};}
 void remember(void* process,void* camera,const CullFrustum& expanded){
  forget(process);entries[next]={process,camera,expanded};next=(next+1)%16;
 }
 bool matches(void* process)const{
  if(!process)return false;auto bytes=static_cast<const unsigned char*>(process);
  for(const auto& e:entries)if(e.process==process){
   void* camera;memcpy(&camera,bytes+0x0c,sizeof(camera));
   return camera==e.camera&&!memcmp(bytes+0x10,&e.frustum,sizeof(e.frustum));
  }
  return false;
 }
};
// Layout verified in this executable's Process2 and frustum copy routines.
// Diagnostic only: limit the override to the observed narrow camera frustum.
class FirstPersonCullScope {
 unsigned* mode=nullptr;unsigned previous=0;
public:
 FirstPersonCullScope(void* process,bool enabled,bool worldTest=false,bool verifiedExpandedWorld=false){
  if(!enabled||!process)return;
  auto bytes=static_cast<unsigned char*>(process);float f[6];unsigned ortho;
  memcpy(f,bytes+0x10,sizeof(f));memcpy(&ortho,bytes+0x28,4);
  for(float v:f)if(!std::isfinite(v))return;
  float vertical=std::fabs(f[2]-f[3]);
  bool firstPerson=vertical>=0.70f&&vertical<=0.85f&&f[4]>=4.9f&&f[4]<=5.1f;
  // Opt-in only: observed world projection, not orthographic shadow cameras.
  bool world=worldTest&&(verifiedExpandedWorld||(vertical>=1.10f&&vertical<=1.20f))&&f[4]>=4.9f&&f[4]<=40;
  if(ortho||(!firstPerson&&!world)||f[5]<=f[4])return;
  auto candidate=reinterpret_cast<unsigned*>(bytes+0x90);
  // Do not infer visibility from MeshLOD/NoDismember flags: NPCs also use
  // these flags. First-person garment masking is a separate exact-mesh rule.
  if(*candidate!=0)return;
  mode=candidate;previous=*mode;*mode=1;
 }
 bool active()const{return mode!=nullptr;}
 bool forcedVisible()const{return mode&&previous==0;}
 ~FirstPersonCullScope(){if(mode)*mode=previous;}
 FirstPersonCullScope(const FirstPersonCullScope&)=delete;
 FirstPersonCullScope& operator=(const FirstPersonCullScope&)=delete;
};
