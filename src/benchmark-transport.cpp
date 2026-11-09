#define NOMINMAX
#include <windows.h>
#include "frame-link.h"
#include <vector>
#include <cstdio>
static double nowMs(){LARGE_INTEGER q,f;QueryPerformanceCounter(&q);QueryPerformanceFrequency(&f);return 1000.0*q.QuadPart/f.QuadPart;}
int main(){
 FrameLink writer,reader;if(!writer.writer()||!reader.reader()){puts("Close active game before benchmarking.");return 1;}
 std::vector<unsigned char> source(EyeBytes,0x3b),target(EyeBytes);
 EyeImageMeta sent,received;sent.generation=867;
 double publish=0,read=0,duplicate=0;const unsigned count=240;
 for(unsigned i=0;i<count+20;i++){
  sent.sequence=i+1;double start=nowMs();
  if(!writer.publish(0,sent,source.data()))return 2;
  double a=nowMs();if(!reader.read(0,received,target.data()))return 3;
  double b=nowMs();if(reader.readFrame(0,received,target.data(),&received)!=FrameRead::Unchanged)return 4;
  double c=nowMs();if(i>=20){publish+=a-start;read+=b-a;duplicate+=c-b;}
 }
 if(target!=source)return 5;
 printf("CPU_TRANSPORT size=%ux%u samples=%u publishMs=%.6f fullReadMs=%.6f duplicateReadMs=%.6f\n",EyeWidth,EyeHeight,count,publish/count,read/count,duplicate/count);
 puts("Local same-process shared-memory benchmark; excludes rendering, GPU readback/upload, interprocess contention and headset latency. Not a game FPS measurement.");
 writer.invalidate();return 0;
}
