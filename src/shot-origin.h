#pragma once
#include <cmath>
#include <cstring>
#include <initializer_list>
// NiAVObject layout used by the exact supported executable. Read-only,
// bounded by the original projectile origin; callers already gate the host.
inline bool ReadEmissionNode(void* node,const float* origin,float out[3]){
 __try {
  if(!node||!origin)return false;
  auto bytes=static_cast<const unsigned char*>(node);
  const char* name=*reinterpret_cast<const char* const*>(bytes+8);
  if(!name||std::strncmp(name,"ProjectileNode",15)!=0)return false;
  float point[3];memcpy(point,bytes+0x8c,sizeof(point));double distance=0;
  for(int i=0;i<3;i++){if(!std::isfinite(point[i])||!std::isfinite(origin[i]))return false;double d=static_cast<double>(point[i])-origin[i];distance+=d*d;}
  if(distance>140.0*140.0)return false;
  memcpy(out,point,sizeof(point));return true;
 } __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
inline bool TransformShotOrigin(const float* origin,const float* camera,const float* rotation,const float* translation,float* out){
 float local[3],result[3];float distance=0,shift=0;
 for(int i=0;i<3;i++){local[i]=origin[i]-camera[i];if(!std::isfinite(local[i])||!std::isfinite(translation[i]))return false;distance+=local[i]*local[i];}
 if(distance>140*140)return false;
 for(int r=0;r<3;r++){result[r]=camera[r]+translation[r];for(int k=0;k<3;k++)result[r]+=rotation[r*3+k]*local[k];if(!std::isfinite(result[r]))return false;shift+=(result[r]-origin[r])*(result[r]-origin[r]);}
 if(shift>140*140)return false;for(int i=0;i<3;i++)out[i]=result[i];return true;
}
// The first-person NiCamera position is camera-relative, not a second world
// origin. Place the tracked grip directly in the main camera's world frame.
// local is handOffset + handPivot: it already includes physical room movement
// and the same small alignment offsets as the rendered hand.
inline bool TrackedShotOrigin(const float camera[3],const float reference[16],const float local[3],float out[3]){
 double distance=0;float result[3];
 for(int i=0;i<3;i++){
  if(!std::isfinite(camera[i])||!std::isfinite(local[i]))return false;
  distance+=static_cast<double>(local[i])*local[i];
  for(int j=0;j<3;j++)if(!std::isfinite(reference[i*4+j]))return false;
 }
 if(distance>220.0*220.0)return false; // 3 m tracking bound plus hand alignment.
 for(int i=0;i<3;i++)for(int j=0;j<3;j++){
  float dot=0;for(int k=0;k<3;k++)dot+=reference[i*4+k]*reference[j*4+k];
  if(std::fabs(dot-(i==j?1.f:0.f))>.02f)return false;
 }
 for(int i=0;i<3;i++){
  double value=camera[i];for(int k=0;k<3;k++)value+=static_cast<double>(reference[i*4+k])*local[k];
  result[i]=static_cast<float>(value);if(!std::isfinite(result[i]))return false;
 }
 memcpy(out,result,sizeof(result));return true;
}
inline bool ShotSnapshotFresh(bool ready,unsigned long long now,unsigned long long time){
 return ready&&time&&now>=time&&now-time<=50;
}
inline bool CopyTrackedShotOrigin(const float native[3],const float tracked[3],float out[3]){
 double distance=0;
 for(int i=0;i<3;i++){
  if(!std::isfinite(native[i])||!std::isfinite(tracked[i]))return false;
  double d=static_cast<double>(tracked[i])-native[i];distance+=d*d;
 }
 // Native muzzle reach plus the bounded physical tracking displacement.
 if(distance>350.0*350.0)return false;
 memcpy(out,tracked,3*sizeof(float));return true;
}
// The requested VR ray is the tracked aim axis, not a rotated native ray.
// Native auto-aim, convergence, sway and spread have already changed that ray
// by the time the shot hook runs. Do not carry those angular offsets over.
inline bool StraightShotAngles(const float direction[3],float out[2]){
 double length2=0;
 for(int i=0;i<3;i++){
  if(!std::isfinite(direction[i]))return false;
  length2+=static_cast<double>(direction[i])*direction[i];
 }
 // This is a rotation axis from the tracking snapshot, not a target point.
 if(length2<.98||length2>1.02)return false;
 double horizontal=std::hypot(static_cast<double>(direction[0]),static_cast<double>(direction[1]));
 double yaw=horizontal>1e-9?std::atan2(static_cast<double>(direction[0]),static_cast<double>(direction[1])):0;
 if(yaw<0)yaw+=6.283185307179586;
 float angles[2]={static_cast<float>(yaw),static_cast<float>(std::atan2(-static_cast<double>(direction[2]),horizontal))};
 memcpy(out,angles,sizeof(angles));return true;
}
inline bool TrackedShotRay(const float native[3],const float tracked[3],const float direction[3],float origin[3],float angles[2]){
 float position[3],rotation[2];
 if(!CopyTrackedShotOrigin(native,tracked,position)||!StraightShotAngles(direction,rotation))return false;
 memcpy(origin,position,sizeof(position));memcpy(angles,rotation,sizeof(rotation));return true;
}
// BeamProjectile::Update copies the emission node into the beam's local
// translation immediately before SetPosition. Change only that verified copy;
// the source emission node and world actors must remain untouched.
inline bool MoveBeamNodeOrigin(void* node,const float native[3],const float corrected[3]){
 __try {
  if(!node||!native||!corrected)return false;
  auto position=reinterpret_cast<float*>(static_cast<unsigned char*>(node)+0x58);
  double shift=0;
  for(int i=0;i<3;i++){
   if(!std::isfinite(native[i])||!std::isfinite(corrected[i])||!std::isfinite(position[i])||std::fabs(position[i]-native[i])>.01f)return false;
   double d=static_cast<double>(corrected[i])-native[i];shift+=d*d;
  }
  if(shift>350.0*350.0)return false;
  memcpy(position,corrected,3*sizeof(float));return true;
 } __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
inline bool OffsetShotOrigin(const float origin[3],const float delta[3],float out[3]){
 float temp[3];double length2=0;
 for(int i=0;i<3;i++){
  if(!std::isfinite(origin[i])||!std::isfinite(delta[i]))return false;
  length2+=static_cast<double>(delta[i])*delta[i];temp[i]=origin[i]+delta[i];if(!std::isfinite(temp[i]))return false;
 }
 if(length2>49.0*49.0)return false;
 for(int i=0;i<3;i++)out[i]=temp[i];return true;
}

// Rotate the engine's final trajectory, including its angular spread, into the visual basis.
inline bool RotateShotAngles(float yaw,float pitch,const float r[9],float out[2]){
 if(!std::isfinite(yaw)||!std::isfinite(pitch))return false;
 for(float v : {yaw,pitch})if(std::fabs(v)>100)return false;
 for(int i=0;i<9;i++)if(!std::isfinite(r[i]))return false;
 for(int i=0;i<3;i++)for(int j=0;j<3;j++){
  float dot=0;for(int k=0;k<3;k++)dot+=r[i*3+k]*r[j*3+k];
  if(std::fabs(dot-(i==j?1.0f:0.0f))>0.02f)return false;
 }
 float source[3]={std::sin(yaw)*std::cos(pitch),std::cos(yaw)*std::cos(pitch),-std::sin(pitch)},v[3]{};
 for(int i=0;i<3;i++)for(int k=0;k<3;k++)v[i]+=r[i*3+k]*source[k];
 float horizontal=std::hypot(v[0],v[1]);
 out[0]=horizontal>0.000001f?std::atan2(v[0],v[1]):yaw;
 if(out[0]<0)out[0]+=6.283185307f;
 out[1]=std::atan2(-v[2],horizontal);return true;
}
// D3D row-vector view B, camera compensation C, direct hand rotation D.
// World correction = transpose(B) * D * transpose(C) * B.
inline void ShotRotation(const float view[16],const float hand[9],const float camera[9],float out[9]){
 float local[9]{},temp[9]{};
 for(int i=0;i<3;i++)for(int j=0;j<3;j++)for(int k=0;k<3;k++)local[i*3+j]+=hand[i*3+k]*camera[j*3+k];
 for(int i=0;i<3;i++)for(int j=0;j<3;j++)for(int k=0;k<3;k++)temp[i*3+j]+=view[i*4+k]*local[k*3+j];
 for(int i=0;i<3;i++)for(int j=0;j<3;j++){
  out[i*3+j]=0;for(int k=0;k<3;k++)out[i*3+j]+=temp[i*3+k]*view[j*4+k];
 }
}
