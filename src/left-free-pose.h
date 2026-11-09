#pragma once
#include "left-hand.h"
#include <cstdio>
#include <string>
struct LeftFreePose {
 float bones[3][216]{};bool ready=false;
 bool load(const std::wstring& path){
  FILE* f=nullptr;if(_wfopen_s(&f,path.c_str(),L"rb"))return false;unsigned header[2]{};float data[3][216];
  bool ok=fread(header,sizeof(header),1,f)==1&&header[0]==0x504c5246&&header[1]==1&&fread(data,sizeof(data),1,f)==1&&fgetc(f)==EOF;fclose(f);
  if(!ok)return false;for(const auto& pose:data)for(float v:pose)if(!std::isfinite(v)||std::fabs(v)>100000)return false;
  memcpy(bones,data,sizeof(bones));ready=true;return true;
 }
 const float* get(const LeftHandMesh& mesh)const{return !ready||mesh.arm||mesh.rightArm?nullptr:bones[mesh.glove?0:mesh.sleeve?2:1];}
};
inline LeftFreePose& FreePose(){static thread_local LeftFreePose pose;return pose;}
