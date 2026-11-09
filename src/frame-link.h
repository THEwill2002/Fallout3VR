#pragma once
#include "pose-link.h"
#include <cstring>
#ifndef VR_EYE_SIZE
#define VR_EYE_SIZE 512
#endif
static_assert(VR_EYE_SIZE==512||VR_EYE_SIZE==1024||VR_EYE_SIZE==1536||VR_EYE_SIZE==2160);
constexpr unsigned EyeWidth=VR_EYE_SIZE,EyeHeight=VR_EYE_SIZE,EyeBytes=EyeWidth*EyeHeight*4;
struct EyeImageMeta {DWORD valid=0,sequence=0,poseSequence=0,eye=0;ULONGLONG timestamp=0;PoseView view;DWORD generation=0;};
enum class FrameRead {Updated,Unchanged,Busy,Invalid};
inline bool FramePairReady(const EyeImageMeta (&meta)[2],ULONGLONG now){
 if((meta[0].valid!=1&&meta[0].valid!=2)||meta[0].valid!=meta[1].valid||meta[0].generation!=meta[1].generation)return false;
 for(unsigned i=0;i<2;i++)if(meta[i].eye!=i||meta[i].timestamp>now||now-meta[i].timestamp>=300)return false;
 auto a=meta[0].timestamp,b=meta[1].timestamp;return (a>b?a-b:b-a)<100;
}
static_assert(sizeof(EyeImageMeta)==72);
inline bool HeldFramePairReady(const EyeImageMeta (&meta)[2],ULONGLONG now){
 if((meta[0].valid!=1&&meta[0].valid!=2)||meta[0].valid!=meta[1].valid||meta[0].generation!=meta[1].generation)return false;
 for(unsigned i=0;i<2;i++)if(meta[i].eye!=i||meta[i].timestamp>now||now-meta[i].timestamp>=1000)return false;
 return true;
}
struct FrameData {DWORD magic,version,width,height;EyeImageMeta meta[2];unsigned char pixels[2][EyeBytes];};
class FrameLink {
 HANDLE mapping=nullptr,mutex=nullptr,lease=nullptr;
 FrameData* data=nullptr;
public:
 FrameLink()=default;FrameLink(const FrameLink&)=delete;
 ~FrameLink(){if(data)UnmapViewOfFile(data);if(mapping)CloseHandle(mapping);if(mutex)CloseHandle(mutex);if(lease){ReleaseMutex(lease);CloseHandle(lease);}}
 bool writer(){
  if(data&&lease)return true;
  if(!lease){lease=CreateMutexW(nullptr,TRUE,L"Local\\Fallout3VR.Frames.v1.Writer");if(!lease)return false;if(GetLastError()==ERROR_ALREADY_EXISTS){CloseHandle(lease);lease=nullptr;return false;}}
  if(!mutex)mutex=CreateMutexW(nullptr,FALSE,L"Local\\Fallout3VR.Frames.v1.Lock");
  if(!mapping)mapping=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(FrameData),L"Local\\Fallout3VR.Frames.v1.Data");
  if(mapping&&!data){data=static_cast<FrameData*>(MapViewOfFile(mapping,FILE_MAP_ALL_ACCESS,0,0,sizeof(FrameData)));if(data&&mutex){DWORD wait=WaitForSingleObject(mutex,0);if(wait==WAIT_OBJECT_0||wait==WAIT_ABANDONED){data->magic=0x38565246;data->version=1;data->width=EyeWidth;data->height=EyeHeight;data->meta[0].valid=data->meta[1].valid=0;ReleaseMutex(mutex);}}}
  return data&&mutex;
 }
 bool reader(){
  if(!mutex)mutex=OpenMutexW(SYNCHRONIZE|MUTEX_MODIFY_STATE,FALSE,L"Local\\Fallout3VR.Frames.v1.Lock");
  if(!mapping)mapping=OpenFileMappingW(FILE_MAP_READ,FALSE,L"Local\\Fallout3VR.Frames.v1.Data");
  if(mapping&&!data)data=static_cast<FrameData*>(MapViewOfFile(mapping,FILE_MAP_READ,0,0,sizeof(FrameData)));
  return data&&mutex;
 }
 bool publish(unsigned eye,EyeImageMeta meta,const unsigned char* pixels,unsigned pitch=EyeWidth*4){
  if(eye>1||!lease||!data||!mutex||!pixels||pitch<EyeWidth*4)return false;
  DWORD wait=WaitForSingleObject(mutex,0);if(wait!=WAIT_OBJECT_0&&wait!=WAIT_ABANDONED)return false;
  data->magic=0x38565246;data->version=1;data->width=EyeWidth;data->height=EyeHeight;
  meta.timestamp=GetTickCount64();meta.eye=eye;meta.valid=meta.valid==2?2:1;data->meta[eye]=meta;
  if(pitch==EyeWidth*4)memcpy(data->pixels[eye],pixels,EyeBytes);
  else for(unsigned y=0;y<EyeHeight;y++)memcpy(data->pixels[eye]+y*EyeWidth*4,pixels+static_cast<size_t>(y)*pitch,EyeWidth*4);
  ReleaseMutex(mutex);return true;
 }
 FrameRead readFrame(unsigned eye,EyeImageMeta& meta,unsigned char* pixels,const EyeImageMeta* previous=nullptr){
  if(eye>1||!data||!mutex||!pixels)return FrameRead::Invalid;
  const EyeImageMeta saved=previous?*previous:EyeImageMeta{};
  DWORD wait=WaitForSingleObject(mutex,0);if(wait==WAIT_ABANDONED){ReleaseMutex(mutex);return FrameRead::Invalid;}if(wait!=WAIT_OBJECT_0)return FrameRead::Busy;
  bool ok=data->magic==0x38565246&&data->version==1&&data->width==EyeWidth&&data->height==EyeHeight;
  if(ok){meta=data->meta[eye];ok=(meta.valid==1||meta.valid==2)&&meta.eye==eye&&meta.timestamp<=GetTickCount64()&&GetTickCount64()-meta.timestamp<300;}
  if(ok&&previous&&saved.valid==meta.valid&&meta.sequence==saved.sequence&&meta.generation==saved.generation&&meta.timestamp==saved.timestamp){ReleaseMutex(mutex);return FrameRead::Unchanged;}
  if(ok)memcpy(pixels,data->pixels[eye],EyeBytes);ReleaseMutex(mutex);return ok?FrameRead::Updated:FrameRead::Invalid;
 }
 bool read(unsigned eye,EyeImageMeta& meta,unsigned char* pixels,const EyeImageMeta* previous=nullptr){
  return readFrame(eye,meta,pixels,previous)==FrameRead::Updated;
 }
 void invalidate(){if(data&&mutex&&lease){DWORD wait=WaitForSingleObject(mutex,0);if(wait==WAIT_OBJECT_0||wait==WAIT_ABANDONED){data->meta[0].valid=data->meta[1].valid=0;ReleaseMutex(mutex);}}}
};

