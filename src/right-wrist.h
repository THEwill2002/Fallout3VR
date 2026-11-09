#pragma once
#include <cmath>
#include <cstring>
// Wrist frame from the BB-gun capture, calibrated in controller-local space.
// RC6: two natural poses averaged, matched to the user's third target pose.
// This affects the glove only, not the weapon or ballistic aim.
// Only used for the exact glove variant which was captured in both poses.
inline bool NormalizeRightWrist(const float* bones,const float* m,const float* p,const float* centre,float* rotation,float* translation){
 const float reference[9]={0.311921265f,0.417748298f,0.853341337f,0.092403183f,-0.907232659f,0.410354395f,0.945603993f,-0.049146844f,-0.321586444f};
 if(p[0]<=0||p[5]<=0)return false;
 float basis[9]{};
 for(int r=0;r<3;r++)for(int j=0;j<3;j++){
  int row=r==2?3:r;
  for(int k=0;k<3;k++)basis[r*3+j]+=m[row*4+k]*bones[12+k*4+j];
  if(r<2)basis[r*3+j]/=p[r==0?0:5];
 }
 auto norm=[](float* v){float n=0;for(int i=0;i<3;i++)n+=v[i]*v[i];if(!std::isfinite(n)||n<1e-8f)return false;for(int i=0;i<3;i++)v[i]/=std::sqrt(n);return true;};
 float x[3]={basis[0],basis[3],basis[6]},y[3]={basis[1],basis[4],basis[7]};
 if(!norm(x))return false;float dot=0;for(int i=0;i<3;i++)dot+=x[i]*y[i];for(int i=0;i<3;i++)y[i]-=dot*x[i];if(!norm(y))return false;
 float z[3]={x[1]*y[2]-x[2]*y[1],x[2]*y[0]-x[0]*y[2],x[0]*y[1]-x[1]*y[0]};
 for(int i=0;i<3;i++){basis[i*3]=x[i];basis[i*3+1]=y[i];basis[i*3+2]=z[i];}
 float delta[9]{},result[9]{},shift[3];
 for(int r=0;r<3;r++)for(int c=0;c<3;c++)for(int k=0;k<3;k++)delta[r*3+c]+=reference[r*3+k]*basis[c*3+k];
 for(int r=0;r<3;r++)for(int c=0;c<3;c++)for(int k=0;k<3;k++)result[r*3+c]+=rotation[r*3+k]*delta[k*3+c];
 for(int r=0;r<3;r++){shift[r]=translation[r];for(int k=0;k<3;k++)shift[r]+=(result[r*3+k]-rotation[r*3+k])*centre[k];if(!std::isfinite(shift[r]))return false;}
 for(float v:result)if(!std::isfinite(v)||std::fabs(v)>1.01f)return false;
 memcpy(rotation,result,sizeof(result));memcpy(translation,shift,sizeof(shift));return true;
}
