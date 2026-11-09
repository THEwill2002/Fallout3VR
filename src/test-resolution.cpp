#define NOMINMAX
#include <windows.h>
#include "game-capture.h"
#include "game-display.h"
#include <cstdio>
using Microsoft::WRL::ComPtr;
int main(int argc,char**){
 bool deferred=argc==2;
 ComPtr<IDirect3D9> api;api.Attach(Direct3DCreate9(D3D_SDK_VERSION));if(!api)return 1;
 HWND window=CreateWindowExW(0,L"STATIC",L"Resolution verification",WS_POPUP,0,0,64,64,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
 if(!window)return 2;
 D3DPRESENT_PARAMETERS pp{};pp.Windowed=TRUE;pp.SwapEffect=D3DSWAPEFFECT_DISCARD;pp.hDeviceWindow=window;
 pp.BackBufferWidth=EyeWidth*4/3;pp.BackBufferHeight=EyeHeight;pp.BackBufferFormat=D3DFMT_X8R8G8B8;pp.BackBufferCount=1;
 ComPtr<IDirect3DDevice9> device;HRESULT hr=api->CreateDevice(D3DADAPTER_DEFAULT,D3DDEVTYPE_HAL,window,D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,&device);
 if(FAILED(hr)){printf("D3D9 unavailable %08lx\n",hr);return 3;}
 ComPtr<IDirect3DSurface9> back;if(FAILED(device->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&back)))return 4;
 if(FAILED(device->ColorFill(back.Get(),nullptr,D3DCOLOR_XRGB(0,0,0))))return 5;
 // One-pixel alternating lines cannot survive an intermediate low-resolution image.
 for(unsigned y=0;y<EyeHeight;y+=2){RECT row{0,static_cast<LONG>(y),static_cast<LONG>(pp.BackBufferWidth),static_cast<LONG>(y+1)};
  if(FAILED(device->ColorFill(back.Get(),&row,D3DCOLOR_XRGB(255,255,255))))return 6;}
 ComPtr<ID3D11Device> d11;ComPtr<ID3D11DeviceContext> context;
 if(FAILED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&d11,nullptr,&context)))return 7;
 GameCapture capture;GameDisplay display;if(FAILED(display.init(d11.Get())))return 8;
 EyeImageMeta meta;meta.generation=1;
 if(deferred){
  bool ready=false;
  for(unsigned i=0;i<200&&!ready;i++){
   if(FAILED(capture.capture(device.Get(),i%2,meta,nullptr,false,true)))return 9;
   if(FAILED(device->Present(nullptr,nullptr,nullptr,nullptr)))return 16;
   Sleep(1);ready=display.update(context.Get());
  }
  if(!ready)return 17;
 }else for(unsigned eye=0;eye<2;eye++)if(FAILED(capture.capture(device.Get(),eye,meta)))return 9;
 if(!display.update(context.Get()))return 10;
 for(unsigned eye=0;eye<2;eye++){
  ComPtr<ID3D11Resource> resource;display.texture(eye)->GetResource(&resource);ComPtr<ID3D11Texture2D> texture;
  if(FAILED(resource.As(&texture)))return 11;
  D3D11_TEXTURE2D_DESC desc{};texture->GetDesc(&desc);if(desc.Width!=EyeWidth||desc.Height!=EyeHeight)return 12;
  desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;ComPtr<ID3D11Texture2D> staging;
  if(FAILED(d11->CreateTexture2D(&desc,nullptr,&staging)))return 13;
  context->CopyResource(staging.Get(),texture.Get());D3D11_MAPPED_SUBRESOURCE map{};
  if(FAILED(context->Map(staging.Get(),0,D3D11_MAP_READ,0,&map)))return 14;
  unsigned errors=0;
  for(unsigned y=0;y<EyeHeight;y++){
   auto* p=static_cast<unsigned char*>(map.pData)+static_cast<size_t>(y)*map.RowPitch+(EyeWidth/2)*4;
   for(unsigned c=0;c<3;c++)if(p[c]!=(y%2?0:255))++errors;
  }
  context->Unmap(staging.Get(),0);if(errors){printf("Eye %u: %u lost stripe components\n",eye,errors);return 15;}
 }
 printf("PASS: actual GPU D3D9 %ux%u -> capture/shared memory %ux%u -> both D3D11 eye textures; all %u one-pixel rows preserved. No headset/runtime test.\n",pp.BackBufferWidth,pp.BackBufferHeight,EyeWidth,EyeHeight,EyeHeight);
 capture.reset();back.Reset();device.Reset();DestroyWindow(window);return 0;
}
