#pragma once
#include "scene-log.h"
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <wrl/client.h>
class EyeMirror {
 HWND window=nullptr;Microsoft::WRL::ComPtr<IDXGISwapChain> chain;
 Microsoft::WRL::ComPtr<ID3D11Texture2D> snapshot;
 bool pending=false;
 bool attempted=false;
 bool enabled=true,keyHeld=false;ULONGLONG lastPresent=0;
 static LRESULT CALLBACK proc(HWND w,UINT m,WPARAM a,LPARAM b){return DefWindowProcW(w,m,a,b);}
public:
 ~EyeMirror(){chain.Reset();if(window&&IsWindow(window))DestroyWindow(window);}
 // Copy while the XR image is acquired; never read it after release.
 void capture(ID3D11Device* device,ID3D11DeviceContext* ctx,ID3D11Texture2D* image){
  pending=false;
  if(lastPresent&&GetTickCount64()-lastPresent<33)return;
  if(!snapshot){D3D11_TEXTURE2D_DESC td{};image->GetDesc(&td);td.BindFlags=0;td.MiscFlags=0;td.CPUAccessFlags=0;td.Usage=D3D11_USAGE_DEFAULT;
   if(FAILED(device->CreateTexture2D(&td,nullptr,&snapshot)))return;}
  ctx->CopyResource(snapshot.Get(),image);pending=true;
 }
 // Desktop Present must run after xrEndFrame, outside the two-eye submission.
 void show(ID3D11Device* device,ID3D11DeviceContext* ctx){
  if(!pending||!snapshot)return;
  pending=false;auto* image=snapshot.Get();
  bool key=(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState(VK_SHIFT)&0x8000)&&(GetAsyncKeyState('M')&0x8000);
  if(key&&!keyHeld){enabled=!enabled;ScenePrintf("MIRROR enabled=%u\n",enabled?1:0);if(window)ShowWindow(window,enabled?SW_SHOWNOACTIVATE:SW_HIDE);}keyHeld=key;
  if(!enabled)return;
  if(!attempted){
   attempted=true;D3D11_TEXTURE2D_DESC td{};image->GetDesc(&td);
   WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"Fallout3VRMirror";RegisterClassW(&wc);
   window=CreateWindowExW(WS_EX_NOACTIVATE,wc.lpszClassName,L"Fallout 3 VR - miroir oeil gauche",WS_OVERLAPPEDWINDOW,100,100,800,800,nullptr,nullptr,wc.hInstance,nullptr);
   Microsoft::WRL::ComPtr<IDXGIDevice> dx;Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;Microsoft::WRL::ComPtr<IDXGIFactory> factory;
   if(!window||FAILED(device->QueryInterface(IID_PPV_ARGS(&dx)))||FAILED(dx->GetAdapter(&adapter))||FAILED(adapter->GetParent(IID_PPV_ARGS(&factory))))return;
   DXGI_SWAP_CHAIN_DESC desc{};desc.BufferDesc.Width=td.Width;desc.BufferDesc.Height=td.Height;
   desc.BufferDesc.Format=(td.Format==DXGI_FORMAT_B8G8R8A8_UNORM||td.Format==DXGI_FORMAT_B8G8R8A8_UNORM_SRGB||td.Format==DXGI_FORMAT_B8G8R8A8_TYPELESS)?DXGI_FORMAT_B8G8R8A8_UNORM:DXGI_FORMAT_R8G8B8A8_UNORM;
   desc.SampleDesc.Count=1;desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;desc.BufferCount=2;desc.OutputWindow=window;desc.Windowed=TRUE;desc.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;
   HRESULT hr=factory->CreateSwapChain(device,&desc,&chain);ScenePrintf("MIRROR create=%08lx size=%ux%u\n",hr,td.Width,td.Height);
   if(FAILED(hr)){DestroyWindow(window);window=nullptr;return;}
   factory->MakeWindowAssociation(window,DXGI_MWA_NO_ALT_ENTER);
   RECT rect{0,0,800,static_cast<LONG>(800.0*td.Height/td.Width)};AdjustWindowRect(&rect,WS_OVERLAPPEDWINDOW,FALSE);
   SetWindowPos(window,nullptr,0,0,rect.right-rect.left,rect.bottom-rect.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
   ShowWindow(window,SW_SHOWNOACTIVATE);
  }
  if(!window||!IsWindow(window)||!chain)return;
  MSG msg;while(PeekMessageW(&msg,window,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
  if(!IsWindow(window)||IsIconic(window))return;
  // The desktop preview must not dictate headset cadence. Keep its copies
  // below 31 Hz and skip presentation when the desktop queue is full.
  auto now=GetTickCount64();if(lastPresent&&now-lastPresent<33)return;lastPresent=now;
  Microsoft::WRL::ComPtr<ID3D11Texture2D> back;
  if(SUCCEEDED(chain->GetBuffer(0,IID_PPV_ARGS(&back)))){ctx->CopyResource(back.Get(),image);HRESULT hr=chain->Present(0,DXGI_PRESENT_DO_NOT_WAIT);if(FAILED(hr)&&hr!=DXGI_ERROR_WAS_STILL_DRAWING){ScenePrintf("MIRROR disabled after Present=%08lx\n",hr);enabled=false;ShowWindow(window,SW_HIDE);}}
 }
};

