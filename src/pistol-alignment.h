#pragma once
#include <cmath>
#include <cstring>
// Exact captured pistol assembly: barrel is local +X, up is +Y. The native
// animated pose tilts this barrel away from camera +Z. Remove that tilt from
// the displayed pistol, keeping the projectile on the unchanged controller ray.
inline bool PistolFrameInverse(const float* m,const float* p,float out[9]){
 if(!std::isfinite(p[0])||!std::isfinite(p[5])||p[0]<=0||p[5]<=0)return false;
 float forward[3]={(m[0]-p[8]*m[12])/p[0],(m[4]-p[9]*m[12])/p[5],m[12]};
 float up[3]={(m[1]-p[8]*m[13])/p[0],(m[5]-p[9]*m[13])/p[5],m[13]};
 auto normalize=[](float* a){float n=0;for(int i=0;i<3;i++){if(!std::isfinite(a[i]))return false;n+=a[i]*a[i];}if(n<.000001f)return false;for(int i=0;i<3;i++)a[i]/=std::sqrt(n);return true;};
 if(!normalize(forward))return false;
 // Reject wrong/holstered models instead of rotating them through 180 degrees.
 if(forward[2]<.5f)return false;
 float dot=0;for(int i=0;i<3;i++)dot+=up[i]*forward[i];for(int i=0;i<3;i++)up[i]-=dot*forward[i];if(!normalize(up))return false;
 float right[3]={up[1]*forward[2]-up[2]*forward[1],up[2]*forward[0]-up[0]*forward[2],up[0]*forward[1]-up[1]*forward[0]};
 memcpy(out,right,12);memcpy(out+3,up,12);memcpy(out+6,forward,12);return true;
}
inline void AlignPistolAboutGrip(const float correction[9],const float pivot[3],float rotation[9],float translation[3]){
 float result[9]{};
 for(int r=0;r<3;r++)for(int c=0;c<3;c++)for(int k=0;k<3;k++)result[r*3+c]+=rotation[r*3+k]*correction[k*3+c];
 for(int r=0;r<3;r++)for(int k=0;k<3;k++)translation[r]+=(result[r*3+k]-rotation[r*3+k])*pivot[k];
 memcpy(rotation,result,sizeof(result));
}
