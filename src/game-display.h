#pragma once
#include "frame-link.h"
#include <d3d11.h>
#include <wrl/client.h>
#include <vector>
class GameDisplay {
 FrameLink link;
 std::vector<unsigned char> pixels;
 Microsoft::WRL::ComPtr<ID3D11Texture2D> textures[2];
 Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> views[2];
 EyeImageMeta meta[2];
 Microsoft::WRL::ComPtr<ID3D11Texture2D> pendingTextures[2];
 EyeImageMeta pending[2];
 Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> pendingViews[2];
 bool dirty[2]={false,false};
 bool everReady=false;
public:
 struct Metrics {unsigned long long reads=0,uploads=0,unchanged=0,busy=0,invalid=0;double readMs=0,uploadMs=0,maxUploadMs=0;} metrics;
 static double clockMs(){LARGE_INTEGER now,frequency;QueryPerformanceCounter(&now);QueryPerformanceFrequency(&frequency);return 1000.0*now.QuadPart/frequency.QuadPart;}
 HRESULT init(ID3D11Device* device){
  pixels.resize(EyeBytes);
  D3D11_TEXTURE2D_DESC desc{};desc.Width=EyeWidth;desc.Height=EyeHeight;desc.MipLevels=1;desc.ArraySize=1;desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;desc.SampleDesc.Count=1;desc.Usage=D3D11_USAGE_DEFAULT;desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
  for(int i=0;i<2;i++){HRESULT hr=device->CreateTexture2D(&desc,nullptr,&textures[i]);if(FAILED(hr))return hr;hr=device->CreateTexture2D(&desc,nullptr,&pendingTextures[i]);if(FAILED(hr))return hr;hr=device->CreateShaderResourceView(textures[i].Get(),nullptr,&views[i]);if(FAILED(hr))return hr;hr=device->CreateShaderResourceView(pendingTextures[i].Get(),nullptr,&pendingViews[i]);if(FAILED(hr))return hr;}return S_OK;
 }
 bool update(ID3D11DeviceContext* context){
  if(link.reader())for(unsigned i=0;i<2;i++){
   EyeImageMeta incoming;
   double start=clockMs();
   auto result=link.readFrame(i,incoming,pixels.data(),&pending[i]);
   metrics.readMs+=clockMs()-start;++metrics.reads;
   if(result==FrameRead::Updated){
    start=clockMs();context->UpdateSubresource(pendingTextures[i].Get(),0,nullptr,pixels.data(),EyeWidth*4,0);pending[i]=incoming;dirty[i]=true;
    double elapsed=clockMs()-start;metrics.uploadMs+=elapsed;metrics.maxUploadMs=(std::max)(metrics.maxUploadMs,elapsed);++metrics.uploads;
   }else if(result==FrameRead::Invalid){pending[i].valid=0;++metrics.invalid;}
   else if(result==FrameRead::Unchanged)++metrics.unchanged;
   else ++metrics.busy;
  }
  auto now=GetTickCount64();
  if(FramePairReady(pending,now)){
   for(unsigned i=0;i<2;i++){
    // Promote a coherent pair without another full image copy on the GPU.
    if(dirty[i]){textures[i].Swap(pendingTextures[i]);views[i].Swap(pendingViews[i]);dirty[i]=false;}
    meta[i]=pending[i];
   }
   everReady=true;
  }
  return HeldFramePairReady(meta,now);
 }
 bool hasDisplayedGame()const{return everReady;}
 ID3D11ShaderResourceView* texture(unsigned eye){return views[eye].Get();}
 const PoseView& pose(unsigned eye)const{return meta[eye].view;}
 bool panel()const{return meta[0].valid==2&&meta[1].valid==2;}
 unsigned sequence(unsigned eye)const{return meta[eye].sequence;}
 const EyeImageMeta& metadata(unsigned eye)const{return meta[eye];}
};

