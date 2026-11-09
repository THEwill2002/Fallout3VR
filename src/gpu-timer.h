#pragma once
#include <d3d11.h>
#include <wrl/client.h>
#include <cstdio>
#include "scene-log.h"
// Sample one frame in eight; never flush, wait, or reuse pending queries.
class GpuTimer {
 struct Slot {Microsoft::WRL::ComPtr<ID3D11Query> disjoint,start,end;bool pending=false;};
 Slot slots[4];bool ready=false;int active=-1;unsigned frame=0;
 unsigned samples=0,skipped=0,invalid=0;double totalMs=0,maxMs=0;
public:
 void init(ID3D11Device* device){
  for(auto& s:slots){
   D3D11_QUERY_DESC d{D3D11_QUERY_TIMESTAMP_DISJOINT,0};
   if(FAILED(device->CreateQuery(&d,&s.disjoint)))return;
   d.Query=D3D11_QUERY_TIMESTAMP;
   if(FAILED(device->CreateQuery(&d,&s.start))||FAILED(device->CreateQuery(&d,&s.end)))return;
  }
  ready=true;
 }
 void begin(ID3D11DeviceContext* ctx){
  if(!ready||active>=0)return;
  for(auto& s:slots)if(s.pending){
   D3D11_QUERY_DATA_TIMESTAMP_DISJOINT d{};UINT64 a=0,b=0;
   HRESULT hr=ctx->GetData(s.disjoint.Get(),&d,sizeof(d),D3D11_ASYNC_GETDATA_DONOTFLUSH);
   if(hr==S_FALSE)continue;
   if(FAILED(hr)||d.Disjoint||!d.Frequency){s.pending=false;++invalid;continue;}
   hr=ctx->GetData(s.start.Get(),&a,sizeof(a),D3D11_ASYNC_GETDATA_DONOTFLUSH);if(hr==S_FALSE)continue;
   if(FAILED(hr)){s.pending=false;++invalid;continue;}
   hr=ctx->GetData(s.end.Get(),&b,sizeof(b),D3D11_ASYNC_GETDATA_DONOTFLUSH);if(hr==S_FALSE)continue;
   s.pending=false;if(FAILED(hr)||b<a){++invalid;continue;}
   double ms=1000.0*static_cast<double>(b-a)/static_cast<double>(d.Frequency);
   totalMs+=ms;if(ms>maxMs)maxMs=ms;++samples;
  }
  if(++frame%8)return;
  for(int i=0;i<4;i++)if(!slots[i].pending){active=i;ctx->Begin(slots[i].disjoint.Get());ctx->End(slots[i].start.Get());return;}
  ++skipped;
 }
 void end(ID3D11DeviceContext* ctx){
  if(active<0)return;auto& s=slots[active];ctx->End(s.end.Get());ctx->End(s.disjoint.Get());s.pending=true;active=-1;
 }
 void report(){
  ScenePrintf("SCENE_GPU available=%u samples=%u skipped=%u invalid=%u avgSpanMs=%.3f maxSpanMs=%.3f scope=left-eye-draw\n",ready?1:0,samples,skipped,invalid,samples?totalMs/samples:0,maxMs);
  samples=skipped=invalid=0;totalMs=maxMs=0;
 }
};
