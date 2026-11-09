#pragma once
#include <d3d9.h>
#include <vector>
#include <string>
#include <algorithm>
#include <wrl/client.h>
#include "draw-camera.h"
// The binary state format is local diagnostic data, never a distributable game asset.
struct ShaderStateSample {
 DWORD magic=0x35565246,version=1,capture=0,index=0,frame=0,shaderHash=0;
 DWORD targetWidth=0,targetHeight=0,targetFormat=0,constantCount=0;
 HRESULT projectionResult=E_FAIL,viewResult=E_FAIL,constantsResult=E_FAIL;
 DWORD drawKind=0,primitiveCount=0;
 float projection[16]{},view[16]{},constants[256][4]{};
};
static_assert(sizeof(ShaderStateSample)==4284,"Snapshot layout must remain stable");
class ShaderInventory {
 struct Key {
  IDirect3DVertexShader9* shader;DWORD width,height;D3DFORMAT format;float projection[16];Microsoft::WRL::ComPtr<IDirect3DPixelShader9> pixel;DWORD clip=0;
  Microsoft::WRL::ComPtr<IDirect3DVertexBuffer9> vertices;
  Microsoft::WRL::ComPtr<IDirect3DIndexBuffer9> indices;
  Microsoft::WRL::ComPtr<IDirect3DVertexDeclaration9> declaration;
  UINT offset=0,stride=0,minVertex=0,vertexCount=0,startIndex=0,primitives=0;INT baseVertex=0;
 };
 std::vector<Key> seen;
 struct MeshSource {Microsoft::WRL::ComPtr<IDirect3DVertexBuffer9> buffer;unsigned sample;};
 std::vector<MeshSource> meshSources;
 unsigned captureId=0,untilFrame=0,attempts=0,firstPersonSamples=0,skinSamples=0;
 std::wstring directory;
 bool captureMeshes=false;unsigned meshBytes=0;
 bool write(const std::wstring& path,const void* data,DWORD size) {
  HANDLE f=CreateFileW(path.c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
  if(f==INVALID_HANDLE_VALUE)return false;
  DWORD done=0;bool ok=WriteFile(f,data,size,&done,nullptr)&&done==size;CloseHandle(f);return ok;
 }
public:
 void rightPose(unsigned frameNumber,const CameraMotion& motion,const float* aim,const float* reference){
  char text[1000];int n=sprintf_s(text,"version=2 frame=%u tracked=%u\naim=%.9g,%.9g,%.9g,%.9g\nreference=%.9g,%.9g,%.9g,%.9g\nmatrix=%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g\n",frameNumber,motion.directHand?1:0,aim[0],aim[1],aim[2],aim[3],reference[0],reference[1],reference[2],reference[3],motion.handMatrix[0],motion.handMatrix[1],motion.handMatrix[2],motion.handMatrix[3],motion.handMatrix[4],motion.handMatrix[5],motion.handMatrix[6],motion.handMatrix[7],motion.handMatrix[8]);
  if(n>0)write(directory+L"right-pose.txt",text,static_cast<DWORD>(n));
 }
 void leftPose(unsigned frameNumber,const CameraMotion& motion,const float* grip,const float* reference,const float* position,const float* origin,const float* correction){
  char text[1200];int n=sprintf_s(text,"version=1 frame=%u tracked=%u\ngrip=%.9g,%.9g,%.9g,%.9g\nreference=%.9g,%.9g,%.9g,%.9g\npalm=%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g\n",frameNumber,motion.leftHandTracked?1:0,grip[0],grip[1],grip[2],grip[3],reference[0],reference[1],reference[2],reference[3],motion.leftHandMatrix[0],motion.leftHandMatrix[1],motion.leftHandMatrix[2],motion.leftHandMatrix[3],motion.leftHandMatrix[4],motion.leftHandMatrix[5],motion.leftHandMatrix[6],motion.leftHandMatrix[7],motion.leftHandMatrix[8]);
  if(n>0)write(directory+L"left-pose.txt",text,static_cast<DWORD>(n));
  n=sprintf_s(text,"version=1\nposition=%.9g,%.9g,%.9g\norigin=%.9g,%.9g,%.9g\nhead=%.9g,%.9g,%.9g,%.9g\ncorrection=%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g\n",position[0],position[1],position[2],origin[0],origin[1],origin[2],motion.rotation[0],motion.rotation[1],motion.rotation[2],motion.rotation[3],correction[0],correction[1],correction[2],correction[3],correction[4],correction[5],correction[6],correction[7],correction[8]);
  if(n>0)write(directory+L"left-calibration.txt",text,static_cast<DWORD>(n));
 }
 // Diagnostic references must not retain shader resources after the four-frame capture.
 unsigned finish(unsigned frameNumber){
  if(!untilFrame||frameNumber<untilFrame)return 0;
  unsigned n=count();for(auto& key:seen)key.shader->Release();seen.clear();meshSources.clear();untilFrame=0;return n;
 }
 void begin(const std::wstring& path,unsigned frameNumber,bool meshes=false) {
  captureMeshes=meshes;meshBytes=0;meshSources.clear();
  directory=path+L"Fallout3VR-capture-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64())+L"\\";CreateDirectoryW(directory.c_str(),nullptr);for(auto& key:seen)key.shader->Release();seen.clear();++captureId;untilFrame=frameNumber+4;attempts=0;firstPersonSamples=skinSamples=0;
 }
 unsigned count()const{return static_cast<unsigned>(seen.size());}
 unsigned id()const{return captureId;}
 // Called only on the render thread. Expensive reads are bounded to four frames.
 int sample(IDirect3DDevice9* device,unsigned frameNumber,unsigned kind,unsigned primitives,INT baseVertex=0,UINT minVertex=0,UINT vertexCount=0,UINT startIndex=0) {
  if(!captureId || frameNumber>=untilFrame || seen.size()>=256 || attempts>=20000)return 0;
  ++attempts;
  IDirect3DVertexShader9* shader=nullptr;
  if(FAILED(device->GetVertexShader(&shader))||!shader)return 0;
  IDirect3DSurface9* target=nullptr;D3DSURFACE_DESC desc{};
  if(SUCCEEDED(device->GetRenderTarget(0,&target))&&target){target->GetDesc(&desc);target->Release();}
  ShaderStateSample state;
  state.projectionResult=device->GetTransform(D3DTS_PROJECTION,reinterpret_cast<D3DMATRIX*>(state.projection));
  bool firstPerson=SUCCEEDED(state.projectionResult)&&state.projection[5]>2.2f&&std::fabs(state.projection[11]-1)<0.00001f;
  // Reserve the capture for world actors; repeated player-arm draws previously
  // exhausted all 128 slots before later world passes could be observed.
  Microsoft::WRL::ComPtr<IDirect3DPixelShader9> pixel;device->GetPixelShader(&pixel);DWORD clipMask=0;device->GetRenderState(D3DRS_CLIPPLANEENABLE,&clipMask);
  UINT bytes=0;
  if(FAILED(shader->GetFunction(nullptr,&bytes))||bytes==0||bytes>65536){shader->Release();return -1;}
  std::vector<unsigned char> code(bytes);
  if(FAILED(shader->GetFunction(code.data(),&bytes))){shader->Release();return -1;}
  unsigned hash=2166136261u;for(auto c:code)hash=(hash^c)*16777619u;
  bool worldSkin=!firstPerson&&ProfileRegister(hash)==1;
  if(worldSkin&&skinSamples>=128){shader->Release();return 0;}
  // Clothes, fingers and weapon parts can share both shaders. During a mesh
  // capture, deduplicate the actual draw range, not just the material. Own COM
  // references until finish() so recycled addresses cannot hide a new mesh.
  Key geometry{};bool detailedMesh=captureMeshes&&firstPerson&&kind==82;
  if(detailedMesh){
   device->GetStreamSource(0,&geometry.vertices,&geometry.offset,&geometry.stride);
   device->GetIndices(&geometry.indices);device->GetVertexDeclaration(&geometry.declaration);
   geometry.baseVertex=baseVertex;geometry.minVertex=minVertex;geometry.vertexCount=vertexCount;geometry.startIndex=startIndex;geometry.primitives=primitives;
  }
  if((!firstPerson&&!worldSkin)||(firstPerson&&firstPersonSamples>=16))for(auto& key:seen){
   bool sameGeometry=!detailedMesh||(key.vertices.Get()==geometry.vertices.Get()&&key.indices.Get()==geometry.indices.Get()&&key.declaration.Get()==geometry.declaration.Get()&&key.offset==geometry.offset&&key.stride==geometry.stride&&key.baseVertex==baseVertex&&key.minVertex==minVertex&&key.vertexCount==vertexCount&&key.startIndex==startIndex&&key.primitives==primitives);
   if(sameGeometry&&key.shader==shader&&key.pixel.Get()==pixel.Get()&&key.clip==clipMask&&key.width==desc.Width&&key.height==desc.Height&&key.format==desc.Format&&memcmp(key.projection,state.projection,sizeof(key.projection))==0){shader->Release();return 0;}
  }
  if(firstPerson)++firstPersonSamples;if(worldSkin)++skinSamples;
  state.capture=captureId;state.index=count();state.frame=frameNumber;state.shaderHash=hash;
  state.targetWidth=desc.Width;state.targetHeight=desc.Height;state.targetFormat=desc.Format;
  state.drawKind=kind;state.primitiveCount=primitives;
  state.viewResult=device->GetTransform(D3DTS_VIEW,reinterpret_cast<D3DMATRIX*>(state.view));
  D3DCAPS9 caps{};if(SUCCEEDED(device->GetDeviceCaps(&caps)))state.constantCount=std::min(caps.MaxVertexShaderConst,256ul);
  if(state.constantCount)state.constantsResult=device->GetVertexShaderConstantF(0,&state.constants[0][0],state.constantCount);
  wchar_t filename[128];swprintf_s(filename,L"Fallout3VR-shader-%08x.bin",hash);
  bool saved=write(directory+filename,code.data(),bytes);
  swprintf_s(filename,L"Fallout3VR-state-%u-%u-%08x.bin",captureId,state.index,hash);
  saved=write(directory+filename,&state,sizeof(state))&&saved;
  {
   IDirect3DVertexBuffer9* vertices=nullptr;IDirect3DIndexBuffer9* indices=nullptr;
   UINT offset=0,stride=0;
   HRESULT streamResult=device->GetStreamSource(0,&vertices,&offset,&stride),indexResult=device->GetIndices(&indices);
   D3DVIEWPORT9 viewport{};HRESULT viewportResult=device->GetViewport(&viewport);
   RECT scissor{};HRESULT scissorResult=device->GetScissorRect(&scissor);
   char details[4096];int used=snprintf(details,sizeof(details),
    "capture=%u frame=%u sample=%u shader=%08x primitives=%u kind=%u\nstreamHR=%08lx vertexBuffer=%p offset=%u stride=%u indexHR=%08lx indexBuffer=%p\nviewportHR=%08lx viewport=%lu,%lu,%lu,%lu depth=%.9g,%.9g scissorHR=%08lx scissor=%ld,%ld,%ld,%ld\n",
    captureId,frameNumber,state.index,hash,primitives,kind,streamResult,static_cast<void*>(vertices),offset,stride,indexResult,static_cast<void*>(indices),
    viewportResult,viewport.X,viewport.Y,viewport.Width,viewport.Height,viewport.MinZ,viewport.MaxZ,scissorResult,scissor.left,scissor.top,scissor.right,scissor.bottom);
   if(used>0&&used<3000)used+=snprintf(details+used,sizeof(details)-used,"baseVertex=%d minVertex=%u vertexCount=%u startIndex=%u\n",baseVertex,minVertex,vertexCount,startIndex);
   // Identifies same-size offscreen/depth passes without dumping textures.
   IDirect3DSurface9 *rt=nullptr,*bb=nullptr,*depth=nullptr;
   device->GetRenderTarget(0,&rt);device->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&bb);device->GetDepthStencilSurface(&depth);
   if(used>0&&used<3000)used+=snprintf(details+used,sizeof(details)-used,"renderTarget=%p backBuffer=%p depthSurface=%p isBackBuffer=%u\n",static_cast<void*>(rt),static_cast<void*>(bb),static_cast<void*>(depth),rt&&rt==bb?1u:0u);
   if(rt)rt->Release();if(bb)bb->Release();if(depth)depth->Release();
   if(hash==0xb2475655u)for(DWORD stage=0;stage<5;stage++){
    IDirect3DBaseTexture9* texture=nullptr;
    if(SUCCEEDED(device->GetTexture(stage,&texture))&&texture){
     if(texture->GetType()==D3DRTYPE_TEXTURE){
      D3DSURFACE_DESC td{};HRESULT th=static_cast<IDirect3DTexture9*>(texture)->GetLevelDesc(0,&td);
      DWORD au=0,av=0;auto hu=device->GetSamplerState(stage,D3DSAMP_ADDRESSU,&au),hv=device->GetSamplerState(stage,D3DSAMP_ADDRESSV,&av);
      if(used>0&&used<2800)used+=snprintf(details+used,sizeof(details)-used,"waterSampler stage=%lu u=%lu v=%lu hr=%08lx,%08lx\n",stage,au,av,hu,hv);
      IDirect3DSurface9* textureTarget=nullptr;static_cast<IDirect3DTexture9*>(texture)->GetSurfaceLevel(0,&textureTarget);
      if(used>0&&used<3000)used+=snprintf(details+used,sizeof(details)-used,"waterTexture stage=%lu hr=%08lx pointer=%p size=%ux%u format=%u usage=%lu surface=%p depthTracked=%u depthVR=%u\n",stage,th,static_cast<void*>(texture),td.Width,td.Height,static_cast<unsigned>(td.Format),td.Usage,static_cast<void*>(textureTarget),WaterDepth().contains(textureTarget)?1u:0u,WaterDepth().inVR(static_cast<IDirect3DTexture9*>(texture))?1u:0u);
      if(textureTarget)textureTarget->Release();
     }
     texture->Release();
    }
   }
   // F8 during hand aiming, or Ctrl+F8. Local data, never a release asset.
   if(captureMeshes&&kind==82&&firstPerson&&vertices&&stride>=12&&stride<=128&&meshBytes<8*1024*1024){
    D3DVERTEXBUFFER_DESC vd{};void* meshData=nullptr;
    unsigned sourceSample=state.index;bool alreadySaved=false;
    for(const auto& source:meshSources)if(source.buffer.Get()==vertices){sourceSample=source.sample;alreadySaved=true;break;}
    if(!alreadySaved&&SUCCEEDED(vertices->GetDesc(&vd))&&vd.Size&&vd.Size<=512*1024&&vd.Size<=8*1024*1024-meshBytes&&SUCCEEDED(vertices->Lock(0,vd.Size,&meshData,D3DLOCK_READONLY))){
     swprintf_s(filename,L"Fallout3VR-mesh-%u-%u.bin",captureId,state.index);
     if(meshData)saved=write(directory+filename,meshData,vd.Size)&&saved;
     // Keep a fingerprint in the shareable text even though the collector
     // deliberately excludes the game's raw mesh assets.
     if(meshData&&used>0&&used<3000){unsigned meshHash=2166136261u;const auto* meshRaw=static_cast<const unsigned char*>(meshData);for(unsigned i=0;i<vd.Size;i++)meshHash=(meshHash^meshRaw[i])*16777619u;used+=snprintf(details+used,sizeof(details)-used,"meshFingerprint=%08x meshBytes=%lu\n",meshHash,vd.Size);}
     vertices->Unlock();meshBytes+=vd.Size;
     MeshSource source;source.buffer=vertices;source.sample=state.index;meshSources.push_back(source);
    }
    if(used>0&&used<3000)used+=snprintf(details+used,sizeof(details)-used,"meshSourceSample=%u\n",sourceSample);
    IDirect3DVertexDeclaration9* declaration=nullptr;
    if(SUCCEEDED(device->GetVertexDeclaration(&declaration))&&declaration){
     D3DVERTEXELEMENT9 elements[MAXD3DDECLLENGTH+1]{};UINT count=MAXD3DDECLLENGTH+1;
     if(SUCCEEDED(declaration->GetDeclaration(elements,&count))&&count<=MAXD3DDECLLENGTH+1){
      swprintf_s(filename,L"Fallout3VR-declaration-%u-%u.bin",captureId,state.index);saved=write(directory+filename,elements,count*sizeof(D3DVERTEXELEMENT9))&&saved;
     }
     declaration->Release();
    }
    if(indices&&meshBytes<8*1024*1024){
     D3DINDEXBUFFER_DESC id{};void* data=nullptr;
     if(SUCCEEDED(indices->GetDesc(&id))&&id.Size&&id.Size<=512*1024&&id.Size<=8*1024*1024-meshBytes&&SUCCEEDED(indices->Lock(0,id.Size,&data,D3DLOCK_READONLY))){
      swprintf_s(filename,L"Fallout3VR-indices-%u-%u.bin",captureId,state.index);
      if(data)saved=write(directory+filename,data,id.Size)&&saved;
      indices->Unlock();meshBytes+=id.Size;
      if(used>0&&used<3000)used+=snprintf(details+used,sizeof(details)-used,"indexFormat=%u indexBytes=%u\n",static_cast<unsigned>(id.Format),id.Size);
     }
    }
   }
   if(vertices)vertices->Release();if(indices)indices->Release();
   for(auto rs:{D3DRS_CLIPPLANEENABLE,D3DRS_SCISSORTESTENABLE,D3DRS_CULLMODE,D3DRS_ZENABLE,D3DRS_ZWRITEENABLE,D3DRS_ZFUNC,D3DRS_ALPHATESTENABLE,D3DRS_ALPHAFUNC,D3DRS_ALPHAREF,D3DRS_COLORWRITEENABLE,D3DRS_DEPTHBIAS,D3DRS_SLOPESCALEDEPTHBIAS,D3DRS_STENCILENABLE,D3DRS_STENCILFUNC,D3DRS_STENCILREF,D3DRS_STENCILMASK,D3DRS_STENCILPASS,D3DRS_STENCILFAIL,D3DRS_STENCILZFAIL}){
    DWORD value=0;HRESULT hr=device->GetRenderState(rs,&value);
    if(used>0&&used<3500)used+=snprintf(details+used,sizeof(details)-used,"renderState=%u hr=%08lx value=%lu\n",static_cast<unsigned>(rs),hr,value);
   }
   for(DWORD i=0;i<6;i++){
    float plane[4]{};HRESULT hr=device->GetClipPlane(i,plane);
    if(used>0&&used<3500)used+=snprintf(details+used,sizeof(details)-used,"clipPlane=%lu hr=%08lx value=%.9g,%.9g,%.9g,%.9g\n",i,hr,plane[0],plane[1],plane[2],plane[3]);
   }
   swprintf_s(filename,L"Fallout3VR-draw-%u-%u.txt",captureId,state.index);
   if(used>0&&used<static_cast<int>(sizeof(details)))saved=write(directory+filename,details,static_cast<DWORD>(used))&&saved;
  }
  if(pixel){
   UINT pixelBytes=0;
   if(SUCCEEDED(pixel->GetFunction(nullptr,&pixelBytes))&&pixelBytes&&pixelBytes<65536){
    std::vector<unsigned char> pixelCode(pixelBytes);
    if(SUCCEEDED(pixel->GetFunction(pixelCode.data(),&pixelBytes))){
     swprintf_s(filename,L"Fallout3VR-pixel-%u-%u.bin",captureId,state.index);saved=write(directory+filename,pixelCode.data(),pixelBytes)&&saved;
    }
   }
   float pixelConstants[224][4]{};
   if(SUCCEEDED(device->GetPixelShaderConstantF(0,&pixelConstants[0][0],224))){swprintf_s(filename,L"Fallout3VR-pixel-constants-%u-%u.bin",captureId,state.index);saved=write(directory+filename,pixelConstants,sizeof(pixelConstants))&&saved;}
  }
  Key key=geometry;key.shader=shader;key.width=desc.Width;key.height=desc.Height;key.format=desc.Format;memcpy(key.projection,state.projection,sizeof(key.projection));
  key.pixel=pixel;key.clip=clipMask;seen.push_back(key);return saved?1:-1;
 }
};

