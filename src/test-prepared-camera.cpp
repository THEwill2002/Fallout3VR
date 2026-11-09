#define NOMINMAX
#include <windows.h>
#include "head-math.h"
#include "test-camera-reference.h"
#include <filesystem>
#include <fstream>
#include <cstdio>
#include <random>
#include <thread>
#include <atomic>
static double worstRelative=0,worstPixel=0;static unsigned comparisons=0;
static bool compare(const float* p,const float* input,const CameraMotion& motion,bool measure=true){
 float expected[16]{},actual[16]{};
 bool a=ReferenceTransformCamera(p,input,motion,expected),b=TransformCamera(p,input,motion,actual);
 if(a!=b)return false;if(!a)return true;
 if(measure)++comparisons;
 for(unsigned i=0;i<16;i++){
  double relative=std::fabs(static_cast<double>(expected[i])-actual[i])/(1+std::fabs(expected[i]));
  if(measure)worstRelative=(std::max)(worstRelative,relative);
  if(relative>2e-6)return false;
 }
 if(std::fabs(expected[15])>.5f&&std::fabs(actual[15])>.5f){
  for(unsigned r=0;r<2;r++){
   double error=std::fabs(static_cast<double>(actual[r*4+3])/actual[15]-static_cast<double>(expected[r*4+3])/expected[15])*1080;
   // Only screen-visible points contribute a meaningful pixel error.
   if(std::fabs(expected[r*4+3]/expected[15])<=1){if(measure)worstPixel=(std::max)(worstPixel,error);if(error>.02)return false;}
  }
 }
 float inplace[16];memcpy(inplace,input,sizeof(inplace));
 if(!TransformCamera(p,inplace,motion,inplace)||memcmp(actual,inplace,sizeof(inplace)))return false;
 return true;
}
static CameraMotion motionFor(unsigned seed){
 CameraMotion m;float angle=static_cast<float>(seed%1000)*.013f;
 const float axis[3]={.26726124f,.53452248f,.80178373f};
 for(unsigned k=0;k<3;k++){m.rotation[k]=axis[k]*std::sin(angle*.5f);m.translation[k]=std::sin(angle+k)*100;}
 m.rotation[3]=std::cos(angle*.5f);m.eyeProjection=(seed%3)!=0;m.independentAim=(seed%2)!=0;
 m.fov[0]=-.8f;m.fov[1]=.75f+(seed%11)*.001f;m.fov[2]=.9f;m.fov[3]=-.85f;
 float c=std::cos(angle*.7f),s=std::sin(angle*.7f);m.cameraRebase[0]=m.cameraRebase[8]=c;m.cameraRebase[2]=s;m.cameraRebase[6]=-s;
 return m;
}
int wmain(int argc,wchar_t** argv){
 std::mt19937 rng(20580);std::uniform_real_distribution<float> value(-50000,50000),unit(-1,1);
 float p[16]={1.3f,0,0,0,0,1.7f,0,0,0,0,1.0001f,1,0,0,-5,0};
 for(unsigned n=0;n<20000;n++){
  auto motion=motionFor(n);p[0]=1.1f+(n%13)*.01f;p[5]=n%4==0?2.6f:1.7f;p[8]=unit(rng)*.1f;p[9]=unit(rng)*.1f;p[14]=n%7==0?-15.f:-5.f;
  float input[16];for(unsigned j=0;j<4;j++){
   float x=j==3?value(rng):unit(rng),y=j==3?value(rng):unit(rng),z=j==3?value(rng):unit(rng);
   input[j]=p[0]*x+p[8]*z;input[4+j]=p[5]*y+p[9]*z;input[8+j]=p[10]*z+(j==3?p[14]:0);input[12+j]=z;
  }
  if(!compare(p,input,motion)){printf("FAIL random %u\n",n);return 1;}
  auto invalid=motion;invalid.rotation[2]=NAN;if(!compare(p,input,invalid))return 2;
  invalid=motion;invalid.translation[0]=151;if(!compare(p,input,invalid))return 3;
  invalid=motion;invalid.independentAim=true;invalid.cameraRebase[0]=NAN;if(!compare(p,input,invalid))return 4;
  invalid=motion;invalid.eyeProjection=true;invalid.fov[1]=invalid.fov[0];if(!compare(p,input,invalid))return 5;
  if(!compare(p,input,motion))return 6; // Invalid keys must never poison a valid entry.
 }
 unsigned captures=0;
 for(int a=1;a<argc;a++)for(const auto& entry:std::filesystem::directory_iterator(argv[a])){
  if(entry.path().filename().wstring().find(L"Fallout3VR-state-")!=0||entry.path().extension()!=L".bin")continue;
  if(entry.file_size()!=4284)continue;
  unsigned char bytes[4284];std::ifstream f(entry.path(),std::ios::binary);f.read(reinterpret_cast<char*>(bytes),sizeof(bytes));if(!f)return 7;
  float projection[16],constants[1024];memcpy(projection,bytes+60,sizeof(projection));memcpy(constants,bytes+188,sizeof(constants));
  for(unsigned reg:{0u,1u,9u})for(unsigned n=0;n<12;n++)if(!compare(projection,constants+reg*4,motionFor(n*77))){wprintf(L"FAIL capture %s reg=%u trial=%u\n",entry.path().c_str(),reg,n);return 8;}
  ++captures;
 }
 std::atomic<bool> ok{true};std::thread threads[4];
 for(unsigned t=0;t<4;t++)threads[t]=std::thread([&,t]{float proj[16]={1.3f,0,0,0,0,1.7f,0,0,0,0,1.0001f,1,0,0,-5,0},input[16]={1.3f,0,0,20,0,1.7f,0,30,0,0,1.0001f,95.01f,0,0,1,100};for(unsigned i=0;i<5000;i++)if(!compare(proj,input,motionFor(i+t*191),false))ok=false;});
 for(auto& t:threads)t.join();if(!ok)return 9;
 printf("PASS %u valid comparisons, %u captured states, in-place output, invalid keys and four render threads. Worst relative error %.9g; visible-point error %.9g pixels at 2160.\n",comparisons,captures,worstRelative,worstPixel);return 0;
}
