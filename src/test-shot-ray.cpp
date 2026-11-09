#define NOMINMAX
#include <windows.h>
#include "shot-origin.h"
#include <cstdio>
#include <algorithm>
#include <fstream>
#include <string>
#define CHECK(x) do{if(!(x)){printf("FAIL line %u\n",__LINE__);return 1;}}while(0)
static double worst=0;
static bool checkRay(const float* direction){
 float angles[2];if(!StraightShotAngles(direction,angles))return false;
 double actual[3]={std::sin(static_cast<double>(angles[0]))*std::cos(angles[1]),std::cos(static_cast<double>(angles[0]))*std::cos(angles[1]),-std::sin(static_cast<double>(angles[1]))};
 double norm=std::sqrt(static_cast<double>(direction[0])*direction[0]+static_cast<double>(direction[1])*direction[1]+static_cast<double>(direction[2])*direction[2]);
 // 100 m independent endpoint comparison. This detects yaw/pitch/sign swaps.
 for(int i=0;i<3;i++){double error=std::fabs(actual[i]-direction[i]/norm)*100;worst=(std::max)(worst,error);if(error>.00006)return false;}
 return true;
}
int wmain(int argc,wchar_t** argv){
 unsigned count=0;
 for(float heading:{-3.14159265f,-1.6f,-.1f,0.f,.5f,1.5f,3.f,6.2f})for(float pitch:{-1.5707963f,-1.5f,-.6f,0.f,.8f,1.5f,1.5707963f}){
  float direction[3]={std::sin(heading)*std::cos(pitch),std::cos(heading)*std::cos(pitch),-std::sin(pitch)};
  CHECK(checkRay(direction));++count;
  float tracked[3]={37256.852f,-53877.438f,116.015f};
  for(float nativeOffset:{-100.f,-20.f,0.f,70.f}){
   float native[3]={tracked[0]+nativeOffset,tracked[1]+50,tracked[2]-10},origin[3],angles[2];
   CHECK(TrackedShotRay(native,tracked,direction,origin,angles));CHECK(!memcmp(origin,tracked,sizeof(origin)));
   // Reconstruct endpoint after the common spawn path writes the projectile
   // angles. Neither native muzzle placement nor native angles are inputs.
   float expected[2];CHECK(StraightShotAngles(direction,expected));CHECK(!memcmp(angles,expected,sizeof(angles)));
  }
 }
 float native[3]={10,20,30},tracked[3]={12,24,32},direction[3]={0,1,0},origin[3]={7,8,9},angles[2]={11,12};
 for(float bad:{NAN,INFINITY,0.f,2.f}){
  direction[1]=bad;CHECK(!TrackedShotRay(native,tracked,direction,origin,angles));
  CHECK(origin[0]==7&&origin[1]==8&&origin[2]==9&&angles[0]==11&&angles[1]==12);
 }
 direction[1]=1;tracked[0]=500;CHECK(!TrackedShotRay(native,tracked,direction,origin,angles));CHECK(origin[0]==7&&angles[0]==11);
 unsigned captured=0;
 if(argc==2){std::ifstream log(argv[1]);CHECK(log.good());std::string line;
  while(std::getline(log,line)){
   auto at=line.find("visualForward=");if(at==std::string::npos)continue;
   float v[3];if(sscanf_s(line.c_str()+at,"visualForward=%f,%f,%f",v,v+1,v+2)!=3)continue;
   CHECK(checkRay(v));++captured;
  }CHECK(captured>0);
 }
 printf("PASS controller ray: %u headings/pitches (including vertical), four native origins each, atomic invalid rejection, %u captured shot axes; worst endpoint error %.9g m at 100 m. Native auto-aim/spread is not retained.\n",count,captured,worst);return 0;
}
