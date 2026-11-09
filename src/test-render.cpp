#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <d3d9.h>
#include <dinput.h>
#include <cstdio>
#include <cstring>
int wmain(int argc,wchar_t** argv) {
 if(argc!=2)return 1;
 auto api=Direct3DCreate9(D3D_SDK_VERSION);if(!api)return 2;
 printf("Adapters: %u\n",api->GetAdapterCount());
 UINT adapter=0;
 for(;adapter<api->GetAdapterCount();adapter++){D3DCAPS9 caps{};HRESULT cap=api->GetDeviceCaps(adapter,D3DDEVTYPE_HAL,&caps);printf("Adapter %u caps: %08lx\n",adapter,cap);if(SUCCEEDED(cap))break;}
 HWND window=CreateWindowExW(0,L"STATIC",L"Render test",WS_POPUP,0,0,32,32,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
 if(!window)return 3;
 D3DPRESENT_PARAMETERS pp{};pp.Windowed=TRUE;pp.SwapEffect=D3DSWAPEFFECT_DISCARD;pp.hDeviceWindow=window;pp.BackBufferWidth=32;pp.BackBufferHeight=32;pp.BackBufferFormat=D3DFMT_X8R8G8B8;pp.BackBufferCount=1;
 printf("Window valid: %d\n",IsWindow(window));
 IDirect3DDevice9* device=nullptr;
 HRESULT hr=api->CreateDevice(adapter,D3DDEVTYPE_HAL,window,D3DCREATE_HARDWARE_VERTEXPROCESSING|D3DCREATE_MULTITHREADED,&pp,&device);
 if(FAILED(hr)){printf("CreateDevice failed: %08lx\n",hr);return 4;}
 HMODULE proxy=LoadLibraryExW(argv[1],nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);if(!proxy)return 5;
 auto create=reinterpret_cast<HRESULT(WINAPI*)(HINSTANCE,DWORD,REFIID,LPVOID*,LPUNKNOWN)>(GetProcAddress(proxy,"DirectInput8Create"));if(!create)return 6;
 IDirectInput8W* input=nullptr;hr=create(GetModuleHandleW(nullptr),DIRECTINPUT_VERSION,IID_IDirectInput8W,reinterpret_cast<void**>(&input),nullptr);
 if(FAILED(hr))return 7;
 // Exercise the real device while the observer initializes on its worker.
 for(unsigned i=0;i<250;i++) {
  D3DMATRIX expected{};expected._11=1;expected._22=2;expected._33=3;expected._44=1;expected._41=4;
  D3DMATRIX actual{};
  if(FAILED(device->SetTransform(D3DTS_VIEW,&expected)))return 8;
  if(FAILED(device->GetTransform(D3DTS_VIEW,&actual))||memcmp(&actual,&expected,sizeof(actual)))return 9;
  float sent[16]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16},received[16]{};
  if(FAILED(device->SetVertexShaderConstantF(0,sent,4)))return 10;
  if(FAILED(device->GetVertexShaderConstantF(0,received,4))||memcmp(sent,received,sizeof(sent)))return 11;
  if(FAILED(device->Present(nullptr,nullptr,nullptr,nullptr)))return 12;
  Sleep(10);
 }
 input->Release();device->Release();api->Release();DestroyWindow(window);
 puts("PASS: 250 frames; view transforms and shader constants unchanged. Inspect observer log for hook coverage.");return 0;
}
