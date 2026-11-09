#include "camera-math.h"
#include "host-check.h"
#include <cstdio>
#include <limits>
int wmain(int argc,wchar_t** argv) {
 float p[16]{};p[0]=1.303225f;p[5]=1.737634f;p[10]=1.0001f;p[11]=1;p[14]=-35.38754f;
 float displacements[2]{};
 for(unsigned i=0;i<2;i++) {
  float depth=i?200.0f:100.0f;
  float matrix[16]{};matrix[0]=p[0];matrix[5]=p[5];matrix[10]=p[10];matrix[11]=p[10]*depth+p[14];matrix[14]=1;matrix[15]=depth;
  float original[16];memcpy(original,matrix,sizeof(matrix));float out[16]{};
  if(!ShiftCameraRight(p,matrix,5,out))return 1;
  if(memcmp(original,matrix,sizeof(matrix)))return 2;
  if(std::fabs(out[3]+p[0]*5)>0.00001f)return 3;
  for(unsigned j=0;j<16;j++)if(j!=3 && out[j]!=matrix[j])return 4;
  displacements[i]=out[3]/depth;
  if(!ShiftCameraRight(p,matrix,0,out)||memcmp(out,matrix,sizeof(matrix)))return 5;
  if(ShiftCameraRight(p,matrix,51,out))return 6;
  matrix[8]+=10;if(ShiftCameraRight(p,matrix,5,out))return 7;
 }
 if(std::fabs(displacements[0]-2*displacements[1])>0.00001f)return 8;
 float identity[16]{};identity[0]=identity[5]=identity[10]=identity[15]=1;float out[16]{};
 if(ShiftCameraRight(identity,identity,5,out))return 9;
 identity[0]=std::numeric_limits<float>::quiet_NaN();if(ShiftCameraRight(p,identity,5,out))return 10;
 if(KnownFalloutHost())return 11;
 if(argc==2 && !KnownFalloutHost(argv[1]))return 12;
 puts("PASS: depth-dependent parallax, unchanged input/other components, zero offset, bounds, orthographic and invalid rejection, executable SHA256 guard.");return 0;
}
