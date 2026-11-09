#define NOMINMAX
#include <windows.h>
#include "head-math.h"
#include "left-calibration.h"
#include "two-hand.h"
#include "controller-button.h"
#include "swing-detector.h"
#include "menu-wheel.h"
#include "trigger-fire.h"
#include "shot-origin.h"
#include "left-hand.h"
#include <limits>
#include <cstdio>
int main(){
 {
  alignas(void*) unsigned char node[0xa0]{};
  const char* name="ProjectileNode";memcpy(node+8,&name,sizeof(name));
  float origin[3]={1000,2030,-500},muzzle[3]={1008,2030,-500},out[3]{};
  memcpy(node+0x8c,muzzle,sizeof(muzzle));
  if(!ReadEmissionNode(node,origin,out)||memcmp(out,muzzle,sizeof(out)))return 180;
  float camera[3]={1000,2000,-500},r[9]={0,-1,0,1,0,0,0,0,1},delta[3]={35,0,0};
  if(!TransformShotOrigin(out,camera,r,delta,out)||std::fabs(out[0]-1005)>.001f||std::fabs(out[1]-2008)>.001f||out[2]!=-500)return 181;
  name="Bip01 R Hand";memcpy(node+8,&name,sizeof(name));
  if(ReadEmissionNode(node,origin,out))return 182;
  name="ProjectileNode";memcpy(node+8,&name,sizeof(name));muzzle[0]+=200;memcpy(node+0x8c,muzzle,sizeof(muzzle));
  if(ReadEmissionNode(node,origin,out))return 183;
  muzzle[0]=NAN;memcpy(node+0x8c,muzzle,sizeof(muzzle));
  if(ReadEmissionNode(node,origin,out)||ReadEmissionNode(nullptr,origin,out)||ReadEmissionNode(reinterpret_cast<void*>(1),origin,out))return 184;
  puts("PASS: named muzzle transformed without lateral spawn offset; other nodes, distant/nonfinite and inaccessible pointers rejected.");
 }
 {
  LeftHandMesh mesh;mesh.weights[0][3]=1;
  float bones[216]{},matrix[16]{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
  float projection[16]{1,0,0,0,0,1,0,0,0,0,1,1,0,0,0,0},point[3]{};
  bones[3]=2;bones[7]=3;bones[11]=4;
  bones[192]=std::numeric_limits<float>::quiet_NaN();
  if(!mesh.centre(bones,matrix,projection,point)||point[0]!=2||point[1]!=3)return 170;
  bones[3]=std::numeric_limits<float>::quiet_NaN();
  if(mesh.centre(bones,matrix,projection,point))return 171;
  puts("PASS: unused invalid skin registers ignored; active invalid registers rejected.");
 }
 {
  LeftCalibration defaults;defaults.modelDefault();
  if(!LeftCalibration::valid(defaults.correction))return 157;
  if(std::fabs(defaults.correction[0]-.1992257f)>.00001f)return 158;
 }
 {
  const float pitch=.55f,c=std::cos(pitch),s=std::sin(pitch);
  float view[16]={1,0,0,0,0,-s,c,0,0,c,s,0,-10,20*s-30*c,-20*c-30*s,1},level[16];
  if(!LevelGameView(view,level))return 153;
  float expected[16]={1,0,0,0,0,0,1,0,0,1,0,0,-10,-30,-20,1};
  for(int i=0;i<16;i++)if(std::fabs(level[i]-expected[i])>.0001f)return 154;
  float again[16];if(!LevelGameView(level,again))return 155;
  for(int i=0;i<16;i++)if(std::fabs(level[i]-again[i])>.0001f)return 156;
  puts("PASS: saved game pitch removed, Z-up horizon and camera position retained; recenter idempotent.");
 }
 {
  SharedPose startup,reference;startup.position[0]=1.25f;
  float yaw[4]={0,std::sin(.6f),0,std::cos(.6f)};
  float pitch[4]={std::sin(.3f),0,0,std::cos(.3f)};
  float roll[4]={0,0,std::sin(-.2f),std::cos(-.2f)},temp[4];
  QuatMultiply(yaw,pitch,temp);QuatMultiply(temp,roll,startup.orientation);
  if(!LevelHeadReference(startup,reference)||reference.position[0]!=1.25f)return 150;
  for(int i=0;i<4;i++)if(std::fabs(reference.orientation[i]-yaw[i])>.0001f)return 151;
  startup.orientation[0]=std::sin(3.14159265f/4);startup.orientation[1]=startup.orientation[2]=0;startup.orientation[3]=std::cos(3.14159265f/4);
  if(LevelHeadReference(startup,reference))return 152;
  puts("PASS: startup/recenter keeps heading and position without tilted head basis; vertical heading waits.");
 }
 {
  EyeProjectionCache cache;double out[4];
  for(int i=0;i<100;i++){
   float fov[4]={i%2?-0.79f:-0.82f,0.8f,0.81f,-0.8f};
   if(i==50)fov[1]=0.9f; // Runtime FOV update must not reuse stale terms.
   if(!cache.get(fov,out))return 80;
   double l=std::tan(fov[0]),r=std::tan(fov[1]),u=std::tan(fov[2]),d=std::tan(fov[3]);
   double expected[4]={2/(r-l),2/(u-d),-(r+l)/(r-l),-(u+d)/(u-d)};
   if(memcmp(out,expected,sizeof(out)))return 81;
  }
  float bad[4]={0,0,0,0};double saved[4];memcpy(saved,out,sizeof(saved));
  if(cache.get(bad,out)||memcmp(saved,out,sizeof(out)))return 82;
  bad[0]=NAN;if(cache.get(bad,out)||memcmp(saved,out,sizeof(out)))return 83;
  puts("PASS: alternating-eye projection cache, runtime FOV changes, degenerate/NaN rejection, exact reference results.");
 }
 float anchor[3]{},hand[3]={0.1f,0.2f,-0.3f},q[4]={0,0,0,1},offset[3];
 if(!HandDisplacement(anchor,hand,q,offset)||std::fabs(offset[0]-7)>0.001||std::fabs(offset[1]-14)>0.001||std::fabs(offset[2]-21)>0.001)return 17;
 hand[0]=10;if(HandDisplacement(anchor,hand,q,offset))return 18;
 float front[3]={0.25f,-0.3f,-0.5f},behind[3]={-0.25f,-0.3f,0.5f};
 if(!HandDisplacement(front,behind,q,offset)||std::fabs(offset[0]+35)>0.001f||std::fabs(offset[2]+70)>0.001f)return 28;
 q[3]=0;if(HandDisplacement(anchor,hand,q,offset))return 19;
 puts("PASS: hand displacement XYZ mapping, full half-turn around body and implausible jump rejection.");
 SharedPose ref,pose;ref.valid=pose.valid=1;
 pose.position[0]=0.1f;pose.position[1]=-0.1f;pose.position[2]=-0.1f;
 auto motion=RelativeHead(ref,pose);
 if(std::fabs(motion.translation[0]-7)>0.0001f||std::fabs(motion.translation[1]+7)>0.0001f||std::fabs(motion.translation[2]-7)>0.0001f)return 1;
 pose.position[0]=10;if(std::fabs(RelativeHead(ref,pose).translation[0]-140)>0.0001f)return 2;
 pose=ref;pose.orientation[1]=std::sin(0.4f);pose.orientation[3]=std::cos(0.4f);
 motion=RelativeHead(ref,pose);if(std::fabs(2*std::acos(motion.rotation[3])-0.8f)>0.0001f)return 3;
 for(int axis=0;axis<3;axis++){
  pose=ref;pose.orientation[axis]=std::sin(0.8f);pose.orientation[3]=std::cos(0.8f);
  auto wide=RelativeHead(ref,pose);if(std::fabs(2*std::acos(wide.rotation[3])-1.04719755f)>0.0001f)return 13;
  for(float& component:pose.orientation)component=-component;
  auto same=RelativeHead(ref,pose);for(int i=0;i<4;i++)if(std::fabs(same.rotation[i]-wide.rotation[i])>0.0001f)return 14;
 }
 puts("PASS: 45.8-degree turn preserved, 60-degree cap on three axes, quaternion sign equivalence.");
 for(int axis=0;axis<3;axis++)for(float angle:{1.57f,2.8f,3.14159f,4.0f,6.0f}){
  pose=ref;pose.orientation[axis]=std::sin(angle/2);pose.orientation[3]=std::cos(angle/2);
  auto free=RelativeHead(ref,pose,true);
  float sign=pose.orientation[3]<0?-1.0f:1.0f;
  if(std::fabs(free.rotation[axis]-pose.orientation[axis]*sign*(axis==2?1:-1))>0.00001f||std::fabs(free.rotation[3]-pose.orientation[3]*sign)>0.00001f)return 160;
 }
 puts("PASS: unrestricted physical head orientation beyond 60 degrees on all axes (quaternion rotation).");
 float p[16]{};p[0]=1.3f;p[5]=1.7f;p[10]=1.0001f;p[11]=1;p[14]=-5;
 float m[16]{};m[0]=p[0];m[5]=p[5];m[10]=p[10];m[11]=p[10]*100-5;m[14]=1;m[15]=100;
 float out[16];CameraMotion zero;zero.translation[0]=0;
 if(!TransformCamera(p,m,zero,out))return 4;
 for(unsigned i=0;i<16;i++)if(std::fabs(out[i]-m[i])>0.0001f)return 5;
 CameraMotion move;move.translation[0]=7;move.translation[1]=7;move.translation[2]=7;
 if(!TransformCamera(p,m,move,out)||std::fabs(out[3]+9.1f)>0.0001f||std::fabs(out[7]+11.9f)>0.0001f||std::fabs(out[15]-93)>0.0001f)return 6;
 CameraMotion turn=zero;turn.rotation[1]=std::sin(0.05f);turn.rotation[3]=std::cos(0.05f);
 if(!TransformCamera(p,m,turn,out)||std::fabs(out[3]+130*std::sin(0.1f))>0.001f||std::fabs(out[15]-100*std::cos(0.1f))>0.001f)return 7;
 float rotated[16];memcpy(rotated,out,sizeof(rotated));
 CameraMotion cancel=zero;cancel.independentAim=true;
 cancel.cameraRebase[0]=cancel.cameraRebase[8]=std::cos(0.1f);cancel.cameraRebase[2]=std::sin(0.1f);cancel.cameraRebase[6]=-std::sin(0.1f);
 if(!TransformCamera(p,rotated,cancel,out))return 15;
 for(int i=0;i<16;i++)if(std::fabs(out[i]-m[i])>0.002f)return 16;
 puts("PASS: measured camera basis cancellation restores projected world geometry.");
  cancel.handPivot[0]=7;cancel.handPivot[1]=-14;cancel.handPivot[2]=21;
 cancel.handOffset[0]=2;cancel.handOffset[1]=3;cancel.handOffset[2]=-4;
 float pivotOffset[3];HandRenderOffset(cancel,pivotOffset);
 for(int row=0;row<3;row++){
  float result=pivotOffset[row];for(int k=0;k<3;k++)result+=cancel.cameraRebase[row*3+k]*cancel.handPivot[k];
  if(std::fabs(result-cancel.handPivot[row]-cancel.handOffset[row])>0.0001f)return 20;
 }
 puts("PASS: grip pivot stays fixed under rotation with additive displacement.");
  float rollQ[4]={0,0,1,0},roll=0;
 if(!ControllerRoll(rollQ,roll)||std::fabs(std::fabs(roll)-3.14159265f)>0.0001f)return 21;
 CameraMotion rollMotion=zero;rollMotion.independentAim=true;rollMotion.handRoll=roll;
 rollMotion.handPivot[0]=7;rollMotion.handPivot[1]=-14;rollMotion.handPivot[2]=21;
 auto flipped=FirstPersonMotion(rollMotion);
 if(std::fabs(flipped.cameraRebase[0]+1)>0.0001f||std::fabs(flipped.cameraRebase[4]+1)>0.0001f||flipped.cameraRebase[8]!=1)return 22;
 HandRenderOffset(flipped,pivotOffset);
 for(int row=0;row<3;row++){
  float result=pivotOffset[row];for(int k=0;k<3;k++)result+=flipped.cameraRebase[row*3+k]*flipped.handPivot[k];
  if(std::fabs(result-flipped.handPivot[row])>0.0001f)return 23;
 }
 if(rollMotion.cameraRebase[0]!=1)return 24;
 rollQ[0]=std::sin(0.785398163f);rollQ[1]=rollQ[2]=0;rollQ[3]=std::cos(0.785398163f);
 roll=0.7f;if(ControllerRoll(rollQ,roll)||roll!=0.7f)return 25;
 rollQ[3]=10;if(ControllerRoll(rollQ,roll))return 26;
 puts("PASS: 180-degree weapon roll, invariant grip/forward axis, unchanged world matrix, vertical/invalid hold.");
 roll=0;
 for(int degree=70;degree<=110;degree++){
  float angle=degree*3.14159265359f/180;
  float pitchQ[4]={std::sin(angle/2),0,0,std::cos(angle/2)};
  ControllerRoll(pitchQ,roll,true);
  if(std::fabs(roll)>0.001f)return 27;
 }
 roll=0;
 for(int degree=0;degree<=360;degree++){
  float angle=degree*3.14159265359f/180;
  float twistQ[4]={0,0,std::sin(angle/2),std::cos(angle/2)};
  if(!ControllerRoll(twistQ,roll,true)||std::fabs(roll-angle)>0.001f)return 28;
 }
 puts("PASS: no roll flip across vertical pitch, intentional continuous 360-degree roll preserved.");
 float identityQ[4]={0,0,0,1},matrix[9],previous[9]{};
 for(int degree=-180;degree<=180;degree++){
  float angle=degree*3.14159265359f/180;
  float currentQ[4]={std::sin(angle/2),0,0,std::cos(angle/2)};
  if(!HandOrientation(identityQ,currentQ,identityQ,matrix))return 29;
  if(std::fabs(matrix[5]-std::sin(angle))>0.0001f||std::fabs(matrix[8]-std::cos(angle))>0.0001f)return 30;
  if(degree>-180)for(int i=0;i<9;i++)if(std::fabs(matrix[i]-previous[i])>0.018f)return 31;
  memcpy(previous,matrix,sizeof(matrix));
  for(float& v:currentQ)v=-v;
  if(!HandOrientation(identityQ,currentQ,identityQ,matrix))return 32;
  for(int i=0;i<9;i++)if(std::fabs(matrix[i]-previous[i])>0.0001f)return 33;
 }
 CameraMotion direct=cancel;direct.directHand=true;memcpy(direct.handMatrix,matrix,sizeof(matrix));
 auto applied=FirstPersonMotion(direct);
 for(int i=0;i<9;i++)if(applied.cameraRebase[i]!=matrix[i])return 34;
 puts("PASS: direct quaternion pitch -180..180 continuous through both poles; quaternion sign and engine camera independence.");
 // Verify anatomical axes, then rotate the entire tracking reference: the
 // palm must remain unchanged relative to the head (including at 180 degrees).
 const float palmExpected[9]={0,0,-1,0,1,0,1,0,0};float palm[9];
 if(!LeftPalmOrientation(identityQ,identityQ,palm))return 40;
 for(int i=0;i<9;i++)if(std::fabs(palm[i]-palmExpected[i])>0.0001f)return 41;
 for(int axis=0;axis<3;axis++)for(int degree=-180;degree<=180;degree++){
  float angle=degree*3.14159265f/180,palmQ[4]={0,0,0,std::cos(angle/2)};palmQ[axis]=std::sin(angle/2);
  if(!LeftPalmOrientation(palmQ,palmQ,palm))return 42;
  for(int i=0;i<9;i++)if(std::fabs(palm[i]-palmExpected[i])>0.0001f)return 43;
  if(!LeftPalmOrientation(palmQ,identityQ,palm))return 44;
  // Independently rotate the expected anatomical vectors in OpenXR space.
  for(int col=0;col<3;col++){
   float v[4]={palmExpected[col],palmExpected[3+col],-palmExpected[6+col],0};
   float inverse[4]={-palmQ[0],-palmQ[1],-palmQ[2],palmQ[3]},tmp[4],palmRotated[4];
   QuatMultiply(palmQ,v,tmp);QuatMultiply(tmp,inverse,palmRotated);
   for(int row=0;row<3;row++)if(std::fabs(palm[row*3+col]-palmRotated[row]*(row==2?-1.f:1.f))>0.0001f)return 45;
  }
 }
 float badGrip[4]={0,0,0,0};if(LeftPalmOrientation(badGrip,identityQ,palm))return 46;
 puts("PASS: left palm thumb/finger axes, XYZ rotations through 180 degrees, reference invariance, invalid grip rejection.");
 LeftCalibration calibration;
 float natural[9]={0,0,1,0,1,0,-1,0,0},desiredPalm[9]={1,0,0,0,0,-1,0,1,0};
 if(calibration.sample(natural,1)!=1||calibration.sample(desiredPalm,1)!=2)return 47;
 float corrected[9];memcpy(corrected,natural,sizeof(corrected));calibration.apply(corrected);
 for(int i=0;i<9;i++)if(std::fabs(corrected[i]-desiredPalm[i])>.0001f)return 48;
 if(calibration.sample(natural,1)!=1||calibration.sample(desiredPalm,2)!=1)return 49;
 float invalidMatrix[9]{};if(calibration.sample(invalidMatrix,2)!=0)return 50;
 wchar_t tempDir[MAX_PATH],tempFile[MAX_PATH];if(!GetTempPathW(MAX_PATH,tempDir)||!GetTempFileNameW(tempDir,L"flc",0,tempFile))return 51;
 bool saved=calibration.save(tempFile);LeftCalibration loaded;bool loadedOk=loaded.load(tempFile);DeleteFileW(tempFile);
 if(!saved||!loadedOk)return 52;
 for(int i=0;i<9;i++)if(loaded.correction[i]!=calibration.correction[i])return 53;
 puts("PASS: two-pose calibration matches target, recenter restarts pairing, invalid rotations rejected, persistence round trip.");
 // Absolute anchoring must not depend on where Ctrl+J was pressed or on a
 // preceding menu. Move the controller and change the native animation pivot.
 for(float nativeX:{3.f,9.f})for(float gripX:{-.2f,.4f}){
  float origin[3]{},gripPosition[3]={gripX,-.3f,-.5f},native[3]={nativeX,-12,27};CameraMotion absolute;
  absolute.directHand=true;absolute.independentAim=true;
  absolute.handMatrix[0]=0;absolute.handMatrix[2]=1;absolute.handMatrix[6]=-1;absolute.handMatrix[8]=0;
  memcpy(absolute.handPivot,native,sizeof(native));
  if(!AbsoluteHandOffset(origin,gripPosition,identityQ,native,absolute.handOffset))return 54;
  auto render=FirstPersonMotion(absolute);float absoluteOffset[3];HandRenderOffset(render,absoluteOffset);
  for(int r=0;r<3;r++){float actual=absoluteOffset[r];for(int k=0;k<3;k++)actual+=render.cameraRebase[r*3+k]*native[k];if(std::fabs(actual-gripPosition[r]*70*(r==2?-1:1))>.0001f)return 55;}
 }
 puts("PASS: absolute right palm aligns with current grip independently of previous activation and native animation pivot.");
 {
  TwoHandGrip grab;float right[3]{},left[3]={0,0,25},support[3]={0,0,25},rotation[9]={1,0,0,0,1,0,0,0,1};
  if(!grab.update(true,true,1,right,left,support,rotation))return 56;
  left[0]=15;left[2]=20;if(!grab.update(true,true,1,right,left,support,rotation))return 57;
  if(std::fabs(rotation[2]-.6f)>.0001f||std::fabs(rotation[8]-.8f)>.0001f||!LeftCalibration::valid(rotation))return 58;
  if(grab.update(false,true,1,right,left,support,rotation)||grab.update(true,true,1,right,left,support,rotation))return 59;
  grab.update(true,false,1,right,left,support,rotation);
  left[0]=100;if(grab.update(true,true,1,right,left,support,rotation))return 60;
  grab.update(true,false,1,right,left,support,rotation);left[0]=15;
  if(!grab.update(true,true,1,right,left,support,rotation)||grab.update(true,true,2,right,left,support,rotation))return 61;
  puts("PASS: two-hand proximity, steering, proper rotation, release, context loss and weapon-change rejection.");
 }
 {
  // Walking one metre with the hand held at a fixed body-relative position
  // must not change the rendered separation (old 20 cm clamp failed this).
  SharedPose reference{},head;reference.orientation[3]=1;head=reference;
  float grip[3]={.2f,-.3f,-.5f},position[3];
  for(float step:{0.f,.3f,.8f,1.f}){
   head.position[0]=step;grip[0]=step+.2f;auto walking=RelativeHead(reference,head,true);
   if(!HandDisplacement(reference.position,grip,reference.orientation,position)||std::fabs(position[0]-walking.translation[0]-14)>.001f)return 90;
  }
  float view[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1},origin[3],direction[3];CameraMotion gaze;gaze.translation[0]=70;gaze.translation[1]=gaze.translation[2]=0;
  gaze.rotation[1]=std::sin(.785398163f);gaze.rotation[3]=std::cos(.785398163f);
  gaze.eyeOffset[0]=2;gaze.translation[2]=-2;
  if(!GazeRay(view,view,gaze,origin,direction)||std::fabs(origin[0]-70)>.001f||std::fabs(origin[2])>.001f||std::fabs(direction[0]-1)>.001f)return 91;
  gaze.rotation[0]=NAN;if(GazeRay(view,view,gaze,origin,direction))return 92;
  LeftCalibration right;if(!right.load(L"work/Fallout3VR-right-calibration.bin"))return 93;
  float first[9]={.866609f,-.419860f,.269641f,.412497f,.906858f,.086340f,-.280777f,.036403f,.959082f};
  float second[9]={.965835f,.001674f,.259152f,.000780f,.999956f,-.009365f,-.259157f,.009247f,.965791f};right.apply(first);
  for(int i=0;i<9;i++)if(std::fabs(first[i]-second[i])>.00001f)return 94;
  puts("PASS: room-scale hand/head consistency beyond 20 cm, centre-eye gaze at 90 degrees, invalid gaze and captured right calibration.");
 }
 {
  float camera[3]={-5500,-9000,12000},origin[3]={-5500,-8970,12000},r[9]={0,-1,0,1,0,0,0,0,1},shotShift[3]={35,0,0},shotResult[3];
  if(!TransformShotOrigin(origin,camera,r,shotShift,shotResult)||std::fabs(shotResult[0]+5495)>.001f||shotResult[1]!=-9000||shotResult[2]!=12000)return 95;
  for(int i=0;i<3;i++){origin[i]+=1000;camera[i]+=1000;}
  float moved[3];if(!TransformShotOrigin(origin,camera,r,shotShift,moved))return 96;
  for(int i=0;i<3;i++)if(std::fabs(moved[i]-shotResult[i]-1000)>.001f)return 97;
  puts("PASS: absolute engine shot origin, 90-degree turn plus physical displacement, translation invariance far from world origin.");
 }
 {
  float bindIdentity[4]={0,0,0,1},turned[4]={0,.70710678f,0,.70710678f},bound[9];
  if(!BoundHandOrientation(bindIdentity,turned,bindIdentity,turned,bound))return 98;
  for(int i=0;i<9;i++)if(std::fabs(bound[i]-(i%4==0?1.f:0.f))>.00001f)return 99;
  RecenterGesture gesture;
  if(gesture.update(true,true,100)||gesture.update(true,true,1200))return 100;
  gesture.update(true,false,1300);
  if(gesture.update(true,true,1400)||gesture.update(true,true,2399)||!gesture.update(true,true,2400)||gesture.update(true,true,3500))return 101;
  gesture.update(false,false,3600);if(gesture.update(true,true,4700))return 102;
  puts("PASS: right model bind survives 90-degree recenter; dual-grip one-second hold, one-shot and reconnect guards.");
 }
 {
  SwingDetector swing;float position[3]{};
  for(ULONGLONG t=100;t<=450;t+=50)if(swing.update(true,position,t))return 103;
  position[0]=.1f;if(swing.update(true,position,500))return 104;
  position[0]=.2f;if(!swing.update(true,position,550))return 105;
  swing.update(false,position,600);position[0]=.5f;
  if(swing.update(true,position,650))return 106;
  puts("PASS: diagnostic swing detection, rest-to-arm, one event per swing and reconnect suppression; no attack emitted.");
 }
 {
  float neutral[4]={0,0,0,1},ninety[4]={0,.70710678f,0,.70710678f},absolute[9];
  if(!HandOrientation(ninety,neutral,ninety,absolute)||std::fabs(absolute[2]-1)>.00001f)return 107;
  if(!HandOrientation(ninety,ninety,ninety,absolute))return 108;
  for(int i=0;i<9;i++)if(std::fabs(absolute[i]-(i%4==0?1.f:0.f))>.00001f)return 109;
  puts("PASS: absolute controller aim independent of startup hand pose and consistent with recentered head basis.");
 }
 {
  CameraMotion leftOnly;leftOnly.directHand=false;leftOnly.leftHandTracked=true;leftOnly.translation[0]=70;leftOnly.translation[1]=2;leftOnly.translation[2]=3;
  leftOnly.rotation[1]=.70710678f;leftOnly.rotation[3]=.70710678f;CameraMotion selected;TrackedLeftView(leftOnly,selected);
  if(!selected.independentAim||memcmp(selected.translation,leftOnly.translation,12)||memcmp(selected.rotation,leftOnly.rotation,16))return 110;
  TwoHandGrip approach;float gripRight[3]{},gripLeft[3]={25,0,25},gripNative[3]={0,0,25},gripMatrix[9]={1,0,0,0,1,0,0,0,1};
  if(approach.update(true,true,1,gripRight,gripLeft,gripNative,gripMatrix))return 111;
  gripLeft[0]=0;if(!approach.update(true,true,1,gripRight,gripLeft,gripNative,gripMatrix))return 112;
  if(approach.update(true,true,2,gripRight,gripLeft,gripNative,gripMatrix)||approach.update(true,true,2,gripRight,gripLeft,gripNative,gripMatrix))return 113;
  approach.update(true,false,2,gripRight,gripLeft,gripNative,gripMatrix);
  if(!approach.update(true,true,2,gripRight,gripLeft,gripNative,gripMatrix))return 114;
  puts("PASS: left-only view retains head pose; held grip attaches on approach, weapon change requires release.");
 }
 {
  ControllerButton pause;int downsPause=0,upsPause=0;auto sendPauseTest=[&](bool down){if(down)++downsPause;else ++upsPause;return true;};
  pause.update(true,false,1,sendPauseTest);pause.update(true,true,10,sendPauseTest);
  pause.update(true,true,80,sendPauseTest);pause.update(true,true,1000,sendPauseTest);
  if(downsPause!=1||upsPause!=1)return 115;
  pause.update(true,false,1010,sendPauseTest);pause.update(true,true,1020,sendPauseTest);pause.update(false,false,1030,sendPauseTest);
  if(downsPause!=2||upsPause!=2)return 116;
  SwingDetector filtered;float handTest[3]{};
  for(ULONGLONG t=100;t<=450;t+=50)filtered.update(true,handTest,t);
  handTest[0]=.1f;if(filtered.update(true,handTest,500)||filtered.update(true,handTest,550))return 117;
  handTest[0]=2;if(filtered.update(true,handTest,600))return 118;
  puts("PASS: pause pulse survives menu transition without retrigger, releases on context loss; isolated motion spike and teleport do not attack.");
 }
 {
  MenuWheel wheel;
  if(wheel.update(true,1,100))return 119;
  wheel.update(true,0,110);
  if(wheel.update(true,1,120)!=1||wheel.update(true,1,200)||wheel.update(true,1,300)!=1)return 120;
  if(wheel.update(true,-1,500))return 121;
  wheel.update(true,0,510);if(wheel.update(true,-1,520)!=-1)return 122;
  wheel.update(false,0,530);if(wheel.update(true,1,540))return 123;
  TriggerFire mouse;int down=0,up=0;auto emit=[&](bool pressed){if(pressed)++down;else ++up;return true;};
  mouse.update(true,0,emit);mouse.update(true,1,emit);mouse.update(false,0,emit);
  mouse.update(true,1,emit);if(down!=1||up!=1)return 124;
  mouse.update(true,0,emit);mouse.update(true,1,emit);mouse.update(false,0,emit);
  if(down!=2||up!=2)return 125;
  puts("PASS: map wheel rate, neutral rearming, direction change; held menu drag cannot become a world attack across context change.");
 }
 {
  float wristHand[3]{},head[3]{},wristQ[4]={0,0,0,1},probe[3];WeaponSwing wrist;
  if(!MeleeProbe(wristHand,head,wristQ,probe)||std::fabs(probe[2]+.35f)>.0001f)return 126;
  for(ULONGLONG t=100;t<=450;t+=50)if(wrist.update(true,1,probe,t))return 127;
  float angle=.3f;wristQ[0]=std::sin(angle/2);wristQ[3]=std::cos(angle/2);MeleeProbe(wristHand,head,wristQ,probe);
  if(wrist.update(true,1,probe,500)||wrist.update(true,1,probe,500))return 128;
  angle=.6f;wristQ[0]=std::sin(angle/2);wristQ[3]=std::cos(angle/2);MeleeProbe(wristHand,head,wristQ,probe);
  if(!wrist.update(true,1,probe,550)||wrist.update(true,1,probe,550))return 129;
  if(wrist.update(true,2,probe,600))return 130;
  float original[3];memcpy(original,probe,sizeof(probe));wristHand[0]=head[0]=2;MeleeProbe(wristHand,head,wristQ,probe);
  for(int i=0;i<3;i++)if(std::fabs(original[i]-probe[i])>.0001f)return 131;
  wristQ[0]=NAN;if(MeleeProbe(wristHand,head,wristQ,probe))return 132;
  TwoHandGrip grip;float right[3]{},left[3]={0,0,25},native[3]={0,0,25},r[9]={1,0,0,0,1,0,0,0,1};
  if(!grip.update(true,true,1,right,left,native,r))return 133;
  left[2]=35;if(!grip.update(true,true,1,right,left,native,r))return 134;
  left[2]=50;if(grip.update(true,true,1,right,left,native,r))return 135;
  left[2]=25;if(grip.update(true,true,1,right,left,native,r))return 136;
  grip.update(true,false,1,right,left,native,r);if(!grip.update(true,true,1,right,left,native,r))return 137;
  puts("PASS: wrist-only swing, duplicate packet rejection, weapon change, shared translation, invalid pose; two-wristHand release hysteresis and rearm.");
 }
 {
  TwoHandGrip stable;float stableAnchor[3]{},supportHand[3]={0,0,25},animated[3]={0,0,25},basis[9]={1,0,0,0,1,0,0,0,1};
  if(!stable.update(true,true,3,stableAnchor,supportHand,animated,basis))return 138;
  animated[0]=20;animated[2]=40;
  if(!stable.update(true,true,3,stableAnchor,supportHand,animated,basis))return 139;
  for(int i=0;i<9;i++)if(std::fabs(basis[i]-(i%4==0?1.f:0.f))>.0001f)return 140;
  stable.update(true,false,3,stableAnchor,supportHand,animated,basis);
  supportHand[0]=20;supportHand[2]=40;
  if(!stable.update(true,true,3,stableAnchor,supportHand,animated,basis))return 141;
  if(std::fabs(stable.capturedSupport[0]-20)>.001f||std::fabs(stable.capturedSupport[2]-40)>.001f)return 142;
  puts("PASS: native animation cannot move the support axis while held; release and regrab captures the new support pose.");
 }
 PoseLink writer,reader;if(!writer.writer()){puts("IPC test unavailable: close running VR scene first.");return 8;}
 SharedPose sample;sample.valid=1;sample.sequence=123;sample.position[0]=0.123f;
 if(!writer.publish(sample)||!reader.reader())return 9;
 SharedPose received;if(!reader.read(received)||received.sequence!=123||received.position[0]!=sample.position[0])return 10;
 sample.valid=0;writer.publish(sample);if(reader.read(received))return 11;
 sample.valid=1;writer.publish(sample);Sleep(250);if(reader.read(received))return 12;
 puts("PASS: recenter basis, XYZ handedness/scaling, clamps, projected translation and rotation, IPC transfer, invalid/stale rejection.");return 0;
}




