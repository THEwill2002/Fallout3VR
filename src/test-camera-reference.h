#pragma once
// RC19 scalar implementation retained only for regression comparison.
inline bool ReferenceTransformCamera(const float* p,const float* input,const CameraMotion& motion,float* out){
 float validated[16];if(!ShiftCameraRight(p,input,0,validated))return false;
 for(float v:motion.translation)if(!std::isfinite(v)||std::fabs(v)>150)return false;
 float norm=0;for(float v:motion.rotation){if(!std::isfinite(v))return false;norm+=v*v;}if(std::fabs(norm-1)>0.02)return false;
 if(motion.independentAim)for(float v:motion.cameraRebase)if(!std::isfinite(v)||std::fabs(v)>1.01f)return false;
 double px=p[0],py=p[5],ox=p[8],oy=p[9];
 if(motion.eyeProjection){
  static thread_local EyeProjectionCache cache;double terms[4];
  if(!cache.get(motion.fov,terms))return false;
  px=terms[0];py=terms[1];ox=terms[2];oy=terms[3];
 }
 const double x=motion.rotation[0],y=motion.rotation[1],z=motion.rotation[2],w=motion.rotation[3];
 // Transpose of head rotation = camera/view rotation.
 double r[3][3]={{1-2*(y*y+z*z),2*(x*y+z*w),2*(x*z-y*w)},
  {2*(x*y-z*w),1-2*(x*x+z*z),2*(y*z+x*w)},
  {2*(x*z+y*w),2*(y*z-x*w),1-2*(x*x+y*y)}};
 for(int j=0;j<4;j++){
  // Invert the asymmetric perspective projection for this matrix column.
  double vz=input[12+j],vw=(input[8+j]-p[10]*vz)/p[14];
  double source[3]={(input[j]-p[8]*vz)/p[0],(input[4+j]-p[9]*vz)/p[5],vz},v[3]{};
  for(int row=0;row<3;row++){
   if(motion.independentAim){for(int k=0;k<3;k++)v[row]+=motion.cameraRebase[row*3+k]*source[k];}
   else v[row]=source[row];
   v[row]-=motion.translation[row]*vw;
  }
  double transformed[3]{};for(int row=0;row<3;row++)for(int k=0;k<3;k++)transformed[row]+=r[row][k]*v[k];
  out[j]=static_cast<float>(px*transformed[0]+ox*transformed[2]);
  out[4+j]=static_cast<float>(py*transformed[1]+oy*transformed[2]);
  out[8+j]=static_cast<float>(p[10]*transformed[2]+p[14]*vw);out[12+j]=static_cast<float>(transformed[2]);
 }
 return true;
}
