#define NOMINMAX
#include <windows.h>
#include "head-math.h"
#include "frame-link.h"
#include "stereo-reprojection.h"
#include <vector>
#include <cstdio>
int main(){
 {
  EyeImageMeta held[2];
  if(HeldFramePairReady(held,1000))return 70;
  for(unsigned i=0;i<2;i++){held[i].valid=1;held[i].eye=i;held[i].generation=3;held[i].timestamp=1000+i*15;}
  if(!FramePairReady(held,1040)||!HeldFramePairReady(held,1400)||FramePairReady(held,1400))return 71;
  if(HeldFramePairReady(held,2000)||HeldFramePairReady(held,999))return 72;
  held[1].generation=4;if(HeldFramePairReady(held,1100))return 73;
  held[1].generation=3;held[1].valid=2;if(HeldFramePairReady(held,1100))return 74;
  puts("PASS: coherent pair held across a 400ms delay; expires at 1s; invalid/mixed frames rejected.");
 }
 float source[4]{0,0,0,1},target[4]{0,std::sin(.3f),0,std::cos(.3f)},q[4],back[4],product[4];
 if(!ReprojectionRotation(source,target,q)||std::fabs(q[1]-target[1])>1e-6f)return 40;
 if(!ReprojectionRotation(target,source,back))return 41;
 QuatMultiply(q,back,product);if(std::fabs(product[3]-1)>1e-6f)return 42;
 if(!ReprojectionRotation(target,target,q)||std::fabs(q[1])>1e-6f||std::fabs(q[3]-1)>1e-6f)return 43;
 float opposite[4];for(int i=0;i<4;i++)opposite[i]=-target[i];
 if(!ReprojectionRotation(target,opposite,q)||std::fabs(std::fabs(q[3])-1)>1e-6f)return 44;
 float bad[4]{};if(ReprojectionRotation(bad,target,q))return 45;
 float angles[4]{-.7f,.9f,.8f,-.6f},tangents[4];
 if(!ReprojectionFov(angles,tangents)||std::fabs(tangents[0]-std::tan(-.7f))>1e-6f)return 46;
 angles[1]=angles[0];if(ReprojectionFov(angles,tangents))return 47;
 puts("PASS: per-eye reprojection identity, yaw, inverse, quaternion sign, invalid pose and asymmetric FOV.");

 float p[16]{};p[0]=1.3f;p[5]=1.7f;p[10]=1.0001f;p[11]=1;p[14]=-5;
 float m[16]{};m[0]=p[0];m[5]=p[5];m[10]=p[10];m[11]=p[10]*100-5;m[14]=1;m[15]=100;
 CameraMotion left;left.translation[0]=-2.24f;left.eyeProjection=true;left.fov[0]=-0.7f;left.fov[1]=0.9f;left.fov[2]=0.8f;left.fov[3]=-0.8f;
 CameraMotion right=left;right.translation[0]=2.24f;float l[16],r[16];
 if(!TransformCamera(p,m,left,l)||!TransformCamera(p,m,right,r))return 1;
 double scale=2/(std::tan(0.9)-std::tan(-0.7));
 if(std::fabs((l[3]-r[3])-4.48*scale)>0.001)return 2;
 double offset=-(std::tan(0.9)+std::tan(-0.7))/(std::tan(0.9)-std::tan(-0.7));
 if(std::fabs((l[3]+r[3])/200-offset)>0.0001)return 3;
 SharedPose reference;auto view=EffectiveView(reference,left);
 if(std::fabs(view.position[0]+0.032f)>0.0001||view.fov[1]!=0.9f)return 4;
 FrameLink writer,reader;if(!writer.writer()){puts("Close active game before transport tests");return 5;}
 std::vector<unsigned char> a(EyeBytes,0x2a),b(EyeBytes,0x7b),out(EyeBytes);
 EyeImageMeta meta;meta.generation=42;meta.sequence=1;meta.view=view;
 if(!writer.publish(0,meta,a.data()))return 6;meta.sequence=2;
 if(!writer.publish(1,meta,b.data())||!reader.reader())return 7;
 EyeImageMeta received;
 if(!reader.read(0,received,out.data())||received.eye!=0||received.generation!=42||out!=a)return 8;
 if(!reader.read(1,received,out.data())||received.eye!=1||received.sequence!=2||out!=b)return 9;
 EyeImageMeta same=received;
 std::fill(out.begin(),out.end(),static_cast<unsigned char>(0x91));
 if(reader.read(1,received,out.data(),&same))return 13;
 if(!std::all_of(out.begin(),out.end(),[](unsigned char v){return v==0x91;}))return 14;
 unsigned pitch=EyeWidth*4+32;std::vector<unsigned char> padded(static_cast<size_t>(pitch)*EyeHeight,0x99);
 for(unsigned y=0;y<EyeHeight;y++)memcpy(padded.data()+static_cast<size_t>(y)*pitch,a.data()+y*EyeWidth*4,EyeWidth*4);
 meta.sequence=3;if(!writer.publish(1,meta,padded.data(),pitch)||!reader.read(1,received,out.data(),&same)||out!=a)return 15;
 if(writer.publish(1,meta,padded.data(),EyeWidth*4-1))return 16;
 same=received;meta.generation++;if(!writer.publish(1,meta,b.data())||!reader.read(1,received,out.data(),&same)||out!=b)return 17;
 puts("PASS: duplicate frames skip pixel copy; pitched surfaces preserve rows; new generation delivered.");
 if(reader.readFrame(1,received,out.data(),&received)!=FrameRead::Unchanged)return 18;
 EyeImageMeta pair[2];pair[0].valid=pair[1].valid=1;pair[0].eye=0;pair[1].eye=1;
 pair[0].timestamp=pair[1].timestamp=1000;
 if(!FramePairReady(pair,1050))return 19;
 pair[1].valid=2;if(FramePairReady(pair,1050))return 20;
 pair[0].valid=2;if(!FramePairReady(pair,1050))return 21;
 pair[1].generation=1;if(FramePairReady(pair,1050))return 22;pair[1].generation=0;
 pair[1].timestamp=900;if(FramePairReady(pair,1050))return 23;pair[1].timestamp=1000;
 if(FramePairReady(pair,999)||FramePairReady(pair,1300))return 24;
 pair[0].valid=0;if(FramePairReady(pair,1050))return 25;
 puts("PASS: coherent menu/world pairs, generation, eye age and explicit invalidation states.");
 writer.invalidate();if(reader.read(0,received,out.data())||reader.read(1,received,out.data()))return 10;
 if(reader.readFrame(0,received,out.data())!=FrameRead::Invalid)return 26;
 if(writer.publish(2,meta,a.data()))return 11;
 writer.publish(0,meta,a.data());Sleep(320);if(reader.read(0,received,out.data()))return 12;
 puts("PASS: independent eye disparity, asymmetric FOV, effective source pose, two BGRA image payloads, invalidation, index bounds and stale image rejection.");return 0;
}
