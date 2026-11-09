#pragma once
#include "frame-link.h"
#include "reticle-pixel.h"
#include <d3d9.h>
#include <vector>
class GameCapture {
 FrameLink link;
 IDirect3DSurface9 *captureSurface=nullptr,*readbackSurface=nullptr,*resolveSurface=nullptr;
 unsigned resolveWidth=0,resolveHeight=0;
 D3DFORMAT format=D3DFMT_UNKNOWN;
 std::vector<unsigned char> pixels;
 unsigned sequence=0;
 IDirect3DQuery9* fence=nullptr;bool pending=false;unsigned pendingEye=0,lastQueuedEye=2;EyeImageMeta pendingMeta{};float pendingMarker[2]{};bool hasMarker=false;
 HRESULT publishReady(IDirect3DDevice9* device,unsigned eye,EyeImageMeta meta,const float* marker){
  double start=clockMs();HRESULT hr=device->GetRenderTargetData(captureSurface,readbackSurface);metrics.readbackMs+=clockMs()-start;if(FAILED(hr))return hr;
  D3DLOCKED_RECT locked{};hr=readbackSurface->LockRect(&locked,nullptr,D3DLOCK_READONLY);if(FAILED(hr))return hr;
  if(!locked.pBits||locked.Pitch<static_cast<INT>(EyeWidth*4)){readbackSurface->UnlockRect();return D3DERR_INVALIDCALL;}
  start=clockMs();meta.sequence=++sequence;bool published=false;
  if(marker){
   if(pixels.size()!=EyeBytes)pixels.resize(EyeBytes);
   for(unsigned y=0;y<EyeHeight;y++)memcpy(pixels.data()+y*EyeWidth*4,static_cast<unsigned char*>(locked.pBits)+static_cast<size_t>(y)*locked.Pitch,EyeWidth*4);
   DrawReticle(pixels.data(),EyeWidth,EyeHeight,marker);published=link.publish(eye,meta,pixels.data());
  }else published=link.publish(eye,meta,static_cast<unsigned char*>(locked.pBits),static_cast<unsigned>(locked.Pitch));
  readbackSurface->UnlockRect();metrics.publishMs+=clockMs()-start;++metrics.frames;if(!published)++metrics.dropped;
  return published?S_OK:E_PENDING;
 }
public:
 struct Metrics {unsigned sourceWidth=0,sourceHeight=0,sourceMSAA=0;unsigned long long frames=0,dropped=0,resolveAllocations=0,deferred=0;double copyMs=0,readbackMs=0,publishMs=0;} metrics;
 static double clockMs(){LARGE_INTEGER now,frequency;QueryPerformanceCounter(&now);QueryPerformanceFrequency(&frequency);return 1000.0*now.QuadPart/frequency.QuadPart;}
 void reset(){if(fence)fence->Release();fence=nullptr;pending=false;lastQueuedEye=2;if(captureSurface)captureSurface->Release();if(readbackSurface)readbackSurface->Release();if(resolveSurface)resolveSurface->Release();captureSurface=readbackSurface=resolveSurface=nullptr;resolveWidth=resolveHeight=0;format=D3DFMT_UNKNOWN;link.invalidate();}
 void invalidate(){pending=false;lastQueuedEye=2;link.invalidate();}
 HRESULT capture(IDirect3DDevice9* device,unsigned eye,EyeImageMeta meta,const float* marker=nullptr,bool nativePanel=false,bool deferred=false){
  if(!link.writer())return E_PENDING;
  IDirect3DSurface9* back=nullptr;HRESULT hr=device->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&back);
  if(FAILED(hr)||!back)return FAILED(hr)?hr:E_FAIL;
  D3DSURFACE_DESC desc{};hr=back->GetDesc(&desc);if(FAILED(hr)){back->Release();return hr;}
  metrics.sourceWidth=desc.Width;metrics.sourceHeight=desc.Height;metrics.sourceMSAA=static_cast<unsigned>(desc.MultiSampleType);
  if(desc.Format!=D3DFMT_A8R8G8B8&&desc.Format!=D3DFMT_X8R8G8B8){back->Release();return D3DERR_NOTAVAILABLE;}
  if(format!=desc.Format||!captureSurface||!readbackSurface){
   reset();format=desc.Format;
   hr=device->CreateRenderTarget(EyeWidth,EyeHeight,format,D3DMULTISAMPLE_NONE,0,FALSE,&captureSurface,nullptr);
   if(SUCCEEDED(hr))hr=device->CreateOffscreenPlainSurface(EyeWidth,EyeHeight,format,D3DPOOL_SYSTEMMEM,&readbackSurface,nullptr);
   if(FAILED(hr)){back->Release();reset();return hr;}
  }
  // Poll completion once, never spin or force-flush the GPU on the game thread.
  // Keep the old frame's eye/pose/menu metadata with its pixels. Only one slot,
  // so UHD does not allocate another full-size render/readback pair.
  if(deferred&&!fence){hr=device->CreateQuery(D3DQUERYTYPE_EVENT,&fence);if(FAILED(hr)){back->Release();return hr;}}
  if(pending){
   HRESULT ready=fence->GetData(nullptr,0,0);
   if(ready==S_FALSE){++metrics.deferred;back->Release();return S_FALSE;}
   if(FAILED(ready)){pending=false;back->Release();return ready;}
   pending=false;hr=publishReady(device,pendingEye,pendingMeta,hasMarker?pendingMarker:nullptr);
   if(FAILED(hr)&&hr!=E_PENDING){back->Release();return hr;}
  }
  // A slow GPU may finish on the same alternating eye that was queued.
  // Wait for the opposite eye instead of locking the stream to one parity.
  if(deferred&&eye==lastQueuedEye){back->Release();return S_FALSE;}
  // Resolve MSAA before rescaling; some D3D9 drivers reject a scaled MSAA resolve.
  double start=clockMs();
  IDirect3DSurface9* resolved=nullptr;
  if(desc.MultiSampleType!=D3DMULTISAMPLE_NONE){
   if(!resolveSurface||resolveWidth!=desc.Width||resolveHeight!=desc.Height){
    if(resolveSurface)resolveSurface->Release();resolveSurface=nullptr;
    hr=device->CreateRenderTarget(desc.Width,desc.Height,format,D3DMULTISAMPLE_NONE,0,FALSE,&resolveSurface,nullptr);
    if(SUCCEEDED(hr)){resolveWidth=desc.Width;resolveHeight=desc.Height;++metrics.resolveAllocations;}
   }
   resolved=resolveSurface;
   if(SUCCEEDED(hr))hr=device->StretchRect(back,nullptr,resolved,nullptr,D3DTEXF_NONE);
  }
  RECT panel{};
  if(nativePanel&&SUCCEEDED(hr)){
   float scale=(std::min)(0.75f*EyeWidth/desc.Width,0.75f*EyeHeight/desc.Height);
   LONG width=static_cast<LONG>(desc.Width*scale),height=static_cast<LONG>(desc.Height*scale);
   panel.left=(EyeWidth-width)/2;panel.top=(EyeHeight-height)/2;panel.right=panel.left+width;panel.bottom=panel.top+height;
   hr=device->ColorFill(captureSurface,nullptr,D3DCOLOR_XRGB(0,0,0));
  }
  if(SUCCEEDED(hr))hr=device->StretchRect(resolved?resolved:back,nullptr,captureSurface,nativePanel?&panel:nullptr,D3DTEXF_LINEAR);
  back->Release();metrics.copyMs+=clockMs()-start;
  if(FAILED(hr))return hr;
  meta.valid=nativePanel?2:1;
  if(deferred){
   hr=fence->Issue(D3DISSUE_END);if(FAILED(hr))return hr;
   pending=true;pendingEye=eye;lastQueuedEye=eye;pendingMeta=meta;hasMarker=marker!=nullptr;if(marker)memcpy(pendingMarker,marker,sizeof(pendingMarker));
   return S_FALSE;
  }
  return publishReady(device,eye,meta,marker);
 }
};






