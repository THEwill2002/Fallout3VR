#pragma once
#include <cmath>
#include <cstring>
#include <initializer_list>
// Matrices uploaded in four shader registers are rows of P*V*M.
// D3D's SetTransform projection is the transpose of P.
// For affine V*M, row2 - P22*row3 = (0,0,0,P23).
inline bool ShiftCameraRight(const float* projection,const float* input,float units,float* output) {
 for(unsigned i=0;i<16;i++)if(!std::isfinite(projection[i])||!std::isfinite(input[i]))return false;
 if(!std::isfinite(units)||std::fabs(units)>50.0f)return false;
 if(projection[0]<=0 || projection[5]<=0 || projection[14]>=-0.001f)return false;
 if(std::fabs(projection[11]-1)>0.00001f || std::fabs(projection[15])>0.00001f)return false;
 for(unsigned i:{1u,2u,3u,4u,6u,7u,12u,13u})if(std::fabs(projection[i])>0.00001f)return false;
 for(unsigned j=0;j<4;j++) {
  const float expected=j==3?projection[14]:0;
  // Float uploads can contain large world translations. Use double for the comparison.
  double error=static_cast<double>(input[8+j])-static_cast<double>(projection[10])*input[12+j]-expected;
  double tolerance=0.002+0.000002*(std::fabs(input[8+j])+std::fabs(input[12+j]));
  if(std::fabs(error)>tolerance)return false;
 }
 std::memcpy(output,input,16*sizeof(float));
 output[3]-=projection[0]*units;
 return true;
}
