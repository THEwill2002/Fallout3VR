#pragma once
#include <d3d9.h>
#include <vector>
#include <wrl/client.h>
#include "water-depth-target.h"
// Exact captured water VS only. Separate native texture projection from VR oPos.
inline bool PatchWaterProjection(std::vector<DWORD>& code){
 unsigned hash=2166136261u;
 for(size_t i=0;i<code.size()*4;i++)hash=(hash^reinterpret_cast<const unsigned char*>(code.data())[i])*16777619u;
 if(hash!=0xb2475655u||code.empty()||code[0]!=0xfffe0101u)return false;
 auto patched=code;unsigned replaced=0,positions=0;
 for(size_t i=1;i<code.size();){
  unsigned op=code[i]&0xffffu;
  if(op==0xffffu){if(replaced!=5||positions!=4)return false;code.swap(patched);return true;}
  if(op==0xfffeu){size_t n=1+((code[i]>>16)&0x7fffu);if(n>code.size()-i)return false;i+=n;continue;}
  unsigned n=0;
  switch(op){case 1:case 6:case 7:case 31:n=3;break;case 2:case 5:case 8:case 9:case 12:n=4;break;case 4:n=5;break;case 81:n=6;break;default:return false;}
  if(n>code.size()-i)return false;
  unsigned dest=code[i+1],type=((dest>>28)&7u)|((dest>>8)&24u);
  bool position=op==9&&type==4&&(dest&0x7ffu)==0;
  if(position)++positions;
  if(!position&&op!=31&&op!=81)for(unsigned j=2;j<n;j++){
   DWORD token=code[i+j];unsigned reg=token&0x7ffu,sourceType=((token>>28)&7u)|((token>>8)&24u);
   if(sourceType==2&&reg<4){patched[i+j]=(token&~0x7ffu)|(90+reg);++replaced;}
  }
  i+=n;
 }
 return false;
}
// Exact vanilla water variants from packages 4 and 13; offsets are DWORDs.
// These shaders use t1 as the unprojected point and t2..t5 as native projection rows.
struct WaterPixelProfile {unsigned hash,projectionOffset,point,scratch,depth,refraction;bool reflectionStrength;};
inline const WaterPixelProfile* WaterPixelInfo(const std::vector<DWORD>& code){
 unsigned hash=2166136261u;for(size_t i=0;i<code.size()*4;i++)hash=(hash^reinterpret_cast<const unsigned char*>(code.data())[i])*16777619u;
 static const WaterPixelProfile profiles[]{
  {0xa8886352u,350,0x80e40004u,7,1,1,true}, // WATER000.pso
  {0x3ad7d740u,339,0x80e40004u,6,1,1,true}, // WATER001.pso
  {0xf2aae775u,0,0x00000000u,6,1,0,true}, // WATER002.pso
  {0xb523ec7bu,0,0x00000000u,5,1,0,true}, // WATER003.pso
  {0xafeb69a3u,262,0x80e40004u,9,0,1,true}, // WATER004.pso
  {0x2b04e7f4u,251,0x80e40000u,7,0,1,true}, // WATER005.pso
  {0x636b8889u,330,0x80e40001u,6,1,1,true}, // WATER008.pso
  {0x60f520a0u,319,0x80e40001u,6,1,1,true}, // WATER009.pso
  {0xf5c4e85cu,0,0x00000000u,6,1,0,true}, // WATER010.pso
  {0x45b8170cu,0,0x00000000u,4,1,0,false}, // WATER011.pso
  {0xbeefce61u,300,0x80e40006u,8,0,1,true}, // WATER012.pso
  {0x47ddb711u,231,0x80e40003u,6,0,1,true}, // WATER013.pso
  {0x3f9f0297u,414,0x80e40001u,7,1,1,true}, // WATER017.pso
  {0x1e128d8du,403,0x80e40001u,6,1,1,true}, // WATER018.pso
  {0x45a98f8cu,0,0x00000000u,6,1,0,true}, // WATER019.pso
  {0x12de83a1u,0,0x00000000u,5,1,0,true}, // WATER020.pso
  {0x49f5202du,331,0x80e40003u,6,0,1,true}, // WATER021.pso
  {0xa4f4f389u,316,0x80e40003u,6,0,1,true}, // WATER022.pso
  {0xae801d64u,394,0x80e40005u,7,1,1,true}, // WATER025.pso
  {0x095b084bu,383,0x80e40004u,6,1,1,true}, // WATER026.pso
  {0xfa0e916eu,0,0x00000000u,7,1,0,true}, // WATER027.pso
  {0x88186299u,0,0x00000000u,4,1,0,false}, // WATER028.pso
  {0x63994930u,369,0x80e40004u,7,0,1,true}, // WATER029.pso
  {0xf622f67bu,296,0x80e40003u,5,0,1,true}, // WATER030.pso
 };
 for(const auto& p:profiles)if(p.hash==hash)return &p;
 return nullptr;
}
inline bool PatchWaterDepth(std::vector<DWORD>& code){
 const auto* profile=WaterPixelInfo(code);if(!profile)return false;
 std::vector<DWORD> patched{code[0]};unsigned projected=0,depth=0,refraction=0;
 auto project=[&](DWORD point,unsigned firstConstant=17){
  for(unsigned r=0;r<4;r++){
   patched.push_back(0x03000009u);patched.push_back(0x80000000u|profile->scratch|((1u<<r)<<16));
   patched.push_back(0xa0e40000u|(firstConstant+r));patched.push_back(point);
  }
 };
 for(size_t i=1;i<code.size();){
  unsigned op=code[i]&0xffffu;
  if(op==0xffffu){
   if(projected!=profile->refraction||depth!=profile->depth||refraction!=profile->refraction)return false;
   patched.push_back(code[i]);code.swap(patched);return true;
  }
  size_t n=op==0xfffeu?1+((code[i]>>16)&0x7fffu):1+((code[i]>>24)&15u);
  if(n<=1||n>code.size()-i)return false;
  // Save the perturbed point BEFORE native projection can overwrite it.
  // The scratch temporary is unused in each exact original shader.
  if(i==profile->projectionOffset){
   if(op!=9||n!=4||code[i+3]!=profile->point)return false;
   project(profile->point);++projected;
  }
  bool screenSample=op==66&&n==4&&((code[i+3]&0x7ffu)==1||(code[i+3]&0x7ffu)==4);
  if(screenSample&&(code[i+3]&0x7ffu)==4){project(0xb0e40001u,21);++depth;}
  if(screenSample&&(code[i+3]&0x7ffu)==1)++refraction;
  size_t start=patched.size();patched.insert(patched.end(),code.begin()+i,code.begin()+i+n);
  // Change only DepthMap/RefractionMap coordinates; native reflection and noise remain separate.
  if(screenSample)patched[start+2]=0x80e40000u|profile->scratch;
  i+=n;
 }
 return false;
}
inline void WaterDepthRows(const float* projection,float* rows){
 for(int r=0;r<3;r++)for(int j=0;j<4;j++)rows[r*4+j]=0.5f*(projection[r*4+j]+projection[12+j]);
 for(int j=0;j<4;j++){rows[4+j]=0.5f*(projection[12+j]-projection[4+j]);rows[12+j]=projection[12+j];}
}
class WaterShaderCache {
 Microsoft::WRL::ComPtr<IDirect3DVertexShader9> original,modified;
 struct Pixel {Microsoft::WRL::ComPtr<IDirect3DPixelShader9> original,modified;bool reflectionStrength=false;unsigned depth=0,refraction=0;};
 std::vector<Pixel> pixels;
public:
 void clear(){modified.Reset();original.Reset();pixels.clear();}
 IDirect3DPixelShader9* depthShader(IDirect3DDevice9* d,IDirect3DPixelShader9* source,bool& reflectionStrength,unsigned& depth,unsigned& refraction){
  for(auto& e:pixels)if(e.original.Get()==source){reflectionStrength=e.reflectionStrength;depth=e.depth;refraction=e.refraction;return e.modified.Get();}
  if(pixels.size()>=64)pixels.clear();
  Pixel e;e.original=source;UINT bytes=0;
  if(SUCCEEDED(source->GetFunction(nullptr,&bytes))&&bytes&&bytes%4==0&&bytes<65536){
   std::vector<DWORD> code(bytes/4);
   if(SUCCEEDED(source->GetFunction(code.data(),&bytes))){
    if(const auto* profile=WaterPixelInfo(code)){e.reflectionStrength=profile->reflectionStrength;e.depth=profile->depth;e.refraction=profile->refraction;}
    if(PatchWaterDepth(code))d->CreatePixelShader(code.data(),&e.modified);
   }
  }
  reflectionStrength=e.reflectionStrength;depth=e.depth;refraction=e.refraction;pixels.push_back(e);return pixels.back().modified.Get();
 }
 IDirect3DVertexShader9* get(IDirect3DDevice9* d,IDirect3DVertexShader9* source){
  if(original.Get()==source)return modified.Get();
  clear();original=source;UINT bytes=0;
  if(FAILED(source->GetFunction(nullptr,&bytes))||!bytes||bytes%4||bytes>65536)return nullptr;
  std::vector<DWORD> code(bytes/4);
  if(FAILED(source->GetFunction(code.data(),&bytes))||!PatchWaterProjection(code))return nullptr;
  if(FAILED(d->CreateVertexShader(code.data(),&modified)))return nullptr;
  return modified.Get();
 }
};
inline WaterShaderCache& WaterCache(){static thread_local WaterShaderCache cache;return cache;}
class WaterProjectionScope {
 IDirect3DDevice9* device=nullptr;IDirect3DVertexShader9* original=nullptr;float saved[16]{};
 IDirect3DPixelShader9* originalPixel=nullptr;float savedDepth[32]{};bool depthSaved=false;
 using Setter=HRESULT(WINAPI*)(IDirect3DDevice9*,UINT,const float*,UINT);
 Setter set=nullptr;bool constantsSaved=false;
 DWORD addressU[2]{},addressV[2]{};bool samplerSaved[2]{};
 float reflectionAmounts[4]{};bool reflectionSaved=false;
 DWORD stencilEnabled=0;bool stencilSaved=false;
public:
 bool begin(IDirect3DDevice9* d,Setter setter,const float* nativeProjection,const float* vrProjection=nullptr,bool stableReflection=true,UINT worldWidth=0,UINT worldHeight=0,bool stableStencil=false){
  device=d;set=setter;
  if(FAILED(d->GetVertexShader(&original))||!original)return false;
  auto* shader=WaterCache().get(d,original);if(!shader)return false;
  if(FAILED(d->GetVertexShaderConstantF(90,saved,4)))return false;
  constantsSaved=true;
  if(FAILED(set(d,90,nativeProjection,4))||FAILED(d->SetVertexShader(shader)))return false;
  if(vrProjection&&SUCCEEDED(d->GetPixelShader(&originalPixel))&&originalPixel){
   bool reflectionStrength=false;unsigned usesDepth=0,usesRefraction=0;auto* pixel=WaterCache().depthShader(d,originalPixel,reflectionStrength,usesDepth,usesRefraction);
   if(pixel){
    // The verified surface material already depth-tests its projected water
    // geometry. The native stencil is populated by a separate visibility pass
    // and can reject whole tiles after a VR view change. Bypass only its read
    // on the material draw; mask writers and auxiliary depth passes stay native.
    if(stableStencil&&SUCCEEDED(d->GetRenderState(D3DRS_STENCILENABLE,&stencilEnabled))&&stencilEnabled){
     DWORD function=0,mask=0,write=0,ref=0,pass=0,fail=0,zfail=0;
     if(SUCCEEDED(d->GetRenderState(D3DRS_STENCILFUNC,&function))&&SUCCEEDED(d->GetRenderState(D3DRS_STENCILMASK,&mask))&&SUCCEEDED(d->GetRenderState(D3DRS_STENCILWRITEMASK,&write))&&SUCCEEDED(d->GetRenderState(D3DRS_STENCILREF,&ref))&&SUCCEEDED(d->GetRenderState(D3DRS_STENCILPASS,&pass))&&SUCCEEDED(d->GetRenderState(D3DRS_STENCILFAIL,&fail))&&SUCCEEDED(d->GetRenderState(D3DRS_STENCILZFAIL,&zfail))&&function==D3DCMP_NOTEQUAL&&mask==1&&write==1&&ref==1&&pass==D3DSTENCILOP_KEEP&&fail==D3DSTENCILOP_KEEP&&zfail==D3DSTENCILOP_KEEP){
      if(FAILED(d->SetRenderState(D3DRS_STENCILENABLE,FALSE)))return false;stencilSaved=true;
     }
    }
    // Known shaders: c8.y is planar ReflectionMap strength; c4 retains the
    // material reflection colour. Avoid a native-camera reflection in VR.
    if(stableReflection&&reflectionStrength){
     if(FAILED(d->GetPixelShaderConstantF(8,reflectionAmounts,1)))return false;
     reflectionSaved=true;float values[4];memcpy(values,reflectionAmounts,sizeof(values));values[1]=0;
     if(FAILED(d->SetPixelShaderConstantF(8,values,1)))return false;
    }
    if(FAILED(d->GetPixelShaderConstantF(17,savedDepth,8)))return false;
    depthSaved=true;float rows[32];WaterDepthRows(vrProjection,rows);
    // Only observe textures actually sampled by this verified shader variant.
    // An unused stage may still hold another pass's render target. Dimensions
    // alone never prove that a texture contains this frame's VR depth.
    bool depthInVR=false;Microsoft::WRL::ComPtr<IDirect3DBaseTexture9> depthTexture;
    if(usesDepth&&worldWidth&&worldHeight&&SUCCEEDED(d->GetTexture(4,&depthTexture))&&depthTexture&&depthTexture->GetType()==D3DRTYPE_TEXTURE){
     auto* texture=static_cast<IDirect3DTexture9*>(depthTexture.Get());
     WaterDepth().observe(texture);depthInVR=WaterDepth().inVR(texture);
    }
    WaterDepthRows(depthInVR?vrProjection:nativeProjection,rows+16);
    // Both screen-space inputs must clamp; never clamp the water noise textures.
    for(unsigned i=0;i<2;i++){
     if(i?!usesDepth:!usesRefraction)continue;
     DWORD stage=i?4:1;
     if(FAILED(d->GetSamplerState(stage,D3DSAMP_ADDRESSU,&addressU[i]))||FAILED(d->GetSamplerState(stage,D3DSAMP_ADDRESSV,&addressV[i])))return false;
     samplerSaved[i]=true;
     if(FAILED(d->SetSamplerState(stage,D3DSAMP_ADDRESSU,D3DTADDRESS_CLAMP))||FAILED(d->SetSamplerState(stage,D3DSAMP_ADDRESSV,D3DTADDRESS_CLAMP)))return false;
    }
    if(FAILED(d->SetPixelShaderConstantF(17,rows,8))||FAILED(d->SetPixelShader(pixel)))return false;
   }
  }
  return true;
 }
 ~WaterProjectionScope(){
  if(stencilSaved)device->SetRenderState(D3DRS_STENCILENABLE,stencilEnabled);
  if(reflectionSaved)device->SetPixelShaderConstantF(8,reflectionAmounts,1);
  for(unsigned i=0;i<2;i++)if(samplerSaved[i]){DWORD stage=i?4:1;device->SetSamplerState(stage,D3DSAMP_ADDRESSU,addressU[i]);device->SetSamplerState(stage,D3DSAMP_ADDRESSV,addressV[i]);}
  if(depthSaved)device->SetPixelShaderConstantF(17,savedDepth,8);
  if(originalPixel){device->SetPixelShader(originalPixel);originalPixel->Release();}
  if(constantsSaved)set(device,90,saved,4);
  if(original){device->SetVertexShader(original);original->Release();}
 }
};
