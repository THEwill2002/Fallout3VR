#define NOMINMAX
#include <windows.h>
#include "draw-camera.h"
#include "engine-cull.h"
#include <cstdio>
struct Surface {void** table;unsigned width;};
static Surface mockTarget{},mockBack{};
static Surface* selectedTarget=&mockTarget;
static HRESULT WINAPI depthDesc(IDirect3DTexture9*,UINT,D3DSURFACE_DESC* d){*d={};d->Width=d->Height=512;d->Usage=D3DUSAGE_RENDERTARGET;return S_OK;}
static HRESULT WINAPI depthSurface(IDirect3DTexture9*,UINT,IDirect3DSurface9** p){*p=reinterpret_cast<IDirect3DSurface9*>(&mockTarget);return S_OK;}
static float registers[1024]{};
static D3DMATRIX projection{};
static unsigned writes=0;
static unsigned backQueries=0;
static DWORD clipMask=0;static float clipPlanes[6][4]{};
static HRESULT WINAPI getState(IDirect3DDevice9*,D3DRENDERSTATETYPE,DWORD* v){*v=clipMask;return S_OK;}
static HRESULT WINAPI getClip(IDirect3DDevice9*,DWORD i,float* v){memcpy(v,clipPlanes[i],16);return S_OK;}
static HRESULT WINAPI setClip(IDirect3DDevice9*,DWORD i,const float* v){memcpy(clipPlanes[i],v,16);return S_OK;}
static HRESULT WINAPI getTarget(IDirect3DDevice9*,DWORD,IDirect3DSurface9** p){*p=reinterpret_cast<IDirect3DSurface9*>(selectedTarget);return S_OK;}
static HRESULT WINAPI getBack(IDirect3DDevice9*,UINT,UINT,D3DBACKBUFFER_TYPE,IDirect3DSurface9** p){++backQueries;*p=reinterpret_cast<IDirect3DSurface9*>(&mockBack);return S_OK;}
static HRESULT WINAPI getProjection(IDirect3DDevice9*,D3DTRANSFORMSTATETYPE,D3DMATRIX* p){*p=projection;return S_OK;}
static HRESULT WINAPI getConstants(IDirect3DDevice9*,UINT reg,float* p,UINT n){memcpy(p,registers+reg*4,n*16);return S_OK;}
static HRESULT WINAPI getStream(IDirect3DDevice9*,UINT,IDirect3DVertexBuffer9** b,UINT* o,UINT* s){*b=nullptr;*o=*s=0;return D3DERR_INVALIDCALL;}
static HRESULT WINAPI setConstants(IDirect3DDevice9*,UINT reg,const float* p,UINT n){memcpy(registers+reg*4,p,n*16);++writes;return S_OK;}
static HRESULT WINAPI desc(IDirect3DSurface9* self,D3DSURFACE_DESC* p){*p={};p->Width=reinterpret_cast<Surface*>(self)->width;p->Height=1080;return S_OK;}
static ULONG WINAPI release(IDirect3DSurface9*){return 1;}
struct Cache {int reg;int get(IDirect3DDevice9*){return reg;}};
int main(){
 for(float angle:{0.f,.7f,-1.4f,3.14f}){
  float oldM[16]={1.3f,0,0,2,0,1.7f,0,-3,0,0,1.001f,-5,0,0,1,0};
  float newM[16]={1.1f*std::cos(angle),0,1.1f*std::sin(angle),4,0,1.4f,0,-2,-std::sin(angle),0,std::cos(angle),-5,-std::sin(angle),0,std::cos(angle),0};
  float plane[4]={.3f,-.4f,1,-.7f},out[4];if(!VRClipPlane(oldM,newM,plane,out))return 80;
  for(float x:{-30.f,0.f,45.f}){float point[4]={x,7,55,1};double original=0,converted=0;
   for(int r=0;r<4;r++)for(int c=0;c<4;c++){original+=static_cast<double>(plane[r])*oldM[r*4+c]*point[c];converted+=static_cast<double>(out[r])*newM[r*4+c]*point[c];}
   if(std::fabs(original-converted)>.001)return 81;
  }
  float singular[16]{};if(VRClipPlane(oldM,singular,plane,out))return 82;
 }
 puts("PASS: clip half-spaces preserved through rotation, translation, eye projection; singular rejected.");
 {
  PreparedCameraCache cache;float p[16]={1.3f,0,0,0,0,1.7f,0,0,0,0,1.0001f,1,0,0,-5.0005f,0};
  for(float angle:{-2.4f,-.6f,0.f,.6f,2.4f}){
   CameraMotion m;m.translation[0]=45;m.translation[1]=-30;m.translation[2]=70;m.rotation[1]=std::sin(angle/2);m.rotation[3]=std::cos(angle/2);m.eyeProjection=true;
   m.fov[0]=-.9f;m.fov[1]=.8f;m.fov[2]=.85f;m.fov[3]=-.8f;
   const double* map=cache.get(p,m);if(!map)return 111;
   float plane[4]={.053f,-.2647f,-188.989258f,189.869629f},converted[4];
   if(!VRClipPlaneScope::mapped(map,plane,converted))return 112;
   for(double z:{5.,30.,1000.,50000.})for(double x:{-100.,0.,100.}){
    double point[4]={x,2.,1.0001*z-5.0005,z},transformed[4]{},a=0,b=0;
    for(int r=0;r<4;r++)for(int c=0;c<4;c++)transformed[r]+=map[r*4+c]*point[c];
    for(int i=0;i<4;i++){a+=plane[i]*point[i];b+=converted[i]*transformed[i];}
    if(std::fabs(a-b)>.0002*std::max(1.,std::fabs(a)))return 113;
   }
  }
  double singular[16]{};float plane[4]={1,0,0,0},out[4];if(VRClipPlaneScope::mapped(singular,plane,out))return 114;
  puts("PASS: direct clip-space inverse preserves captured light-plane distances under wide turns, translations and distant geometry; no per-object inverse.");
 }
 for(unsigned hash:{0x93aef6bbu,0xed35945au,0x162fae12u})if(ProfileRegister(hash)!=1)return 62;
 if(ProfileRegister(0x8e74e059u)!=0)return 63;
 for(unsigned hash:{0x294e156bu,0xda60e4ebu,0x83e14aaeu,0x5999d5b0u})if(ProfileRegister(hash)!=256)return 61;
 for(unsigned hash:{0x062a924du,0x29523b16u,0xa7413f37u,0x6f10635au,0xeee9f324u})if(ProfileRegister(hash)!=0)return 60;
 CullFrustum world{-0.77f,0.77f,0.575f,-0.575f,5,10000,0},expanded{};
 CullFrustum saved=world;
 if(!ExpandWorldFrustum(world,4,expanded)||expanded.left!=-4||expanded.top!=4||expanded.nearZ!=5||expanded.farZ!=10000||memcmp(&world,&saved,sizeof(world)))return 30;
 world.ortho=1;if(ExpandWorldFrustum(world,4,expanded))return 31;
 world=saved;world.top=0.39f;world.bottom=-0.39f;if(ExpandWorldFrustum(world,4,expanded))return 32;
 puts("PASS: world frustum expansion, original untouched, depth range retained, body/orthographic exclusion.");
 alignas(4) unsigned char process[0x100]{};float frustum[6]={-0.52f,0.52f,0.3904f,-0.3904f,5,10000};
 memcpy(process+0x10,frustum,sizeof(frustum));auto mode=reinterpret_cast<unsigned*>(process+0x90);
 {FirstPersonCullScope scope(process,true);if(!scope.active()||*mode!=1)return 20;{FirstPersonCullScope nested(process,true);if(nested.active()||*mode!=1)return 21;}}
 if(*mode)return 22;
 // A nested actor visit must retain its parent's VR culling mode, even
 // when its mesh is flagged NoDismember. Mode 2 remains engine-owned.
 *mode=1;{FirstPersonCullScope child(process,true,true);if(child.active()||*mode!=1)return 97;}
 *mode=2;{FirstPersonCullScope engineOwned(process,true,true);if(engineOwned.active()||*mode!=2)return 98;}*mode=0;
 puts("PASS: nested NPC visits retain VR visibility; engine-owned modes preserved.");
 {FirstPersonCullScope scope(process,false);if(scope.active()||*mode)return 23;}
 frustum[2]=0.6f;frustum[3]=-0.6f;memcpy(process+0x10,frustum,sizeof(frustum));
 {FirstPersonCullScope scope(process,true);if(scope.active()||*mode)return 24;}
 frustum[2]=0.575f;frustum[3]=-0.575f;memcpy(process+0x10,frustum,sizeof(frustum));
 {FirstPersonCullScope scope(process,true);if(scope.active()||*mode)return 25;}
 {FirstPersonCullScope scope(process,true,true);if(!scope.active()||*mode!=1)return 26;}
 if(*mode)return 27;
 *reinterpret_cast<unsigned*>(process+0x28)=1;
 {FirstPersonCullScope scope(process,true,true);if(scope.active()||*mode)return 28;}
 *reinterpret_cast<unsigned*>(process+0x28)=0;*mode=2;
 {FirstPersonCullScope scope(process,true,true);if(scope.active()||*mode!=2)return 29;}
 puts("PASS: culling override scoped/restored, recursion, disabled and world-frustum rejection (mock layout).");
 {
  ExpandedWorldFrusta registry;void* camera=reinterpret_cast<void*>(0x12340000);
  memcpy(process+0x0c,&camera,sizeof(camera));*mode=0;
  world=saved;if(!ExpandWorldFrustum(world,13.441f,expanded))return 115;
  memcpy(process+0x10,&expanded,sizeof(expanded));registry.remember(process,camera,expanded);
  if(!registry.matches(process))return 116;
  {FirstPersonCullScope scope(process,true,true,registry.matches(process));if(!scope.active()||*mode!=1)return 117;
   {FirstPersonCullScope nested(process,true,true,registry.matches(process));if(nested.active()||*mode!=1)return 118;}}
  if(*mode)return 119;
  // Auxiliary passes retain the expanded planes, while a reused camera or
  // process with a new frustum must not receive the world traversal override.
  camera=reinterpret_cast<void*>(0x12350000);memcpy(process+0x0c,&camera,sizeof(camera));if(registry.matches(process))return 120;
  registry.remember(process,camera,expanded);process[0x10]^=1;if(registry.matches(process))return 121;process[0x10]^=1;
  registry.forget(process);if(registry.matches(process))return 122;
  {FirstPersonCullScope unrelated(process,true,true,registry.matches(process));if(unrelated.active()||*mode)return 123;}
  puts("PASS: widened world frustum preserves nested NPC visibility; camera/process reuse and unrelated passes rejected.");
 }
 void* surfaceTable[17]{};surfaceTable[1]=surfaceTable[2]=reinterpret_cast<void*>(&release);surfaceTable[12]=reinterpret_cast<void*>(&desc);
 mockTarget={surfaceTable,1440};mockBack=mockTarget;
 void* table[119]{};table[18]=reinterpret_cast<void*>(&getBack);table[38]=reinterpret_cast<void*>(&getTarget);
 table[45]=reinterpret_cast<void*>(&getProjection);table[95]=reinterpret_cast<void*>(&getConstants);
 table[101]=reinterpret_cast<void*>(&getStream);
 table[58]=reinterpret_cast<void*>(&getState);table[55]=reinterpret_cast<void*>(&setClip);table[56]=reinterpret_cast<void*>(&getClip);
 struct Device {void** table;} mock{table};auto device=reinterpret_cast<IDirect3DDevice9*>(&mock);
 {
  float oldM[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1},newM[16]={1,0,0,5,0,1,0,0,0,0,1,0,0,0,0,1};
  clipMask=1;clipPlanes[0][0]=1;float savedPlanes[6][4];memcpy(savedPlanes,clipPlanes,sizeof(clipPlanes));
  {VRClipPlaneScope scope;scope.begin(device,oldM,newM);if(clipPlanes[0][3]!=-5||clipPlanes[1][3]!=0)return 83;}
  if(memcmp(savedPlanes,clipPlanes,sizeof(clipPlanes)))return 84;
  clipMask=0;
 }
 projection._11=1.3f;projection._22=1.7f;projection._33=1.0001f;projection._34=1;projection._43=-5;
 CameraDrawCounters stats;
 for(int reg:{0,1,9}){
  memset(registers,0,sizeof(registers));float* m=registers+reg*4;m[0]=1.3f;m[5]=1.7f;m[10]=1.0001f;m[11]=1.0001f*100-5;m[14]=1;m[15]=100;
  float original[1024];memcpy(original,registers,sizeof(registers));Cache cache{reg};writes=0;
  {DrawCameraScope scope(device,setConstants,cache,stats,true);
   if(std::fabs(registers[reg*4+3]+65)>0.00001f)return 1;
   for(unsigned i=0;i<1024;i++)if(i!=static_cast<unsigned>(reg)*4+3&&registers[i]!=original[i])return 2;
  }
  if(memcmp(original,registers,sizeof(registers))||writes!=2)return 3;
  mockTarget.width=512;{DrawCameraScope scope(device,setConstants,cache,stats,true);}mockTarget.width=1440;if(writes!=2)return 4;
  {DrawCameraScope scope(device,setConstants,cache,stats,false);}if(writes!=2)return 5;
 }
 Cache unknown{-1};unsigned old=writes;{DrawCameraScope scope(device,setConstants,unknown,stats,true);}if(writes!=old)return 6;
 if(stats.changed[0]!=1||stats.changed[1]!=1||stats.changed[2]!=1||stats.targetRejected!=3||stats.unknown!=1)return 7;
 for(unsigned hash:{0x6930d489u,0xcdc33cadu,0xee5e48eeu})if(ProfileRegister(hash)!=1)return 13;
 if(ProfileRegister(0x31a0c78c)!=1||ProfileRegister(0x6f11326f)!=9||ProfileRegister(0x9e65c2ca)!=-1)return 8;
 // A narrow first-person pass must keep rigid and animated parts aligned:
 // changing head pose must not change either part, but changing eye must.
 projection._22=2.6f;
 float left[16]{};
 for(int reg:{0,1,9}){
  memset(registers,0,sizeof(registers));float* m=registers+reg*4;
  m[0]=1.3f;m[5]=2.6f;m[10]=1.0001f;m[11]=95.01f;m[14]=1;m[15]=100;
  float original[1024];memcpy(original,registers,sizeof(registers));Cache cache{reg};
  CameraMotion a;a.eyeProjection=true;a.fov[0]=a.fov[3]=-0.8f;a.fov[1]=a.fov[2]=0.8f;a.eyeOffset[0]=-2;
  {DrawCameraScope scope(device,setConstants,cache,stats,true,a,true);
   if(reg==0)memcpy(left,m,sizeof(left));else if(memcmp(left,m,sizeof(left)))return 9;
  }
  CameraMotion distant=a;distant.pipboyDistanceTest=true;
  {DrawCameraScope scope(device,setConstants,cache,stats,true,distant,true);
   if(std::fabs(m[15]-left[15]-35.0f)>0.001f)return 17;
   if(std::fabs(m[3]-left[3])>0.001f||std::fabs(m[7]-left[7])>0.001f)return 18;
  }
  if(memcmp(original,registers,sizeof(registers)))return 19;
  CameraMotion originalFov=a;originalFov.originalFirstPersonFov=true;
  {DrawCameraScope scope(device,setConstants,cache,stats,true,originalFov,true);if(std::fabs(m[0]-1.3f)>0.0001f||std::fabs(m[3]-2.6f)>0.0001f)return 14;}
  CameraMotion nearTest=a;nearTest.nearPlaneTest=true;
  {DrawCameraScope scope(device,setConstants,cache,stats,true,nearTest,true);for(int j=0;j<16;j++)if((j<8||j>=12)&&m[j]!=left[j])return 15;if(std::fabs(m[11]-left[11])<4)return 16;}
  CameraMotion b=a;b.translation[0]=7;b.rotation[1]=0.1f;b.rotation[3]=std::sqrt(0.99f);
  {DrawCameraScope scope(device,setConstants,cache,stats,true,b,true);if(memcmp(left,m,sizeof(left)))return 10;}
  for(float angle:{0.5f,1.5707963f,3.14159265f,-3.14159265f}){
   CameraMotion turning=a;turning.independentAim=true;
   turning.cameraRebase[0]=turning.cameraRebase[8]=std::cos(angle);
   turning.cameraRebase[2]=std::sin(angle);turning.cameraRebase[6]=-std::sin(angle);
   turning.rotation[1]=std::sin(angle/2);turning.rotation[3]=std::cos(angle/2);
   {DrawCameraScope scope(device,setConstants,cache,stats,true,turning,true);if(memcmp(left,m,sizeof(left)))return 71;}
   turning.directHand=true;memcpy(turning.handMatrix,turning.cameraRebase,sizeof(turning.handMatrix));
   turning.translation[0]=-2*std::cos(angle);turning.translation[1]=0;turning.translation[2]=2*std::sin(angle);
   // Turn head and hand together: stereo separation must remain unchanged.
   {DrawCameraScope scope(device,setConstants,cache,stats,true,turning,true);
    for(int i=0;i<16;i++)if(std::fabs(left[i]-m[i])>0.0002f)return 72;
   }
  }
  // Physical head translation must affect a tracked hand exactly as it affects
  // world geometry, while the legacy non-controller view remains head-relative.
  CameraMotion tracked=a;tracked.directHand=true;tracked.independentAim=true;
  tracked.translation[0]=5;tracked.translation[1]=3;tracked.translation[2]=-4;
  float expected[16];if(!TransformCamera(&projection._11,original+reg*4,tracked,expected))return 73;
  {DrawCameraScope scope(device,setConstants,cache,stats,true,tracked,true);
   for(int i=0;i<16;i++)if(std::fabs(m[i]-expected[i])>0.0002f)return 74;
  }
  b.eyeOffset[0]=2;
  {DrawCameraScope scope(device,setConstants,cache,stats,true,b,true);if(std::fabs(m[3]-left[3])<1)return 11;}
  if(memcmp(original,registers,sizeof(registers)))return 12;
 }
 puts("PASS: first-person rigid/animated alignment, head-relative stability, eye disparity and restoration.");
 {
  Cache cache{0};D3DSURFACE_DESC cached{};cached.Width=1440;cached.Height=1080;
  memcpy(registers,registers+9*4,16*sizeof(float)); // Last loop populated c9.
  unsigned queries=backQueries,previousWrites=writes;
  {DrawCameraScope scope(device,setConstants,cache,stats,true,CameraMotion{},false,&cached);}
  if(backQueries!=queries||writes!=previousWrites+2)return 70;
  cached.Width=512;previousWrites=writes;
  {DrawCameraScope scope(device,setConstants,cache,stats,true,CameraMotion{},false,&cached);}
  if(backQueries!=queries||writes!=previousWrites)return 71;
  puts("PASS: cached backbuffer dimensions avoid driver query; mismatched targets still rejected.");
 }
 {
  Cache hud{258};projection={};projection._11=.0015625f;projection._22=.0020833333f;projection._44=1;
  memset(registers,0,sizeof(registers));registers[0]=registers[5]=registers[10]=registers[15]=1;
  float original[1024];memcpy(original,registers,sizeof(original));CameraMotion motion;motion.hudWorld=true;motion.eyeProjection=true;
  motion.fov[0]=motion.fov[3]=-.785398163f;motion.fov[1]=motion.fov[2]=.785398163f;motion.eyeOffset[0]=-2;
  {DrawCameraScope scope(device,setConstants,hud,stats,true,motion);if(scope.suppressed()||std::fabs(registers[0]-.6f)>.0001f||std::fabs(registers[5]-.45f)>.0001f||std::fabs(registers[3]-2.f/105.f)>.0001f)return 72;}
  if(memcmp(original,registers,sizeof(original)))return 73;
  motion.hudVisible=false;unsigned previous=writes;
  {DrawCameraScope scope(device,setConstants,hud,stats,true,motion);if(!scope.suppressed())return 74;}
  motion.hudWorld=false;
  {DrawCameraScope scope(device,setConstants,hud,stats,true,motion);if(scope.suppressed())return 75;}
  if(writes!=previous)return 76;
  puts("PASS: HUD plane angular size/disparity, exact restoration, hide toggle and menu exclusion.");
 }
 {
  // Same-sized shadow and water-depth targets must take different paths.
  void* textureTable[19]{};textureTable[1]=textureTable[2]=reinterpret_cast<void*>(&release);textureTable[17]=reinterpret_cast<void*>(&depthDesc);textureTable[18]=reinterpret_cast<void*>(&depthSurface);
  struct Texture{void** table;} texture{textureTable};auto* depth=reinterpret_cast<IDirect3DTexture9*>(&texture);
  WaterDepth().observe(depth);mockTarget.width=512;Surface shadow=mockTarget;
  projection={};projection._11=1.3f;projection._22=1.7f;projection._33=1.0001f;projection._34=1;projection._43=-5;
  memset(registers,0,sizeof(registers));registers[0]=1.3f;registers[5]=1.7f;registers[10]=1.0001f;registers[11]=95.01f;registers[14]=1;registers[15]=100;
  float original[1024];memcpy(original,registers,sizeof(original));CameraMotion motion;motion.eyeProjection=motion.waterDepthCorrection=true;
  motion.fov[0]=motion.fov[3]=-.8f;motion.fov[1]=motion.fov[2]=.8f;motion.rotation[1]=std::sin(.3f);motion.rotation[3]=std::cos(.3f);motion.translation[0]=7;
  Cache cache{0};float depthMvp[16];
  {DrawCameraScope scope(device,setConstants,cache,stats,true,motion);memcpy(depthMvp,registers,sizeof(depthMvp));if(!WaterDepth().inVR(depth)||!memcmp(original,registers,sizeof(depthMvp)))return 85;}
  if(memcmp(original,registers,sizeof(original)))return 86;
  Cache waterMask{257};
  {DrawCameraScope scope(device,setConstants,waterMask,stats,true,motion);if(memcmp(depthMvp,registers,sizeof(depthMvp)))return 90;}
  mockTarget.width=1440;
  {DrawCameraScope scope(device,setConstants,cache,stats,true,motion);if(memcmp(depthMvp,registers,sizeof(depthMvp)))return 87;}
  mockTarget.width=512;WaterDepth().beginFrame();selectedTarget=&shadow;unsigned previous=writes;
  {DrawCameraScope scope(device,setConstants,cache,stats,true,motion);}
  if(writes!=previous||WaterDepth().inVR(depth))return 88;
  selectedTarget=&mockTarget;motion.waterDepthCorrection=false;
  {DrawCameraScope scope(device,setConstants,cache,stats,true,motion);}
  motion.waterDepthCorrection=true;projection._34=0;projection._44=1;
  {DrawCameraScope scope(device,setConstants,cache,stats,true,motion);}
  projection._34=1;projection._44=0;projection._22=2.6f;
  {DrawCameraScope scope(device,setConstants,cache,stats,true,motion);}
  if(writes!=previous||WaterDepth().inVR(depth)||memcmp(original,registers,sizeof(original)))return 89;
  WaterDepth().clear();mockTarget.width=1440;
  puts("PASS: auxiliary water depth and main scene share identical VR projection; same-size shadow, orthographic, first-person and disabled paths excluded; full restoration.");
 }
 puts("PASS: c0/c1/c9 scoped translations, exact restoration of all constants, offscreen mockTarget and unknown shader rejection, disabled path, sky excluded.");return 0;
}









