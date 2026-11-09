#define NOMINMAX
#include <windows.h>
#include "draw-camera.h"
#include <cstdio>
struct Resource {void** table=nullptr;unsigned refs=1,reads=0;bool unreadable=false;};
static Resource* active=nullptr;static Resource surface;
static std::vector<unsigned char> code;
static ULONG WINAPI addRef(IUnknown* self){return ++reinterpret_cast<Resource*>(self)->refs;}
static ULONG WINAPI release(IUnknown* self){return --reinterpret_cast<Resource*>(self)->refs;}
static HRESULT WINAPI getCode(IDirect3DVertexShader9* self,void* out,UINT* bytes){
 auto& r=*reinterpret_cast<Resource*>(self);++r.reads;if(r.unreadable)return E_FAIL;
 if(out)memcpy(out,code.data(),code.size());*bytes=static_cast<UINT>(code.size());return S_OK;
}
static HRESULT WINAPI getShader(IDirect3DDevice9*,IDirect3DVertexShader9** out){
 *out=reinterpret_cast<IDirect3DVertexShader9*>(active);if(active)++active->refs;return S_OK;
}
static HRESULT WINAPI getDesc(IDirect3DTexture9*,UINT,D3DSURFACE_DESC* out){*out={};out->Usage=D3DUSAGE_RENDERTARGET;out->Width=out->Height=512;return S_OK;}
static HRESULT WINAPI getSurface(IDirect3DTexture9*,UINT,IDirect3DSurface9** out){++surface.refs;*out=reinterpret_cast<IDirect3DSurface9*>(&surface);return S_OK;}
int wmain(int argc,wchar_t** argv){
 if(argc!=2)return 1;FILE* file=nullptr;if(_wfopen_s(&file,argv[1],L"rb"))return 1;
 fseek(file,0,SEEK_END);long bytes=ftell(file);rewind(file);if(bytes<=0||bytes>=65536){fclose(file);return 1;}
 code.resize(bytes);size_t read=fread(code.data(),1,code.size(),file);fclose(file);if(read!=code.size())return 1;
 // Supply an actual captured ordinary c0 world shader (not water/HUD).
 unsigned hash=2166136261u;for(auto c:code)hash=(hash^c)*16777619u;
 if(IdentifyShaderProfile(code.data(),static_cast<UINT>(code.size()))!=0||hash==0xb2475655u||hash==0x29523b16u||hash==0xa7413f37u)return 1;
 void* st[5]{};st[1]=reinterpret_cast<void*>(&addRef);st[2]=reinterpret_cast<void*>(&release);st[4]=reinterpret_cast<void*>(&getCode);
 void* dt[119]{};dt[93]=reinterpret_cast<void*>(&getShader);struct Device{void** table;} mock{dt};auto* device=reinterpret_cast<IDirect3DDevice9*>(&mock);
 Resource shaders[800];for(auto& s:shaders)s.table=st;
 ShaderProfileCache cache;cache.clear();
 for(unsigned i=0;i<256;i++){active=&shaders[i];if(cache.get(device)!=0||active->refs!=2||active->reads!=2)return 2;}
 void* tt[22]{};tt[1]=st[1];tt[2]=st[2];tt[17]=reinterpret_cast<void*>(&getDesc);tt[18]=reinterpret_cast<void*>(&getSurface);
 Resource texture{tt};surface.table=st;auto* depth=reinterpret_cast<IDirect3DTexture9*>(&texture);auto* target=reinterpret_cast<IDirect3DSurface9*>(&surface);
 WaterDepth().observe(depth);WaterDepth().corrected(target);
 if(!WaterDepth().inVR(depth)||texture.refs!=2||surface.refs!=2)return 3;
 active=&shaders[128];for(int i=0;i<10;i++)if(cache.get(device)!=0||active->reads!=2)return 4;
 active=&shaders[256];if(cache.get(device)!=0||shaders[0].refs!=1)return 5;
 for(unsigned i=1;i<=256;i++)if(shaders[i].refs!=2)return 6;
 active=&shaders[128];if(cache.get(device)!=0||active->reads!=2)return 7;
 if(!WaterDepth().inVR(depth)||texture.refs!=2||surface.refs!=2)return 8;
 for(unsigned i=257;i<800;i++){
  active=&shaders[i];if(cache.get(device)!=0)return 9;
  unsigned retained=0;for(auto& s:shaders){if(s.refs<1||s.refs>2)return 10;retained+=s.refs-1;}
  if(retained!=256||!WaterDepth().inVR(depth))return 11;
 }
 cache.clear();for(auto& s:shaders)if(s.refs!=1)return 12;
 if(WaterDepth().size()!=0||texture.refs!=1||surface.refs!=1)return 13;
 active=&shaders[799];if(cache.get(device)!=0||active->reads!=4||active->refs!=2)return 14;
 cache.clear();active->unreadable=true;unsigned previous=active->reads;
 for(int i=0;i<10;i++)if(cache.get(device)!=-1)return 15;
 if(active->reads!=previous+1||active->refs!=2)return 16;
 active=nullptr;if(cache.get(device)!=-1)return 17;
 cache.clear();cache.clear();for(auto& s:shaders)if(s.refs!=1)return 18;
 puts("PASS: 800 shader identities, single-entry eviction, retained profile hits, bounded COM references, water depth survives capacity churn, explicit reset releases resources, stale last entry and failed reads.");return 0;
}
