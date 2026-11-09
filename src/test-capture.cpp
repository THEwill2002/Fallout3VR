#define NOMINMAX
#include <windows.h>
#include "game-capture.h"
#include <cstdio>
int main(){
 auto api=Direct3DCreate9(D3D_SDK_VERSION);if(!api)return 1;
 HWND window=CreateWindowExW(0,L"STATIC",L"VR capture verification",WS_POPUP,0,0,640,480,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
 if(!window)return 2;
 D3DPRESENT_PARAMETERS pp{};pp.Windowed=TRUE;pp.SwapEffect=D3DSWAPEFFECT_DISCARD;pp.hDeviceWindow=window;
 pp.BackBufferWidth=640;pp.BackBufferHeight=480;pp.BackBufferFormat=D3DFMT_X8R8G8B8;pp.BackBufferCount=1;
 UINT adapter=0;for(;adapter<api->GetAdapterCount();adapter++){D3DCAPS9 caps{};if(SUCCEEDED(api->GetDeviceCaps(adapter,D3DDEVTYPE_HAL,&caps)))break;}
 DWORD quality=0;
 if(SUCCEEDED(api->CheckDeviceMultiSampleType(adapter,D3DDEVTYPE_HAL,pp.BackBufferFormat,TRUE,D3DMULTISAMPLE_2_SAMPLES,&quality)))pp.MultiSampleType=D3DMULTISAMPLE_2_SAMPLES;
 IDirect3DDevice9* device=nullptr;
 HRESULT hr=api->CreateDevice(adapter,D3DDEVTYPE_HAL,window,D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,&device);
 if(FAILED(hr)){printf("GPU test unavailable: CreateDevice=%08lx\n",hr);return 3;}
 GameCapture capture;FrameLink reader;EyeImageMeta meta,received;meta.generation=999;
 std::vector<unsigned char> pixels(EyeBytes);
 for(unsigned i=0;i<120;i++){
  if(FAILED(device->Clear(0,nullptr,D3DCLEAR_TARGET,D3DCOLOR_XRGB(17,34,51),1,0)))return 4;
  const float marker[2]={0.5f,0.5f};
  bool panel=i==119;
  hr=capture.capture(device,i%2,meta,i==118?marker:nullptr,panel);
  if(FAILED(hr)){printf("Capture=%08lx\n",hr);return 5;}
  if(!reader.reader()||!reader.read(i%2,received,pixels.data()))return 6;
  size_t centre=(static_cast<size_t>(EyeHeight/2)*EyeWidth+EyeWidth/2)*4;
  if(pixels[centre]!=51||pixels[centre+1]!=34||pixels[centre+2]!=17)return 7;
  if(panel&&(received.valid!=2||pixels[0]!=0||pixels[1]!=0||pixels[2]!=0))return 8;
 }
 unsigned expected=pp.MultiSampleType==D3DMULTISAMPLE_NONE?0:1;
 if(capture.metrics.resolveAllocations!=expected)return 9;
 capture.reset();if(reader.read(0,received,pixels.data()))return 10;
 if(FAILED(device->Reset(&pp)))return 11;
 if(FAILED(device->Clear(0,nullptr,D3DCLEAR_TARGET,D3DCOLOR_XRGB(17,34,51),1,0))||FAILED(capture.capture(device,0,meta)))return 12;
 if(capture.metrics.resolveAllocations!=2*expected)return 13;
 const auto& m=capture.metrics;double n=static_cast<double>(m.frames);
 printf("PASS: real D3D9 %ux%u, MSAA=%u, 120 captures, BGRA pixels, panel, marker path, cached resolve and device reset. avg copy=%.3fms readback=%.3fms publish=%.3fms\n",EyeWidth,EyeHeight,static_cast<unsigned>(pp.MultiSampleType),m.copyMs/n,m.readbackMs/n,m.publishMs/n);
 capture.reset();device->Release();api->Release();DestroyWindow(window);return 0;
}
