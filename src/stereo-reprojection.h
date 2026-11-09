#pragma once
#include <cmath>
#include "head-math.h"
// Destination eye rays mapped into the orientation of the captured source eye.
// No depth is available: retain the source eye origin in the submitted layer.
inline bool ReprojectionRotation(const float* source,const float* target,float* out){
 float s[4],t[4];double sn=0,tn=0;
 for(int i=0;i<4;i++){if(!std::isfinite(source[i])||!std::isfinite(target[i]))return false;sn+=source[i]*source[i];tn+=target[i]*target[i];}
 if(sn<0.5||sn>1.5||tn<0.5||tn>1.5)return false;
 for(int i=0;i<4;i++){s[i]=source[i]/static_cast<float>(std::sqrt(sn));t[i]=target[i]/static_cast<float>(std::sqrt(tn));}
 for(int i=0;i<3;i++)s[i]=-s[i];
 QuatMultiply(s,t,out);return true;
}
inline bool ReprojectionFov(const float* angles,float* out){
 for(int i=0;i<4;i++){if(!std::isfinite(angles[i])||std::fabs(angles[i])>=1.56f)return false;out[i]=std::tan(angles[i]);}
 return out[1]-out[0]>0.001f&&out[2]-out[3]>0.001f;
}
