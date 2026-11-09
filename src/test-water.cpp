#define NOMINMAX
#include <windows.h>
#include "water-projection.h"
#include <cstdio>
#include <cstring>
struct Shader {void** table;unsigned refs=1;};
static Shader native{},replacement{};
static std::vector<DWORD> bytecode;
static std::vector<DWORD> pixelBytecode;
static Shader pixelNative{},pixelReplacement{};
static IDirect3DPixelShader9* activePixel=nullptr;
static Shader depthMap{};static UINT depthWidth=512,depthHeight=512;
static Shader depthSurface{};static DWORD depthUsage=0;
static HRESULT WINAPI getTexture(IDirect3DDevice9*,DWORD stage,IDirect3DBaseTexture9** out){if(stage!=4)return E_FAIL;++depthMap.refs;*out=reinterpret_cast<IDirect3DBaseTexture9*>(&depthMap);return S_OK;}
static D3DRESOURCETYPE WINAPI textureType(IDirect3DBaseTexture9*){return D3DRTYPE_TEXTURE;}
static HRESULT WINAPI textureDesc(IDirect3DTexture9*,UINT,D3DSURFACE_DESC* out){*out={};out->Width=depthWidth;out->Height=depthHeight;out->Usage=depthUsage;return S_OK;}
static HRESULT WINAPI textureSurface(IDirect3DTexture9*,UINT,IDirect3DSurface9** out){++depthSurface.refs;*out=reinterpret_cast<IDirect3DSurface9*>(&depthSurface);return S_OK;}
static float reflectValues[4]{1,.75f,3,4};
static float pixelConstants[32]{};static bool failPixelBind=false;static unsigned pixelCreations=0;
static IDirect3DVertexShader9* active=nullptr;
static float constants[16]{};
static bool failBind=false,failCreate=false;
static unsigned creations=0;
static DWORD samplerU=D3DTADDRESS_WRAP,samplerV=D3DTADDRESS_MIRROR;
static DWORD depthU=D3DTADDRESS_MIRROR,depthV=D3DTADDRESS_WRAP;
static bool failSampler=false;static DWORD failSamplerStage=1;
static DWORD stencil=1,stencilFunc=D3DCMP_NOTEQUAL,stencilMask=1,stencilWrite=1,stencilRef=1,stencilPass=D3DSTENCILOP_KEEP;static bool failStencil=false;
static HRESULT WINAPI getRenderState(IDirect3DDevice9*,D3DRENDERSTATETYPE s,DWORD* v){switch(s){case D3DRS_STENCILENABLE:*v=stencil;break;case D3DRS_STENCILFUNC:*v=stencilFunc;break;case D3DRS_STENCILMASK:*v=stencilMask;break;case D3DRS_STENCILWRITEMASK:*v=stencilWrite;break;case D3DRS_STENCILREF:*v=stencilRef;break;case D3DRS_STENCILPASS:*v=stencilPass;break;case D3DRS_STENCILFAIL:case D3DRS_STENCILZFAIL:*v=D3DSTENCILOP_KEEP;break;default:return E_FAIL;}return S_OK;}
static HRESULT WINAPI setRenderState(IDirect3DDevice9*,D3DRENDERSTATETYPE s,DWORD v){if(s!=D3DRS_STENCILENABLE||(failStencil&&!v))return E_FAIL;stencil=v;return S_OK;}
static HRESULT WINAPI getSampler(IDirect3DDevice9*,DWORD stage,D3DSAMPLERSTATETYPE type,DWORD* out){if(stage!=1&&stage!=4)return E_FAIL;*out=stage==1?(type==D3DSAMP_ADDRESSU?samplerU:samplerV):(type==D3DSAMP_ADDRESSU?depthU:depthV);return S_OK;}
static HRESULT WINAPI setSampler(IDirect3DDevice9*,DWORD stage,D3DSAMPLERSTATETYPE type,DWORD value){if(stage!=1&&stage!=4)return E_FAIL;if(failSampler&&stage==failSamplerStage&&type==D3DSAMP_ADDRESSV&&value==D3DTADDRESS_CLAMP)return E_FAIL;(stage==1?(type==D3DSAMP_ADDRESSU?samplerU:samplerV):(type==D3DSAMP_ADDRESSU?depthU:depthV))=value;return S_OK;}
static ULONG WINAPI addRef(IDirect3DVertexShader9* p){return ++reinterpret_cast<Shader*>(p)->refs;}
static ULONG WINAPI release(IDirect3DVertexShader9* p){return --reinterpret_cast<Shader*>(p)->refs;}
static HRESULT WINAPI getCode(IDirect3DVertexShader9* source,void* out,UINT* bytes){
 const auto& b=source==reinterpret_cast<IDirect3DVertexShader9*>(&pixelNative)?pixelBytecode:bytecode;
 if(out)memcpy(out,b.data(),b.size()*4);*bytes=static_cast<UINT>(b.size()*4);return S_OK;
}
static HRESULT WINAPI createPixel(IDirect3DDevice9*,const DWORD*,IDirect3DPixelShader9** out){++pixelCreations;*out=reinterpret_cast<IDirect3DPixelShader9*>(&pixelReplacement);++pixelReplacement.refs;return S_OK;}
static HRESULT WINAPI getPixel(IDirect3DDevice9*,IDirect3DPixelShader9** out){*out=activePixel;++pixelNative.refs;return S_OK;}
static HRESULT WINAPI setPixel(IDirect3DDevice9*,IDirect3DPixelShader9* p){if(failPixelBind&&p==reinterpret_cast<IDirect3DPixelShader9*>(&pixelReplacement))return E_FAIL;activePixel=p;return S_OK;}
static HRESULT WINAPI getDepth(IDirect3DDevice9*,UINT reg,float* out,UINT n){if(reg==8&&n==1){memcpy(out,reflectValues,sizeof(reflectValues));return S_OK;}if(reg!=17||n!=8)return E_FAIL;memcpy(out,pixelConstants,sizeof(pixelConstants));return S_OK;}
static HRESULT WINAPI setDepth(IDirect3DDevice9*,UINT reg,const float* in,UINT n){if(reg==8&&n==1){memcpy(reflectValues,in,sizeof(reflectValues));return S_OK;}if(reg!=17||n!=8)return E_FAIL;memcpy(pixelConstants,in,sizeof(pixelConstants));return S_OK;}
static HRESULT WINAPI create(IDirect3DDevice9*,const DWORD*,IDirect3DVertexShader9** out){
 ++creations;if(failCreate)return E_FAIL;*out=reinterpret_cast<IDirect3DVertexShader9*>(&replacement);addRef(*out);return S_OK;
}
static HRESULT WINAPI getShader(IDirect3DDevice9*,IDirect3DVertexShader9** out){*out=active;addRef(active);return S_OK;}
static HRESULT WINAPI setShader(IDirect3DDevice9*,IDirect3DVertexShader9* p){if(failBind&&p==reinterpret_cast<IDirect3DVertexShader9*>(&replacement))return E_FAIL;active=p;return S_OK;}
static HRESULT WINAPI getConstants(IDirect3DDevice9*,UINT reg,float* out,UINT n){if(reg!=90||n!=4)return E_FAIL;memcpy(out,constants,sizeof(constants));return S_OK;}
static HRESULT WINAPI setConstants(IDirect3DDevice9*,UINT reg,const float* in,UINT n){if(reg!=90||n!=4)return E_FAIL;memcpy(constants,in,sizeof(constants));return S_OK;}
int wmain(int argc,wchar_t** argv){
 if(argc<2)return 1;FILE* f=nullptr;if(_wfopen_s(&f,argv[1],L"rb"))return 2;
 fseek(f,0,SEEK_END);long size=ftell(f);rewind(f);if(size<=0||size%4||size>65536){fclose(f);return 3;}
 bytecode.resize(size/4);size_t read=fread(bytecode.data(),1,size,f);fclose(f);if(read!=static_cast<size_t>(size))return 4;
 auto patched=bytecode;if(!PatchWaterProjection(patched))return 5;
 unsigned changed=0;for(size_t i=0;i<patched.size();i++)if(patched[i]!=bytecode[i])++changed;if(changed!=5)return 6;
 if(PatchWaterProjection(patched))return 7;
 auto corrupt=bytecode;corrupt.back()^=1;auto saved=corrupt;if(PatchWaterProjection(corrupt)||corrupt!=saved)return 8;
 if(argc>=3){if(_wfopen_s(&f,argv[2],L"wb"))return 9;fwrite(patched.data(),4,patched.size(),f);fclose(f);}
 if(argc>=4){
  if(_wfopen_s(&f,argv[3],L"rb"))return 18;fseek(f,0,SEEK_END);long pn=ftell(f);rewind(f);if(pn<=0||pn%4||pn>65536){fclose(f);return 19;}
  pixelBytecode.resize(pn/4);size_t got=fread(pixelBytecode.data(),1,pn,f);fclose(f);if(got!=static_cast<size_t>(pn))return 20;
  auto depth=pixelBytecode;if(!PatchWaterDepth(depth))return 21;
  const auto* profile=WaterPixelInfo(pixelBytecode);if(!profile)return 22;
  if(depth.size()!=pixelBytecode.size()+16*(profile->depth+profile->refraction))return 22;
  auto foreign=pixelBytecode;foreign.back()^=1;auto before=foreign;
  if(PatchWaterDepth(foreign)||foreign!=before||PatchWaterDepth(depth))return 36;
  if(argc>=5){if(_wfopen_s(&f,argv[4],L"wb"))return 23;fwrite(depth.data(),4,depth.size(),f);fclose(f);}
 }
 void* st[5]{};st[1]=reinterpret_cast<void*>(&addRef);st[2]=reinterpret_cast<void*>(&release);st[4]=reinterpret_cast<void*>(&getCode);native.table=replacement.table=st;
 void* dt[119]{};dt[91]=reinterpret_cast<void*>(&create);dt[92]=reinterpret_cast<void*>(&setShader);dt[93]=reinterpret_cast<void*>(&getShader);dt[95]=reinterpret_cast<void*>(&getConstants);
 struct Device{void** table;} mock{dt};auto* device=reinterpret_cast<IDirect3DDevice9*>(&mock);
 auto* original=reinterpret_cast<IDirect3DVertexShader9*>(&native);active=original;
 float expected[16],old[16];for(int i=0;i<16;i++){expected[i]=static_cast<float>(i);old[i]=constants[i]=100.0f+i;}
 for(int trial=0;trial<3;trial++){
  failBind=trial==1;
  {WaterProjectionScope scope;bool ok=scope.begin(device,setConstants,expected);
   if(ok==failBind)return 10;
   if(memcmp(constants,expected,sizeof(expected)))return 11;
   if(ok&&active==original)return 12;
  }
  if(active!=original||memcmp(constants,old,sizeof(old)))return 13;
 }
 if(creations!=1)return 14;
 WaterCache().clear();failCreate=true;
 {WaterProjectionScope scope;if(scope.begin(device,setConstants,expected))return 15;}
 if(active!=original||memcmp(constants,old,sizeof(old)))return 16;
 WaterCache().clear();if(native.refs!=1||replacement.refs!=1)return 17;
 if(!pixelBytecode.empty()){
  pixelNative.table=pixelReplacement.table=st;activePixel=reinterpret_cast<IDirect3DPixelShader9*>(&pixelNative);
  dt[106]=reinterpret_cast<void*>(&createPixel);dt[107]=reinterpret_cast<void*>(&setPixel);dt[108]=reinterpret_cast<void*>(&getPixel);dt[109]=reinterpret_cast<void*>(&setDepth);dt[110]=reinterpret_cast<void*>(&getDepth);
  dt[68]=reinterpret_cast<void*>(&getSampler);dt[69]=reinterpret_cast<void*>(&setSampler);
  dt[57]=reinterpret_cast<void*>(&setRenderState);dt[58]=reinterpret_cast<void*>(&getRenderState);
  failCreate=failBind=false;float savedDepth[32],rows[32];
  const auto* tested=WaterPixelInfo(pixelBytecode);
  for(int i=0;i<32;i++)savedDepth[i]=pixelConstants[i]=200.0f+i;
  WaterDepthRows(expected,rows);WaterDepthRows(expected,rows+16);
  for(int trial=0;trial<3;trial++){
   failPixelBind=trial==1;
   {WaterProjectionScope scope;if(scope.begin(device,setConstants,expected,expected)==failPixelBind)return 24;if(memcmp(pixelConstants,rows,sizeof(rows)))return 25;if(samplerU!=static_cast<DWORD>(tested->refraction?D3DTADDRESS_CLAMP:D3DTADDRESS_WRAP)||samplerV!=static_cast<DWORD>(tested->refraction?D3DTADDRESS_CLAMP:D3DTADDRESS_MIRROR)||depthU!=static_cast<DWORD>(tested->depth?D3DTADDRESS_CLAMP:D3DTADDRESS_MIRROR)||depthV!=static_cast<DWORD>(tested->depth?D3DTADDRESS_CLAMP:D3DTADDRESS_WRAP))return 29;if(reflectValues[1]!=(WaterPixelInfo(pixelBytecode)->reflectionStrength?0:.75f)||reflectValues[0]!=1||reflectValues[2]!=3||reflectValues[3]!=4)return 33;}
   if(samplerU!=D3DTADDRESS_WRAP||samplerV!=D3DTADDRESS_MIRROR||depthU!=D3DTADDRESS_MIRROR||depthV!=D3DTADDRESS_WRAP||reflectValues[1]!=.75f)return 30;
   if(memcmp(pixelConstants,savedDepth,sizeof(rows))||activePixel!=reinterpret_cast<IDirect3DPixelShader9*>(&pixelNative)||active!=original||memcmp(constants,old,sizeof(old)))return 26;
  }
  failPixelBind=false;failSampler=true;
  for(DWORD stage:{1u,4u}){if(stage==1?!tested->refraction:!tested->depth)continue;failSamplerStage=stage;
  {WaterProjectionScope scope;if(scope.begin(device,setConstants,expected,expected))return 31;}
  if(samplerU!=D3DTADDRESS_WRAP||samplerV!=D3DTADDRESS_MIRROR||depthU!=D3DTADDRESS_MIRROR||depthV!=D3DTADDRESS_WRAP||activePixel!=reinterpret_cast<IDirect3DPixelShader9*>(&pixelNative))return 32;
  }
  failSampler=false;
  if(reflectValues[1]!=.75f)return 34;
  {WaterProjectionScope scope;if(!scope.begin(device,setConstants,expected,expected,false)||reflectValues[1]!=.75f)return 35;}
  void* tt[19]{};tt[1]=reinterpret_cast<void*>(&addRef);tt[2]=reinterpret_cast<void*>(&release);tt[10]=reinterpret_cast<void*>(&textureType);tt[17]=reinterpret_cast<void*>(&textureDesc);tt[18]=reinterpret_cast<void*>(&textureSurface);depthMap.table=tt;depthSurface.table=tt;dt[64]=reinterpret_cast<void*>(&getTexture);
  float vr[16];memcpy(vr,expected,sizeof(vr));vr[0]+=3;vr[7]-=5;
  for(unsigned full=0;full<2;full++){
   depthWidth=full?2048:512;depthHeight=full?1536:512;
   WaterDepthRows(vr,rows);WaterDepthRows(expected,rows+16);
   {WaterProjectionScope scope;if(!scope.begin(device,setConstants,expected,vr,true,2048,1536)||memcmp(pixelConstants,rows,sizeof(rows)))return 37;}
   if(memcmp(pixelConstants,savedDepth,sizeof(rows))||depthMap.refs!=1)return 38;
  }
  depthWidth=depthHeight=512;depthUsage=D3DUSAGE_RENDERTARGET;
  auto* depthTexture=reinterpret_cast<IDirect3DTexture9*>(&depthMap);auto* surface=reinterpret_cast<IDirect3DSurface9*>(&depthSurface);
  WaterDepthRows(vr,rows);WaterDepthRows(expected,rows+16);
  {WaterProjectionScope scope;if(!scope.begin(device,setConstants,expected,vr,true,2048,1536)||memcmp(pixelConstants,rows,sizeof(rows)))return 39;}
  if(WaterDepth().contains(surface)!=(tested->depth!=0)||WaterDepth().inVR(depthTexture)||depthMap.refs!=(tested->depth?2u:1u)||depthSurface.refs!=(tested->depth?2u:1u))return 40;
  WaterDepth().corrected(surface);WaterDepthRows(tested->depth?vr:expected,rows+16);
  {WaterProjectionScope scope;if(!scope.begin(device,setConstants,expected,vr,true,2048,1536)||memcmp(pixelConstants,rows,sizeof(rows)))return 41;}
  WaterDepth().beginFrame();WaterDepthRows(expected,rows+16);
  {WaterProjectionScope scope;if(!scope.begin(device,setConstants,expected,vr,true,2048,1536)||memcmp(pixelConstants,rows,sizeof(rows)))return 42;}
  WaterDepth().clear();if(depthMap.refs!=1||depthSurface.refs!=1||memcmp(pixelConstants,savedDepth,sizeof(rows)))return 43;
  puts("PASS: identified auxiliary depth switches to VR only after a corrected draw in this frame; next-frame fallback, references and constants restored.");
  puts("PASS: 512-square native depth and full-size VR refraction use separate projections; full-size uncorrected depth stays native; all eight constants restored.");
  if(pixelCreations!=1)return 27;WaterCache().clear();
  for(unsigned trial=0;trial<6;trial++){
   stencil=1;stencilFunc=trial==1?D3DCMP_LESS:D3DCMP_NOTEQUAL;stencilWrite=trial==2?0:1;failStencil=trial==3;
   stencilRef=trial==4?0:1;stencilPass=trial==5?D3DSTENCILOP_REPLACE:D3DSTENCILOP_KEEP;
   {WaterProjectionScope scope;bool ok=scope.begin(device,setConstants,expected,vr,true,2048,1536,true);
    if(ok==failStencil)return 44;if(stencil!=(trial==0?0u:1u))return 45;}
   if(stencil!=1)return 46;
  }
  failStencil=false;WaterCache().clear();WaterDepth().clear();
  if(depthMap.refs!=1||depthSurface.refs!=1)return 47;
  puts("PASS: verified water material bypasses only captured NOTEQUAL-bit1 stencil read; unrelated masks and failures preserve state.");
  if(pixelNative.refs!=1||pixelReplacement.refs!=1||native.refs!=1||replacement.refs!=1)return 28;
  puts("PASS: water refraction uses four VR rows, cached pixel shader and complete restoration on pixel bind failure.");
 }
 puts("PASS: exact water shader patch, five texture-only operands, cache reuse, shader/constants restoration including bind/create failures. Mock GPU.");return 0;
}
