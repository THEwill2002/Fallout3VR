#pragma once
#include <windows.h>
#include <cmath>
struct PoseView {float position[3]{},orientation[4]{0,0,0,1},fov[4]{};};
static_assert(sizeof(PoseView)==44);
struct SharedPose {
 DWORD magic=0x37565246,version=2,size=152,writer=0;
 ULONGLONG timestamp=0;
 float position[3]{},orientation[4]{0,0,0,1};
 DWORD valid=0,sequence=0,reserved=0;
 PoseView eyes[2];
};
static_assert(sizeof(SharedPose)==152);
class PoseLink {
 HANDLE mapping=nullptr,mutex=nullptr,lease=nullptr;
 SharedPose* data=nullptr;
public:
 ~PoseLink(){if(data)UnmapViewOfFile(data);if(mapping)CloseHandle(mapping);if(mutex)CloseHandle(mutex);if(lease){ReleaseMutex(lease);CloseHandle(lease);}}
 bool writer(){
  lease=CreateMutexW(nullptr,TRUE,L"Local\\Fallout3VR.Pose.v2.Writer");
  if(!lease)return false;
  if(GetLastError()==ERROR_ALREADY_EXISTS){CloseHandle(lease);lease=nullptr;return false;}
  mutex=CreateMutexW(nullptr,FALSE,L"Local\\Fallout3VR.Pose.v2.Lock");
  mapping=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(SharedPose),L"Local\\Fallout3VR.Pose.v2.Data");
  if(mapping)data=static_cast<SharedPose*>(MapViewOfFile(mapping,FILE_MAP_ALL_ACCESS,0,0,sizeof(SharedPose)));
  return mutex&&data;
 }
 bool reader(){
  if(data&&mutex)return true;
  if(!mutex)mutex=OpenMutexW(SYNCHRONIZE|MUTEX_MODIFY_STATE,FALSE,L"Local\\Fallout3VR.Pose.v2.Lock");
  if(!mapping)mapping=OpenFileMappingW(FILE_MAP_READ,FALSE,L"Local\\Fallout3VR.Pose.v2.Data");
  if(mapping&&!data)data=static_cast<SharedPose*>(MapViewOfFile(mapping,FILE_MAP_READ,0,0,sizeof(SharedPose)));
  return mutex&&data;
 }
 bool publish(SharedPose pose){
  if(!lease||!mutex||!data)return false;
  DWORD wait=WaitForSingleObject(mutex,0);if(wait!=WAIT_OBJECT_0&&wait!=WAIT_ABANDONED)return false;
  pose.writer=GetCurrentProcessId();pose.timestamp=GetTickCount64();*data=pose;ReleaseMutex(mutex);return true;
 }
 bool read(SharedPose& pose){
  if(!data||!mutex)return false;
  DWORD wait=WaitForSingleObject(mutex,0);if(wait!=WAIT_OBJECT_0&&wait!=WAIT_ABANDONED)return false;
  if(wait==WAIT_ABANDONED){ReleaseMutex(mutex);return false;}
  pose=*data;ReleaseMutex(mutex);
  if(pose.magic!=0x37565246||pose.version!=2||pose.size!=152||!pose.valid)return false;
  ULONGLONG now=GetTickCount64();if(pose.timestamp>now||now-pose.timestamp>200)return false;
  for(float v:pose.position)if(!std::isfinite(v))return false;
  float norm=0;for(float v:pose.orientation){if(!std::isfinite(v))return false;norm+=v*v;}
  if(!(norm>0.98f&&norm<1.02f))return false;
  if(pose.reserved&1)for(const auto& eye:pose.eyes){
   for(float v:eye.position)if(!std::isfinite(v))return false;
   float eyeNorm=0;for(float v:eye.orientation){if(!std::isfinite(v))return false;eyeNorm+=v*v;}if(eyeNorm<0.98f||eyeNorm>1.02f)return false;
   for(float v:eye.fov)if(!std::isfinite(v)||std::fabs(v)>1.55f)return false;
   if(eye.fov[0]>=eye.fov[1]||eye.fov[3]>=eye.fov[2])return false;
  }
  return true;
 }
 PoseLink()=default;PoseLink(const PoseLink&)=delete;PoseLink& operator=(const PoseLink&)=delete;
};

