#define XR_USE_PLATFORM_WIN32
#define XR_USE_GRAPHICS_API_D3D11
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
#include <vector>
#include <array>
#include <cstdio>
#include "scene-log.h"
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <string>
#include "pose-link.h"
#include "game-display.h"
#include "controller-probe.h"
#include "eye-mirror.h"
#include "gpu-timer.h"
#include "hand-link.h"
#include "head-math.h"
#include "stereo-reprojection.h"
using Microsoft::WRL::ComPtr;
static void xrcheck(XrResult r) { if (XR_FAILED(r)) throw std::runtime_error("OpenXR error " + std::to_string(r)); }
static void dxcheck(HRESULT r) { if (FAILED(r)) throw std::runtime_error("D3D error " + std::to_string(r)); }
static const char* shader = R"(
cbuffer Eye : register(b0) { float4 eye; float4 rotation; float4 fov; float4 handPosition[2]; float4 handRotation[2]; float4 aimPosition[2]; float4 aimRotation[2]; float4 sourceFov; };
Texture2D gameImage:register(t0);
SamplerState gameSampler:register(s0);
struct Pixel { float4 pos: SV_Position; float2 uv: TEXCOORD0; };
Pixel VS(uint id: SV_VertexID) {
 Pixel p; p.uv=float2((id<<1)&2,id&2);
 p.pos=float4(p.uv*float2(2,-2)+float2(-1,1),0,1); return p;
}
float4 PSGame(Pixel p):SV_Target {
 float2 uv=p.uv;
 if(eye.w< -0.5){
  float3 d=float3(lerp(fov.x,fov.y,uv.x),lerp(fov.w,fov.z,uv.y),-1);
  d=d+2*cross(rotation.xyz,cross(rotation.xyz,d)+rotation.w*d);
  if(d.z>=-0.001)return float4(0,0,0,1);
  float2 slope=d.xy/(-d.z);
  uv=float2((slope.x-sourceFov.x)/(sourceFov.y-sourceFov.x),(sourceFov.z-slope.y)/(sourceFov.z-sourceFov.w));
  if(any(uv<0)||any(uv>1))return float4(0,0,0,1);
 }
 if(eye.w>0.5){
  float3 d=float3(lerp(fov.x,fov.y,uv.x),lerp(fov.w,fov.z,uv.y),-1);
  d=d+2*cross(rotation.xyz,cross(rotation.xyz,d)+rotation.w*d);
  if(d.z>=-0.001)return float4(0,0,0,1);
  float t=(-1.5-eye.z)/d.z;float3 hit=eye.xyz+t*d;
  uv=float2(hit.x/1.8+0.5,0.5-hit.y/1.8);
  if(t<=0||any(uv<0)||any(uv>1))return float4(0,0,0,1);
 }
 return float4(gameImage.Sample(gameSampler,uv).rgb,1);
}
float sphere(float3 o,float3 d,float3 c,float r) {
 float3 v=o-c; float b=dot(v,d), h=b*b-dot(v,v)+r*r;
 if(h<0) return 10000; float t=-b-sqrt(h); return t>0.01?t:10000;
}
float4 PS(Pixel p): SV_Target {
 float3 d=normalize(float3(lerp(fov.x,fov.y,p.uv.x),lerp(fov.w,fov.z,p.uv.y),-1));
 d=d+2*cross(rotation.xyz,cross(rotation.xyz,d)+rotation.w*d);
 float3 o=eye.xyz; float best=10000;
 float3 color=float3(0.025,0.035,0.055);
 if(d.y < -0.0001) {
   float t=(-1.5-o.y)/d.y;
   if(t>0 && t<25) {
     best=t; float3 hit=o+t*d;
     float2 g=abs(frac(hit.xz*2+0.5)-0.5);
     float gridLine=1-smoothstep(0.012,0.035,min(g.x,g.y));
     color=lerp(float3(0.06,0.08,0.10),float3(0.20,0.35,0.38),gridLine);
   }
 }
 float3 centers[3]={float3(-0.55,-0.15,-1.4),float3(0.45,0.0,-2.3),float3(0,0.25,-3.6)};
 float3 colors[3]={float3(0.95,0.22,0.05),float3(0.04,0.65,0.75),float3(0.35,0.8,0.15)};
 for(int i=0;i<3;i++) {
   float t=sphere(o,d,centers[i],0.20);
   if(t<best) { best=t; float3 n=normalize(o+t*d-centers[i]);
      color=colors[i]*(0.3+0.7*max(0,dot(n,normalize(float3(-1,2,1))))); }
 }
 // Coloured grips and three small beads along local -Z show wrist rotation.
 for(int h=0;h<2;h++)if(handPosition[h].w>0.5){
  float3 axis=float3(0,0,-1);float4 q=handRotation[h];
  axis=axis+2*cross(q.xyz,cross(q.xyz,axis)+q.w*axis);
  for(int bead=0;bead<4;bead++){
   float t=sphere(o,d,handPosition[h].xyz+axis*(bead*0.045),bead==0?0.025:0.009);
   if(t<best){best=t;color=h==0?float3(0.05,0.8,1):float3(1,0.35,0.05);}
  }
 }
 for(int handIndex=0;handIndex<2;handIndex++)if(aimPosition[handIndex].w>0.5){
  float3 axis=float3(0,0,-1);float4 q=aimRotation[handIndex];
  axis=axis+2*cross(q.xyz,cross(q.xyz,axis)+q.w*axis);
  for(int aimBead=1;aimBead<=8;aimBead++){
   float t=sphere(o,d,aimPosition[handIndex].xyz+axis*(aimBead*0.06),0.007);
   if(t<best){best=t;color=lerp(float3(1,1,1),float3(1,0.7,0.05),saturate(aimPosition[handIndex].w-1));}
  }
 }
 return float4(color,1);
}
)";
struct EyeBuffer { float position[4]; float rotation[4]; float fov[4]; float handPosition[2][4]{}; float handRotation[2][4]{}; float aimPosition[2][4]{}; float aimRotation[2][4]{}; float sourceFov[4]{}; };
int TestSceneShaders() {
 for (const char* entry : {"VS", "PS", "PSGame"}) {
  ComPtr<ID3DBlob> blob, errors;
  HRESULT hr = D3DCompile(shader, strlen(shader), nullptr, nullptr, nullptr, entry,
      !strcmp(entry,"VS") ? "vs_4_0" : "ps_4_0", D3DCOMPILE_ENABLE_STRICTNESS, 0, &blob, &errors);
  if (errors) ScenePuts(static_cast<const char*>(errors->GetBufferPointer()));
  if (FAILED(hr)) return 11;
  ScenePrintf("%s shader compilation PASS\n", entry);
 }
 return 0;
}
static_assert(sizeof(EyeBuffer)==192);
struct EyeChain {
 XrSwapchain handle=XR_NULL_HANDLE; uint32_t w=0,h=0;
 std::vector<XrSwapchainImageD3D11KHR> images;
 std::vector<ComPtr<ID3D11RenderTargetView>> targets;
};
int RunScene(XrInstance instance, XrSystemId system, XrSession session, ID3D11Device* device, ID3D11DeviceContext* ctx) {
 EyeMirror mirror;
 XrInstanceProperties runtime{XR_TYPE_INSTANCE_PROPERTIES};
 bool commonOrientation=XR_SUCCEEDED(xrGetInstanceProperties(instance,&runtime))&&(strstr(runtime.runtimeName,"SteamVR")||strstr(runtime.runtimeName,"VirtualDesktop"));
 bool reprojectionKeyHeld=false;unsigned rateSequence[2]{},freshEyes[2]{};
 ScenePrintf("STEREO_REPROJECTION enabled=%u rotational-only source-eye-origin preserved\n",commonOrientation?1:0);
 HandLink handLink;bool handWriter=handLink.writer();
 ControllerProbe controllers;
 XrSpace space=XR_NULL_HANDLE;
 XrSpace headSpace=XR_NULL_HANDLE;
 PoseLink poseLink;bool poseWriter=poseLink.writer();unsigned poseSequence=0;
 ScenePrintf("Pose link writer: %s\n",poseWriter?"ready":"unavailable (another scene may be running)");
 if(poseWriter)poseLink.publish(SharedPose{});
 std::array<EyeChain,2> chains;
 int result=0;
 try {
  XrReferenceSpaceCreateInfo sci{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
  sci.referenceSpaceType=XR_REFERENCE_SPACE_TYPE_LOCAL; sci.poseInReferenceSpace.orientation.w=1;
  xrcheck(xrCreateReferenceSpace(session,&sci,&space));
  sci.referenceSpaceType=XR_REFERENCE_SPACE_TYPE_VIEW;
  xrcheck(xrCreateReferenceSpace(session,&sci,&headSpace));
  ScenePrintf("CONTROLLERS initialized=%u (tracking only)\n",controllers.init(instance,session)?1:0);
  uint32_t count=0;
  xrcheck(xrEnumerateViewConfigurationViews(instance,system,XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,0,&count,nullptr));
  if(count!=2) throw std::runtime_error("Stereo view count must be two");
  std::vector<XrViewConfigurationView> config(count,{XR_TYPE_VIEW_CONFIGURATION_VIEW});
  xrcheck(xrEnumerateViewConfigurationViews(instance,system,XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,count,&count,config.data()));
  xrcheck(xrEnumerateSwapchainFormats(session,0,&count,nullptr));
  std::vector<int64_t> formats(count); xrcheck(xrEnumerateSwapchainFormats(session,count,&count,formats.data()));
  int64_t format=0;
  for(auto f:formats) if(f==DXGI_FORMAT_R8G8B8A8_UNORM_SRGB || f==DXGI_FORMAT_B8G8R8A8_UNORM_SRGB) {format=f;break;}
  if(!format) throw std::runtime_error("No supported sRGB swapchain format");
  for(unsigned i=0;i<2;i++) {
   auto& chain=chains[i]; chain.w=config[i].recommendedImageRectWidth; chain.h=config[i].recommendedImageRectHeight;
   if constexpr(EyeWidth>=2160){chain.w=(std::min)(config[i].maxImageRectWidth,(std::max)(chain.w,EyeWidth));chain.h=(std::min)(config[i].maxImageRectHeight,(std::max)(chain.h,EyeHeight));}
   XrSwapchainCreateInfo ci{XR_TYPE_SWAPCHAIN_CREATE_INFO}; ci.usageFlags=XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT;
   ci.format=format; ci.sampleCount=1; ci.width=chain.w; ci.height=chain.h; ci.faceCount=1;ci.arraySize=1;ci.mipCount=1;
   xrcheck(xrCreateSwapchain(session,&ci,&chain.handle));
   xrcheck(xrEnumerateSwapchainImages(chain.handle,0,&count,nullptr));
   chain.images.resize(count,{XR_TYPE_SWAPCHAIN_IMAGE_D3D11_KHR});
   xrcheck(xrEnumerateSwapchainImages(chain.handle,count,&count,reinterpret_cast<XrSwapchainImageBaseHeader*>(chain.images.data())));
   for(auto& image:chain.images) {
    ComPtr<ID3D11RenderTargetView> target;
    D3D11_RENDER_TARGET_VIEW_DESC desc{};desc.Format=static_cast<DXGI_FORMAT>(format);desc.ViewDimension=D3D11_RTV_DIMENSION_TEXTURE2D;
    dxcheck(device->CreateRenderTargetView(image.texture,&desc,&target));chain.targets.push_back(target);
   }
   ScenePrintf("Eye %u: %u x %u, %u images\n",i,chain.w,chain.h,count);
   ScenePrintf("DISPLAY_RESOLUTION eye=%u transport=%ux%u swapchain=%ux%u runtimeRecommended=%ux%u runtimeMax=%ux%u\n",i,EyeWidth,EyeHeight,chain.w,chain.h,config[i].recommendedImageRectWidth,config[i].recommendedImageRectHeight,config[i].maxImageRectWidth,config[i].maxImageRectHeight);
  }
  ComPtr<ID3DBlob> vsBlob,psBlob,errors;
  HRESULT hr=D3DCompile(shader,strlen(shader),nullptr,nullptr,nullptr,"VS","vs_4_0",D3DCOMPILE_ENABLE_STRICTNESS,0,&vsBlob,&errors);
  if(FAILED(hr)&&errors) ScenePuts(static_cast<const char*>(errors->GetBufferPointer())); dxcheck(hr);
  errors.Reset(); hr=D3DCompile(shader,strlen(shader),nullptr,nullptr,nullptr,"PS","ps_4_0",D3DCOMPILE_ENABLE_STRICTNESS,0,&psBlob,&errors);
  if(FAILED(hr)&&errors) ScenePuts(static_cast<const char*>(errors->GetBufferPointer())); dxcheck(hr);
  ComPtr<ID3D11VertexShader> vs;ComPtr<ID3D11PixelShader> ps;
  dxcheck(device->CreateVertexShader(vsBlob->GetBufferPointer(),vsBlob->GetBufferSize(),nullptr,&vs));
  dxcheck(device->CreatePixelShader(psBlob->GetBufferPointer(),psBlob->GetBufferSize(),nullptr,&ps));
  ComPtr<ID3DBlob> gameBlob;
  dxcheck(D3DCompile(shader,strlen(shader),nullptr,nullptr,nullptr,"PSGame","ps_4_0",D3DCOMPILE_ENABLE_STRICTNESS,0,&gameBlob,nullptr));
  ComPtr<ID3D11PixelShader> gameShader;dxcheck(device->CreatePixelShader(gameBlob->GetBufferPointer(),gameBlob->GetBufferSize(),nullptr,&gameShader));
  D3D11_SAMPLER_DESC sd{};sd.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;sd.AddressU=sd.AddressV=sd.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;sd.MaxLOD=D3D11_FLOAT32_MAX;
  ComPtr<ID3D11SamplerState> sampler;dxcheck(device->CreateSamplerState(&sd,&sampler));
  GameDisplay gameDisplay;dxcheck(gameDisplay.init(device));bool gameWasVisible=false; GpuTimer gpuTimer;gpuTimer.init(device);
  D3D11_BUFFER_DESC bd{};bd.ByteWidth=sizeof(EyeBuffer);bd.Usage=D3D11_USAGE_DEFAULT;bd.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
  ComPtr<ID3D11Buffer> buffer;dxcheck(device->CreateBuffer(&bd,nullptr,&buffer));
  D3D11_RASTERIZER_DESC rd{};rd.FillMode=D3D11_FILL_SOLID;rd.CullMode=D3D11_CULL_NONE;rd.DepthClipEnable=TRUE;
  ComPtr<ID3D11RasterizerState> raster;dxcheck(device->CreateRasterizerState(&rd,&raster));
  bool running=false,quit=false,requested=false;unsigned long long frames=0;
  ULONGLONG lastLog=0,exitTime=0;
  double timingWait=0,timingWork=0,timingMirror=0,timingEnd=0,timingMax=0,timingStart=GameDisplay::clockMs();unsigned timingCount=0;
  std::array<XrCompositionLayerProjectionView,2> lastProjection{};
  ULONGLONG lastProjectionTime=0;unsigned heldLayers=0,emptyLayers=0,hiddenFrames=0,invalidViews=0;
  ScenePuts("Scene 0.78 ready (Hands.v4, grip input). No play-time limit. CTRL+END exits; CTRL+SHIFT+M toggles desktop mirror (30 fps).");
  while(!quit) {
   XrEventDataBuffer ev{XR_TYPE_EVENT_DATA_BUFFER}; XrResult poll;
   while((poll=xrPollEvent(instance,&ev))==XR_SUCCESS) {
    if(ev.type==XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING) quit=true;
    if(ev.type==XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) {
     auto state=reinterpret_cast<XrEventDataSessionStateChanged*>(&ev)->state;ScenePrintf("Session state: %d\n",state);
     if(state==XR_SESSION_STATE_READY) {XrSessionBeginInfo bi{XR_TYPE_SESSION_BEGIN_INFO};bi.primaryViewConfigurationType=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;xrcheck(xrBeginSession(session,&bi));running=true;}
     if(state==XR_SESSION_STATE_STOPPING) {xrcheck(xrEndSession(session));running=false;quit=true;}
     if(state==XR_SESSION_STATE_EXITING || state==XR_SESSION_STATE_LOSS_PENDING) quit=true;
    }
    ev={XR_TYPE_EVENT_DATA_BUFFER};
   }
   xrcheck(poll); if(quit) break;
   if((GetAsyncKeyState(VK_END)&0x8000)&&(GetAsyncKeyState(VK_CONTROL)&0x8000)) {
    if(!running) break;
    if(!requested) {xrcheck(xrRequestExitSession(session));requested=true;exitTime=GetTickCount64();}
   }
   if(requested && GetTickCount64()-exitTime>5000) break;
   if(!running) {Sleep(20);continue;}
   bool reprojectionKey=(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState(VK_SHIFT)&0x8000)&&(GetAsyncKeyState('R')&0x8000);
   if(reprojectionKey&&!reprojectionKeyHeld){commonOrientation=!commonOrientation;ScenePrintf("STEREO_REPROJECTION enabled=%u\n",commonOrientation?1:0);}
   reprojectionKeyHeld=reprojectionKey;
   double cycleStart=GameDisplay::clockMs();
   XrFrameWaitInfo wi{XR_TYPE_FRAME_WAIT_INFO};XrFrameState frame{XR_TYPE_FRAME_STATE};xrcheck(xrWaitFrame(session,&wi,&frame));
   double afterWait=GameDisplay::clockMs();timingWait+=afterWait-cycleStart;
   XrFrameBeginInfo bi{XR_TYPE_FRAME_BEGIN_INFO};xrcheck(xrBeginFrame(session,&bi));
   std::array<XrCompositionLayerProjectionView,2> projection{{{XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW},{XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW}}};
   XrCompositionLayerProjection layer{XR_TYPE_COMPOSITION_LAYER_PROJECTION};layer.space=space;layer.viewCount=2;layer.views=projection.data();
   double inputStart=GameDisplay::clockMs();
   controllers.sample(session,space,frame.predictedDisplayTime);
   bool rendered=false;
   SharedPose framePose;framePose.sequence=++poseSequence;
   // Publish tracking before uploads and swapchain waits. The game no longer
   // waits for both eye submissions to receive this cycle's controller pose.
   XrViewState state{XR_TYPE_VIEW_STATE};std::array<XrView,2> views{{{XR_TYPE_VIEW},{XR_TYPE_VIEW}}};
   const auto needed=XR_VIEW_STATE_POSITION_VALID_BIT|XR_VIEW_STATE_ORIENTATION_VALID_BIT;
   if(frame.shouldRender){
    XrViewLocateInfo li{XR_TYPE_VIEW_LOCATE_INFO};li.viewConfigurationType=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;li.displayTime=frame.predictedDisplayTime;li.space=space;
    xrcheck(xrLocateViews(session,&li,&state,2,&count,views.data()));
    XrSpaceLocation head{XR_TYPE_SPACE_LOCATION};
    if(XR_SUCCEEDED(xrLocateSpace(headSpace,space,frame.predictedDisplayTime,&head)) && (head.locationFlags&(XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_VALID_BIT))==(XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_VALID_BIT)) {
     framePose.valid=1;
     framePose.position[0]=head.pose.position.x;framePose.position[1]=head.pose.position.y;framePose.position[2]=head.pose.position.z;
     framePose.orientation[0]=head.pose.orientation.x;framePose.orientation[1]=head.pose.orientation.y;framePose.orientation[2]=head.pose.orientation.z;framePose.orientation[3]=head.pose.orientation.w;
    }
    if(count==2 && (state.viewStateFlags&needed)==needed) {
     if(framePose.valid){
      framePose.reserved=1;
      for(unsigned i=0;i<2;i++){
       framePose.eyes[i].position[0]=views[i].pose.position.x;framePose.eyes[i].position[1]=views[i].pose.position.y;framePose.eyes[i].position[2]=views[i].pose.position.z;
       framePose.eyes[i].orientation[0]=views[i].pose.orientation.x;framePose.eyes[i].orientation[1]=views[i].pose.orientation.y;framePose.eyes[i].orientation[2]=views[i].pose.orientation.z;framePose.eyes[i].orientation[3]=views[i].pose.orientation.w;
       framePose.eyes[i].fov[0]=views[i].fov.angleLeft;framePose.eyes[i].fov[1]=views[i].fov.angleRight;framePose.eyes[i].fov[2]=views[i].fov.angleUp;framePose.eyes[i].fov[3]=views[i].fov.angleDown;
      }
     }
    }
   }
   if(handWriter){
    SharedHands packet;
    for(unsigned h=0;h<2;h++){
     XrPosef grip{},aim{};
     // Button/axis activity is independent of spatial tracking (e.g. hand at the hip).
     if(framePose.valid){
      packet.hands[h].buttonsActive=controllers.buttonsActive[h];packet.hands[h].buttons=controllers.buttons[h];
      packet.hands[h].stickValid=controllers.stickActive[h]?1:0;memcpy(packet.hands[h].stick,controllers.stickValues[h],sizeof(packet.hands[h].stick));
     }
     if(framePose.valid&&controllers.get(h,grip)&&controllers.getAim(h,aim)){
      packet.hands[h].valid=1;packet.hands[h].trigger=controllers.triggerValue(h);
      memcpy(packet.hands[h].grip.position,&grip.position,12);memcpy(packet.hands[h].grip.orientation,&grip.orientation,16);
      memcpy(packet.hands[h].aim.position,&aim.position,12);memcpy(packet.hands[h].aim.orientation,&aim.orientation,16);
     }
    }
    handLink.publish(packet);
   }
   if(poseWriter)poseLink.publish(framePose);
   double inputEnd=GameDisplay::clockMs();
   bool gameReady=frame.shouldRender?gameDisplay.update(ctx):gameWasVisible;
   double uploadEnd=GameDisplay::clockMs();
   if(poseSequence%120==0&&gameDisplay.metrics.reads){const auto& m=gameDisplay.metrics;ScenePrintf("DISPLAY_PERF size=%ux%u reads=%llu uploads=%llu unchanged=%llu busy=%llu invalid=%llu avgReadMs=%.4f avgUploadCallMs=%.4f maxUploadCallMs=%.4f\n",EyeWidth,EyeHeight,m.reads,m.uploads,m.unchanged,m.busy,m.invalid,m.readMs/static_cast<double>(m.reads),m.uploads?m.uploadMs/static_cast<double>(m.uploads):0,m.maxUploadMs);}
   if(gameReady)for(unsigned eye=0;eye<2;eye++){unsigned seq=gameDisplay.sequence(eye);if(seq!=rateSequence[eye]){++freshEyes[eye];rateSequence[eye]=seq;}}
   if(gameReady!=gameWasVisible){ScenePrintf("GAME_PREVIEW %s leftSequence=%u rightSequence=%u\n",gameReady?"VISIBLE":"WAITING_FOR_FRESH_PAIR",gameDisplay.sequence(0),gameDisplay.sequence(1));gameWasVisible=gameReady;}
   if(frame.shouldRender) {
    if(count==2 && (state.viewStateFlags&needed)==needed) {
     for(unsigned i=0;i<2;i++) {
      auto& chain=chains[i]; auto& view=views[i];uint32_t index=0;
      XrSwapchainImageAcquireInfo ai{XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};xrcheck(xrAcquireSwapchainImage(chain.handle,&ai,&index));
      XrSwapchainImageWaitInfo swi{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};swi.timeout=XR_INFINITE_DURATION;xrcheck(xrWaitSwapchainImage(chain.handle,&swi));
      EyeBuffer data{{view.pose.position.x,view.pose.position.y,view.pose.position.z,0},
       {view.pose.orientation.x,view.pose.orientation.y,view.pose.orientation.z,view.pose.orientation.w},
       {tanf(view.fov.angleLeft),tanf(view.fov.angleRight),tanf(view.fov.angleDown),tanf(view.fov.angleUp)}};
      bool panel=gameReady&&gameDisplay.panel()&&framePose.valid;
      bool reproject=false;
      if(gameReady&&!panel&&commonOrientation){
       const auto& source=gameDisplay.pose(i);
       reproject=ReprojectionRotation(source.orientation,&view.pose.orientation.x,data.rotation)&&ReprojectionFov(source.fov,data.sourceFov);
       if(reproject)data.position[3]=-1;
      }
      if(panel){
       float inv[4]={-framePose.orientation[0],-framePose.orientation[1],-framePose.orientation[2],framePose.orientation[3]};
       float delta[4]={view.pose.position.x-framePose.position[0],view.pose.position.y-framePose.position[1],view.pose.position.z-framePose.position[2],0},temp[4],local[4];
       QuatMultiply(inv,delta,temp);QuatMultiply(temp,framePose.orientation,local);
       memcpy(data.position,local,3*sizeof(float));data.position[3]=1;
       float q[4]={view.pose.orientation.x,view.pose.orientation.y,view.pose.orientation.z,view.pose.orientation.w};
       QuatMultiply(inv,q,data.rotation);
      }
      for(unsigned h=0;h<2;h++){
       XrPosef hand{};
       if(controllers.getAim(h,hand)){
        data.aimPosition[h][0]=hand.position.x;data.aimPosition[h][1]=hand.position.y;data.aimPosition[h][2]=hand.position.z;data.aimPosition[h][3]=1+controllers.triggerValue(h);
        data.aimRotation[h][0]=hand.orientation.x;data.aimRotation[h][1]=hand.orientation.y;data.aimRotation[h][2]=hand.orientation.z;data.aimRotation[h][3]=hand.orientation.w;
       }
       if(controllers.get(h,hand)){
        data.handPosition[h][0]=hand.position.x;data.handPosition[h][1]=hand.position.y;data.handPosition[h][2]=hand.position.z;data.handPosition[h][3]=1;
        data.handRotation[h][0]=hand.orientation.x;data.handRotation[h][1]=hand.orientation.y;data.handRotation[h][2]=hand.orientation.z;data.handRotation[h][3]=hand.orientation.w;
       }
      }
      if(i==0)gpuTimer.begin(ctx);ctx->UpdateSubresource(buffer.Get(),0,nullptr,&data,0,0);
      auto* target=chain.targets.at(index).Get();ctx->OMSetRenderTargets(1,&target,nullptr);
      D3D11_VIEWPORT vp{0,0,static_cast<float>(chain.w),static_cast<float>(chain.h),0,1};ctx->RSSetViewports(1,&vp);ctx->RSSetState(raster.Get());
      ctx->IASetInputLayout(nullptr);ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
      ctx->VSSetShader(vs.Get(),nullptr,0);ctx->PSSetShader(gameReady?gameShader.Get():ps.Get(),nullptr,0);auto* cb=buffer.Get();ctx->PSSetConstantBuffers(0,1,&cb);
      if(gameReady){auto* texture=gameDisplay.texture(panel?0:i);auto* filter=sampler.Get();ctx->PSSetShaderResources(0,1,&texture);ctx->PSSetSamplers(0,1,&filter);}
      if(gameReady||!gameDisplay.hasDisplayedGame())ctx->Draw(3,0);
      else {const float black[4]={0,0,0,1};ctx->ClearRenderTargetView(target,black);}
      if(i==0)gpuTimer.end(ctx);ID3D11ShaderResourceView* empty=nullptr;ctx->PSSetShaderResources(0,1,&empty);
      ctx->OMSetRenderTargets(0,nullptr,nullptr);
      if(i==0){double start=GameDisplay::clockMs();mirror.capture(device,ctx,chain.images.at(index).texture);timingMirror+=GameDisplay::clockMs()-start;}
      XrSwapchainImageReleaseInfo ri{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};xrcheck(xrReleaseSwapchainImage(chain.handle,&ri));
      projection[i].pose=view.pose;projection[i].fov=view.fov;projection[i].subImage.swapchain=chain.handle;
      if(gameReady&&!panel){const auto& source=gameDisplay.pose(i);projection[i].pose={{source.orientation[0],source.orientation[1],source.orientation[2],source.orientation[3]},{source.position[0],source.position[1],source.position[2]}};projection[i].fov={source.fov[0],source.fov[1],source.fov[2],source.fov[3]};if(reproject){projection[i].pose.orientation=view.pose.orientation;projection[i].fov=view.fov;}}
      projection[i].subImage.imageRect.extent={static_cast<int32_t>(chain.w),static_cast<int32_t>(chain.h)};
     }
     rendered=true;++frames;lastProjection=projection;lastProjectionTime=GetTickCount64();
     if(GetTickCount64()-lastLog>1000) {auto p=views[0].pose.position;ScenePrintf("Frame %llu: left eye %.3f %.3f %.3f m; tracking flags 0x%llx\n",frames,p.x,p.y,p.z,static_cast<unsigned long long>(state.viewStateFlags));lastLog=GetTickCount64();}
    }
   }
   // Reuse released images briefly during tracking gaps, without fabricating
   // tracking data or overriding the runtime's shouldRender decision.
   if(frame.shouldRender&&!rendered){
    ++invalidViews;auto now=GetTickCount64();
    if(lastProjectionTime&&now>=lastProjectionTime&&now-lastProjectionTime<250){projection=lastProjection;rendered=true;++heldLayers;}
   }
   if(!frame.shouldRender)++hiddenFrames;
   if(!rendered)++emptyLayers;
   const XrCompositionLayerBaseHeader* layers[]={reinterpret_cast<const XrCompositionLayerBaseHeader*>(&layer)};
   XrFrameEndInfo ei{XR_TYPE_FRAME_END_INFO};ei.displayTime=frame.predictedDisplayTime;ei.environmentBlendMode=XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
   ei.layerCount=rendered?1:0;ei.layers=rendered?layers:nullptr;
   double beforeEnd=GameDisplay::clockMs();timingWork+=beforeEnd-afterWait;xrcheck(xrEndFrame(session,&ei));
   double afterEnd=GameDisplay::clockMs();timingEnd+=afterEnd-beforeEnd;mirror.show(device,ctx);timingMirror+=GameDisplay::clockMs()-afterEnd;
   double cycleEnd=GameDisplay::clockMs();
   if(cycleEnd-cycleStart>50)ScenePrintf("SLOW_FRAME waitMs=%.3f beginMs=%.3f inputMs=%.3f uploadMs=%.3f renderMs=%.3f endMs=%.3f mirrorMs=%.3f layers=%u render=%u\n",afterWait-cycleStart,inputStart-afterWait,inputEnd-inputStart,uploadEnd-inputEnd,beforeEnd-uploadEnd,afterEnd-beforeEnd,cycleEnd-afterEnd,ei.layerCount,frame.shouldRender);timingMax=(std::max)(timingMax,cycleEnd-cycleStart);++timingCount;
   if(cycleEnd-timingStart>=2000){
    double seconds=(cycleEnd-timingStart)/1000.0;
    ScenePrintf("FRAME_DELIVERY xrLoopsPerSecond=%.2f freshLeftPerSecond=%.2f freshRightPerSecond=%.2f rotationalReprojection=%u\n",timingCount/seconds,freshEyes[0]/seconds,freshEyes[1]/seconds,commonOrientation?1:0);freshEyes[0]=freshEyes[1]=0;
    if(gameReady){auto now=GetTickCount64();const auto& a=gameDisplay.metadata(0);const auto& b=gameDisplay.metadata(1);
     ScenePrintf("STEREO_AGE leftMs=%llu rightMs=%llu leftPose=%u rightPose=%u leftFrame=%u rightFrame=%u\n",now>=a.timestamp?now-a.timestamp:0,now>=b.timestamp?now-b.timestamp:0,a.poseSequence,b.poseSequence,a.sequence,b.sequence);}
    ScenePrintf("XR_SUBMISSION held=%u empty=%u hidden=%u invalidViews=%u\n",heldLayers,emptyLayers,hiddenFrames,invalidViews);heldLayers=emptyLayers=hiddenFrames=invalidViews=0;gpuTimer.report();ScenePrintf("SCENE_PACING game=%u render=%u loops=%u avgWaitMs=%.3f avgWorkMs=%.3f avgMirrorMs=%.3f avgEndMs=%.3f maxCycleMs=%.3f predictedPeriodMs=%.3f\n",gameReady?1:0,frame.shouldRender?1:0,timingCount,timingWait/timingCount,timingWork/timingCount,timingMirror/timingCount,timingEnd/timingCount,timingMax,frame.predictedDisplayPeriod/1000000.0);timingWait=timingWork=timingMirror=timingEnd=timingMax=0;timingCount=0;timingStart=cycleEnd;}
  }
  ScenePrintf("Scene stopped. Rendered frames: %llu. Visual validation requires headset feedback.\n",frames);
 } catch(const std::exception& e) {ScenePrintf("Scene failed: %s\n",e.what());result=10;}
 ctx->ClearState();ctx->Flush();
 for(auto& chain:chains) {chain.targets.clear();if(chain.handle) xrDestroySwapchain(chain.handle);}
 if(space) xrDestroySpace(space);
 if(headSpace)xrDestroySpace(headSpace);
 if(handWriter)handLink.publish(SharedHands{});
 if(poseWriter)poseLink.publish(SharedPose{});
 return result;
}









