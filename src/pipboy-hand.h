#pragma once
#include "left-hand.h"
#include "right-wrist.h"
#include "pistol-alignment.h"
struct RigidPalmDefinition {unsigned hash,size,stride;float anchor[3],basis[9];};
#include "pipboy-bind.h"
struct NativeRightPalm {float position[3]{};bool valid=false;};
inline NativeRightPalm& RightPalm(){static thread_local NativeRightPalm value;return value;}
struct NativeSupport {float position[3]{};unsigned weapon=0;ULONGLONG poseTime=0,weaponTime=0;};
inline NativeSupport& SupportPalm(){static thread_local NativeSupport value;return value;}
class PipboyHandCache {
 struct Entry {Microsoft::WRL::ComPtr<IDirect3DVertexBuffer9> buffer;unsigned hash=0,size=0,stride=0;LeftHandMesh right;bool isRight=false;unsigned palmChecks=0,palmFailures=0;};
 unsigned weaponSize=0;std::vector<Entry> entries;float root[3]{},rootInverse[9]{},delta[9]{1,0,0,0,1,0,0,0,1},deltaPoint[3]{};bool rootReady=false,deltaReady=false;
 float nextDelta[9]{},nextPoint[3]{};bool nextReady=false;
 float pistolInverse[9]{};bool pistolReady=false;
public:
 // The glove is submitted after the housing. Stage its calibration for the
 // NEXT frame; changing it halfway through the current frame misaligns the
 // base/depth and additive light passes (equal-depth testing drops the latter).
 void beginFrame(){if(nextReady){memcpy(delta,nextDelta,sizeof(delta));memcpy(deltaPoint,nextPoint,sizeof(deltaPoint));deltaReady=true;}nextReady=false;rootReady=false;weaponSize=0;pistolReady=false;}
 template<class Log> void diagnostics(Log output)const{
  output("HAND_MESH_CACHE entries=%u palm=%u\n",static_cast<unsigned>(entries.size()),RightPalm().valid?1u:0u);
  for(const auto& e:entries)output("HAND_MESH hash=%08x size=%u stride=%u recognizedRight=%u palmChecks=%u palmFailures=%u\n",e.hash,e.size,e.stride,e.isRight?1u:0u,e.palmChecks,e.palmFailures);
 }
 void clear(){entries.clear();rootReady=deltaReady=nextReady=pistolReady=false;RightPalm().valid=false;}
 void observeLeft(const LeftHandMesh& mesh,const float* bones,const float* m,const float* p){
  if(!mesh.glove)return;float point[3],inverse[9],identity[9]={1,0,0,0,1,0,0,0,1};
  if(!mesh.centre(bones,m,p,point)||!mesh.orientation(bones,m,p,identity,inverse))return;
  memcpy(SupportPalm().position,point,sizeof(point));SupportPalm().poseTime=GetTickCount64();
  if(!rootReady)return;
  memset(nextDelta,0,sizeof(nextDelta));memset(nextPoint,0,sizeof(nextPoint));
  for(int r=0;r<3;r++)for(int k=0;k<3;k++){
   nextPoint[r]+=rootInverse[r*3+k]*(point[k]-root[k]);
   for(int c=0;c<3;c++)nextDelta[r*3+c]+=rootInverse[r*3+k]*inverse[c*3+k];
  }
  nextReady=true;
 }
 Entry* get(IDirect3DDevice9* d){
  Microsoft::WRL::ComPtr<IDirect3DVertexBuffer9> buffer;UINT offset=0,stride=0;
  if(FAILED(d->GetStreamSource(0,&buffer,&offset,&stride))||!buffer||offset||(stride!=24&&stride!=72&&stride!=88))return nullptr;
  for(auto& e:entries)if(e.buffer.Get()==buffer.Get()&&e.stride==stride)return &e;
  if(entries.size()>=64)entries.clear();Entry e;e.buffer=buffer;e.stride=stride;
  D3DVERTEXBUFFER_DESC desc{};if(FAILED(buffer->GetDesc(&desc)))return nullptr;e.size=desc.Size;
  bool candidate=(stride==88&&(desc.Size==58256||desc.Size==68640||desc.Size==68376))||(stride==72&&desc.Size>=1000&&desc.Size<=2*1024*1024);
  for(const auto& p:pipboyDefinitions)if(p.size==desc.Size&&p.stride==stride)candidate=true;
  void* raw=nullptr;
  if(candidate&&SUCCEEDED(buffer->Lock(0,desc.Size,&raw,D3DLOCK_READONLY))){
   const auto* b=static_cast<const unsigned char*>(raw);e.hash=2166136261u;
   for(unsigned i=0;i<desc.Size;i++)e.hash=(e.hash^b[i])*16777619u;
   // Trever RC18: alternate bare right hand, alongside the same known left glove.
   // Exact fingerprint + first-person pass; never infer a hand from the shader.
   if(stride==88&&((desc.Size==58256&&e.hash==0xc0240804u)||(desc.Size==68640&&e.hash==0x40b8876au)||(desc.Size==68376&&e.hash==0xc7f15676u))){
    e.isRight=true;
    for(unsigned i=0;i<desc.Size;i+=88){float v[4]{},w[4]{};memcpy(v,b+i,12);v[3]=1;memcpy(w,b+i+12,12);w[3]=1-w[0]-w[1]-w[2];
     for(int k=0;k<4;k++){unsigned bone=b[i+24+k];if(bone>=18){e.isRight=false;break;}for(int j=0;j<4;j++)e.right.weights[bone][j]+=w[k]*v[j]/static_cast<float>(desc.Size/88);}
    }
   }
   buffer->Unlock();
  }
  entries.push_back(e);return &entries.back();
 }
 void observeRight(IDirect3DDevice9* d,const float* m,const float* p){
  auto* e=get(d);if(!e||!e->isRight)return;float bones[216],point[3];
  ++e->palmChecks;
  if(SUCCEEDED(d->GetVertexShaderConstantF(44,bones,54))&&e->right.centre(bones,m,p,point)){memcpy(RightPalm().position,point,sizeof(point));RightPalm().valid=true;}else ++e->palmFailures;
 }
 bool normalizeRight(IDirect3DDevice9* d,const float* m,const float* p,float* rotation,float* translation){
  auto* e=get(d);if(!e||!e->isRight||(e->hash!=0x40b8876au&&e->hash!=0xc7f15676u))return false;
  float bones[216],centre[3];
  if(FAILED(d->GetVertexShaderConstantF(44,bones,54))||!e->right.centre(bones,m,p,centre))return false;
  return NormalizeRightWrist(bones,m,p,centre,rotation,translation);
 }
 void observeWeapon(IDirect3DDevice9* d){
  auto* e=get(d);if(!e||e->stride!=72||!e->hash||e->size<1000||e->size<weaponSize)return;
  for(const auto& part:pipboyDefinitions)if(part.hash==e->hash)return;
  weaponSize=e->size;SupportPalm().weapon=e->hash;SupportPalm().weaponTime=GetTickCount64();
 }
 bool alignPistol(IDirect3DDevice9* d,const float* m,const float* p,const float* pivot,float* rotation,float* translation){
  auto* e=get(d);if(!e||e->stride!=72)return false;
  if(e->hash==0x3197a7b0u&&e->size==74664&&!pistolReady)pistolReady=PistolFrameInverse(m,p,pistolInverse);
  if(!pistolReady)return false;
  // Main body, slide/barrel and magazine pieces observed together in five F8s.
  if(e->hash!=0x3197a7b0u&&e->hash!=0xff194774u&&e->hash!=0x4719c8ecu&&e->hash!=0x2793d544u&&e->hash!=0xfab8b546u&&e->hash!=0xac3d5103u)return false;
  AlignPistolAboutGrip(pistolInverse,pivot,rotation,translation);return true;
 }
 bool transform(IDirect3DDevice9* d,const float* m,const float* p,const float* target,float centre[3],float rotation[9]){
  auto* e=get(d);if(!e)return false;
  const RigidPalmDefinition* best=nullptr;float bestDistance=1e30f,bestPoint[3]{};
  float bones[216]{};bones[0]=bones[5]=bones[10]=1;
  for(const auto& def:pipboyDefinitions){
   if(def.hash!=e->hash||def.size!=e->size||def.stride!=e->stride)continue;
   if(def.hash==0xfad08db3u&&!rootReady)return false;
   LeftHandMesh mesh;memcpy(mesh.weights[0],def.anchor,12);mesh.weights[0][3]=1;float pt[3];
   if(!mesh.centre(bones,m,p,pt))continue;float distance=0;
   if(rootReady)for(int i=0;i<3;i++)distance+=(pt[i]-root[i])*(pt[i]-root[i]);
   if(distance<bestDistance){best=&def;bestDistance=distance;memcpy(bestPoint,pt,sizeof(pt));}
  }
  if(!best)return false;LeftHandMesh mesh;float inverse[9],identity[9]={1,0,0,0,1,0,0,0,1};
  if(!mesh.orientation(bones,m,p,identity,inverse,best->basis))return false;
  if(best->hash==0xedab7873u){memcpy(root,bestPoint,sizeof(root));memcpy(rootInverse,inverse,sizeof(inverse));rootReady=true;}
  // Once the housing has rendered, all parts use its common camera-space
  // transform. This preserves native gauge/button animation and avoids
  // assigning a different pivot to repeated instances of the same mesh.
  else if(rootReady){memcpy(bestPoint,root,sizeof(root));memcpy(inverse,rootInverse,sizeof(inverse));}
  if(!deltaReady)return false;
  memcpy(centre,bestPoint,sizeof(bestPoint));float source[9]{};
  for(int r=0;r<3;r++)for(int k=0;k<3;k++){
   centre[r]+=inverse[k*3+r]*deltaPoint[k];
   for(int c=0;c<3;c++)source[r*3+c]+=inverse[k*3+r]*delta[k*3+c];
  }
  memset(rotation,0,9*sizeof(float));for(int r=0;r<3;r++)for(int c=0;c<3;c++)for(int k=0;k<3;k++)rotation[r*3+c]+=target[r*3+k]*source[c*3+k];
  return true;
 }
};
inline PipboyHandCache& PipboyCache(){static thread_local PipboyHandCache value;return value;}
