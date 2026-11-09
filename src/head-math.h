#pragma once
#include "camera-math.h"
#include "pose-link.h"
#include <algorithm>
struct CameraMotion {float translation[3]{50,0,0};float rotation[4]{0,0,0,1};float handOffset[3]{};float handPivot[3]{};float handRoll=0;bool directHand=false;bool rightWristCorrection=true;float handMatrix[9]{1,0,0,0,1,0,0,0,1};bool hudWorld=false,hudVisible=true;bool waterDepthCorrection=true;bool stableWaterReflection=true;bool stableWaterStencil=true;bool twoHandedGrip=false;bool leftHandTracked=false;float leftHandPosition[3]{},leftHandMatrix[9]{1,0,0,0,1,0,0,0,1};bool independentAim=false;float cameraRebase[9]{1,0,0,0,1,0,0,0,1};bool eyeProjection=false;bool originalFirstPersonFov=false;bool nearPlaneTest=false;bool pipboyDistanceTest=false;float fov[4]{},eyeOffset[3]{};};
// Yaw(Y), pitch(X), roll(Z): retain last value near the vertical singularity.
inline bool ControllerRoll(const float q[4],float& roll,bool continuous=false){
 float norm=0;for(int i=0;i<4;i++){if(!std::isfinite(q[i]))return false;norm+=q[i]*q[i];}
 if(std::fabs(norm-1)>0.02f)return false;
 float a=2*(q[0]*q[1]+q[2]*q[3]),b=1-2*(q[0]*q[0]+q[2]*q[2]);
 if(a*a+b*b<0.0025f)return false;
 float next=std::atan2(a,b);
 // Euler branches differ by pi when pitch crosses vertical. Preserve the nearby branch.
 roll=continuous?roll+std::remainder(next-roll,3.14159265359f):next;return true;
}
inline CameraMotion FirstPersonMotion(const CameraMotion& motion){
 CameraMotion out=motion;
 if(motion.directHand){memcpy(out.cameraRebase,motion.handMatrix,sizeof(out.cameraRebase));return out;}
 float c=std::cos(motion.handRoll),s=std::sin(motion.handRoll);
 for(int row=0;row<3;row++){
  out.cameraRebase[row*3]=motion.cameraRebase[row*3]*c+motion.cameraRebase[row*3+1]*s;
  out.cameraRebase[row*3+1]=-motion.cameraRebase[row*3]*s+motion.cameraRebase[row*3+1]*c;
 }
 return out;
}
// Approximate grip pivot in the reference camera basis; shared by rendering and shots.
inline void HandRenderOffset(const CameraMotion& motion,float out[3]){
 for(int row=0;row<3;row++){
  out[row]=motion.handOffset[row]+motion.handPivot[row];
  for(int k=0;k<3;k++)out[row]-=motion.cameraRebase[row*3+k]*motion.handPivot[k];
 }
}
inline void QuatMultiply(const float* a,const float* b,float* c){
 c[0]=a[3]*b[0]+a[0]*b[3]+a[1]*b[2]-a[2]*b[1];
 c[1]=a[3]*b[1]-a[0]*b[2]+a[1]*b[3]+a[2]*b[0];
 c[2]=a[3]*b[2]+a[0]*b[1]-a[1]*b[0]+a[2]*b[3];
 c[3]=a[3]*b[3]-a[0]*b[0]-a[1]*b[1]-a[2]*b[2];
}
// Recenter the horizontal heading without baking headset pitch/roll into hands
// or the world's up axis. Looking vertically has no reliable heading.
inline bool LevelHeadReference(const SharedPose& pose,SharedPose& reference){
 const float* q=pose.orientation;float norm=0;
 for(int i=0;i<4;i++){if(!std::isfinite(q[i]))return false;norm+=q[i]*q[i];}
 if(std::fabs(norm-1)>0.02f)return false;
 float x=2*(q[0]*q[2]+q[1]*q[3]),z=1-2*(q[0]*q[0]+q[1]*q[1]);
 if(x*x+z*z<0.01f)return false;
 float yaw=std::atan2(x,z);reference=pose;
 reference.orientation[0]=reference.orientation[2]=0;
 reference.orientation[1]=std::sin(yaw*.5f);reference.orientation[3]=std::cos(yaw*.5f);
 return true;
}
// Fallout world is Z-up. A saved/native camera pitch must not become the
// fixed VR horizon. Preserve heading, handedness and camera position.
inline bool LevelGameView(const float input[16],float output[16]){
 for(int i=0;i<16;i++)if(!std::isfinite(input[i]))return false;
 float fx=input[2],fy=input[6],length=std::hypot(fx,fy);
 if(length<.01f)return false;
 fx/=length;fy/=length;
 float rx=fy,ry=-fx;
 if(rx*input[0]+ry*input[4]<0){rx=-rx;ry=-ry;}
 float position[3]{};
 for(int row=0;row<3;row++)for(int col=0;col<3;col++)position[row]-=input[row*4+col]*input[12+col];
 float result[16]={rx,0,fx,0,ry,0,fy,0,0,1,0,0,0,0,0,1};
 for(int col=0;col<3;col++)for(int row=0;row<3;row++)result[12+col]-=position[row]*result[row*4+col];
 memcpy(output,result,sizeof(result));return true;
}
inline void FirstPersonEyeTranslation(const CameraMotion& motion,float out[3]){
 if(!motion.directHand){memcpy(out,motion.eyeOffset,3*sizeof(float));return;}
 // Tracked hands live in the reference-head space, just like world geometry.
 // RelativeHead(eyePose) already includes head displacement AND the rotated
 // eye baseline. Keeping only the baseline makes hands translate with the head.
 memcpy(out,motion.translation,3*sizeof(float));
}
// A tracked left hand remains head-relative even without a right-hand pose.
inline void TrackedLeftView(const CameraMotion& motion,CameraMotion& selected){
 memcpy(selected.translation,motion.translation,sizeof(selected.translation));
 memcpy(selected.rotation,motion.rotation,sizeof(selected.rotation));
 selected.independentAim=true;
}
// Absolute quaternion delta in the reference-head basis, reflected into D3D.
// No Euler decomposition, pitch clamp, or mouse-camera rotation enters this matrix.
inline bool HandOrientation(const float* anchor,const float* current,const float* head,float out[9]){
 for(const float* q : {anchor,current,head}){
  float norm=0;for(int i=0;i<4;i++){if(!std::isfinite(q[i]))return false;norm+=q[i]*q[i];}
  if(std::fabs(norm-1)>0.02f)return false;
 }
 float invA[4]={-anchor[0],-anchor[1],-anchor[2],anchor[3]};
 float invH[4]={-head[0],-head[1],-head[2],head[3]},delta[4],temp[4],local[4];
 QuatMultiply(current,invA,delta);QuatMultiply(invH,delta,temp);QuatMultiply(temp,head,local);
 float norm=0;for(float v:local)norm+=v*v;float scale=1/std::sqrt(norm);
 float x=-local[0]*scale,y=-local[1]*scale,z=local[2]*scale,w=local[3]*scale;
 float m[9]={1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w),
  2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w),
  2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)};
 memcpy(out,m,sizeof(m));return true;
}
// OpenXR left grip: +X points out of the palm, -Z along the curled-finger
// tube toward the thumb. Our model frame uses X toward thumb, Y toward
// knuckles, Z=X cross Y in D3D space. Convert LOCAL axes before rotating;
// an identity grip is not an identity anatomical palm frame.
inline bool LeftPalmOrientation(const float* grip,const float* reference,float out[9]){
 float rotation[9];if(!HandOrientation(reference,grip,reference,rotation))return false;
 for(int r=0;r<3;r++){
  out[r*3]=rotation[r*3+2];
  out[r*3+1]=rotation[r*3+1];
  out[r*3+2]=-rotation[r*3];
 }
 return true;
}
inline bool HandDisplacement(const float* anchor,const float* current,const float* referenceQ,float out[3]){
 float norm=0;for(int i=0;i<4;i++){if(!std::isfinite(referenceQ[i]))return false;norm+=referenceQ[i]*referenceQ[i];}
 if(std::fabs(norm-1)>0.02f)return false;
 float delta[4]{};float distanceSquared=0;
 for(int i=0;i<3;i++){if(!std::isfinite(anchor[i])||!std::isfinite(current[i]))return false;delta[i]=current[i]-anchor[i];distanceSquared+=delta[i]*delta[i];}
 // A body turn can move a controller a full metre from its initial anchor.
 // Preserve that rigid displacement; reject implausible jumps instead of
 // clamping each axis and leaving the grip on the wrong side of the camera.
 if(!std::isfinite(distanceSquared)||distanceSquared>9.0f)return false;
 float inv[4]={-referenceQ[0],-referenceQ[1],-referenceQ[2],referenceQ[3]},temp[4],local[4];
 QuatMultiply(inv,delta,temp);QuatMultiply(temp,referenceQ,local);
 for(int i=0;i<3;i++)out[i]=local[i]*70*(i==2?-1:1);
 return true;
}
inline bool AbsoluteHandOffset(const float* referencePosition,const float* gripPosition,const float* referenceQ,const float* nativePalm,float out[3]){
 float position[3];if(!HandDisplacement(referencePosition,gripPosition,referenceQ,position))return false;
 for(int i=0;i<3;i++){if(!std::isfinite(nativePalm[i]))return false;position[i]-=nativePalm[i];}
 memcpy(out,position,sizeof(position));return true;
}
inline CameraMotion RelativeHead(const SharedPose& reference,const SharedPose& current,bool unrestricted=false){
 CameraMotion motion;
 float inverse[4]={-reference.orientation[0],-reference.orientation[1],-reference.orientation[2],reference.orientation[3]};
 float relative[4];QuatMultiply(inverse,current.orientation,relative);
 if(relative[3]<0)for(float& v:relative)v=-v;
 // Bounded 60-degree render rotation; wider turns require the world culling fallback.
 float angle=2*std::acos(std::clamp(relative[3],-1.0f,1.0f));
 if(!unrestricted&&angle>1.04719755f){float n=std::sqrt(relative[0]*relative[0]+relative[1]*relative[1]+relative[2]*relative[2]);float scale=std::sin(0.523598775f)/n;for(int i=0;i<3;i++)relative[i]*=scale;relative[3]=std::cos(0.523598775f);}
 float vector[4]={current.position[0]-reference.position[0],current.position[1]-reference.position[1],current.position[2]-reference.position[2],0};
 float temp[4],local[4];QuatMultiply(inverse,vector,temp);QuatMultiply(temp,reference.orientation,local);
 // Keep head and controller motion consistent for room-scale steps (2 m per axis).
 for(int i=0;i<3;i++)motion.translation[i]=std::clamp(local[i],-2.0f,2.0f)*70*(i==2?-1:1);
 // Reflect OpenXR's -Z forward basis into D3D's +Z forward basis.
 motion.rotation[0]=-relative[0];motion.rotation[1]=-relative[1];motion.rotation[2]=relative[2];motion.rotation[3]=relative[3];
 return motion;
}
// Two eyes, no allocations or GPU state retained. Exact FOV keys allow runtime
// FOV changes while avoiding four transcendental calls for every world draw.
struct EyeProjectionCache {
 struct Entry {bool valid=false;float fov[4]{};double values[4]{};};
 Entry entries[2];unsigned next=0;
 bool get(const float* fov,double* out){
  for(int i=0;i<4;i++)if(!std::isfinite(fov[i])||std::fabs(fov[i])>1.55f)return false;
  for(const auto& e:entries)if(e.valid&&memcmp(e.fov,fov,sizeof(e.fov))==0){memcpy(out,e.values,sizeof(e.values));return true;}
  double left=std::tan(fov[0]),right=std::tan(fov[1]),up=std::tan(fov[2]),down=std::tan(fov[3]);
  if(right-left<0.1||up-down<0.1)return false;
  auto& e=entries[next];next^=1;memcpy(e.fov,fov,sizeof(e.fov));
  e.values[0]=2/(right-left);e.values[1]=2/(up-down);e.values[2]=-(right+left)/(right-left);e.values[3]=-(up+down)/(up-down);
  e.valid=true;memcpy(out,e.values,sizeof(e.values));return true;
 }
};
// The native projection and head/hand basis are common to many draws. Cache
// their clip-to-clip map, never the per-object MVP or a GPU resource.
struct PreparedCameraCache {
 struct Key {float projection[6]{},translation[3]{},rotation[4]{},rebase[9]{},fov[4]{};unsigned flags=0;};
 static_assert(sizeof(Key)==27*sizeof(float));
 struct Entry {Key key{};double matrix[16]{};bool valid=false;};
 Entry entries[4];unsigned last=0,next=0;
 const double* get(const float* p,const CameraMotion& motion){
  Key key;const unsigned indices[6]={0,5,8,9,10,14};
  for(unsigned i=0;i<6;i++)key.projection[i]=p[indices[i]];
  memcpy(key.translation,motion.translation,sizeof(key.translation));memcpy(key.rotation,motion.rotation,sizeof(key.rotation));
  if(motion.independentAim){key.flags|=1;memcpy(key.rebase,motion.cameraRebase,sizeof(key.rebase));}
  if(motion.eyeProjection){key.flags|=2;memcpy(key.fov,motion.fov,sizeof(key.fov));}
  auto matches=[&](unsigned i){return entries[i].valid&&memcmp(&key,&entries[i].key,sizeof(key))==0;};
  if(matches(last))return entries[last].matrix;
  for(unsigned i=0;i<4;i++)if(i!=last&&matches(i)){last=i;return entries[i].matrix;}
 for(float v:motion.translation)if(!std::isfinite(v)||std::fabs(v)>150)return nullptr;
 float norm=0;for(float v:motion.rotation){if(!std::isfinite(v))return nullptr;norm+=v*v;}if(std::fabs(norm-1)>0.02)return nullptr;
 if(motion.independentAim)for(float v:motion.cameraRebase)if(!std::isfinite(v)||std::fabs(v)>1.01f)return nullptr;
 double px=p[0],py=p[5],ox=p[8],oy=p[9];
 if(motion.eyeProjection){
  static thread_local EyeProjectionCache cache;double terms[4];
  if(!cache.get(motion.fov,terms))return nullptr;
  px=terms[0];py=terms[1];ox=terms[2];oy=terms[3];
 }
 const double x=motion.rotation[0],y=motion.rotation[1],z=motion.rotation[2],w=motion.rotation[3];
 // Transpose of head rotation = camera/view rotation.
 double r[3][3]={{1-2*(y*y+z*z),2*(x*y+z*w),2*(x*z-y*w)},
  {2*(x*y-z*w),1-2*(x*x+z*z),2*(y*z+x*w)},
  {2*(x*z+y*w),2*(y*z-x*w),1-2*(x*x+y*y)}};
  double matrix[16]{};
 for(int j=0;j<4;j++){
  // Apply the original sequence to each homogeneous clip-space basis vector.
  double vz=j==3?1.:0.,vw=((j==2?1.:0.)-p[10]*vz)/p[14];
  double source[3]={((j==0?1.:0.)-p[8]*vz)/p[0],((j==1?1.:0.)-p[9]*vz)/p[5],vz},v[3]{};
  for(int row=0;row<3;row++){
   if(motion.independentAim){for(int k=0;k<3;k++)v[row]+=motion.cameraRebase[row*3+k]*source[k];}
   else v[row]=source[row];
   v[row]-=motion.translation[row]*vw;
  }
  double transformed[3]{};for(int row=0;row<3;row++)for(int k=0;k<3;k++)transformed[row]+=r[row][k]*v[k];
  matrix[j]=px*transformed[0]+ox*transformed[2];
  matrix[4+j]=py*transformed[1]+oy*transformed[2];
  matrix[8+j]=p[10]*transformed[2]+p[14]*vw;matrix[12+j]=transformed[2];
 }
  last=next;next=(next+1)%4;auto& e=entries[last];e.key=key;memcpy(e.matrix,matrix,sizeof(matrix));e.valid=true;return e.matrix;
 }
};
inline bool TransformCamera(const float* p,const float* input,const CameraMotion& motion,float* out,const double** clipMap=nullptr){
 float validated[16];if(!ShiftCameraRight(p,input,0,validated))return false;
 static thread_local PreparedCameraCache cache;const double* matrix=cache.get(p,motion);if(!matrix)return false;
 float result[16];
 for(unsigned row=0;row<4;row++)for(unsigned col=0;col<4;col++){
  double sum=0;for(unsigned k=0;k<4;k++)sum+=matrix[row*4+k]*input[k*4+col];
  result[row*4+col]=static_cast<float>(sum);
 }
 memcpy(out,result,sizeof(result));
 if(clipMap)*clipMap=matrix;
 return true;
}
inline PoseView EffectiveView(const SharedPose& reference,const CameraMotion& motion){
 PoseView out;
 float localQ[4]={-motion.rotation[0],-motion.rotation[1],motion.rotation[2],motion.rotation[3]};
 QuatMultiply(reference.orientation,localQ,out.orientation);
 float local[4]={motion.translation[0]/70,motion.translation[1]/70,-motion.translation[2]/70,0};
 float inverse[4]={-reference.orientation[0],-reference.orientation[1],-reference.orientation[2],reference.orientation[3]},temp[4],world[4];
 QuatMultiply(reference.orientation,local,temp);QuatMultiply(temp,inverse,world);
 for(int i=0;i<3;i++)out.position[i]=reference.position[i]+world[i];
 memcpy(out.fov,motion.fov,sizeof(out.fov));return out;
}







inline bool GazeRay(const float* reference,const float* nativeView,const CameraMotion& motion,float origin[3],float direction[3]){
 const float* q=motion.rotation;float inv[4]={-q[0],-q[1],-q[2],q[3]},eye[4]={motion.eyeOffset[0],motion.eyeOffset[1],motion.eyeOffset[2],0},forward[4]={0,0,1,0},temp[4],e[4],d[4];
 QuatMultiply(q,eye,temp);QuatMultiply(temp,inv,e);QuatMultiply(q,forward,temp);QuatMultiply(temp,inv,d);
 for(int r=0;r<3;r++){
  origin[r]=direction[r]=0;
  for(int k=0;k<3;k++){origin[r]-=nativeView[r*4+k]*nativeView[12+k];origin[r]+=reference[r*4+k]*(motion.translation[k]-e[k]);direction[r]+=reference[r*4+k]*d[k];}
  if(!std::isfinite(origin[r])||!std::isfinite(direction[r]))return false;
 }
 float norm=0;for(int i=0;i<3;i++)norm+=direction[i]*direction[i];if(std::fabs(norm-1)>.02f)return false;
 for(int i=0;i<3;i++)direction[i]/=std::sqrt(norm);return true;
}

// Preserve the controller-to-model bind across changes of head reference.
inline bool BoundHandOrientation(const float* anchor,const float* current,const float* initialHead,const float* head,float out[9]){
 float inv[4]={-anchor[0],-anchor[1],-anchor[2],anchor[3]},bind[4],target[4];
 QuatMultiply(inv,initialHead,bind);QuatMultiply(current,bind,target);
 return HandOrientation(head,target,head,out);
}

