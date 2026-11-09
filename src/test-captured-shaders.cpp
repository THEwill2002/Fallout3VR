#define NOMINMAX
#include <windows.h>
#include "draw-camera.h"
#include "shader-inventory.h"
#include <cstdio>
int wmain(int argc,wchar_t** argv){
 if(argc!=2)return 1;
 std::wstring root=std::wstring(argv[1])+L"\\";WIN32_FIND_DATAW entry{};
 HANDLE find=FindFirstFileW((root+L"Fallout3VR-state-*.bin").c_str(),&entry);if(find==INVALID_HANDLE_VALUE)return 2;
 unsigned checked=0,rejected=0,planeChecks=0,unknown=0,special=0,discovered=0;
 do{
  FILE* file=nullptr;if(_wfopen_s(&file,(root+entry.cFileName).c_str(),L"rb")){FindClose(find);return 3;}
  ShaderStateSample state;size_t n=fread(&state,1,sizeof(state),file);fclose(file);if(n!=sizeof(state)||state.magic!=0x35565246){FindClose(find);return 4;}
  bool mainSize=(state.targetWidth==1440&&state.targetHeight==1080)||(state.targetWidth==2048&&state.targetHeight==1536)||(state.targetWidth==2880&&state.targetHeight==2160);
  if(!mainSize||std::fabs(state.projection[11]-1)>0.00001f)continue;
  wchar_t shaderName[128];swprintf_s(shaderName,L"Fallout3VR-shader-%08lx.bin",state.shaderHash);
  FILE* shader=nullptr;if(_wfopen_s(&shader,(root+shaderName).c_str(),L"rb")){FindClose(find);return 5;}
  fseek(shader,0,SEEK_END);long bytes=ftell(shader);rewind(shader);
  if(bytes<=0||bytes>=65536){fclose(shader);FindClose(find);return 5;}
  std::vector<unsigned char> code(bytes);size_t read=fread(code.data(),1,code.size(),shader);fclose(shader);
  if(read!=code.size()){FindClose(find);return 5;}
  int reg=IdentifyShaderProfile(code.data(),static_cast<UINT>(code.size()));
  if(reg<0){printf("UNKNOWN shader=%08lx sample=%lu\n",state.shaderHash,state.index);++unknown;continue;}
  if(reg==256||reg==258){++special;continue;} // Sky/HUD have their own transform tests.
  if(reg==257)reg=0;
  if(reg+4>static_cast<int>(state.constantCount)){FindClose(find);return 5;}
  if(ProfileRegister(state.shaderHash)<0)++discovered;
  float* input=&state.constants[reg][0];float original[16];memcpy(original,input,sizeof(original));
  CameraMotion motion;motion.translation[0]=0;float output[16];
  DWORD clipMask=0;float planes[6][4]{};bool planesRead[6]{};
  wchar_t drawName[128];swprintf_s(drawName,L"Fallout3VR-draw-%lu-%lu.txt",state.capture,state.index);
  FILE* draw=nullptr;if(!_wfopen_s(&draw,(root+drawName).c_str(),L"r")){
   char line[1024];while(fgets(line,sizeof(line),draw)){unsigned rs=0,hr=0,value=0,index=0;float x,y,z,w;
    if(sscanf_s(line,"renderState=%u hr=%x value=%u",&rs,&hr,&value)==3&&rs==152&&hr==0)clipMask=value;
    if(sscanf_s(line,"clipPlane=%u hr=%x value=%f,%f,%f,%f",&index,&hr,&x,&y,&z,&w)==6&&index<6&&hr==0){planes[index][0]=x;planes[index][1]=y;planes[index][2]=z;planes[index][3]=w;planesRead[index]=true;}
   }fclose(draw);
  }
  bool ok=TransformCamera(state.projection,input,motion,output);
  if(ok)for(int i=0;i<16;i++)if(std::fabs(output[i]-input[i])>0.002f+std::fabs(input[i])*0.00001f)ok=false;
  for(float angle:{-1.5f,-0.6f,0.6f,1.5f}){
   motion.rotation[0]=std::sin(angle/2);motion.rotation[3]=std::cos(angle/2);
   motion.translation[1]=angle>0?-70.f:0.f;
   const double* clipMap=nullptr;
   ok=TransformCamera(state.projection,input,motion,output,&clipMap)&&ok;
   for(float v:output)if(!std::isfinite(v))ok=false;
   for(unsigned plane=0;plane<6;plane++)if((clipMask&(1u<<plane))&&planesRead[plane]){
    float converted[4];if(!clipMap||!VRClipPlaneScope::mapped(clipMap,planes[plane],converted)){ok=false;continue;}
    for(float x:{-10.f,0.f,10.f}){float point[4]={x,2,30,1};double a=0,b=0;
     for(int r=0;r<4;r++)for(int c=0;c<4;c++){a+=static_cast<double>(planes[plane][r])*input[r*4+c]*point[c];b+=static_cast<double>(converted[r])*output[r*4+c]*point[c];}
     if(std::fabs(a-b)>.05+.0001*std::fabs(a))ok=false;
    }++planeChecks;
   }
  }
  if(memcmp(original,input,sizeof(original)))ok=false;
  ++checked;if(!ok){++rejected;printf("REJECT shader=%08lx sample=%lu\n",state.shaderHash,state.index);}
 }while(FindNextFileW(find,&entry));FindClose(find);
 printf("CAPTURE_REPLAY tested=%u rejected=%u (identity and head pitch both directions; CPU matrices, not GPU image validation)\n",checked,rejected);
 printf("CLIP_PLANE_REPLAY checks=%u\n",planeChecks);
 printf("PROFILE_COVERAGE discovered=%u unknown=%u special=%u (all main perspective states inspected)\n",discovered,unknown,special);
 return checked&&!rejected?0:6;
}
