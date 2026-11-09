#pragma once
#include "camera-math.h"
#include "head-math.h"
#include <d3d9.h>
#include <vector>
#include <d3dcompiler.h>
#include "shader-mvp.h"
#pragma comment(lib,"d3dcompiler.lib")
#include "water-projection.h"
#include "clip-plane-vr.h"
#include "left-hand.h"
#include "pipboy-hand.h"
#include "left-free-pose.h"
struct ShaderProfile {unsigned hash,reg;};
static constexpr ShaderProfile profiles[]={
 {0xd822cb22u,1}, // RC12 captures: skinned lighting/fog MVP c1-c4, indirect xyz output.
 // Full capture audit: unhandled perspective skin/fog/effect passes (not shadow-map variants).
 {0x93aef6bbu,1},{0xed35945au,1},{0x162fae12u,1},{0x8e74e059u,0},
 // Captured package-4 sky: far-plane z/w, rotation only (never controller/eye translation).
 {0x294e156bu,256},{0xda60e4ebu,256},{0x83e14aaeu,256},{0x5999d5b0u,256},
 {0x4eec5c91u,9}, // RC13 HDR grass, verified MVP c9-c12.
 {0xf9da9b96u,9},{0x5ae75391u,0},{0x815933cdu,1}, // Trever RC8: grass, leaf billboards, skinned fog; verified indirect MVP outputs.
 {0xb3562067u,0},{0x29b8917au,0}, // Reactor captures: MVP c0-c3 via r0.xyz -> oPos.xyz; w directly c3.
 {0xeeee0904u,0}, // World material from capture 596: oPos uses ModelViewProj c0-c3.
 {0x88b59833u,1}, // Skinned actor pass, verified capture 13956.
 {0x39e9d7e7u,1},{0x68b576d5u,1},{0x6c344d9au,1},{0x91edd5cdu,1},{0xb81fd19eu,1},
 // Additional actor lighting passes from the 09:54 interior capture.
 {0x0d19b864u,1},{0x3deb9a1fu,1},
 // Interior light/material variants verified in the 2026-09-15 captures.
 {0x00dfc400u,0},{0x188dd242u,1},{0x18da3cbfu,0},{0x25bbcffbu,0},
 {0x491c3356u,0},{0x60b7b966u,0},{0x731ce1f8u,0},{0xa7236f74u,0},
 {0xadb9e72au,0},{0xb6a485bbu,0},{0xbd9027b0u,0},{0xc79f000bu,1},
 {0xcc9edb0du,0},{0xcfd41dc4u,0},{0xd5ab4bc0u,1},{0xdaf34005u,0},
 // Distance-dependent actor/material passes verified in the three 22:33 captures.
 {0xd3ba6d46u,1},{0xe6f1e18fu,1},{0xef9d5c7cu,1},
 {0x2c2e4129u,0},{0x9f8c0a08u,0},{0xec0933c2u,0},
 // Creature skinning variants: oPos from c1-c4, Bones c44+, captured 22:09.
 {0x7086dbddu,1},{0xa9c406a9u,1},
 // NPC/decal and water variants verified in the 2026-09-14 F8 captures.
 {0x17960428u,1},{0x575144eeu,1},{0x5a84fdb7u,1},{0x982e62f8u,1},
 {0x18fdfdb1u,0},{0x3a2308efu,0},{0x550014deu,0},{0x5c8af2ccu,0},
 {0x6551e0a0u,0},{0xa00d223au,0},{0xb2475655u,0},{0xe168c5d8u,0},{0xe6dc6c41u,0},
 // Verified ModelViewProj c0-c3 in saved shader disassembly.
 {0x062a924du,0},{0x29523b16u,0},{0xa7413f37u,0},{0x6f10635au,0},{0xeee9f324u,0},
 // Additional skinned first-person variants verified in the latest capture.
 {0x6930d489u,1},{0xcdc33cadu,1},{0xee5e48eeu,1},
 {0x0187cba7u,0},{0x15cc71a7u,0},{0x1b14fde2u,0},{0x31a0c78cu,1},
 {0x587700e3u,0},{0x5f8e2513u,0},{0x69d92049u,0},{0x6f11326fu,9},
 {0x6f98e9b3u,0},{0x8839f40bu,0},{0xacfc9a76u,0},{0xba4c4fc0u,0},
 {0xc5b5fe40u,0},{0xc644e9cbu,0},{0xc8700893u,0},{0xe7106f46u,0},
 {0xebfc9e47u,0},{0xf36ccf49u,0},{0xf80ca834u,0}
};
inline int ProfileRegister(unsigned hash){for(auto p:profiles)if(p.hash==hash)return static_cast<int>(p.reg);return -1;}
inline int IdentifyShaderProfile(const void* data,UINT bytes){
 if(!data||!bytes||bytes>=65536)return -1;
 const auto* code=static_cast<const unsigned char*>(data);
 unsigned hash=2166136261u;for(UINT i=0;i<bytes;i++)hash=(hash^code[i])*16777619u;
 if(hash==0x9e65c2ca||hash==0xa6445ebe||hash==0xaeb06784)return 256;
 if(hash==0xb2475655u)return 257;
 if(hash==0x29523b16u||hash==0xa7413f37u)return 258;
 int reg=ProfileRegister(hash);if(reg>=0)return reg;
 ID3DBlob* assembly=nullptr;
 if(SUCCEEDED(D3DDisassemble(code,bytes,0,nullptr,&assembly))&&assembly){
  reg=VerifiedMvpRegister(static_cast<const char*>(assembly->GetBufferPointer()));assembly->Release();
 }
 return reg;
}
// Own references while cached, so a recycled COM pointer cannot match another shader.
// Cache is bounded; shader constants and render targets are never cached here.
class ShaderProfileCache {
 struct Entry {IDirect3DVertexShader9* shader;int reg;};
 std::vector<Entry> entries;
 Entry last{nullptr,-1}; // Borrowed from entries; avoids a linear scan for consecutive draws.
 size_t next=0;
public:
 void clear(){WaterCache().clear();WaterDepth().clear();LeftMeshCache().clear();last={nullptr,-1};for(auto& e:entries)e.shader->Release();entries.clear();next=0;}
 int get(IDirect3DDevice9* device){
  IDirect3DVertexShader9* shader=nullptr;
  if(FAILED(device->GetVertexShader(&shader))||!shader)return -1;
  if(last.shader==shader){shader->Release();return last.reg;}
  for(auto& e:entries)if(e.shader==shader){last=e;shader->Release();return e.reg;}
  UINT bytes=0;int reg=-1;
  if(SUCCEEDED(shader->GetFunction(nullptr,&bytes))&&bytes>0&&bytes<65536){
   std::vector<unsigned char> code(bytes);
   if(SUCCEEDED(shader->GetFunction(code.data(),&bytes))){
    reg=IdentifyShaderProfile(code.data(),bytes);
   }
  }
  // Capacity pressure is not a device reset. Keep other profiles and the
  // independently tracked water/hand resources alive; evict one owned entry.
  if(entries.size()<256)entries.push_back({shader,reg});
  else {last={nullptr,-1};entries[next].shader->Release();entries[next]={shader,reg};next=(next+1)%entries.size();}
  last={shader,reg};return reg;
 }
};
using SetConstants=HRESULT(WINAPI*)(IDirect3DDevice9*,UINT,const float*,UINT);
struct CameraDrawCounters {unsigned long long changed[3]{},targetRejected=0,unknown=0,matrixRejected=0,errors=0,leftHand=0;};
class DrawCameraScope {
 IDirect3DDevice9* device;SetConstants set;unsigned reg=0;float before[16]{};bool applied=false;
 CameraDrawCounters& counters;
 WaterProjectionScope water;
 VRClipPlaneScope clipPlanes;
 bool hidden=false;
 float savedBones[216]{};bool bonesApplied=false;
public:
 bool suppressed()const{return hidden;}
 template<class Cache>
 DrawCameraScope(IDirect3DDevice9* d,SetConstants setter,Cache& cache,CameraDrawCounters& stats,bool enabled,const CameraMotion& motion=CameraMotion{},bool headMode=false,const D3DSURFACE_DESC* cachedBack=nullptr):device(d),set(setter),counters(stats){
  if(!enabled)return;
  int found=cache.get(device);if(found<0){++counters.unknown;return;}bool sky=found==256,isWater=found==257,isHud=found==258;if(sky&&!motion.eyeProjection)return;reg=(sky||isWater||isHud)?0u:static_cast<unsigned>(found);
  // Exclude the identified first-person animated profile during this head-pose test.
  if(headMode&&reg==1&&!motion.eyeProjection)return;
  IDirect3DSurface9 *target=nullptr,*back=nullptr;D3DSURFACE_DESC targetDesc{},backDesc{};
  bool valid=SUCCEEDED(device->GetRenderTarget(0,&target))&&target&&SUCCEEDED(target->GetDesc(&targetDesc));
  if(cachedBack)backDesc=*cachedBack;
  else valid=SUCCEEDED(device->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&back))&&back&&SUCCEEDED(back->GetDesc(&backDesc))&&valid;
  bool waterDepth=valid&&motion.eyeProjection&&motion.waterDepthCorrection&&WaterDepth().contains(target);
  // Keep a reference through the draw: only this exact sampled depth target
  // may bypass the full-size requirement. Shadow/reflection maps stay native.
  Microsoft::WRL::ComPtr<IDirect3DSurface9> depthTarget;if(waterDepth)depthTarget=target;
  if(target)target->Release();if(back)back->Release();
  if(!valid||(!waterDepth&&(targetDesc.Width!=backDesc.Width||targetDesc.Height!=backDesc.Height))){++counters.targetRejected;return;}
  D3DMATRIX p{};float changed[16];
  if(FAILED(device->GetTransform(D3DTS_PROJECTION,&p))||FAILED(device->GetVertexShaderConstantF(reg,before,4))){++counters.errors;return;}
  if(waterDepth&&(std::fabs(p._34-1)>.00001f||p._22>2.2f||isHud||sky))return;
  if(isHud&&motion.hudWorld&&motion.eyeProjection&&std::fabs(p._44-1)<.00001f&&std::fabs(p._34)<.00001f&&p._11>0&&p._11<.01f&&p._22>0&&p._22<.01f){
   if(!motion.hudVisible){hidden=true;return;}
   static thread_local EyeProjectionCache hudProjection;double terms[4];
   if(!hudProjection.get(motion.fov,terms))return;
   // Head-locked 1.8 x 1.35 m panel at 1.5 m. Retain native depth/order.
   const float distance=105.f,halfWidth=63.f,halfHeight=47.25f;
   memcpy(changed,before,sizeof(changed));
   for(int j=0;j<4;j++){
    changed[j]=static_cast<float>(terms[0]*halfWidth/distance*before[j]+(terms[2]-terms[0]*motion.eyeOffset[0]/distance)*before[12+j]);
    changed[4+j]=static_cast<float>(terms[1]*halfHeight/distance*before[4+j]+(terms[3]-terms[1]*motion.eyeOffset[1]/distance)*before[12+j]);
   }
   if(SUCCEEDED(set(device,reg,changed,4))){applied=true;++counters.changed[0];}else ++counters.errors;
   return;
  }
  CameraMotion selected=motion;
  if(sky){for(float& v:selected.translation)v=0;}
  // The observed narrow first-person pass includes rigid AND animated parts.
  // Keep both head-relative, retaining the physical eye separation and FOV.
  // Projection threshold is provisional, not an engine-level pass identifier.
  if(!sky&&motion.eyeProjection&&p._22>2.2f){
   if(reg==1)PipboyCache().observeRight(device,before,&p._11);
   if(reg==0)PipboyCache().observeWeapon(device);
   if(motion.originalFirstPersonFov)selected.eyeProjection=false;
   FirstPersonEyeTranslation(motion,selected.translation);
   if(motion.directHand&&motion.independentAim){auto hand=FirstPersonMotion(motion);memcpy(selected.cameraRebase,hand.cameraRebase,sizeof(selected.cameraRebase));float offset[3];HandRenderOffset(hand,offset);for(int i=0;i<3;i++)selected.translation[i]-=offset[i];}
   if(motion.pipboyDistanceTest)selected.translation[2]-=35.0f;
   // Native first-person geometry already follows the engine's camera. The
   // world yaw cancellation must not rotate it a second time without hand aim.
   if(!motion.directHand){selected.independentAim=false;selected.rotation[0]=selected.rotation[1]=selected.rotation[2]=0;selected.rotation[3]=1;}
   if(motion.directHand&&motion.independentAim&&motion.rightWristCorrection&&reg==1)PipboyCache().normalizeRight(device,before,&p._11,selected.cameraRebase,selected.translation);
   if(motion.directHand&&motion.independentAim&&reg==0)PipboyCache().alignPistol(device,before,&p._11,motion.handPivot,selected.cameraRebase,selected.translation);
   if(motion.directHand&&reg==1){const auto* right=LeftMeshCache().get(device);if(right&&right->rightArm){hidden=true;return;}}
   if(motion.leftHandTracked&&reg==1){
    const auto* mesh=LeftMeshCache().get(device);
    if(mesh&&!mesh->rightArm){
     if(mesh->arm){hidden=true;return;}
     float bones[54*4],centre[3],offset[3];
     if(SUCCEEDED(device->GetVertexShaderConstantF(44,bones,54))){
      PipboyCache().observeLeft(*mesh,bones,before,&p._11);
      const float* neutral=motion.twoHandedGrip?nullptr:FreePose().get(*mesh);
      if(neutral){memcpy(savedBones,bones,sizeof(bones));if(SUCCEEDED(set(device,44,neutral,54))){bonesApplied=true;memcpy(bones,neutral,sizeof(bones));}}
      if(!motion.twoHandedGrip&&LeftMeshCache().anchor(*mesh).centre(bones,before,&p._11,centre)&&mesh->orientation(bones,before,&p._11,motion.leftHandMatrix,selected.cameraRebase)){
      LeftHandOffset(centre,motion.leftHandPosition,selected.cameraRebase,offset);
      TrackedLeftView(motion,selected);
      for(int i=0;i<3;i++)selected.translation[i]-=offset[i];
      ++counters.leftHand;
      }
     }
    }
   }
   if(motion.leftHandTracked&&reg==0){
    float centre[3],offset[3];
    float leftRotation[9];
    if(PipboyCache().transform(device,before,&p._11,motion.leftHandMatrix,centre,leftRotation)&&!motion.twoHandedGrip){
     memcpy(selected.cameraRebase,leftRotation,sizeof(leftRotation));
     LeftHandOffset(centre,motion.leftHandPosition,selected.cameraRebase,offset);
     TrackedLeftView(motion,selected);
     for(int i=0;i<3;i++)selected.translation[i]-=offset[i];
     ++counters.leftHand;
    }
   }
  }
  const double* clipMap=nullptr;
  if(!TransformCamera(&p._11,before,selected,changed,&clipMap)){++counters.matrixRejected;return;}
  // Diagnostic: lower only the first-person near plane, preserving x/y/w
  // and the far plane. This cannot restore geometry culled by the engine.
  if(!sky&&motion.eyeProjection&&motion.nearPlaneTest&&p._22>2.2f&&p._33>1){
   double farZ=-static_cast<double>(p._43)/(p._33-1);
   double nearZ=0.05,az=farZ/(farZ-nearZ),bz=-nearZ*az;
   for(int j=0;j<4;j++){
    double affineW=(static_cast<double>(before[8+j])-p._33*static_cast<double>(before[12+j]))/p._43;
    changed[8+j]=static_cast<float>(az*changed[12+j]+bz*affineW);
   }
  }
  // The water-plane stencil in the auxiliary depth target must follow the
  // same view too. It only writes a mask; leave its pixel shader untouched.
  if(isWater&&!waterDepth&&motion.eyeProjection&&!water.begin(device,set,before,motion.waterDepthCorrection?changed:nullptr,motion.stableWaterReflection,backDesc.Width,backDesc.Height,motion.stableWaterStencil)){++counters.errors;return;}
  if(FAILED(set(device,reg,changed,4))){++counters.errors;return;}
  if(motion.eyeProjection&&!isHud&&!sky&&p._34!=0){
   if(motion.nearPlaneTest&&p._22>2.2f)clipPlanes.begin(device,before,changed);
   else clipPlanes.beginMapped(device,clipMap);
  }
  applied=true;++counters.changed[reg==0?0:reg==1?1:2];
  if(waterDepth)WaterDepth().corrected(depthTarget.Get());
 }
 ~DrawCameraScope(){if(applied&&FAILED(set(device,reg,before,4)))++counters.errors;if(bonesApplied&&FAILED(set(device,44,savedBones,54)))++counters.errors;}
 DrawCameraScope(const DrawCameraScope&)=delete;
 DrawCameraScope& operator=(const DrawCameraScope&)=delete;
};






