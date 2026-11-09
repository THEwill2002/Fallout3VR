#pragma once
#include <windows.h>
#include <cmath>
#include <initializer_list>
struct HandPose {float position[3]{},orientation[4]{0,0,0,1};};
struct HandState {DWORD valid=0;float trigger=0;HandPose grip,aim;DWORD stickValid=0;float stick[2]{};DWORD buttonsActive=0,buttons=0;};
struct SharedHands {DWORD magic=0x48565246,version=4,size=192,writer=0;ULONGLONG timestamp=0;HandState hands[2];};
static_assert(sizeof(SharedHands)==192);
class HandLink {
 HANDLE mapping=nullptr,mutex=nullptr,lease=nullptr;
 SharedHands* data=nullptr;
public:
 ~HandLink(){if(data)UnmapViewOfFile(data);if(mapping)CloseHandle(mapping);if(mutex)CloseHandle(mutex);if(lease){ReleaseMutex(lease);CloseHandle(lease);}}
 bool writer(){
  lease=CreateMutexW(nullptr,TRUE,L"Local\\Fallout3VR.Hands.v4.Writer");
  if(!lease)return false;
  if(GetLastError()==ERROR_ALREADY_EXISTS){CloseHandle(lease);lease=nullptr;return false;}
  mutex=CreateMutexW(nullptr,FALSE,L"Local\\Fallout3VR.Hands.v4.Lock");
  mapping=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(SharedHands),L"Local\\Fallout3VR.Hands.v4.Data");
  if(mapping)data=static_cast<SharedHands*>(MapViewOfFile(mapping,FILE_MAP_ALL_ACCESS,0,0,sizeof(SharedHands)));
  return mutex&&data;
 }
 bool reader(){
  if(data&&mutex)return true;
  if(!mutex)mutex=OpenMutexW(SYNCHRONIZE|MUTEX_MODIFY_STATE,FALSE,L"Local\\Fallout3VR.Hands.v4.Lock");
  if(!mapping)mapping=OpenFileMappingW(FILE_MAP_READ,FALSE,L"Local\\Fallout3VR.Hands.v4.Data");
  if(mapping&&!data)data=static_cast<SharedHands*>(MapViewOfFile(mapping,FILE_MAP_READ,0,0,sizeof(SharedHands)));
  return mutex&&data;
 }
 bool publish(SharedHands pose){
  if(!lease||!mutex||!data)return false;
  DWORD wait=WaitForSingleObject(mutex,0);if(wait!=WAIT_OBJECT_0&&wait!=WAIT_ABANDONED)return false;
  pose.writer=GetCurrentProcessId();pose.timestamp=GetTickCount64();*data=pose;ReleaseMutex(mutex);return true;
 }
 bool read(SharedHands& pose){
  if(!data||!mutex)return false;
  DWORD wait=WaitForSingleObject(mutex,0);if(wait!=WAIT_OBJECT_0&&wait!=WAIT_ABANDONED)return false;
  if(wait==WAIT_ABANDONED){ReleaseMutex(mutex);return false;}
  pose=*data;ReleaseMutex(mutex);
  if(pose.magic!=0x48565246||pose.version!=4||pose.size!=192)return false;
  ULONGLONG now=GetTickCount64();if(pose.timestamp>now||now-pose.timestamp>200)return false;
  for(const auto& hand:pose.hands){
   if(hand.valid>1||!std::isfinite(hand.trigger)||hand.trigger<0||hand.trigger>1)return false;
   if(hand.stickValid>1||!std::isfinite(hand.stick[0])||!std::isfinite(hand.stick[1])||std::fabs(hand.stick[0])>1||std::fabs(hand.stick[1])>1)return false;
   if((hand.buttonsActive&~7u)||(hand.buttons&~hand.buttonsActive))return false;
   if(!hand.valid)continue;
   for(const auto* p:{&hand.grip,&hand.aim}){
    for(float v:p->position)if(!std::isfinite(v))return false;
    float norm=0;for(float q:p->orientation){if(!std::isfinite(q))return false;norm+=q*q;}
    if(norm<0.98f||norm>1.02f)return false;
   }
  }
  return true;
 }
 HandLink()=default;HandLink(const HandLink&)=delete;HandLink& operator=(const HandLink&)=delete;
};


