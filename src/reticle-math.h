#pragma once
#include <cmath>
#include "head-math.h"
// Project a known engine aim point in eye-local coordinates (+Z forward).
// The caller must supply a real aim point; this does not invent a hit distance.
inline bool ProjectAimPoint(const float point[3],const float fov[4],float uv[2]){
 for(int i=0;i<3;i++)if(!std::isfinite(point[i]))return false;
 if(point[2]<=0.001f)return false;
 for(int i=0;i<4;i++)if(!std::isfinite(fov[i])||std::fabs(fov[i])>=1.55f)return false;
 double left=std::tan(fov[0]),right=std::tan(fov[1]),up=std::tan(fov[2]),down=std::tan(fov[3]);
 if(right-left<0.1||up-down<0.1)return false;
 double x=(point[0]/point[2]-left)/(right-left);
 double y=(up-point[1]/point[2])/(up-down);
 if(x<0||x>1||y<0||y>1)return false;
 uv[0]=static_cast<float>(x);uv[1]=static_cast<float>(y);return true;
}
// Apply the measured pick-to-camera origin delta when available.
inline bool ProjectSelectedRay(const float direction[3],float distance,const float view[16],const CameraMotion& motion,float uv[2],const float* originDelta=nullptr){
 if(!std::isfinite(distance)||distance<=0||distance>150)return false;
 float v[4]{};
 for(int row=0;row<3;row++){
  for(int k=0;k<3;k++){
   float delta=originDelta?originDelta[k]:0;
   if(!std::isfinite(delta)||std::fabs(delta)>50)return false;
   v[row]+=(direction[k]*distance+delta)*view[k*4+row];
  }
  v[row]-=motion.translation[row];
 }
 float inverse[4]={-motion.rotation[0],-motion.rotation[1],-motion.rotation[2],motion.rotation[3]},temp[4],eye[4];
 QuatMultiply(inverse,v,temp);QuatMultiply(temp,motion.rotation,eye);
 return ProjectAimPoint(eye,motion.fov,uv);
}

