#define NOMINMAX
#include <windows.h>
#include <d3d9.h>
#include <intrin.h>
#include <atomic>
#include <cstdio>
#include <cstdarg>
#include <string>
#include <algorithm>
#include "MinHook.h"
#include "camera-math.h"
#include "host-check.h"
#include "shader-inventory.h"
#include "draw-camera.h"
#include "game-capture.h"
#include "aim-input.h"
#include "engine-cull.h"
#include "reticle-math.h"
#include "native-crosshair.h"
#include "menu-mode.h"
#include "hand-link.h"
#include "trigger-fire.h"
#include "controller-move.h"
#include "controller-button.h"
#include "controller-keys.h"
#include "input-release.h"
#include <process.h>
#include <shlobj.h>
#pragma comment(lib,"shell32.lib")
#include "shot-origin.h"
#include "left-calibration.h"
#include "two-hand.h"
#include "weapon-grip-settings.h"
#include "swing-detector.h"
#include "menu-wheel.h"
#include "native-head-follow.h"
static SRWLOCK selectionLock=SRWLOCK_INIT;
static float selectedDirection[3]{},selectedOrigin[3]{},selectedDistance=0;
static float observedCameraOrigin[3]{};
static ULONGLONG observedCameraTime=0;
static ULONGLONG worldViewTime=0;
static bool nativeHeadFollowEnabled=true;
static ULONGLONG selectionTime=0;
static bool selectionValid=false,worldViewReady=false;
static D3DMATRIX reticleWorldView{},handAimBaseView{};
static bool handAimEnabled=true,handAimBaseReady=false;
static bool stickCameraEnabled=false; // Exact visual yaw also when controller weapon aiming is off.
static float lastCameraRebase[9]{1,0,0,0,1,0,0,0,1};
static std::atomic<bool> cullTest{false},cullActive{false};
static thread_local ExpandedWorldFrusta expandedWorldFrusta;
static std::atomic<unsigned long long> cullCalls{0},cullOverrides{0};
static void countDiagnostic(std::atomic<unsigned long long>& total,unsigned& pending){
 if(++pending==256){total.fetch_add(pending,std::memory_order_relaxed);pending=0;}
}
using CullFn=void(__thiscall*)(void*,void*);
static CullFn originalCull;
static void __fastcall cullProcess(void* process,void*,void* object){
 if(!cullActive.load(std::memory_order_relaxed)){originalCull(process,object);return;}
 static thread_local unsigned calls=0,overrides=0;
 countDiagnostic(cullCalls,calls);
 FirstPersonCullScope scope(process,true,cullTest.load(),expandedWorldFrusta.matches(process));
 if(scope.forcedVisible())countDiagnostic(cullOverrides,overrides);
 originalCull(process,object);
}
static std::atomic<float> cullSlope{4.0f};
static std::atomic<unsigned long long> frustumExpanded{0};
using FrustumFn=void(__thiscall*)(void*,const CullFrustum*);
static FrustumFn originalFrustum;
static void __fastcall updateFrustum(void* process,void*,const CullFrustum* input){
 expandedWorldFrusta.forget(process);
 if(!cullActive.load(std::memory_order_relaxed)){originalFrustum(process,input);return;}
 float span=input?std::fabs(input->top-input->bottom):0;
 bool worldCamera=span>1.10f&&span<1.20f;
 void* verifiedCamera=nullptr;
 if(process&&input&&input->ortho==0&&worldCamera){
  auto camera=*reinterpret_cast<unsigned char**>(static_cast<unsigned char*>(process)+0x0c);
  auto base=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
  if(camera&&*reinterpret_cast<void**>(camera)==base+0xc20c4c){
   verifiedCamera=camera;
   float position[3];memcpy(position,camera+0x8c,sizeof(position));
   if(std::isfinite(position[0])&&std::isfinite(position[1])&&std::isfinite(position[2])){
    AcquireSRWLockExclusive(&selectionLock);
    memcpy(observedCameraOrigin,position,sizeof(position));observedCameraTime=GetTickCount64();
    ReleaseSRWLockExclusive(&selectionLock);
   }
  }
 }
 CullFrustum expanded;
 // The traversal mode alone does not expand planes queried by other engine
 // visibility passes. Keep the conservative frustum active alongside it.
 // Remember its identity so expanded spans do not disable the NPC override.
 if(verifiedCamera&&input&&ExpandWorldFrustum(*input,cullSlope.load(),expanded)){
  ++frustumExpanded;originalFrustum(process,&expanded);
  expandedWorldFrusta.remember(process,verifiedCamera,expanded);
 }else originalFrustum(process,input);
}
static AimInput aimInput;
static bool aimHeld=false;
static GameCapture gameCapture;
static unsigned renderEye=0,referenceGeneration=0;
static EyeImageMeta renderMeta;
static thread_local ShaderProfileCache profileCache;
static thread_local D3DSURFACE_DESC frameBackDesc{};
static thread_local bool frameBackValid=false;
static thread_local CameraDrawCounters drawCounters;
static PoseLink poseReader;
static bool headEnabled=false,headActive=false,hasReference=false;
static SharedPose headReference;
static CameraMotion currentMotion;
static ShaderInventory inventory;
// Default observation. Holding F7 enables a bounded camera-space translation experiment.
static bool hostSupported=false;
static std::atomic<bool> shiftEnabled{false};


static std::wstring folder;
static bool smoothTurning=true;
static bool unrestrictedHead=EyeWidth>=1536;
static SRWLOCK lock=SRWLOCK_INIT;
static HANDLE file=INVALID_HANDLE_VALUE;
static std::atomic<unsigned> frame{0}, budget{0}, captures{0};
static std::atomic<unsigned long long> transformCalls{0}, constantCalls{0};
static void log(const char* fmt,...) {
 char buf[4096];va_list args;va_start(args,fmt);int n=vsnprintf(buf,sizeof(buf),fmt,args);va_end(args);
 if(n<=0)return;DWORD written;
 AcquireSRWLockExclusive(&lock);
 if(file!=INVALID_HANDLE_VALUE)WriteFile(file,buf,static_cast<DWORD>(std::min(n,4095)),&written,nullptr);
 ReleaseSRWLockExclusive(&lock);
}
static bool crosshairSupported=false;
static NativeReticleTile nativeReticle;
using SetTileFloatFn=void(__thiscall*)(void*,unsigned,float,bool);
static void updateNativeCrosshair(bool hide){
 if(!hostSupported||!crosshairSupported)return;
 __try {
  auto base=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
  auto hud=*reinterpret_cast<unsigned char**>(base+0xe3a254);
  if(hud&&*reinterpret_cast<void**>(hud)!=base+0xb99f88)hud=nullptr;
  void* tile=hud?*reinterpret_cast<void**>(hud+0x12c):nullptr;
  auto setter=reinterpret_cast<SetTileFloatFn>(base+0x74c9a0);
  unsigned effective=hud?*reinterpret_cast<unsigned*>(hud+0x18c)&0x40u:0;
  if(nativeReticle.update(tile,effective,hide,setter))
   log("NATIVE_CROSSHAIR tile=%p hide=%u engineVisibility=%u\n",tile,hide?1:0,effective);
 } __except(EXCEPTION_EXECUTE_HANDLER) {
  crosshairSupported=false;log("NATIVE_CROSSHAIR invalid HUD access; disabled\n");
 }
}
using PickFn=void*(__thiscall*)(void*,const float*,const float*,float,float*,bool*);
static PickFn originalPick;
static SRWLOCK gazeLock=SRWLOCK_INIT;
static float nativePickOrigin[3]{};static ULONGLONG nativePickTime=0;
static float gazeOrigin[3]{},gazeDirection[3]{};static ULONGLONG gazeTime=0;
static std::atomic<bool> gazeEnabled{false};
static std::atomic<unsigned> pickSamples{0};
static void* __fastcall observePick(void* self,void*,const float* origin,const float* direction,float length,float* distance,bool* result){
 void* caller=_ReturnAddress();
 float localOrigin[3],localDirection[3];
 const bool playerPick=reinterpret_cast<uintptr_t>(caller)-reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr))==0x5093fa;
 const bool finiteOrigin=origin&&std::isfinite(origin[0])&&std::isfinite(origin[1])&&std::isfinite(origin[2]);
 if(playerPick&&finiteOrigin){AcquireSRWLockExclusive(&gazeLock);memcpy(nativePickOrigin,origin,sizeof(nativePickOrigin));nativePickTime=GetTickCount64();ReleaseSRWLockExclusive(&gazeLock);}

 if(playerPick&&finiteOrigin&&gazeEnabled.load()&&length>0&&length<=150){
  AcquireSRWLockShared(&gazeLock);bool fresh=gazeTime&&GetTickCount64()-gazeTime<100;
  if(fresh){for(int i=0;i<3;i++)localOrigin[i]=origin[i]+gazeOrigin[i];memcpy(localDirection,gazeDirection,sizeof(localDirection));}
  ReleaseSRWLockShared(&gazeLock);if(fresh){origin=localOrigin;direction=localDirection;}
 }
 void* reference=originalPick(self,origin,direction,length,distance,result);
 if(reinterpret_cast<uintptr_t>(caller)-reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr))==0x5093fa){
  AcquireSRWLockExclusive(&selectionLock);
  selectionTime=GetTickCount64();selectionValid=reference&&origin&&direction&&distance&&std::isfinite(*distance)&&*distance>0&&*distance<=length&&length<=150;
    bool finiteRay=origin&&direction;
  if(finiteRay)for(int i=0;i<3;i++)finiteRay=finiteRay&&std::isfinite(origin[i])&&std::isfinite(direction[i]);
  // Preserve the current aim ray even when the short-range object pick misses.
  // Visibility still requires selectionValid; never invent a hit distance.
  if(finiteRay){memcpy(selectedOrigin,origin,sizeof(selectedOrigin));memcpy(selectedDirection,direction,sizeof(selectedDirection));}
  else {selectionValid=false;memset(selectedDirection,0,sizeof(selectedDirection));}
  if(selectionValid)selectedDistance=*distance;
  ReleaseSRWLockExclusive(&selectionLock);
 }
 unsigned n=++pickSamples;
 if(origin&&direction&&distance&&result&&(n<=24||n%120==0)){
  auto base=reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
  log("AIM_PICK n=%u callerRVA=%08lx caster=%p ref=%p flag=%u max=%.6g distance=%.6g origin=%.6g,%.6g,%.6g direction=%.6g,%.6g,%.6g\n",n,static_cast<unsigned long>(reinterpret_cast<uintptr_t>(caller)-base),self,reference,*result?1:0,length,*distance,origin[0],origin[1],origin[2],direction[0],direction[1],direction[2]);
 }
 return reference;
}
// Exact-host orientation routine: seven stack arguments, two output angles.
// Player-only correction after original; other callers remain unchanged.
using ShotOrientationFn=void(__thiscall*)(void*,void*,void*,float*,float*,const float*,unsigned,unsigned);
static ShotOrientationFn originalShotOrientation;
static std::atomic<unsigned> shotOrientationSamples{0};
static bool readShotInputs(const float* a,const float* b,float out[2]){
 __try {
  if(!a||!b)return false;out[0]=*a;out[1]=*b;
  return std::isfinite(out[0])&&std::isfinite(out[1]);
 } __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
// Candidate engine auto-aim point, observed only. Zero/nonfinite is not a hit.
static void logEngineAimPoint(void* actor,unsigned sample){
 if(!hostSupported||!actor)return;
 __try {
  auto base=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
  if(actor!=*reinterpret_cast<void**>(base+0xe3c674))return;
  auto bytes=static_cast<unsigned char*>(actor);float target[3];memcpy(target,bytes+0x8e8,sizeof(target));
  bool finite=std::isfinite(target[0])&&std::isfinite(target[1])&&std::isfinite(target[2]);
  log("ENGINE_AIM_POINT sample=%u actor=%p autoAimActor=%p finite=%u point=%.8g,%.8g,%.8g\n",sample,actor,*reinterpret_cast<void**>(bytes+0x8e4),finite?1:0,target[0],target[1],target[2]);
 } __except(EXCEPTION_EXECUTE_HANDLER){log("ENGINE_AIM_POINT unreadable\n");}
}
static SRWLOCK shotOffsetLock=SRWLOCK_INIT;
static bool shotRayReady=false;
static float shotVisualForward[3]{},shotNativeForward[3]{};
static float shotTrackedOrigin[3]{};static ULONGLONG shotOffsetTime=0;
static unsigned shotFirstPersonFrame=~0u;
static std::atomic<bool> shotOffsetEnabled{false};
using SetPositionFn=void(__thiscall*)(void*,const float*);
static SetPositionFn originalSetPosition;
static bool correctBeamOrigin(void* projectile,const float* origin,float corrected[3]){
 if(!hostSupported||!shotOffsetEnabled.load()||!projectile||!origin)return false;
 DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);if(pid!=GetCurrentProcessId())return false;
 float tracked[3];bool ready=false;ULONGLONG time=0;
 if(!TryAcquireSRWLockShared(&shotOffsetLock))return false;
 memcpy(tracked,shotTrackedOrigin,sizeof(tracked));ready=shotRayReady;time=shotOffsetTime;
 ReleaseSRWLockShared(&shotOffsetLock);
 auto now=GetTickCount64();if(!ShotSnapshotFresh(ready,now,time))return false;
 __try {
  auto base=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));auto object=static_cast<unsigned char*>(projectile);
  if(*reinterpret_cast<void**>(object)!=base+0xb8a7f4||*reinterpret_cast<void**>(object+0xf4)!=*reinterpret_cast<void**>(base+0xe3c674))return false;
  using GetNodeFn=void*(__thiscall*)(void*);
  auto getter=reinterpret_cast<GetNodeFn>((*reinterpret_cast<void***>(object))[0x1d0/4]);
  void* node=getter(projectile);
  if(!CopyTrackedShotOrigin(origin,tracked,corrected)||!MoveBeamNodeOrigin(node,origin,corrected))return false;
  static ULONGLONG lastLog=0;
  if(now-lastLog>=5000){lastLog=now;log("BEAM_FOLLOW_ORIGIN native=%.4f,%.4f,%.4f corrected=%.4f,%.4f,%.4f age=%llu\n",origin[0],origin[1],origin[2],corrected[0],corrected[1],corrected[2],now-time);}
  return true;
 } __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
static void __fastcall observeSetPosition(void* self,void*,const float* origin){
 auto caller=reinterpret_cast<uintptr_t>(_ReturnAddress())-reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
 float corrected[3];
 // Exact call in BeamProjectile::Update; all other SetPosition calls are
 // direct pass-through, including other projectile classes and NPCs.
 if(caller==0x40b3ab&&correctBeamOrigin(self,origin,corrected))origin=corrected;
 originalSetPosition(self,origin);
}
static void correctPlayerShot(uintptr_t caller,void* actor,void* projectile,float* yaw,float* pitch,const float* origin){
 if(!hostSupported||caller!=0x44db0b||!shotOffsetEnabled.load()||!projectile)return;
 DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);if(pid!=GetCurrentProcessId())return;
 float tracked[3],visualForward[3],nativeForward[3];ULONGLONG time=0;bool ready=false;
 if(!TryAcquireSRWLockShared(&shotOffsetLock))return;
 memcpy(tracked,shotTrackedOrigin,sizeof(tracked));
 memcpy(visualForward,shotVisualForward,sizeof(visualForward));memcpy(nativeForward,shotNativeForward,sizeof(nativeForward));
 time=shotOffsetTime;ready=shotRayReady;ReleaseSRWLockShared(&shotOffsetLock);
 auto now=GetTickCount64();if(!ShotSnapshotFresh(ready,now,time))return;
 __try {
  auto base=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));auto object=static_cast<unsigned char*>(projectile);
  if(actor!=*reinterpret_cast<void**>(base+0xe3c674)||origin!=reinterpret_cast<float*>(object+0x2c)||yaw!=reinterpret_cast<float*>(object+0x28)||pitch!=reinterpret_cast<float*>(object+0x20))return;
  // Validate position AND direction from one snapshot before writing either.
  // A rejected origin must never leave only the trajectory rotated.
  float corrected[2],shifted[3];
  if(!TrackedShotRay(origin,tracked,visualForward,shifted,corrected))return;
  float oldYaw=*yaw,oldPitch=*pitch,native[3];memcpy(native,origin,sizeof(native));
  memcpy(object+0x2c,shifted,sizeof(shifted));*yaw=corrected[0];*pitch=corrected[1];
  log("HAND_SHOT_TRACKED native=%.4f,%.4f,%.4f tracked=%.4f,%.4f,%.4f age=%llu\n",native[0],native[1],native[2],shifted[0],shifted[1],shifted[2],now-time);
  log("HAND_SHOT_DIRECTION mode=controller-ray before=%.5f,%.5f after=%.5f,%.5f age=%llu\n",oldYaw,oldPitch,*yaw,*pitch,now-time);
  float source[3]={std::sin(oldYaw)*std::cos(oldPitch),std::cos(oldYaw)*std::cos(oldPitch),-std::sin(oldPitch)};
  float finalDirection[3]={std::sin(*yaw)*std::cos(*pitch),std::cos(*yaw)*std::cos(*pitch),-std::sin(*pitch)};
  float nativeDot=0,visualDot=0;
  for(int i=0;i<3;i++){nativeDot+=source[i]*nativeForward[i];visualDot+=finalDirection[i]*visualForward[i];}
  log("HAND_SHOT_ALIGNMENT nativeErrorDeg=%.4f visualErrorDeg=%.4f visualForward=%.6f,%.6f,%.6f nativeForward=%.6f,%.6f,%.6f final=%.6f,%.6f,%.6f\n",std::acos(std::clamp(nativeDot,-1.f,1.f))*57.2957795f,std::acos(std::clamp(visualDot,-1.f,1.f))*57.2957795f,visualForward[0],visualForward[1],visualForward[2],nativeForward[0],nativeForward[1],nativeForward[2],finalDirection[0],finalDirection[1],finalDirection[2]);
 } __except(EXCEPTION_EXECUTE_HANDLER){log("HAND_SHOT_TRACKED rejected memory access\n");}
}
static void __fastcall observeShotOrientation(void* self,void*,void* projectile,void* node,float* angle1,float* angle2,const float* origin,unsigned a,unsigned b){
 auto caller=reinterpret_cast<uintptr_t>(_ReturnAddress())-reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
 float inputAngles[2]{};bool inputValid=readShotInputs(angle1,angle2,inputAngles);
 bool rightHeld=(GetAsyncKeyState(VK_RBUTTON)&0x8000)!=0;
 // Retain native initialization, then replace its ray with the tracked ray.
 originalShotOrientation(self,projectile,node,angle1,angle2,origin,a,b);
 correctPlayerShot(caller,self,projectile,angle1,angle2,origin);
 unsigned n=++shotOrientationSamples;
 logEngineAimPoint(self,n);
 if(n>24&&caller!=0x44db0b&&n%120!=0)return;
 __try {
  if(!angle1||!angle2||!std::isfinite(*angle1)||!std::isfinite(*angle2))return;
  float pos[3]{};bool haveOrigin=origin!=nullptr;
  if(haveOrigin)memcpy(pos,origin,sizeof(pos));
  float ray[3]{},pickOrigin[3]{},pickDistance=0;ULONGLONG age=999999;bool valid=false;
  if(TryAcquireSRWLockShared(&selectionLock)){
   memcpy(ray,selectedDirection,sizeof(ray));memcpy(pickOrigin,selectedOrigin,sizeof(pickOrigin));
   auto now=GetTickCount64();if(now>=selectionTime)age=now-selectionTime;
   valid=selectionValid;pickDistance=selectedDistance;ReleaseSRWLockShared(&selectionLock);
  }
  log("SHOT_COMPONENTS n=%u callerRVA=%08lx inputValid=%u inputAngles=%.8g,%.8g outputAngles=%.8g,%.8g rightHeld=%u pickValid=%u pickDistance=%.8g pickAge=%llu\n",n,static_cast<unsigned long>(caller),inputValid?1:0,inputAngles[0],inputAngles[1],*angle1,*angle2,rightHeld?1:0,valid?1:0,valid?pickDistance:0,age);
  log("SHOT_ORIENTATION n=%u callerRVA=%08lx object=%p node=%p angles=%.8g,%.8g hasOrigin=%u origin=%.8g,%.8g,%.8g pickValid=%u pickAge=%llu pickOrigin=%.8g,%.8g,%.8g pickDirection=%.8g,%.8g,%.8g\n",n,static_cast<unsigned long>(caller),projectile,node,*angle1,*angle2,haveOrigin?1:0,pos[0],pos[1],pos[2],valid?1:0,age,pickOrigin[0],pickOrigin[1],pickOrigin[2],ray[0],ray[1],ray[2]);
 } __except(EXCEPTION_EXECUTE_HANDLER){log("SHOT_ORIENTATION unreadable diagnostic outputs\n");}
}
static unsigned long callerRva(void* address) {
 auto base=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
 auto nt=reinterpret_cast<IMAGE_NT_HEADERS*>(base+reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
 auto p=reinterpret_cast<unsigned char*>(address);
 return (p>=base && p<base+nt->OptionalHeader.SizeOfImage)?static_cast<unsigned long>(p-base):0;
}
static bool sample() {
 unsigned n=budget.load(std::memory_order_relaxed);
 while(n && !budget.compare_exchange_weak(n,n-1,std::memory_order_relaxed)){}
 return n!=0;
}
using PresentFn=HRESULT(WINAPI*)(IDirect3DDevice9*,const RECT*,const RECT*,HWND,const RGNDATA*);
using TransformFn=HRESULT(WINAPI*)(IDirect3DDevice9*,D3DTRANSFORMSTATETYPE,const D3DMATRIX*);
using ConstantFn=HRESULT(WINAPI*)(IDirect3DDevice9*,UINT,const float*,UINT);
static PresentFn originalPresent;
static TransformFn originalTransform;
static ConstantFn originalConstants;
using DrawFn=HRESULT(WINAPI*)(IDirect3DDevice9*,D3DPRIMITIVETYPE,INT,UINT,UINT,UINT,UINT);
static DrawFn originalDraw;
using PrimitiveFn=HRESULT(WINAPI*)(IDirect3DDevice9*,D3DPRIMITIVETYPE,UINT,UINT);
using PrimitiveUPFn=HRESULT(WINAPI*)(IDirect3DDevice9*,D3DPRIMITIVETYPE,UINT,const void*,UINT);
using IndexedUPFn=HRESULT(WINAPI*)(IDirect3DDevice9*,D3DPRIMITIVETYPE,UINT,UINT,UINT,const void*,D3DFORMAT,const void*,UINT);
static PrimitiveFn originalPrimitive;
static PrimitiveUPFn originalPrimitiveUP;
static IndexedUPFn originalIndexedUP;
static unsigned readInterfaceMode();
static void inventoryDraw(IDirect3DDevice9* device,unsigned kind,unsigned primitives,INT baseVertex=0,UINT minVertex=0,UINT vertexCount=0,UINT startIndex=0) {
 if(headActive&&!worldViewReady){
  D3DMATRIX p{};
  if(SUCCEEDED(device->GetTransform(D3DTS_PROJECTION,&p))&&p._22>1.65f&&p._22<1.85f&&std::fabs(p._34-1)<0.00001f){
   IDirect3DSurface9 *target=nullptr,*back=nullptr;D3DSURFACE_DESC td{},bd{};D3DVIEWPORT9 vp{};
   bool mainView=SUCCEEDED(device->GetRenderTarget(0,&target))&&target&&SUCCEEDED(target->GetDesc(&td));
   mainView=SUCCEEDED(device->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&back))&&back&&SUCCEEDED(back->GetDesc(&bd))&&mainView;
   // The identified water-depth prepass uses the same scene camera before
   // the full-size draw. Rebase it from this frame, not the last frame's turn.
   bool depthView=currentMotion.waterDepthCorrection&&WaterDepth().contains(target);
   mainView=SUCCEEDED(device->GetViewport(&vp))&&mainView&&(depthView||(td.Width==bd.Width&&td.Height==bd.Height))&&vp.X==0&&vp.Y==0&&vp.Width==td.Width&&vp.Height==td.Height;
   if(target)target->Release();if(back)back->Release();
   if(mainView){worldViewReady=SUCCEEDED(device->GetTransform(D3DTS_VIEW,&reticleWorldView));if(worldViewReady)worldViewTime=GetTickCount64();}
   if(worldViewReady&&(handAimEnabled||stickCameraEnabled)&&!currentMotion.pipboyDistanceTest&&readInterfaceMode()==1){
    if(!handAimBaseReady){
     if(!LevelGameView(&reticleWorldView._11,&handAimBaseView._11))return;
     handAimBaseReady=true;log("HAND_AIM_CAMERA_REFERENCE captured level-world nativeForward=%.4f,%.4f,%.4f\n",reticleWorldView._13,reticleWorldView._23,reticleWorldView._33);
    }
    const float* a=&handAimBaseView._11;const float* b=&reticleWorldView._11;
    for(int row=0;row<3;row++)for(int col=0;col<3;col++){
     float sum=0;for(int k=0;k<3;k++)sum+=a[k*4+row]*b[k*4+col];
     currentMotion.cameraRebase[row*3+col]=sum;
    }
    memcpy(lastCameraRebase,currentMotion.cameraRebase,sizeof(lastCameraRebase));currentMotion.independentAim=true;
    float tracked[3]{},localGrip[3];
    for(int i=0;i<3;i++)localGrip[i]=currentMotion.handOffset[i]+currentMotion.handPivot[i];
    float nativeCamera[3];auto cameraNow=GetTickCount64();
    AcquireSRWLockShared(&selectionLock);bool cameraFresh=observedCameraTime&&cameraNow>=observedCameraTime&&cameraNow-observedCameraTime<100;
    memcpy(nativeCamera,observedCameraOrigin,sizeof(nativeCamera));ReleaseSRWLockShared(&selectionLock);
    // Fail closed when the actual render pivot is unavailable. A pick/raycast
    // start can be displaced from the camera and creates a parallel muzzle error.
    static ULONGLONG muzzlePivotLog=0;
    if(cameraNow-muzzlePivotLog>=5000){muzzlePivotLog=cameraNow;log("SHOT_RENDER_PIVOT fresh=%u camera=%.3f,%.3f,%.3f\n",cameraFresh?1u:0u,nativeCamera[0],nativeCamera[1],nativeCamera[2]);}
    bool trackedReady=currentMotion.directHand&&cameraFresh&&TrackedShotOrigin(nativeCamera,a,localGrip,tracked);
    AcquireSRWLockExclusive(&shotOffsetLock);shotRayReady=trackedReady;memcpy(shotTrackedOrigin,tracked,sizeof(tracked));
    for(int row=0;row<3;row++){shotVisualForward[row]=0;for(int k=0;k<3;k++)shotVisualForward[row]+=a[row*4+k]*currentMotion.handMatrix[k*3+2];shotNativeForward[row]=b[row*4+2];}
    shotOffsetTime=GetTickCount64();ReleaseSRWLockExclusive(&shotOffsetLock);
   }
   if(worldViewReady&&gazeEnabled.load()){
    float origin[3],direction[3];
    const float* reference=currentMotion.independentAim?&handAimBaseView._11:&reticleWorldView._11;
    // The renderer uses camera-relative world coordinates. Publish only the
    // physical offset; observePick adds it to the current absolute engine origin.
    float rotationView[16];memcpy(rotationView,&reticleWorldView._11,sizeof(rotationView));rotationView[12]=rotationView[13]=rotationView[14]=0;
    if(GazeRay(reference,rotationView,currentMotion,origin,direction)){
     AcquireSRWLockExclusive(&gazeLock);memcpy(gazeOrigin,origin,sizeof(origin));memcpy(gazeDirection,direction,sizeof(direction));gazeTime=GetTickCount64();ReleaseSRWLockExclusive(&gazeLock);
    }
   }
  }
 }
 // First-person orientation is diagnostic only. Never let its animated
 // camera, native sway or model calibration change the controller shot ray.
 if(headActive&&worldViewReady&&handAimBaseReady&&currentMotion.directHand&&!currentMotion.pipboyDistanceTest&&shotFirstPersonFrame!=frame.load()){
  D3DMATRIX p{},v{};
  if(SUCCEEDED(device->GetTransform(D3DTS_PROJECTION,&p))&&p._22>2.5f&&p._22<2.7f&&std::fabs(p._34-1)<.00001f&&SUCCEEDED(device->GetTransform(D3DTS_VIEW,&v))){
   auto now=GetTickCount64();
   AcquireSRWLockExclusive(&shotOffsetLock);
   if(ShotSnapshotFresh(shotRayReady,now,shotOffsetTime)){
    for(int row=0;row<3;row++)shotNativeForward[row]=(&v._11)[row*4+2];
   }
   ReleaseSRWLockExclusive(&shotOffsetLock);shotFirstPersonFrame=frame.load();
  }
 }
 int result=inventory.sample(device,frame.load(),kind,primitives,baseVertex,minVertex,vertexCount,startIndex);
 if(result)log("INVENTORY capture=%u samples=%u kind=%u result=%d\n",inventory.id(),inventory.count(),kind,result);
}
static HRESULT WINAPI primitive(IDirect3DDevice9* device,D3DPRIMITIVETYPE type,UINT start,UINT count) {
 inventoryDraw(device,81,count);DrawCameraScope scope(device,originalConstants,profileCache,drawCounters,hostSupported && !currentMotion.pipboyDistanceTest && (shiftEnabled.load()||headActive),currentMotion,headActive,frameBackValid?&frameBackDesc:nullptr);if(scope.suppressed())return D3D_OK;return originalPrimitive(device,type,start,count);
}
static HRESULT WINAPI primitiveUP(IDirect3DDevice9* device,D3DPRIMITIVETYPE type,UINT count,const void* data,UINT stride) {
 inventoryDraw(device,83,count);DrawCameraScope scope(device,originalConstants,profileCache,drawCounters,hostSupported && !currentMotion.pipboyDistanceTest && (shiftEnabled.load()||headActive),currentMotion,headActive,frameBackValid?&frameBackDesc:nullptr);if(scope.suppressed())return D3D_OK;return originalPrimitiveUP(device,type,count,data,stride);
}
static HRESULT WINAPI indexedUP(IDirect3DDevice9* device,D3DPRIMITIVETYPE type,UINT min,UINT vertices,UINT count,const void* indices,D3DFORMAT format,const void* data,UINT stride) {
 inventoryDraw(device,84,count);DrawCameraScope scope(device,originalConstants,profileCache,drawCounters,hostSupported && !currentMotion.pipboyDistanceTest && (shiftEnabled.load()||headActive),currentMotion,headActive,frameBackValid?&frameBackDesc:nullptr);if(scope.suppressed())return D3D_OK;return originalIndexedUP(device,type,min,vertices,count,indices,format,data,stride);
}
static HRESULT WINAPI draw(IDirect3DDevice9* device,D3DPRIMITIVETYPE type,INT base,UINT min,UINT vertices,UINT start,UINT primitives) {
 inventoryDraw(device,82,primitives,base,min,vertices,start);
 DrawCameraScope scope(device,originalConstants,profileCache,drawCounters,hostSupported && !currentMotion.pipboyDistanceTest && (shiftEnabled.load()||headActive),currentMotion,headActive,frameBackValid?&frameBackDesc:nullptr);
 if(scope.suppressed())return D3D_OK;
 return originalDraw(device,type,base,min,vertices,start,primitives);
}
static void values(const char* kind,IDirect3DDevice9* device,void* caller,UINT reg,UINT count,const float* data) {
 if(!data || !count || !sample())return;
 // Keep one complete upload, bounded by the D3D9 VS register limit.
 unsigned n=std::min(count,256u)*4;
 char buf[16384];int pos=snprintf(buf,sizeof(buf),"%s frame=%u device=%p callerRVA=%08lx register=%u count=%u data=",kind,frame.load(),device,callerRva(caller),reg,count);
 for(unsigned i=0;i<n && pos>0 && pos<static_cast<int>(sizeof(buf))-40;i++)pos+=snprintf(buf+pos,sizeof(buf)-pos,"%.7g,",data[i]);
 // One write, serialized with the frame markers.
 if(pos>0) {
  buf[std::min(pos,static_cast<int>(sizeof(buf))-2)]='\n';
  DWORD bytes=static_cast<DWORD>(std::min(pos+1,static_cast<int>(sizeof(buf))-1)),written;
  AcquireSRWLockExclusive(&lock);if(file!=INVALID_HANDLE_VALUE)WriteFile(file,buf,bytes,&written,nullptr);ReleaseSRWLockExclusive(&lock);
 }
}
static HRESULT WINAPI transform(IDirect3DDevice9* device,D3DTRANSFORMSTATETYPE type,const D3DMATRIX* matrix) {
 if(!headActive&&!shiftEnabled.load(std::memory_order_relaxed)&&!budget.load(std::memory_order_relaxed))return originalTransform(device,type,matrix);
 static thread_local unsigned pending=0;countDiagnostic(transformCalls,pending);
 if(type==D3DTS_VIEW || type==D3DTS_PROJECTION) values("TRANSFORM",device,_ReturnAddress(),static_cast<UINT>(type),4,matrix?&matrix->_11:nullptr);
 return originalTransform(device,type,matrix);
}
static HRESULT WINAPI constants(IDirect3DDevice9* device,UINT reg,const float* data,UINT count) {
 if(!headActive&&!shiftEnabled.load(std::memory_order_relaxed)&&!budget.load(std::memory_order_relaxed))return originalConstants(device,reg,data,count);
 static thread_local unsigned pending=0;countDiagnostic(constantCalls,pending);
 if(reg<256 && count<=256-reg)values("VS_CONSTANTS",device,_ReturnAddress(),reg,count,data);
 return originalConstants(device,reg,data,count);
}
static ControllerKeys controllerKeys;
static SRWLOCK inputLock=SRWLOCK_INIT;
static InputRelease inputRelease;
static std::atomic<unsigned> emergencyReleases{0};
static bool rawControllerInput(unsigned key,bool down){
 INPUT input{};
 if(key==256){input.type=INPUT_MOUSE;input.mi.dwFlags=down?MOUSEEVENTF_LEFTDOWN:MOUSEEVENTF_LEFTUP;}
 else {input.type=INPUT_KEYBOARD;input.ki.wScan=static_cast<WORD>(key&127);input.ki.dwFlags=KEYEVENTF_SCANCODE|((key&128)?KEYEVENTF_EXTENDEDKEY:0)|(down?0:KEYEVENTF_KEYUP);}
 return SendInput(1,&input,sizeof(input))==1;
}
static bool guardedControllerInput(unsigned key,bool down){
 AcquireSRWLockExclusive(&inputLock);bool sent=inputRelease.send(key,down,GetTickCount64(),rawControllerInput);ReleaseSRWLockExclusive(&inputLock);return sent;
}
static bool emitControllerKey(ScanBinding key,bool down){return guardedControllerInput(key.scan|(key.extended?128u:0u),down);}
static unsigned __stdcall inputReleaseWorker(void*){
 HandLink reader;ULONGLONG lastAvailable=0;
 for(;;){
  Sleep(20);auto now=GetTickCount64();DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);
  SharedHands hands{};bool fresh=reader.reader()&&reader.read(hands);
  if(fresh&&(hands.hands[0].stickValid||hands.hands[1].valid))lastAvailable=now;
  bool available=pid==GetCurrentProcessId()&&lastAvailable&&now>=lastAvailable&&now-lastAvailable<100;
  AcquireSRWLockExclusive(&inputLock);unsigned n=inputRelease.poll(now,available,rawControllerInput);ReleaseSRWLockExclusive(&inputLock);
  if(n)emergencyReleases.fetch_add(n);
 }
}
static bool startInputReleaseWorker(){
 HMODULE pinned=nullptr;
 if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,reinterpret_cast<LPCWSTR>(&inputReleaseWorker),&pinned))return false;
 auto handle=reinterpret_cast<HANDLE>(_beginthreadex(nullptr,0,inputReleaseWorker,nullptr,0,nullptr));
 if(!handle)return false;CloseHandle(handle);return true; // Pinned for process lifetime, like the D3D hooks.
}
static void loadControllerKeys(){
 wchar_t documents[MAX_PATH]{};
 if(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_PERSONAL,nullptr,SHGFP_TYPE_CURRENT,documents))){
  std::wstring prefs=std::wstring(documents)+L"\\My Games\\Fallout3\\FalloutPrefs.ini";
  controllerKeys.load(prefs.c_str());
  log("CONTROLLER_KEYS preferencesFound=%u loaded-at-startup\n",GetFileAttributesW(prefs.c_str())!=INVALID_FILE_ATTRIBUTES?1:0);
 }else log("CONTROLLER_KEYS documents-unavailable using-defaults\n");
 for(unsigned i=0;i<9;i++)log("CONTROLLER_KEY action=%u scan=%u extended=%u enabled=%u\n",i,controllerKeys.bindings[i].scan,controllerKeys.bindings[i].extended?1:0,controllerKeys.bindings[i].scan?1:0);
}
static ControllerButton controllerButtons[5];
static ControllerButton menuButtons[6];
static ControllerButton pauseButton;
static ControllerButton mapZoomButtons[2];
static bool sendMapZoom(unsigned i,bool down){bool sent=controllerKeys.send(19+i,down,emitControllerKey);if(down||!sent)log("MAP_ZOOM direction=%s down=%u sent=%u\n",i?"out":"in",down?1:0,sent?1:0);return sent;}
static bool sendPause(bool down){bool sent=controllerKeys.send(18,down,emitControllerKey);log("CONTROLLER_PAUSE %s sent=%u\n",down?"DOWN":"UP",sent?1:0);return sent;}
static ControllerButton pipboyPageButton;
static unsigned pipboyPage=1,pipboyPageAction=16;
static bool sendPipboyPage(bool down){
 if(down)pipboyPageAction=15+(pipboyPage+1)%3;
 bool sent=controllerKeys.send(pipboyPageAction,down,emitControllerKey);
 if(sent&&down){pipboyPage=pipboyPageAction-15;log("PIPBOY_PAGE page=%u sent=1\n",pipboyPage);}
 return sent;
}
static unsigned currentItemMenu=0;
static bool menuModifier=false;static bool menuShiftOwners[6]{};
static void logMenuContext();
static MenuStickGesture menuGesture;
static bool sendMenuButton(unsigned button,bool down){
 if(button>=6)return false;
 static unsigned pressedAction[6]={9,10,11,12,13,2};
 // Latch on key-down so a menu transition cannot release a different key.
 unsigned action=pressedAction[button];
 if(down)action=MenuKeyAction(button,currentItemMenu);
 if(down&&button>=3&&button<=4&&menuModifier){if(!controllerKeys.send(14,true,emitControllerKey))return false;menuShiftOwners[button]=true;}
 bool sent=controllerKeys.send(action,down,emitControllerKey);
 if(!sent&&down&&menuShiftOwners[button]){if(controllerKeys.send(14,false,emitControllerKey))menuShiftOwners[button]=false;}
 if(!down&&sent&&menuShiftOwners[button]){menuShiftOwners[button]=false;if(!controllerKeys.send(14,false,emitControllerKey)){menuShiftOwners[button]=true;return false;}}
 if(sent&&down)pressedAction[button]=action;
 if(sent&&down)logMenuContext();
 log("CONTROLLER_MENU action=%u keyAction=%u itemMenu=%u %s sent=%u\n",button,action,currentItemMenu,down?"DOWN":"UP",sent?1:0);return sent;
}
static bool sendControllerButton(unsigned button,bool down){
 unsigned action=button>=3?button+4:button; if(button>=5||!controllerKeys.bindings[action].scan)return false;
 bool sent=controllerKeys.send(action,down,emitControllerKey);
 log("CONTROLLER_BUTTON action=%u %s sent=%u\n",button,down?"DOWN":"UP",sent?1:0);return sent;
}
static ControllerMove controllerMove;
static bool sendControllerMove(int direction,bool down){
 if(direction<0||direction>3||!controllerKeys.bindings[static_cast<unsigned>(direction)+3].scan)return false;
 bool sent=controllerKeys.send(static_cast<unsigned>(direction)+3,down,emitControllerKey);
 log("CONTROLLER_MOVE key=%d %s sent=%u\n",direction,down?"DOWN":"UP",sent?1:0);return sent;
}
static TriggerFire controllerFire;
static TriggerFire lockpickTorque;
static bool sendLockpickTorque(bool down){
 bool sent=controllerKeys.send(3,down,emitControllerKey);
 log("LOCKPICK_TORQUE %s sent=%u\n",down?"DOWN":"UP",sent?1u:0u);return sent;
}
static bool sendControllerFire(bool down){
 bool sent=guardedControllerInput(256,down);
 log("CONTROLLER_FIRE %s sent=%u\n",down?"DOWN":"UP",sent?1:0);return sent;
}
static void releaseControllerStates(){
 auto now=GetTickCount64();
 controllerFire.update(false,0,sendControllerFire);controllerMove.update(false,0,0,sendControllerMove);
 lockpickTorque.update(false,0,sendLockpickTorque);
 pauseButton.update(false,false,now,sendPause);
 for(unsigned i=0;i<2;i++)mapZoomButtons[i].update(false,false,now,[i](bool down){return sendMapZoom(i,down);});
 for(unsigned i=0;i<5;i++)controllerButtons[i].update(false,false,now,[i](bool down){return sendControllerButton(i,down);});
 pipboyPageButton.update(false,false,now,sendPipboyPage);menuGesture.update(false,0,0);
 for(unsigned i=0;i<6;i++)menuButtons[i].update(false,false,now,[i](bool down){return sendMenuButton(i,down);});
}
// TESObjectREFR rotation.z at +0x28; same exact supported executable as
// projectile/pick hooks. Read actor yaw, never the pitched render camera.
static bool readPlayerYaw(float& yaw){
 if(!hostSupported)return false;
 __try {
  auto base=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
  auto player=*reinterpret_cast<unsigned char**>(base+0xe3c674);
  if(!player)return false;memcpy(&yaw,player+0x28,sizeof(yaw));
  return std::isfinite(yaw)&&std::fabs(yaw)<10000;
 } __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
static unsigned readInterfaceMode(){
 if(!hostSupported)return 0;
 __try {
  auto base=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
  if(!MenuModeSignature(base+0x50cb43,reinterpret_cast<uintptr_t>(base)))return 0;
  auto manager=*reinterpret_cast<unsigned char**>(base+0xe39ca4);
  return manager?*reinterpret_cast<unsigned*>(manager+0x0c):0;
 } __except(EXCEPTION_EXECUTE_HANDLER){return 0;}
}
static unsigned readItemMenu(){
 if(!hostSupported)return 0;
 __try {
  auto base=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
  if(!MenuModeSignature(base+0x50cb43,reinterpret_cast<uintptr_t>(base)))return 0;
  auto manager=*reinterpret_cast<unsigned char**>(base+0xe39ca4);
  if(!manager||*reinterpret_cast<unsigned*>(manager+0x0c)!=2)return 0;
  unsigned stack[10];memcpy(stack,manager+0x114,sizeof(stack));
  unsigned identified=IdentifyItemMenu(stack);if(identified)return identified;
  bool hasPipboy=*reinterpret_cast<void**>(manager+0x174)!=nullptr;
  return CapturedPipboyInventory(stack,hasPipboy,*reinterpret_cast<unsigned*>(manager+0x4bc))?1002u:0u;
 } __except(EXCEPTION_EXECUTE_HANDLER){return 0;}
}
static bool readPipboyOpen(){
 if(!hostSupported)return false;
 __try {
  auto base=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
  if(!MenuModeSignature(base+0x50cb43,reinterpret_cast<uintptr_t>(base)))return false;
  auto manager=*reinterpret_cast<unsigned char**>(base+0xe39ca4);
  if(!manager||*reinterpret_cast<unsigned*>(manager+0xc)!=2||!*reinterpret_cast<void**>(manager+0x174))return false;
  unsigned stack[10];memcpy(stack,manager+0x114,sizeof(stack));
  if(stack[0]!=1)return false;for(unsigned i=1;i<10;i++)if(stack[i])return false;return true;
 } __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
static void logMenuContext(){
 if(!hostSupported)return;
 __try {
  auto base=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
  if(!MenuModeSignature(base+0x50cb43,reinterpret_cast<uintptr_t>(base)))return;
  auto manager=*reinterpret_cast<unsigned char**>(base+0xe39ca4);if(!manager)return;
  unsigned s[10];memcpy(s,manager+0x114,sizeof(s));
  log("MENU_CONTEXT mode=%u stack=%u,%u,%u,%u,%u,%u,%u,%u,%u,%u activeTile=%p pipboy=%p pipboyMode=%u\n",*reinterpret_cast<unsigned*>(manager+0xc),s[0],s[1],s[2],s[3],s[4],s[5],s[6],s[7],s[8],s[9],*reinterpret_cast<void**>(manager+0xcc),*reinterpret_cast<void**>(manager+0x174),*reinterpret_cast<unsigned*>(manager+0x4bc));
 } __except(EXCEPTION_EXECUTE_HANDLER){log("MENU_CONTEXT unreadable\n");}
}
static HRESULT WINAPI present(IDirect3DDevice9* device,const RECT* a,const RECT* b,HWND window,const RGNDATA* region) {
 unsigned f=++frame;
 static bool handSettingsLoaded=false;static float handOutward=1.4f,handForward=1.4f;
 if(!handSettingsLoaded){auto path=folder+L"Fallout3VR-settings.ini";int cm=static_cast<int>(GetPrivateProfileIntW(L"Hands",L"OutwardCm",2,path.c_str()));handOutward=std::clamp(cm,0,5)*.7f;handForward=std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Hands",L"RightForwardCm",2,path.c_str())),0,5)*.7f;handSettingsLoaded=true;}
 PipboyCache().beginFrame();WaterDepth().beginFrame();
 IDirect3DSurface9* backInfo=nullptr;frameBackValid=false;
 if(hostSupported&&SUCCEEDED(device->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&backInfo))&&backInfo){frameBackValid=SUCCEEDED(backInfo->GetDesc(&frameBackDesc));backInfo->Release();}
 unsigned completedCapture=inventory.finish(f);
 if(completedCapture)log("INVENTORY_END capture=%u samples=%u diagnostic-references-released\n",inventory.id(),completedCapture);
 // Present-to-Present intervals include game rendering, waits and F8 disk writes.
 // They are not GPU timings or headset refresh rates.
 static LARGE_INTEGER frequency{},previous{};
 static double totalMs=0,maxMs=0;static unsigned intervals=0;
 LARGE_INTEGER pacingNow{};QueryPerformanceCounter(&pacingNow);
 if(!frequency.QuadPart)QueryPerformanceFrequency(&frequency);
 if(previous.QuadPart&&frequency.QuadPart){
  double ms=1000.0*static_cast<double>(pacingNow.QuadPart-previous.QuadPart)/static_cast<double>(frequency.QuadPart);
  if(ms>=0){totalMs+=ms;maxMs=std::max(maxMs,ms);++intervals;}
  if(intervals>=120){log("FRAME_PACING intervals=%u avgMs=%.3f maxMs=%.3f tracking=%u capture=%u\n",intervals,totalMs/intervals,maxMs,headActive?1:0,inventory.id());totalMs=maxMs=0;intervals=0;}
 }
 previous=pacingNow;
 static HandLink handsReader;
 if(f%120==0){SharedHands hands;bool fresh=handsReader.reader()&&handsReader.read(hands);
  log("GAME_HANDS fresh=%u left=%u right=%u triggers=%.3f,%.3f\n",fresh?1:0,fresh?hands.hands[0].valid:0,fresh?hands.hands[1].valid:0,fresh?hands.hands[0].trigger:0,fresh?hands.hands[1].trigger:0);
 }
 if(hostSupported&&headActive&&f%120==0){
  auto base=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
  logEngineAimPoint(*reinterpret_cast<void**>(base+0xe3c674),0);
 }
 if(headActive&&currentMotion.eyeProjection){
  float markerUV[2];bool marker=false;
  if(worldViewReady&&!handAimEnabled&&TryAcquireSRWLockShared(&selectionLock)){
   ULONGLONG now=GetTickCount64();
   if(selectionValid&&now>=selectionTime&&now-selectionTime<100){
    float delta[3]{};bool freshCamera=observedCameraTime&&now>=observedCameraTime&&now-observedCameraTime<30;
    if(freshCamera)for(int i=0;i<3;i++)delta[i]=selectedOrigin[i]-observedCameraOrigin[i];
    marker=ProjectSelectedRay(selectedDirection,selectedDistance,&reticleWorldView._11,currentMotion,markerUV,freshCamera?delta:nullptr);
   }
   if(f%120==0&&selectionValid)log("RETICLE_ORIGINS ageCamera=%llu agePick=%llu camera=%.6f,%.6f,%.6f pick=%.6f,%.6f,%.6f delta=%.6f,%.6f,%.6f\n",observedCameraTime?now-observedCameraTime:999999,now-selectionTime,observedCameraOrigin[0],observedCameraOrigin[1],observedCameraOrigin[2],selectedOrigin[0],selectedOrigin[1],selectedOrigin[2],selectedOrigin[0]-observedCameraOrigin[0],selectedOrigin[1]-observedCameraOrigin[1],selectedOrigin[2]-observedCameraOrigin[2]);
   ReleaseSRWLockShared(&selectionLock);
  }
  if(f%120==0)log("SELECTION_MARKER eye=%u visible=%u worldView=%u\n",renderEye,marker?1:0,worldViewReady?1:0);
  if constexpr(EyeWidth==2160){if(f<=60)log("CAPTURE_BEGIN frame=%u eye=%u deferred=1\n",f,renderEye);}
  HRESULT imageResult=gameCapture.capture(device,renderEye,renderMeta,marker&&!currentMotion.pipboyDistanceTest?markerUV:nullptr,currentMotion.pipboyDistanceTest,EyeWidth==2160);
  if(f%120==0)log("CAPTURE_QUEUE deferredPolls=%llu asynchronous=%u\n",gameCapture.metrics.deferred,EyeWidth==2160?1u:0u);
  if(f%120==0&&gameCapture.metrics.frames){const auto& m=gameCapture.metrics;double count=static_cast<double>(m.frames);log("CAPTURE_RESOLUTION source=%ux%u transport=%ux%u msaa=%u downscaled=%u upscaled=%u\n",m.sourceWidth,m.sourceHeight,EyeWidth,EyeHeight,m.sourceMSAA,(m.sourceWidth>EyeWidth||m.sourceHeight>EyeHeight)?1u:0u,(m.sourceWidth<EyeWidth||m.sourceHeight<EyeHeight)?1u:0u);log("CAPTURE_PERF size=%ux%u frames=%llu dropped=%llu resolveAllocations=%llu avgCopyMs=%.3f avgReadbackMs=%.3f avgPublishMs=%.3f\n",EyeWidth,EyeHeight,m.frames,m.dropped,m.resolveAllocations,m.copyMs/count,m.readbackMs/count,m.publishMs/count);}
  if(f<=60||f%120==0||FAILED(imageResult)&&imageResult!=E_PENDING)log("GAME_IMAGE eye=%u result=%08lx poseSequence=%lu generation=%lu\n",renderEye,imageResult,renderMeta.poseSequence,renderMeta.generation);
 }else gameCapture.invalidate();
 worldViewReady=false;
 DWORD foregroundPid=0;GetWindowThreadProcessId(GetForegroundWindow(),&foregroundPid);
 bool foreground=foregroundPid==GetCurrentProcessId();
 bool shift=hostSupported && foreground && (GetAsyncKeyState(VK_F7)&0x8000)!=0;
 if(shiftEnabled.exchange(shift)!=shift){log("CAMERA_SHIFT %s frame=%u shiftedDraws=%llu\n",shift?"ON +50 game units":"OFF",f,(drawCounters.changed[0]+drawCounters.changed[1]+drawCounters.changed[2]));log("DRAW_SHIFT c0=%llu c1=%llu c9=%llu targetRejected=%llu unknownShader=%llu matrixRejected=%llu errors=%llu\n",drawCounters.changed[0],drawCounters.changed[1],drawCounters.changed[2],drawCounters.targetRejected,drawCounters.unknown,drawCounters.matrixRejected,drawCounters.errors);if(!shift)profileCache.clear();}
 static bool f6Held=false,f10Held=false,wasTracking=false;
 bool f6=foreground&&(GetAsyncKeyState(VK_F6)&0x8000)!=0;
 SharedHands fireHands{};bool freshHands=handsReader.reader()&&handsReader.read(fireHands);
 static RecenterGesture recenterGesture;
 bool bothGrips=freshHands&&(fireHands.hands[0].buttonsActive&fireHands.hands[0].buttons&4)&&(fireHands.hands[1].buttonsActive&fireHands.hands[1].buttons&4);
 bool recenterHands=recenterGesture.update(foreground&&headEnabled&&freshHands&&readInterfaceMode()==1,bothGrips,GetTickCount64());
 bool f10=foreground&&(GetAsyncKeyState(VK_F10)&0x8000)!=0;
 if(f6&&!f6Held){handAimBaseReady=false;headEnabled=!headEnabled;hasReference=false;log("HEAD_MODE %s\n",headEnabled?"ON":"OFF");}
 if((f10&&!f10Held)||recenterHands){hasReference=false;handAimBaseReady=false;log("HEAD_RECENTER requested\n");}
 f6Held=f6;f10Held=f10;
 bool aimRequested=foreground&&hostSupported&&headEnabled&&!shift&&(GetAsyncKeyState(VK_F4)&0x8000)!=0
  &&!(GetAsyncKeyState(VK_ESCAPE)&0x8000)&&!(GetAsyncKeyState(VK_TAB)&0x8000);
 if(aimRequested!=aimHeld){aimHeld=aimRequested;aimInput.reset();hasReference=false;log("AIM_INPUT %s gain=500 provisional\n",aimHeld?"ON":"OFF");}
 float physicalHead[3]{},followRotation[4]={0,0,0,1};
 headActive=false;currentMotion=CameraMotion{};
 if(headEnabled&&hostSupported&&foreground&&!shift){
  SharedPose pose;
  if(poseReader.reader()&&poseReader.read(pose)&&(hasReference||LevelHeadReference(pose,headReference))){
   memcpy(physicalHead,pose.position,sizeof(physicalHead));
   if(!hasReference){
    hasReference=true;++referenceGeneration;log("HEAD_REFERENCE level-yaw sequence=%lu\n",pose.sequence);
   }
   currentMotion=RelativeHead(headReference,pose,unrestrictedHead);headActive=true;
   // Engine direction follows the centre head pose, never alternating eye
   // orientations (which may differ on a canted-display headset).
   memcpy(followRotation,currentMotion.rotation,sizeof(followRotation));
   if(pose.reserved&1){
    // Conservative angular margin for the bounded render-only rotation,
    // plus provisional translation margin at the smallest observed near plane.
    float largest=0;
    for(const auto& eye:pose.eyes){float horizontal=std::max(std::fabs(eye.fov[0]),std::fabs(eye.fov[1]));float vertical=std::max(std::fabs(eye.fov[2]),std::fabs(eye.fov[3]));largest=std::max(largest,std::atan(std::hypot(std::tan(horizontal),std::tan(vertical))));}
    float envelope=std::min(largest+0.349066f,1.48f);
    cullSlope.store(std::min(19.0f,std::tan(envelope)+5.0f));
    renderEye=f%2;
    SharedPose eyePose=pose;memcpy(eyePose.position,pose.eyes[renderEye].position,sizeof(eyePose.position));memcpy(eyePose.orientation,pose.eyes[renderEye].orientation,sizeof(eyePose.orientation));
    currentMotion=RelativeHead(headReference,eyePose,unrestrictedHead);currentMotion.eyeProjection=true;
    memcpy(currentMotion.fov,pose.eyes[renderEye].fov,sizeof(currentMotion.fov));
    float delta[4]={eyePose.position[0]-pose.position[0],eyePose.position[1]-pose.position[1],eyePose.position[2]-pose.position[2],0};
    float inverse[4]={-pose.orientation[0],-pose.orientation[1],-pose.orientation[2],pose.orientation[3]},temp[4],local[4];
    QuatMultiply(inverse,delta,temp);QuatMultiply(temp,pose.orientation,local);
    for(int i=0;i<3;i++)currentMotion.eyeOffset[i]=local[i]*70*(i==2?-1:1);
    renderMeta.view=EffectiveView(headReference,currentMotion);renderMeta.poseSequence=pose.sequence;renderMeta.generation=referenceGeneration;
   }
   if(aimHeld&&currentMotion.eyeProjection){
    LONG dx=0,dy=0;
    if(aimInput.step(pose,GetTickCount64(),dx,dy)){
     INPUT input{};input.type=INPUT_MOUSE;input.mi.dx=dx;input.mi.dy=dy;input.mi.dwFlags=MOUSEEVENTF_MOVE;
     static unsigned aimAttempts=0;
     ++aimAttempts;
     if(aimAttempts<=8)log("AIM_SEND_BEGIN attempt=%u dx=%ld dy=%ld\n",aimAttempts,dx,dy);
     UINT sent=SendInput(1,&input,sizeof(input));
     if(aimAttempts<=8)log("AIM_SEND_END attempt=%u sent=%u\n",aimAttempts,sent);
     if(f%30==0||sent!=1)log("AIM_MOUSE dx=%ld dy=%ld sent=%u\n",dx,dy,sent);
    }
    // Engine mouse-look owns rotation in this opt-in test. Rotate translation
    // into current head space before removing the extra shader rotation.
    float q[4];memcpy(q,currentMotion.rotation,sizeof(q));
    float inverse[4]={-q[0],-q[1],-q[2],q[3]},v[4]={currentMotion.translation[0],currentMotion.translation[1],currentMotion.translation[2],0},temp[4],local[4];
    QuatMultiply(inverse,v,temp);QuatMultiply(temp,q,local);
    for(int i=0;i<3;i++)currentMotion.translation[i]=local[i];
    currentMotion.rotation[0]=currentMotion.rotation[1]=currentMotion.rotation[2]=0;currentMotion.rotation[3]=1;
   }else aimInput.reset();
   if(f%120==0)log("HEAD_POSE units=%.3f,%.3f,%.3f quaternion=%.4f,%.4f,%.4f,%.4f\n",currentMotion.translation[0],currentMotion.translation[1],currentMotion.translation[2],currentMotion.rotation[0],currentMotion.rotation[1],currentMotion.rotation[2],currentMotion.rotation[3]);
  }
 }
 if((handAimEnabled||stickCameraEnabled)&&handAimBaseReady){memcpy(currentMotion.cameraRebase,lastCameraRebase,sizeof(lastCameraRebase));currentMotion.independentAim=true;}
 static bool panelRequested=false,panelKeyWasDown=false;
 static unsigned previousMode=~0u;
 static bool prologueCompat=[](){wchar_t v[8]{};GetEnvironmentVariableW(L"FALLOUT3VR_PROLOGUE",v,8);return v[0]==L'1';}();
 static bool prologueKeyHeld=false;
 bool prologueKey=foreground&&(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState(VK_MENU)&0x8000)&&(GetAsyncKeyState('P')&0x8000);
 if(prologueKey&&!prologueKeyHeld){prologueCompat=!prologueCompat;handAimBaseReady=false;++referenceGeneration;log("PROLOGUE_COMPAT %u native panel and native stick aim\n",prologueCompat?1:0);}
 prologueKeyHeld=prologueKey;
 unsigned interfaceMode=readInterfaceMode();
 unsigned itemMenu=readItemMenu();
 if(itemMenu!=currentItemMenu){log("ITEM_MENU id=%u previous=%u\n",itemMenu,currentItemMenu);currentItemMenu=itemMenu;}
 if(interfaceMode!=previousMode){if(!nativeHeadFollowEnabled)handAimBaseReady=false;
  log("MENU_AUTO mode=%u previous=%u\n",interfaceMode,previousMode);
  if(interfaceMode==1||PanelInterfaceMode(interfaceMode))panelRequested=PanelInterfaceMode(interfaceMode);
  previousMode=interfaceMode;
 }
 bool panelKeyDown=(GetAsyncKeyState(VK_CONTROL)&0x8000)!=0&&(GetAsyncKeyState('M')&0x8000)!=0;
 if(foreground&&panelKeyDown&&!panelKeyWasDown){panelRequested=!panelRequested;log("MENU_PANEL_REQUEST %s tracking=%u\n",panelRequested?"ON":"OFF",headActive?1:0);}
 panelKeyWasDown=panelKeyDown;
 currentMotion.pipboyDistanceTest=headActive&&foreground&&(panelRequested||prologueCompat);
 static bool wristCorrection=true,wristHeld=false;
 bool wristKey=foreground&&(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState(VK_MENU)&0x8000)&&(GetAsyncKeyState('O')&0x8000);
 if(wristKey&&!wristHeld){wristCorrection=!wristCorrection;log("RIGHT_WRIST_CORRECTION %s\n",wristCorrection?"ON":"OFF");}
 wristHeld=wristKey;currentMotion.rightWristCorrection=wristCorrection;
 static bool stableWaterStencil=true,stencilKeyHeld=false,stencilLoaded=false;
 if(!stencilLoaded){stableWaterStencil=GetPrivateProfileIntW(L"VR",L"StableWaterStencil",1,(folder+L"Fallout3VR-settings.ini").c_str())!=0;stencilLoaded=true;}
 bool stencilKey=foreground&&(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState(VK_SHIFT)&0x8000)&&!(GetAsyncKeyState(VK_MENU)&0x8000)&&(GetAsyncKeyState('W')&0x8000);
 if(stencilKey&&!stencilKeyHeld){stableWaterStencil=!stableWaterStencil;log("WATER_STENCIL_STABLE enabled=%u\n",stableWaterStencil?1u:0u);}stencilKeyHeld=stencilKey;currentMotion.stableWaterStencil=stableWaterStencil;
 static bool waterDepthCorrection=true,waterKeyHeld=false;
 bool waterKey=foreground&&(GetAsyncKeyState(VK_CONTROL)&0x8000)&&!(GetAsyncKeyState(VK_SHIFT)&0x8000)&&!(GetAsyncKeyState(VK_MENU)&0x8000)&&(GetAsyncKeyState('W')&0x8000);
 if(waterKey&&!waterKeyHeld){waterDepthCorrection=!waterDepthCorrection;log("WATER_DEPTH_VR %s\n",waterDepthCorrection?"ON":"OFF native projection comparison");}
 waterKeyHeld=waterKey;currentMotion.waterDepthCorrection=waterDepthCorrection;
 static bool stableWaterReflection=true,reflectionKeyHeld=false;
 bool reflectionKey=foreground&&(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState(VK_MENU)&0x8000)&&(GetAsyncKeyState('W')&0x8000);
 if(reflectionKey&&!reflectionKeyHeld){stableWaterReflection=!stableWaterReflection;log("WATER_REFLECTION materialFallback=%u\n",stableWaterReflection?1:0);}
 reflectionKeyHeld=reflectionKey;currentMotion.stableWaterReflection=stableWaterReflection;


 AcquireSRWLockExclusive(&inputLock);bool inputTripped=inputRelease.begin(GetTickCount64(),hostSupported&&headActive&&foreground&&freshHands);ReleaseSRWLockExclusive(&inputLock);
 if(inputTripped){releaseControllerStates();log("INPUT_FAILSAFE released=%u render-resumed; controls require neutral\n",emergencyReleases.exchange(0));}
 bool fireAllowed=headActive&&foreground&&hostSupported&&interfaceMode==1&&!panelRequested&&freshHands&&fireHands.hands[1].valid;
 // Bounded diagnostic cadence: distinguish runtime pose loss from game-side gates.
 static ULONGLONG controllerStatusTime=0;
 auto controllerStatusNow=GetTickCount64();
 if(controllerStatusNow-controllerStatusTime>=5000){
  controllerStatusTime=controllerStatusNow;
  log("CONTROLLER_STATUS fresh=%u leftPose=%u rightPose=%u leftStick=%u rightStick=%u head=%u foreground=%u supported=%u interface=%u panel=%u prologue=%u handAim=%u palm=%u fireAllowed=%u\n",freshHands?1u:0u,fireHands.hands[0].valid?1u:0u,fireHands.hands[1].valid?1u:0u,fireHands.hands[0].stickValid?1u:0u,fireHands.hands[1].stickValid?1u:0u,headActive?1u:0u,foreground?1u:0u,hostSupported?1u:0u,interfaceMode,panelRequested?1u:0u,prologueCompat?1u:0u,handAimEnabled?1u:0u,RightPalm().valid?1u:0u,fireAllowed?1u:0u);
 }
 static bool movementEnabled=true,moveKeyHeld=false;
 bool moveKey=foreground&&(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState('L')&0x8000);
 if(moveKey&&!moveKeyHeld){movementEnabled=!movementEnabled;log("CONTROLLER_MOVE_MODE %s head-relative eight-direction\n",movementEnabled?"ON":"OFF");}
 moveKeyHeld=moveKey;
 if(!movementEnabled||!headEnabled){stickCameraEnabled=false;if(!handAimEnabled)handAimBaseReady=false;}
 bool moveContext=movementEnabled&&headActive&&foreground&&hostSupported&&interfaceMode==1&&!panelRequested;
 bool moveAvailable=freshHands&&fireHands.hands[0].stickValid;
 float moveAxes[2]{},playerYaw=0;
 static LocomotionHeading moveHeading;static unsigned moveGeneration=0;
 if(!moveContext||moveGeneration!=referenceGeneration){moveHeading.reset();moveGeneration=referenceGeneration;}
 if(moveAvailable&&prologueCompat){moveAxes[0]=fireHands.hands[0].stick[0];moveAxes[1]=fireHands.hands[0].stick[1];}
 else if(moveAvailable){
  if(handAimBaseReady&&readPlayerYaw(playerYaw))moveAvailable=moveHeading.transform(currentMotion.rotation,&handAimBaseView._11,playerYaw,fireHands.hands[0].stick[0],fireHands.hands[0].stick[1],moveAxes);
  else moveAvailable=HeadRelativeStick(currentMotion,fireHands.hands[0].stick[0],fireHands.hands[0].stick[1],moveAxes);
 }
 controllerMove.updateInput(moveContext,moveAvailable,moveAxes[0],moveAxes[1],GetTickCount64(),sendControllerMove);
 bool buttonsAllowed=headActive&&foreground&&hostSupported&&freshHands&&(interfaceMode==1||interfaceMode==2);
 bool worldButtons=buttonsAllowed&&interfaceMode==1&&!panelRequested;
 static bool hudVisible=true,hudKeyHeld=false;
 bool hudKey=foreground&&(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState('U')&0x8000);
 if(hudKey&&!hudKeyHeld){hudVisible=!hudVisible;log("HUD_VISIBLE %u\n",hudVisible?1:0);}hudKeyHeld=hudKey;
 currentMotion.hudWorld=worldButtons;currentMotion.hudVisible=hudVisible;
 gazeEnabled.store(headActive&&worldButtons&&!prologueCompat);
 static MeleeAttack melee;
 auto swingTime=GetTickCount64();bool meleeWeapon=SupportPalm().weapon==0xd6521d44u;bool weaponFresh=swingTime>=SupportPalm().weaponTime&&swingTime-SupportPalm().weaponTime<100;bool baton=meleeWeapon&&weaponFresh;
 float bodyRelative[3]{},worldProbe[3]{},zero[3]{};bool probeValid=MeleeProbe(fireHands.hands[1].grip.position,physicalHead,fireHands.hands[1].aim.orientation,bodyRelative)&&MeleeProbe(fireHands.hands[1].grip.position,zero,fireHands.hands[1].aim.orientation,worldProbe);
 bool meleeAllowed=worldButtons&&fireAllowed&&baton&&probeValid&&fireHands.hands[1].trigger<=.2f;
 bool meleePressed=melee.update(meleeAllowed,SupportPalm().weapon,bodyRelative,worldProbe,fireHands.timestamp,swingTime);
 static ULONGLONG meleeStatusTime=0;
 if(swingTime-meleeStatusTime>=5000){meleeStatusTime=swingTime;log("MELEE_STATUS weapon=%08x supported=%u fresh=%u allowed=%u pulse=%u\n",SupportPalm().weapon,meleeWeapon?1u:0u,weaponFresh?1u:0u,meleeAllowed?1u:0u,meleePressed?1u:0u);}
 if(melee.requested)log("MELEE_SWING weapon=%08x native-attack requested, world/body motion verified\n",SupportPalm().weapon);
 const auto& leftButtons=fireHands.hands[0];const auto& rightButtons=fireHands.hands[1];
 static SnapTurn snapTurn;
 static SmoothTurn smoothTurn;static bool turnSettingHeld=false;static double turnCarry=0;
 bool turnSetting=foreground&&(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState('T')&0x8000);
 if(turnSetting&&!turnSettingHeld){
  smoothTurning=!smoothTurning;turnCarry=0;snapTurn.update(false,0,0);smoothTurn.update(false,0,0,0);
  bool saved=WritePrivateProfileStringW(L"VR",L"SmoothTurning",smoothTurning?L"1":L"0",(folder+L"Fallout3VR-settings.ini").c_str())!=0;
  log("VR_SETTINGS turning=%s saved=%u\n",smoothTurning?"smooth":"snap",saved?1:0);
 }
 turnSettingHeld=turnSetting;
 if(movementEnabled&&worldButtons&&rightButtons.stickValid&&!stickCameraEnabled){
  stickCameraEnabled=true;if(!handAimEnabled)handAimBaseReady=false;
 }
 bool turnAllowed=movementEnabled&&worldButtons&&!prologueCompat&&rightButtons.stickValid&&handAimBaseReady;
 int turn=snapTurn.update(turnAllowed&&!smoothTurning,rightButtons.stick[0],rightButtons.stick[1]);
 float radians=smoothTurn.update(turnAllowed&&smoothTurning,rightButtons.stick[0],rightButtons.stick[1],GetTickCount64())+turn*0.5235987756f;
 if(!turnAllowed)turnCarry=0;
 if(radians){
  turnCarry+=radians*500;LONG counts=static_cast<LONG>(turnCarry);turnCarry-=counts;
  INPUT input{};input.type=INPUT_MOUSE;input.mi.dx=counts;input.mi.dwFlags=MOUSEEVENTF_MOVE;
  bool sent=!counts||SendInput(1,&input,sizeof(input))==1;
  if(sent&&handAimBaseReady)TurnViewBasis(&handAimBaseView._11,radians);
  if(turn||f%120==0||!sent)log("CONTROLLER_TURN radians=%.6f smooth=%u sent=%u independent=%u\n",radians,smoothTurning?1:0,sent?1:0,(handAimEnabled||stickCameraEnabled)?1:0);
 }
 // Native aiming fallback for unsupported child arms during the BB-gun lesson.
 // The unmodified game image is presented as a panel; no shot-origin override.
 static ULONGLONG prologueMouseTime=0;static double prologueX=0,prologueY=0;
 auto nativeNow=GetTickCount64();
 if(prologueCompat&&worldButtons&&rightButtons.stickValid){
  double dt=prologueMouseTime&&nativeNow>=prologueMouseTime?std::min(nativeNow-prologueMouseTime,50ULL)/1000.0:0;
  prologueMouseTime=nativeNow;
  float x=rightButtons.stick[0],y=rightButtons.stick[1];
  if(std::hypot(x,y)>.25f){prologueX+=x*650*dt;prologueY-=y*650*dt;
   INPUT input{};input.type=INPUT_MOUSE;input.mi.dx=static_cast<LONG>(prologueX);input.mi.dy=static_cast<LONG>(prologueY);input.mi.dwFlags=MOUSEEVENTF_MOVE;
   prologueX-=input.mi.dx;prologueY-=input.mi.dy;if(input.mi.dx||input.mi.dy)SendInput(1,&input,sizeof(input));
  }else prologueX=prologueY=0;
 }else {prologueMouseTime=0;prologueX=prologueY=0;}
 auto buttonTime=GetTickCount64();
 bool pauseModifier=(rightButtons.buttonsActive&rightButtons.buttons&4)!=0;
 bool pausePressed=pauseModifier&&(rightButtons.buttonsActive&rightButtons.buttons&2)!=0;
 pauseButton.update(buttonsAllowed,pausePressed,buttonTime,sendPause);
 bool menuAllowed=buttonsAllowed&&interfaceMode==2&&panelRequested;
 bool lockpickMenu=menuAllowed&&itemMenu==1014;
 bool terminalMouse=menuAllowed&&itemMenu==1057;
 bool pipboyMouse=menuAllowed&&readPipboyOpen();

 bool wheelMode=pipboyMouse&&(leftButtons.buttonsActive&leftButtons.buttons&4)!=0;
 static MenuWheel menuWheel;
 int wheel=menuWheel.update(wheelMode&&leftButtons.stickValid,leftButtons.stick[1],buttonTime);
 static ULONGLONG zoomUntil[2]{};
 if(!wheelMode)zoomUntil[0]=zoomUntil[1]=0;
 if(wheel){unsigned index=wheel>0?0u:1u;zoomUntil[index]=buttonTime+60;zoomUntil[1-index]=0;}
 for(unsigned i=0;i<2;i++)mapZoomButtons[i].update(wheelMode,zoomUntil[i]>buttonTime,buttonTime,[i](bool down){return sendMapZoom(i,down);});
 pipboyPageButton.update(menuAllowed&&readPipboyOpen()&&(leftButtons.buttonsActive&1),(leftButtons.buttons&1)!=0,buttonTime,sendPipboyPage);
 static bool menuTriggerPressed=false;
 if(!menuAllowed||rightButtons.trigger<=.2f)menuTriggerPressed=false;else if(rightButtons.trigger>=.8f)menuTriggerPressed=true;
 menuModifier=menuAllowed&&!wheelMode&&(leftButtons.buttonsActive&leftButtons.buttons&4);
 int menuDirection=menuGesture.update(menuAllowed&&!wheelMode&&leftButtons.stickValid,leftButtons.stick[0],leftButtons.stick[1]);
 menuButtons[0].update(menuAllowed&&!lockpickMenu&&!terminalMouse,((rightButtons.buttonsActive&rightButtons.buttons&1)!=0)||(!pipboyMouse&&menuTriggerPressed),buttonTime,[](bool down){return sendMenuButton(0,down);});
 lockpickTorque.update(lockpickMenu,((rightButtons.buttonsActive&rightButtons.buttons&1)!=0)?1.f:rightButtons.trigger,sendLockpickTorque);
 for(unsigned i=0;i<4;i++)menuButtons[i+1].update(menuAllowed&&!lockpickMenu&&!wheelMode&&leftButtons.stickValid,menuDirection==static_cast<int>(i),buttonTime,[i](bool down){return sendMenuButton(i+1,down);});
 menuButtons[5].update(menuAllowed,((leftButtons.buttonsActive&leftButtons.buttons&2)!=0)||((lockpickMenu||TerminalMenu(itemMenu))&&(rightButtons.buttonsActive&rightButtons.buttons&2)!=0),buttonTime,[](bool down){return sendMenuButton(5,down);});
 controllerButtons[0].update(worldButtons&&(rightButtons.buttonsActive&1), (rightButtons.buttons&1)!=0,buttonTime,[](bool down){return sendControllerButton(0,down);});
 controllerButtons[1].update(worldButtons&&(leftButtons.buttonsActive&1), (leftButtons.buttons&1)!=0,buttonTime,[](bool down){return sendControllerButton(1,down);});
 controllerButtons[2].update(worldButtons&&(leftButtons.buttonsActive&2), (leftButtons.buttons&2)!=0,buttonTime,[](bool down){return sendControllerButton(2,down);});
 controllerButtons[3].update(worldButtons&&!pauseModifier&&(rightButtons.buttonsActive&2), (rightButtons.buttons&2)!=0,buttonTime,[](bool down){return sendControllerButton(3,down);});
 static DownStickGesture crouchGesture;
 bool crouchAllowed=worldButtons&&rightButtons.stickValid;
 bool crouchPressed=crouchGesture.update(crouchAllowed,rightButtons.stick[0],rightButtons.stick[1]);
 controllerButtons[4].update(crouchAllowed,crouchPressed,buttonTime,[](bool down){return sendControllerButton(4,down);});
 // Computer screens use a real pointer click, including their red exit button.
 bool mouseMenu=menuAllowed;
 // One mouse-button owner for attacks and Pip-Boy drag. Context changes release
 // and require neutral before accepting a held trigger in the new context.
 static unsigned mouseContext=0;
 unsigned nextMouseContext=fireAllowed?1u:(terminalMouse?3u:(pipboyMouse?2u:0u));
 if(nextMouseContext!=mouseContext){controllerFire.update(false,0,sendControllerFire);mouseContext=nextMouseContext;}
 float mouseTrigger=nextMouseContext==1?(meleePressed?1.f:rightButtons.trigger):(nextMouseContext==2?leftButtons.trigger:0.f);
 if(nextMouseContext==2||nextMouseContext==3)mouseTrigger=PointerMenuTrigger(pipboyMouse,leftButtons.trigger,rightButtons.trigger,terminalMouse&&(rightButtons.buttonsActive&rightButtons.buttons&1)!=0);
 controllerFire.update(nextMouseContext!=0,mouseTrigger,sendControllerFire);
 static ULONGLONG menuMouseTime=0;static double mouseCarryX=0,mouseCarryY=0;
 if(mouseMenu&&rightButtons.stickValid){
  ULONGLONG now=GetTickCount64();double dt=menuMouseTime&&now>=menuMouseTime?std::min(now-menuMouseTime,50ULL)/1000.0:0;menuMouseTime=now;
  float x=rightButtons.stick[0],y=rightButtons.stick[1];
  if(std::hypot(x,y)>.25f){
   double menuSpeed=lockpickMenu?400.0:650.0;
   mouseCarryX+=x*menuSpeed*dt;mouseCarryY-=y*menuSpeed*dt;LONG dx=static_cast<LONG>(mouseCarryX),dy=static_cast<LONG>(mouseCarryY);
   mouseCarryX-=dx;mouseCarryY-=dy;INPUT input{};input.type=INPUT_MOUSE;input.mi.dx=dx;input.mi.dy=dy;input.mi.dwFlags=MOUSEEVENTF_MOVE;
   if(dx||dy)SendInput(1,&input,sizeof(input));
  }else mouseCarryX=mouseCarryY=0;
 }else {menuMouseTime=0;mouseCarryX=mouseCarryY=0;}
 static AimInput handAim;static bool handAimKeyHeld=false;
 static bool nativeHandBridge=false,bridgeKeyHeld=false;
 bool bridgeKey=foreground&&(GetAsyncKeyState(VK_CONTROL)&0x8000)&&!(GetAsyncKeyState(VK_MENU)&0x8000)&&(GetAsyncKeyState('K')&0x8000);
 if(bridgeKey&&!bridgeKeyHeld){nativeHandBridge=!nativeHandBridge;handAim.reset();log("NATIVE_HAND_BRIDGE %s comparison-only\n",nativeHandBridge?"ON":"OFF");}
 bridgeKeyHeld=bridgeKey;
 bool handAimKey=foreground&&(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState('J')&0x8000);
 if(handAimKey&&!handAimKeyHeld){handAimEnabled=!handAimEnabled;handAimBaseReady=false;handAim.reset();log("HAND_AIM %s mouse-bridge gain=500\n",handAimEnabled?"ON":"OFF");}
 handAimKeyHeld=handAimKey;
 // Absolute OpenXR aim: no controller pose captured at startup or recenter.
 static bool handAnchorReady=false;static unsigned handAnchorGeneration=0;static float handAnchor[3]{},lastHandOffset[3]{},handPivot[3]{};static float lastHandMatrix[9]{1,0,0,0,1,0,0,0,1};static bool orientationReady=false;
 if(!handAimEnabled)orientationReady=false;
 if(!handAimEnabled||handAnchorGeneration!=referenceGeneration){handAnchorReady=false;memset(lastHandOffset,0,sizeof(lastHandOffset));}
 if(handAimEnabled&&handAnchorReady){currentMotion.directHand=orientationReady;memcpy(currentMotion.handMatrix,lastHandMatrix,sizeof(lastHandMatrix));memcpy(currentMotion.handOffset,lastHandOffset,sizeof(lastHandOffset));memcpy(currentMotion.handPivot,handPivot,sizeof(handPivot));}
 if(handAimEnabled&&fireAllowed&&!aimHeld&&RightPalm().valid){
  if(!handAnchorReady||handAnchorGeneration!=referenceGeneration){
   memcpy(handAnchor,fireHands.hands[1].grip.position,sizeof(handAnchor));handAnchorGeneration=referenceGeneration;handAnchorReady=true;
   memcpy(handPivot,RightPalm().position,sizeof(handPivot));
   log("HAND_POSITION_REFERENCE captured pivot=%.3f,%.3f,%.3f\n",handPivot[0],handPivot[1],handPivot[2]);
  }
  if(RightPalm().valid)memcpy(handPivot,RightPalm().position,sizeof(handPivot));
  memcpy(currentMotion.handPivot,handPivot,sizeof(handPivot));
  if(HandOrientation(headReference.orientation,fireHands.hands[1].aim.orientation,headReference.orientation,lastHandMatrix))orientationReady=true;
  if(AbsoluteHandOffset(headReference.position,fireHands.hands[1].grip.position,headReference.orientation,handPivot,currentMotion.handOffset)){
   currentMotion.handOffset[0]+=handOutward;
   if(orientationReady)for(int axis=0;axis<3;axis++)currentMotion.handOffset[axis]+=handForward*lastHandMatrix[axis*3+2];
   memcpy(lastHandOffset,currentMotion.handOffset,sizeof(lastHandOffset));
  }
  if(f%120==0)log("HAND_POSITION offset=%.3f,%.3f,%.3f\n",currentMotion.handOffset[0],currentMotion.handOffset[1],currentMotion.handOffset[2]);
  currentMotion.directHand=orientationReady;memcpy(currentMotion.handMatrix,lastHandMatrix,sizeof(lastHandMatrix));
  if(f%120==0)log("HAND_QUATERNION ready=%u forward=%.3f,%.3f,%.3f\n",orientationReady?1:0,lastHandMatrix[2],lastHandMatrix[5],lastHandMatrix[8]);
  SharedPose pointing;memcpy(pointing.orientation,fireHands.hands[1].aim.orientation,sizeof(pointing.orientation));
  LONG dx=0,dy=0;
  if(nativeHandBridge&&handAim.step(pointing,GetTickCount64(),dx,dy,0.6f,true)){
   INPUT input{};input.type=INPUT_MOUSE;input.mi.dx=dx;input.mi.dy=dy;input.mi.dwFlags=MOUSEEVENTF_MOVE;
   bool sent=SendInput(1,&input,sizeof(input))==1;
   if(!sent)handAim.reset();
   if(f%30==0||!sent)log("HAND_AIM_MOUSE dx=%ld dy=%ld sent=%u\n",dx,dy,sent?1:0);
  }
 }else handAim.reset();
 static bool leftPreview=true,leftKeyHeld=false,leftAnchorReady=false;
 static unsigned leftGeneration=0;
 static float leftMatrix[9]{1,0,0,0,1,0,0,0,1},leftPosition[3]{};
 static LeftCalibration leftCalibration;static bool calibrationLoaded=false,calibrationHeld=false;
 static std::wstring calibrationPath;
 if(!calibrationLoaded){calibrationPath=folder+L"Fallout3VR-left-calibration.bin";bool restored=leftCalibration.load(calibrationPath);if(!restored)leftCalibration.modelDefault();leftPreview=true;FreePose().load(folder+L"Fallout3VR-left-freepose.bin");calibrationLoaded=true;log("LEFT_CALIBRATION restored=%u automatic-left=%u\n",restored?1:0,leftPreview?1:0);}
 bool calibrationKey=foreground&&(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState(VK_MENU)&0x8000)&&(GetAsyncKeyState('H')&0x8000);
 bool calibrationPressed=calibrationKey&&!calibrationHeld;calibrationHeld=calibrationKey;
 if(leftCalibration.generation!=referenceGeneration||!leftPreview||!worldButtons)leftCalibration.pending=false;
 bool leftH=(GetAsyncKeyState('H')&0x8000)!=0;
 bool leftKey=foreground&&(GetAsyncKeyState(VK_CONTROL)&0x8000)&&leftH;
 if(leftKey&&!leftKeyHeld&&!(GetAsyncKeyState(VK_MENU)&0x8000)){leftPreview=!leftPreview;leftAnchorReady=false;log("LEFT_HAND_PREVIEW %s absolute-grip anatomical-palm\n",leftPreview?"ON":"OFF");}
 leftKeyHeld=leftH;
 if(!leftPreview||!handAimEnabled||!headActive||leftGeneration!=referenceGeneration){leftAnchorReady=false;leftGeneration=referenceGeneration;}
 leftAnchorReady=false; // Never reuse a tracked pose after loss of tracking or menu entry.
 if(leftPreview&&handAimEnabled&&headActive&&worldButtons&&fireHands.hands[0].valid){
  const auto& hand=fireHands.hands[0];

  float position[3],matrix[9];
  if(HandDisplacement(headReference.position,hand.grip.position,headReference.orientation,position)&&LeftPalmOrientation(hand.grip.orientation,headReference.orientation,matrix)){
   if(calibrationPressed){
    if(GetAsyncKeyState(VK_SHIFT)&0x8000){leftCalibration=LeftCalibration{};leftCalibration.modelDefault();log("LEFT_CALIBRATION reset saved=%u\n",leftCalibration.save(calibrationPath)?1:0);}
    else {int stage=leftCalibration.sample(matrix,referenceGeneration);log("LEFT_CALIBRATION stage=%d saved=%u\n",stage,stage==2&&leftCalibration.save(calibrationPath)?1:0);}
   }
   leftCalibration.apply(matrix);
   position[0]-=handOutward;
   memcpy(leftPosition,position,sizeof(position));memcpy(leftMatrix,matrix,sizeof(matrix));leftAnchorReady=true;
  }
 }
 if(leftPreview&&handAimEnabled&&leftAnchorReady){currentMotion.leftHandTracked=true;memcpy(currentMotion.leftHandPosition,leftPosition,sizeof(leftPosition));memcpy(currentMotion.leftHandMatrix,leftMatrix,sizeof(leftMatrix));}
 if(leftPreview&&f%120==0)log("LEFT_HAND_PREVIEW tracked=%u matchedDraws=%llu position=%.3f,%.3f,%.3f\n",currentMotion.leftHandTracked?1:0,drawCounters.leftHand,leftPosition[0],leftPosition[1],leftPosition[2]);
 static WeaponGripSettings gripSettings;static bool gripSettingHeld=false;
 static std::wstring gripSettingsPath=folder+L"Fallout3VR-settings.ini";
 bool gripSettingKey=foreground&&(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState('B')&0x8000);
 unsigned gripWeapon=SupportPalm().weapon;
 if(gripSettingKey&&!gripSettingHeld&&worldButtons&&gripWeapon&&GetTickCount64()-SupportPalm().weaponTime<100){
  bool saved=gripSettings.toggle(gripWeapon,gripSettingsPath.c_str());
  log("TWO_HAND_WEAPON weapon=%08x enabled=%u saved=%u experimental\n",gripWeapon,gripSettings.enabled(gripWeapon,gripSettingsPath.c_str())?1:0,saved?1:0);
 }
 gripSettingHeld=gripSettingKey;
 static TwoHandGrip supportGrip;static bool previousGrip=false;
 float rightPosition[3],nativeVector[3];for(int i=0;i<3;i++){rightPosition[i]=currentMotion.handOffset[i]+currentMotion.handPivot[i];nativeVector[i]=SupportPalm().position[i]-currentMotion.handPivot[i];}
 auto gripTime=GetTickCount64();
 bool grabAllowed=worldButtons&&currentMotion.directHand&&currentMotion.leftHandTracked&&gripSettings.enabled(gripWeapon,gripSettingsPath.c_str())&&gripTime-SupportPalm().weaponTime<100&&gripTime-SupportPalm().poseTime<100;
 currentMotion.twoHandedGrip=supportGrip.update(grabAllowed,(leftButtons.buttonsActive&leftButtons.buttons&4)!=0,SupportPalm().weapon,rightPosition,leftPosition,nativeVector,currentMotion.handMatrix);
 if(previousGrip!=currentMotion.twoHandedGrip){previousGrip=currentMotion.twoHandedGrip;log("TWO_HAND_GRIP %s weapon=%08x\n",previousGrip?"ATTACHED":"RELEASED",SupportPalm().weapon);}
 shotOffsetEnabled.store(!prologueCompat&&handAimEnabled&&fireAllowed&&!aimHeld&&handAnchorReady);
 if(prologueCompat){currentMotion.directHand=false;currentMotion.leftHandTracked=false;currentMotion.independentAim=false;currentMotion.twoHandedGrip=false;}
 static NativeHeadFollow nativeFollow;static bool followKeyHeld=false;static ULONGLONG followLog=0;
 bool followKey=foreground&&(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState(VK_MENU)&0x8000)&&(GetAsyncKeyState('K')&0x8000);
 if(followKey&&!followKeyHeld){nativeHeadFollowEnabled=!nativeHeadFollowEnabled;nativeFollow.reset();log("NATIVE_HEAD_FOLLOW enabled=%u\n",nativeHeadFollowEnabled?1u:0u);}followKeyHeld=followKey;
 auto followNow=GetTickCount64();float targetAngles[2]{},nativeAngles[2]{};LONG followX=0,followY=0;
 bool followAllowed=nativeHeadFollowEnabled&&headActive&&foreground&&hostSupported&&interfaceMode==1&&!panelRequested&&!prologueCompat&&!aimHeld&&!nativeHandBridge&&!radians&&handAimBaseReady&&currentMotion.independentAim&&worldViewTime&&followNow>=worldViewTime&&followNow-worldViewTime<100;
 if(followAllowed)followAllowed=NativeHeadAngles(&handAimBaseView._11,followRotation,&reticleWorldView._11,targetAngles,nativeAngles);
 if(nativeFollow.step(followAllowed,referenceGeneration,followNow,targetAngles,nativeAngles,followX,followY)){
  INPUT input{};input.type=INPUT_MOUSE;input.mi.dx=followX;input.mi.dy=followY;input.mi.dwFlags=MOUSEEVENTF_MOVE;
  if(SendInput(1,&input,sizeof(input))!=1)nativeFollow.reset();
 }
 if(followNow-followLog>=5000){followLog=followNow;log("NATIVE_HEAD_FOLLOW enabled=%u active=%u errorDegrees=%.3f,%.3f counts=%ld,%ld\n",nativeHeadFollowEnabled?1u:0u,followAllowed?1u:0u,nativeFollow.error[0]*57.29578f,nativeFollow.error[1]*57.29578f,followX,followY);}
 static bool wasPipDistance=false;
 if(wasPipDistance!=currentMotion.pipboyDistanceTest){wasPipDistance=currentMotion.pipboyDistanceTest;log("PIPBOY_NATIVE_PANEL %s native-render fitted-image\n",wasPipDistance?"ON":"OFF");}
 updateNativeCrosshair(headActive&&foreground&&!prologueCompat);
 cullActive.store(headActive&&foreground&&!currentMotion.pipboyDistanceTest);
 bool wideTurn=headActive&&std::fabs(currentMotion.rotation[3])<std::cos(0.174532925f);
 cullTest.store(headActive&&foreground&&!currentMotion.pipboyDistanceTest&&(handAimEnabled||stickCameraEnabled||wideTurn||(GetAsyncKeyState(VK_F11)&0x8000)!=0));
 static bool wasWide=false;if(wideTurn!=wasWide){wasWide=wideTurn;log("WIDE_HEAD_TURN %s world-cull-fallback\n",wideTurn?"ON":"OFF");}
 static bool oldFovTest=false;if(oldFovTest!=cullTest.load()){oldFovTest=cullTest.load();log("WORLD_CULL_TEST %s\n",oldFovTest?"ON":"OFF");}
 if(!headActive)aimInput.reset();
 if(headActive!=wasTracking){log("HEAD_TRACKING %s\n",headActive?"ACTIVE":"INACTIVE (disabled, background or stale/missing pose)");wasTracking=headActive;}
 // Two automatic snapshots, plus up to eight user-selected frames with F8.
 // Holding F8 records once; each capture ends at the next Present.
 budget.store(0);
 static bool held=false;
 bool key=foreground && (GetAsyncKeyState(VK_F8)&0x8000)!=0;
 if(key&&!held) {
  PipboyCache().diagnostics(log);
  inventory.begin(folder,f,handAimEnabled||(GetAsyncKeyState(VK_CONTROL)&0x8000)!=0);
  inventory.rightPose(f,currentMotion,fireHands.hands[1].aim.orientation,headReference.orientation);
  inventory.leftPose(f,currentMotion,fireHands.hands[0].grip.orientation,headReference.orientation,fireHands.hands[0].grip.position,headReference.position,leftCalibration.correction);
  log("HAND_CAPTURE frame=%u direct=%u aim=%u head=%.6f,%.6f,%.6f,%.6f pivot=%.4f,%.4f,%.4f offset=%.4f,%.4f,%.4f handMatrix=%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f\n",f,currentMotion.directHand?1:0,handAimEnabled?1:0,currentMotion.rotation[0],currentMotion.rotation[1],currentMotion.rotation[2],currentMotion.rotation[3],currentMotion.handPivot[0],currentMotion.handPivot[1],currentMotion.handPivot[2],currentMotion.handOffset[0],currentMotion.handOffset[1],currentMotion.handOffset[2],currentMotion.handMatrix[0],currentMotion.handMatrix[1],currentMotion.handMatrix[2],currentMotion.handMatrix[3],currentMotion.handMatrix[4],currentMotion.handMatrix[5],currentMotion.handMatrix[6],currentMotion.handMatrix[7],currentMotion.handMatrix[8]);
  log("INVENTORY_BEGIN capture=%u frame=%u limit=256 states / 4 frames\n",inventory.id(),f);
 }
 if(captures.load()<10 && (f==60 || f==600 || (key&&!held))) {
  unsigned capture=++captures;
  log("CAPTURE %u after frame=%u device=%p\n",capture,f,device);
  for(auto type:{D3DTS_VIEW,D3DTS_PROJECTION}) {
   D3DMATRIX matrix{};HRESULT hr=device->GetTransform(type,&matrix);
   if(SUCCEEDED(hr)) {budget.store(1);values("CURRENT_TRANSFORM",device,nullptr,static_cast<UINT>(type),4,&matrix._11);}
  }
  budget.store(160);
 }
 held=key;
 if(f%120==0)log("WORLD_FRUSTUM expanded=%llu slope=%.3f\n",frustumExpanded.load(),cullSlope.load());
 if(f%120==0){log("ENGINE_CULL calls=%llu overrides=%llu\n",cullCalls.load(),cullOverrides.load());log("WATER_DEPTH_TARGETS tracked=%zu correctedDraws=%llu\n",WaterDepth().size(),WaterDepth().correctedDraws);}
 if(f==1 || f%600==0)log("PRESENT frame=%u transforms=%llu constants=%llu captures=%u shiftedDraws=%llu\n",f,transformCalls.load(),constantCalls.load(),captures.load(),(drawCounters.changed[0]+drawCounters.changed[1]+drawCounters.changed[2]));
 return originalPresent(device,a,b,window,region);
}
using ResetFn=HRESULT(WINAPI*)(IDirect3DDevice9*,D3DPRESENT_PARAMETERS*);
static ResetFn originalReset;
static HRESULT WINAPI resetDevice(IDirect3DDevice9* device,D3DPRESENT_PARAMETERS* pp){
 pauseButton.update(false,false,GetTickCount64(),sendPause);
 for(unsigned i=0;i<2;i++)mapZoomButtons[i].update(false,false,GetTickCount64(),[i](bool down){return sendMapZoom(i,down);});
 shotOffsetEnabled.store(false);
 controllerFire.update(false,0,sendControllerFire);
 controllerMove.update(false,0,0,sendControllerMove);
 for(unsigned i=0;i<5;i++)controllerButtons[i].update(false,false,GetTickCount64(),[i](bool down){return sendControllerButton(i,down);});
 pipboyPageButton.update(false,false,GetTickCount64(),sendPipboyPage);
 menuGesture.update(false,0,0);
 for(unsigned i=0;i<6;i++)menuButtons[i].update(false,false,GetTickCount64(),[i](bool down){return sendMenuButton(i,down);});
 lockpickTorque.update(false,0,sendLockpickTorque);
 updateNativeCrosshair(false);
 frameBackValid=false;gameCapture.reset();profileCache.clear();PipboyCache().clear();headActive=false;hasReference=false;cullActive.store(false);cullTest.store(false);
 return originalReset(device,pp);
}
static bool attachDevice(IDirect3DDevice9* device) {
 void** table=*reinterpret_cast<void***>(device);
 void* targets[]={table[17],table[44],table[94],table[82],table[81],table[83],table[84],table[16]};
 void* hooks[]={reinterpret_cast<void*>(&present),reinterpret_cast<void*>(&transform),reinterpret_cast<void*>(&constants),reinterpret_cast<void*>(&draw),reinterpret_cast<void*>(&primitive),reinterpret_cast<void*>(&primitiveUP),reinterpret_cast<void*>(&indexedUP),reinterpret_cast<void*>(&resetDevice)};
 void** originals[]={reinterpret_cast<void**>(&originalPresent),reinterpret_cast<void**>(&originalTransform),reinterpret_cast<void**>(&originalConstants),reinterpret_cast<void**>(&originalDraw),reinterpret_cast<void**>(&originalPrimitive),reinterpret_cast<void**>(&originalPrimitiveUP),reinterpret_cast<void**>(&originalIndexedUP),reinterpret_cast<void**>(&originalReset)};
 MH_STATUS status=MH_OK;
 bool ok=status==MH_OK;
 if(!ok)log("ERROR MH_Initialize %d\n",status);
 unsigned created=0;
 for(unsigned i=0;ok && i<8;i++) {
  status=MH_CreateHook(targets[i],hooks[i],originals[i]);
  log("Hook %u target=%p status=%d\n",i,targets[i],status);ok=status==MH_OK;
  if(ok) {++created;ok=MH_QueueEnableHook(targets[i])==MH_OK;}
 }
 if(ok) {status=MH_ApplyQueued();ok=status==MH_OK;log("Enable hooks status=%d\n",status);}
 if(!ok) {for(unsigned i=0;i<created;i++) {MH_DisableHook(targets[i]);MH_RemoveHook(targets[i]);}}

 log(ok?"Observer installed; waiting for real game Present.\n":"Observer installation FAILED.\n");
 return ok;
}
using CreateDeviceFn=HRESULT(WINAPI*)(IDirect3D9*,UINT,D3DDEVTYPE,HWND,DWORD,D3DPRESENT_PARAMETERS*,IDirect3DDevice9**);
static CreateDeviceFn originalCreate;
static std::atomic<bool> attached{false};
static HRESULT WINAPI createDevice(IDirect3D9* api,UINT adapter,D3DDEVTYPE type,HWND window,DWORD flags,D3DPRESENT_PARAMETERS* pp,IDirect3DDevice9** output) {
 HRESULT hr=originalCreate(api,adapter,type,window,flags,pp,output);
 log("Game CreateDevice adapter=%u result=%08lx\n",adapter,hr);
 if(SUCCEEDED(hr)&&output&&*output&&!attached.exchange(true)) {
  if(!attachDevice(*output))attached.store(false);
 }
 return hr;
}
bool StartRenderTrace(const wchar_t* path) {
 folder=path;
 wchar_t automatic[8]{};
 bool alphaStart=GetEnvironmentVariableW(L"FALLOUT3VR_AUTO_START",automatic,8)==1&&automatic[0]==L'1';
 if(alphaStart){headEnabled=true;unrestrictedHead=true;}
 smoothTurning=GetPrivateProfileIntW(L"VR",L"SmoothTurning",1,(folder+L"Fallout3VR-settings.ini").c_str())!=0;
 nativeHeadFollowEnabled=GetPrivateProfileIntW(L"VR",L"NativeHeadFollow",1,(folder+L"Fallout3VR-settings.ini").c_str())!=0;
 file=CreateFileW((folder+L"Fallout3VR-render.log").c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(file==INVALID_HANDLE_VALUE)return false;
 hostSupported=KnownFalloutHost();
 if(hostSupported){loadControllerKeys();if(!startInputReleaseWorker()){log("INPUT_FAILSAFE worker unavailable; refusing controller input\n");return false;}}
 if(hostSupported){
  auto base=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
  const unsigned char bitInstruction[]={0x8b,0x89,0x2c,0x01,0,0,0x83,0xe0,0x40};
  const unsigned char setterSignature[]={0x55,0x8b,0xec,0x6a,0xff};
  crosshairSupported=memcmp(base+0x5332a1,bitInstruction,sizeof(bitInstruction))==0
   &&memcmp(base+0x74c9a0,setterSignature,sizeof(setterSignature))==0
   &&*reinterpret_cast<void**>(base+0xd14ff8)==base+0xb98210;
  log("NATIVE_CROSSHAIR guard=%u VR-only reticle tile visibility\n",crosshairSupported?1:0);
 }
 log("Fallout3VR alpha 0.1.0 (build 0.98) x86. Supported executable hash=%u. F6 toggles tracking/capture, F10 recenters. Alternating-eye frames, %ux%u CPU transport.\n",hostSupported?1:0,EyeWidth,EyeHeight);
 HMODULE d3d=GetModuleHandleW(L"d3d9.dll");
 if(!d3d){log("ERROR d3d9 not loaded\n");return false;}
 auto create=reinterpret_cast<IDirect3D9*(WINAPI*)(UINT)>(GetProcAddress(d3d,"Direct3DCreate9"));
 if(!create)return false;
 IDirect3D9* api=create(D3D_SDK_VERSION);
 if(!api){log("ERROR Direct3DCreate9 failed\n");return false;}
 void* target=(*reinterpret_cast<void***>(api))[16];
 MH_STATUS status=MH_Initialize();
 if(status==MH_OK)status=MH_CreateHook(target,reinterpret_cast<void*>(&createDevice),reinterpret_cast<void**>(&originalCreate));
 if(status==MH_OK)status=MH_EnableHook(target);
 log("CreateDevice observation installed: status=%d. Waiting for game device creation.\n",status);
 if(status==MH_OK&&hostSupported){
  auto base=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
  const unsigned char signature[]={0x56,0x8b,0xf1,0x8b,0x8e,0x90,0,0,0,0x83,0xf9,2};
  void* cullTarget=base+0x722d20;
  if(memcmp(cullTarget,signature,sizeof(signature))==0&&*reinterpret_cast<void**>(base+0xb40fd0)==cullTarget){
   MH_STATUS cs=MH_CreateHook(cullTarget,reinterpret_cast<void*>(&cullProcess),reinterpret_cast<void**>(&originalCull));
   if(cs==MH_OK){cs=MH_EnableHook(cullTarget);if(cs!=MH_OK)MH_RemoveHook(cullTarget);}
   log("ENGINE_CULL hook status=%d\n",cs);
  }else log("ENGINE_CULL signature/table mismatch; disabled\n");
 }
 if(status==MH_OK&&hostSupported){
  auto base=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));void* targetFrustum=base+0x893320;
  const unsigned char signature[]={0x55,0x8b,0xec,0x56,0x8b,0xf1,0x8b,0x4e,0x0c,0x85,0xc9};
  if(memcmp(targetFrustum,signature,sizeof(signature))==0){
   MH_STATUS fs=MH_CreateHook(targetFrustum,reinterpret_cast<void*>(&updateFrustum),reinterpret_cast<void**>(&originalFrustum));
   if(fs==MH_OK){fs=MH_EnableHook(targetFrustum);if(fs!=MH_OK)MH_RemoveHook(targetFrustum);}
   log("WORLD_FRUSTUM hook status=%d\n",fs);
  }else log("WORLD_FRUSTUM signature mismatch; disabled\n");
 }
 if(status==MH_OK&&hostSupported){
  auto base=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));void* targetPick=base+0x2185d0;
  const unsigned char signature[]={0x53,0x8b,0xdc,0x83,0xec,0x08,0x83,0xe4,0xf0,0x83,0xc4,0x04};
  const unsigned char ending[]={0xc2,0x14,0x00};
  if(memcmp(targetPick,signature,sizeof(signature))==0&&memcmp(base+0x219604,ending,sizeof(ending))==0){
   MH_STATUS ps=MH_CreateHook(targetPick,reinterpret_cast<void*>(&observePick),reinterpret_cast<void**>(&originalPick));
   if(ps==MH_OK){ps=MH_EnableHook(targetPick);if(ps!=MH_OK)MH_RemoveHook(targetPick);}
   log("AIM_PICK observation hook status=%d\n",ps);
  }else log("AIM_PICK signature mismatch; disabled\n");
 }
 if(status==MH_OK&&hostSupported){
  auto base=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
  const unsigned char sig[]={0x55,0x8b,0xec,0x83,0xe4,0xf8,0x81,0xec,0xe8,0,0,0};
  const unsigned char ret[]={0xc2,0x1c,0};
  auto targetShot=base+0x4afcb0;
  if(memcmp(targetShot,sig,sizeof(sig))==0&&memcmp(base+0x4b10b0,ret,sizeof(ret))==0){
   MH_STATUS ss=MH_CreateHook(targetShot,reinterpret_cast<void*>(&observeShotOrientation),reinterpret_cast<void**>(&originalShotOrientation));
   if(ss==MH_OK){ss=MH_EnableHook(targetShot);if(ss!=MH_OK)MH_RemoveHook(targetShot);}
   log("SHOT_ORIENTATION observation hook status=%d\n",ss);
  }else log("SHOT_ORIENTATION signature mismatch; disabled\n");
 }
 if(status==MH_OK&&hostSupported){
  auto base=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));auto targetPosition=base+0x36b710;
  const unsigned char sig[]={0x55,0x8b,0xec,0x56,0x57,0x8b,0xf1,0x33,0xff};
  const unsigned char ret[]={0xc2,0x04,0x00};
  bool call=base[0x40b3a6]==0xe8&&base+0x40b3ab+*reinterpret_cast<const int*>(base+0x40b3a7)==targetPosition;
  bool table=*reinterpret_cast<void**>(base+0xb8a7f4+0x310)==base+0x40b2b0;
  if(call&&table&&memcmp(targetPosition,sig,sizeof(sig))==0&&memcmp(base+0x36b781,ret,sizeof(ret))==0){
   MH_STATUS bs=MH_CreateHook(targetPosition,reinterpret_cast<void*>(&observeSetPosition),reinterpret_cast<void**>(&originalSetPosition));
   if(bs==MH_OK){bs=MH_EnableHook(targetPosition);if(bs!=MH_OK)MH_RemoveHook(targetPosition);}
   log("BEAM_FOLLOW hook status=%d\n",bs);
  }else log("BEAM_FOLLOW signature/call/table mismatch; disabled\n");
 }
 api->Release();return status==MH_OK;
}











































