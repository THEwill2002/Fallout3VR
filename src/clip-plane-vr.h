#pragma once
#include <cmath>
#include <algorithm>
#include <d3d9.h>
// D3D9 programmable user planes are in homogeneous clip space.
// Preserve plane dot position through newMVP: newPlane = inverse(newMVP)^T * oldMVP^T * oldPlane.
inline bool VRClipPlane(const float* oldMatrix,const float* newMatrix,const float* plane,float* result){
 double a[4][5]{};
 for(int r=0;r<4;r++){
  for(int c=0;c<4;c++){if(!std::isfinite(oldMatrix[c*4+r])||!std::isfinite(newMatrix[c*4+r])||!std::isfinite(plane[c]))return false;a[r][c]=newMatrix[c*4+r];a[r][4]+=static_cast<double>(oldMatrix[c*4+r])*plane[c];}
 }
 for(int col=0;col<4;col++){
  int pivot=col;for(int r=col+1;r<4;r++)if(std::fabs(a[r][col])>std::fabs(a[pivot][col]))pivot=r;
  if(std::fabs(a[pivot][col])<1e-12)return false;
  for(int c=col;c<5;c++)std::swap(a[col][c],a[pivot][c]);
  double divisor=a[col][col];for(int c=col;c<5;c++)a[col][c]/=divisor;
  for(int r=0;r<4;r++)if(r!=col){double factor=a[r][col];for(int c=col;c<5;c++)a[r][c]-=factor*a[col][c];}
 }
 float output[4];for(int i=0;i<4;i++){output[i]=static_cast<float>(a[i][4]);if(!std::isfinite(output[i]))return false;}
 for(int i=0;i<4;i++)result[i]=output[i];return true;
}
class VRClipPlaneScope {
 IDirect3DDevice9* device=nullptr;DWORD changed=0;float saved[6][4]{};
public:
 // Solve T^T newPlane = oldPlane directly in double precision. Using two
 // per-object float MVPs needlessly inverts the object's transform, amplifying
 // cancellation for distant light volumes and nearly planar geometry.
 static bool mapped(const double* map,const float* plane,float* result){
  if(!map||!plane)return false;double a[4][5]{};
  for(int r=0;r<4;r++){if(!std::isfinite(plane[r]))return false;a[r][4]=plane[r];for(int c=0;c<4;c++){a[r][c]=map[c*4+r];if(!std::isfinite(a[r][c]))return false;}}
  for(int col=0;col<4;col++){
   int pivot=col;for(int r=col+1;r<4;r++)if(std::fabs(a[r][col])>std::fabs(a[pivot][col]))pivot=r;
   if(std::fabs(a[pivot][col])<1e-12)return false;
   for(int c=col;c<5;c++)std::swap(a[col][c],a[pivot][c]);
   double d=a[col][col];for(int c=col;c<5;c++)a[col][c]/=d;
   for(int r=0;r<4;r++)if(r!=col){double f=a[r][col];for(int c=col;c<5;c++)a[r][c]-=f*a[col][c];}
  }
  float out[4];for(int i=0;i<4;i++){out[i]=static_cast<float>(a[i][4]);if(!std::isfinite(out[i]))return false;}
  for(int i=0;i<4;i++)result[i]=out[i];return true;
 }
 void beginMapped(IDirect3DDevice9* d,const double* map){
  DWORD enabled=0;if(!map||FAILED(d->GetRenderState(D3DRS_CLIPPLANEENABLE,&enabled))||!(enabled&63))return;device=d;
  for(unsigned i=0;i<6;i++)if(enabled&(1u<<i)){float converted[4];if(SUCCEEDED(d->GetClipPlane(i,saved[i]))&&mapped(map,saved[i],converted)&&SUCCEEDED(d->SetClipPlane(i,converted)))changed|=1u<<i;}
 }
 void begin(IDirect3DDevice9* d,const float* before,const float* after){
  DWORD enabled=0;if(FAILED(d->GetRenderState(D3DRS_CLIPPLANEENABLE,&enabled))||!(enabled&63))return;
  device=d;
  for(unsigned i=0;i<6;i++)if(enabled&(1u<<i)){
   float converted[4];if(SUCCEEDED(d->GetClipPlane(i,saved[i]))&&VRClipPlane(before,after,saved[i],converted)&&SUCCEEDED(d->SetClipPlane(i,converted)))changed|=1u<<i;
  }
 }
 ~VRClipPlaneScope(){for(unsigned i=0;i<6;i++)if(changed&(1u<<i))device->SetClipPlane(i,saved[i]);}
};
