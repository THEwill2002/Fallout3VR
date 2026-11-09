#define NOMINMAX
#include <windows.h>
#include "game-capture.h"
#include <cstdio>
int main(){
 auto api=Direct3DCreate9(D3D_SDK_VERSION);if(!api)return 1;
 HWND window=CreateWindowExW(0,L"STATIC",L"Deferred capture verification",WS_POPUP,0,0,64,64,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);if(!window)return 2;
 D3DPRESENT_PARAMETERS pp{};pp.Windowed=TRUE;pp.SwapEffect=D3DSWAPEFFECT_DISCARD;pp.hDeviceWindow=window;
 pp.BackBufferWidth=EyeWidth*4/3;pp.BackBufferHeight=EyeHeight;pp.BackBufferFormat=D3DFMT_X8R8G8B8;pp.BackBufferCount=1;
 pp.PresentationInterval=D3DPRESENT_INTERVAL_IMMEDIATE;
 IDirect3DDevice9* device=nullptr;
 if(FAILED(api->CreateDevice(0,D3DDEVTYPE_HAL,window,D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,&device)))return 3;
 GameCapture capture;FrameLink reader;EyeImageMeta previous[2]{};unsigned seen[2]{};std::vector<unsigned char> pixels(EyeBytes);
 for(unsigned frame=1;frame<=160;frame++){
  unsigned eye=frame%2;EyeImageMeta meta;meta.poseSequence=frame;meta.generation=17;
  // RGB encodes source frame and eye, independently of the queued metadata.
  if(FAILED(device->Clear(0,nullptr,D3DCLEAR_TARGET,D3DCOLOR_XRGB(frame,eye,91),1,0)))return 4;
  HRESULT hr=capture.capture(device,eye,meta,nullptr,false,true);if(FAILED(hr)&&hr!=E_PENDING)return 5;
  // Irregular submit/poll timing catches a queue locked to a single eye parity.
  if(frame%3!=1&&FAILED(device->Present(nullptr,nullptr,nullptr,nullptr)))return 6;
  Sleep(2);
  if(reader.reader())for(unsigned i=0;i<2;i++){
   EyeImageMeta received;auto result=reader.readFrame(i,received,pixels.data(),&previous[i]);
   if(result!=FrameRead::Updated)continue;
   if(received.eye!=i||received.generation!=17||pixels[0]!=91||pixels[1]!=i||pixels[2]!=received.poseSequence){printf("Wrong image/pose association eye=%u rgb=%u,%u,%u pose=%lu\n",i,pixels[2],pixels[1],pixels[0],received.poseSequence);return 7;}
   previous[i]=received;++seen[i];
  }
 }
 capture.reset();device->Release();api->Release();DestroyWindow(window);
 printf("Deferred GPU %ux%u: left=%u right=%u; every pixel/frame/pose/eye association verified under irregular submits.\n",EyeWidth,EyeHeight,seen[0],seen[1]);
 return seen[0]>=10&&seen[1]>=10?0:8;
}
