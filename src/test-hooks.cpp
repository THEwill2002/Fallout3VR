#include "render-trace.cpp"
static D3DMATRIX savedMatrix{};
static float savedConstants[16]{};
static unsigned presentCount=0;
static HRESULT expectedResult=S_OK;
__declspec(noinline) static HRESULT WINAPI fakeReset(IDirect3DDevice9*,D3DPRESENT_PARAMETERS*) {++presentCount;return expectedResult;}
__declspec(noinline) static HRESULT WINAPI fakePrimitive(IDirect3DDevice9*,D3DPRIMITIVETYPE,UINT,UINT) {++presentCount;return expectedResult;}
__declspec(noinline) static HRESULT WINAPI fakePrimitiveUP(IDirect3DDevice9*,D3DPRIMITIVETYPE,UINT,const void*,UINT) {++presentCount;return expectedResult;}
__declspec(noinline) static HRESULT WINAPI fakeIndexedUP(IDirect3DDevice9*,D3DPRIMITIVETYPE,UINT,UINT,UINT,const void*,D3DFORMAT,const void*,UINT) {++presentCount;return expectedResult;}
__declspec(noinline) static HRESULT WINAPI fakeDraw(IDirect3DDevice9*,D3DPRIMITIVETYPE,INT,UINT,UINT,UINT,UINT) {++presentCount;return expectedResult;}
__declspec(noinline) static HRESULT WINAPI fakePresent(IDirect3DDevice9*,const RECT*,const RECT*,HWND,const RGNDATA*) {++presentCount;return expectedResult;}
__declspec(noinline) static HRESULT WINAPI fakeTransform(IDirect3DDevice9*,D3DTRANSFORMSTATETYPE,const D3DMATRIX* m) {savedMatrix=*m;return expectedResult;}
__declspec(noinline) static HRESULT WINAPI fakeConstants(IDirect3DDevice9*,UINT,const float* p,UINT) {memcpy(savedConstants,p,sizeof(savedConstants));return expectedResult;}
__declspec(noinline) static HRESULT WINAPI fakeGet(IDirect3DDevice9*,D3DTRANSFORMSTATETYPE,D3DMATRIX* m) {*m=savedMatrix;return S_OK;}
static void* __fastcall fakePick(void* self,void*,const float* origin,const float* direction,float length,float* distance,bool* result){
 if(origin[0]!=1||direction[2]!=1)return nullptr;
 *distance=length/2;*result=length>0;return *result?self:nullptr;
}
static unsigned shotMockCalls=0;
static unsigned positionMockCalls=0;
static void __fastcall fakeFrustum(void* process,void*,const CullFrustum* f){memcpy(static_cast<unsigned char*>(process)+0x10,f,sizeof(*f));}
__declspec(noinline) static void __fastcall fakeSetPosition(void* self,void*,const float* origin){
 ++positionMockCalls;if(!self||!origin)std::abort();memcpy(self,origin,3*sizeof(float));
}
static void __fastcall fakeShotOrientation(void* self,void*,void* projectile,void* node,float* x,float* y,const float* origin,unsigned a,unsigned b){
 if(self!=projectile||node!=nullptr||!origin||origin[2]!=3||a!=0x800000||b!=17)std::abort();
 ++shotMockCalls;*x=0.25f;*y=-0.125f;
}
int main() {
 {
  alignas(4) unsigned char process[0xa0]{},camera[0xa0]{};
  void* cameraPointer=camera;memcpy(process+0x0c,&cameraPointer,sizeof(cameraPointer));
  auto base=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));void* cameraType=base+0xc20c4c;memcpy(camera,&cameraType,sizeof(cameraType));
  originalFrustum=reinterpret_cast<FrustumFn>(&fakeFrustum);
  CullFrustum native{-.77f,.77f,.575f,-.575f,5,10000,0};
  cullActive.store(true);cullTest.store(true);cullSlope.store(4);
  updateFrustum(process,nullptr,&native);
  if(!expandedWorldFrusta.matches(process))return 224;
  {FirstPersonCullScope scope(process,true,true,expandedWorldFrusta.matches(process));if(!scope.forcedVisible())return 225;}
  // Replacing a world pass with an orthographic pass invalidates the entry.
  native.ortho=1;updateFrustum(process,nullptr,&native);if(expandedWorldFrusta.matches(process)||memcmp(process+0x10,&native,sizeof(native)))return 226;
  native.ortho=0;cullActive.store(false);updateFrustum(process,nullptr,&native);if(expandedWorldFrusta.matches(process)||memcmp(process+0x10,&native,sizeof(native)))return 227;
  cullActive.store(true);cameraType=nullptr;memcpy(camera,&cameraType,sizeof(cameraType));updateFrustum(process,nullptr,&native);
  if(expandedWorldFrusta.matches(process)||memcmp(process+0x10,&native,sizeof(native)))return 228;
  cullActive.store(false);cullTest.store(false);originalFrustum=nullptr;
  puts("PASS: actual frustum hook expands verified world cameras with traversal enabled; disabled/unknown/orthographic passes retain native state.");
 }
 {
  unsigned char beamNode[0xa0]{};float native[3]={100,200,300},corrected[3]={105,196,302};
  memcpy(beamNode+0x58,native,sizeof(native));memcpy(beamNode+0x8c,native,sizeof(native));
  if(!MoveBeamNodeOrigin(beamNode,native,corrected)||memcmp(beamNode+0x58,corrected,sizeof(corrected))||memcmp(beamNode+0x8c,native,sizeof(native)))return 211;
  if(MoveBeamNodeOrigin(beamNode,native,corrected))return 212; // No accumulated correction.
  memcpy(beamNode+0x58,native,sizeof(native));corrected[0]+=500;
  if(MoveBeamNodeOrigin(beamNode,native,corrected)||memcmp(beamNode+0x58,native,sizeof(native)))return 213;
  if(MoveBeamNodeOrigin(nullptr,native,corrected))return 214;
  puts("PASS: beam origin changes only the verified native copy; no accumulation, partial writes or excessive shift.");
 }
 {
  for(unsigned delay=0;delay<3;delay++)for(float sensitivity:{.0005f,.002f,.009f})for(float invert:{-1.f,1.f}){
   NativeHeadFollow follow;float target[2]={2.5f,-.8f},observed[2]{};long x=0,y=0;
   long queued[4][2]{};
   for(unsigned n=0;n<600;n++){
    follow.step(true,1,1000+n*16,target,observed,x,y);
    if(std::abs(x)>120||std::abs(y)>120)return 201;
    queued[n%4][0]=x;queued[n%4][1]=y;
    if(n>=delay){observed[0]=std::remainder(observed[0]+queued[(n-delay)%4][0]*sensitivity,6.283185307f);observed[1]+=queued[(n-delay)%4][1]*sensitivity*invert;}
   }
   if(std::fabs(std::remainder(target[0]-observed[0],6.283185307f))>.01f||std::fabs(target[1]-observed[1])>.01f)return 202;
   if(follow.step(false,1,11000,target,observed,x,y)||x||y)return 203;
   target[0]=-2;if(follow.step(true,2,11016,target,observed,x,y)||x||y)return 204;
   if(follow.step(true,2,12000,target,observed,x,y)||x||y)return 205;
  }
  float reference[16]={1,0,0,0,0,0,1,0,0,1,0,0,0,0,0,1},q[4]={0,0,0,1},target[2],observed[2];
  if(!NativeHeadAngles(reference,q,reference,target,observed)||std::fabs(target[0])+std::fabs(target[1])>.00001f)return 206;
  q[1]=std::sin(.6f);q[3]=std::cos(.6f);
  if(!NativeHeadAngles(reference,q,reference,target,observed)||std::fabs(target[0]-1.2f)>.00001f)return 207;
  q[0]=1;q[1]=q[3]=0;
  if(!NativeHeadAngles(reference,q,reference,target,observed)||std::fabs(std::fabs(target[0])-3.14159265f)>.00001f)return 208;
  puts("PASS: native-head feedback converges with 0-2 extra input-delay frames across sensitivities/inverted pitch; bounds counts, releases on menus, resets on recenter/stale frame and preserves world heading.");
 }
 {
  std::atomic<unsigned long long> total{0};unsigned pending=0;
  for(unsigned i=0;i<10000;i++)countDiagnostic(total,pending);
  if(total.load()+pending!=10000||pending>=256)return 170;
  HandLink writer,reader;SharedHands sample,received;
  if(!writer.writer()||!reader.reader())return 171;
  sample.hands[0].stickValid=1;sample.hands[0].stick[1]=1;
  sample.hands[0].buttonsActive=2;sample.hands[0].buttons=2;
  if(!writer.publish(sample)||!reader.read(received))return 172;
  if(received.hands[0].valid||!received.hands[0].stickValid||received.hands[0].buttons!=2)return 173;
  sample.hands[0].buttonsActive=7;sample.hands[0].buttons=4;if(!writer.publish(sample)||!reader.read(received)||received.hands[0].buttons!=4)return 177;
  sample.hands[0].buttonsActive=8;sample.hands[0].buttons=8;writer.publish(sample);if(reader.read(received))return 178;
  sample.hands[0]={};if(!writer.publish(sample)||!reader.read(received)||received.hands[0].buttonsActive||received.hands[0].stickValid)return 174;
  puts("PASS: batched diagnostic counts and active controls without pose, then disconnect clearing.");
 }
 {
  SmoothTurn t;float sum=0;
  if(t.update(true,1,0,1))return 160;
  t.update(true,0,0,10);
  for(unsigned i=1;i<=100;i++)sum+=t.update(true,1,0,10+i*10);
  if(std::fabs(sum-1.5707963f)>0.0001f)return 161;
  if(t.update(false,1,0,1100)||t.update(true,1,0,1110))return 162;
  t.update(true,0,0,1120);if(t.update(true,-1,0,1130)>=0)return 163;
  if(t.update(true,1,0,2000)||t.update(true,1,0,2010))return 164;
  puts("PASS: smooth turn 90 degrees per second independent of frame count, loss/stall neutral rearming and direction.");
 }
 {
  unsigned stack[10]={1};if(!CapturedPipboyInventory(stack,true,3)||CapturedPipboyInventory(stack,false,3)||CapturedPipboyInventory(stack,true,2))return 150;
  stack[1]=1008;if(CapturedPipboyInventory(stack,true,3))return 151;
  SnapTurn turn;if(turn.update(true,1,0))return 152;
  turn.update(true,0,0);if(turn.update(true,1,0)!=1||turn.update(true,1,0))return 153;
  turn.update(true,0,0);if(turn.update(true,-1,0)!=-1)return 154;
  turn.update(false,0,0);if(turn.update(true,-1,0))return 155;
  turn.update(true,0,0);if(turn.update(true,0,-1)||turn.update(true,1,1))return 156;
  float v[16]={1,0,0,0,0,1,0,0,0,0,1,0,7,8,9,1};
  TurnViewBasis(v,0.5235987756f);
  if(std::fabs(v[0]-0.8660254f)>0.00001f||std::fabs(v[4]+0.5f)>0.00001f||v[12]!=7||v[14]!=9)return 157;
  TurnViewBasis(v,-0.5235987756f);if(std::fabs(v[0]-1)>0.00001f||std::fabs(v[4])>0.00001f)return 158;
  puts("PASS: captured PipBoy signature, snap turn centre/reconnect/diagonal guards and reversible 30-degree view basis.");
 }
 {
  unsigned stack[10]{};if(IdentifyItemMenu(stack))return 140;
  stack[0]=1002;if(IdentifyItemMenu(stack)!=1002||MenuKeyAction(0,1002)!=9||MenuKeyAction(5,1002)!=2)return 141;
  stack[0]=1008;if(IdentifyItemMenu(stack)!=1008||MenuKeyAction(0,1008)!=9||MenuKeyAction(5,1008)!=0)return 142;
  stack[1]=1002;if(IdentifyItemMenu(stack))return 143;
  stack[1]=0xffffffff;if(IdentifyItemMenu(stack))return 144;
  if(MenuKeyAction(0,0)!=9||MenuKeyAction(5,0)!=2)return 145;
  memset(stack,0,sizeof(stack));stack[0]=1014;
  if(IdentifyItemMenu(stack)!=1014||MenuKeyAction(0,1014)!=3||MenuKeyAction(5,1014)!=0)return 146;
  stack[1]=1002;if(IdentifyItemMenu(stack))return 147;
  memset(stack,0,sizeof(stack));stack[0]=1057;
  if(IdentifyItemMenu(stack)!=1057||MenuKeyAction(5,1057)!=18||MenuKeyAction(0,1057)!=9)return 148;
  stack[0]=1055;if(IdentifyItemMenu(stack)!=1055||MenuKeyAction(5,1055)!=0)return 149;
  stack[1]=1002;if(IdentifyItemMenu(stack))return 150;
  puts("PASS: item-menu classification and context-specific confirm/back routing, ambiguous stacks rejected.");
 }
 {
  MenuStickGesture gesture;ControllerButton buttons[4];int downs[4]{},ups[4]{};
  auto step=[&](bool enabled,float x,float y,ULONGLONG now){int d=gesture.update(enabled,x,y);for(int i=0;i<4;i++)buttons[i].update(enabled,d==i,now,[&](bool down){if(down)++downs[i];else ++ups[i];return true;});};
  step(true,0,1,0);if(downs[0])return 130;
  step(true,0,0,1);step(true,0,1,2);step(true,0,1,100);step(true,1,0,200);
  if(downs[0]!=1||ups[0]!=1||downs[3])return 131;
  step(true,0,0,201);step(true,-1,0,202);step(false,-1,0,203);
  if(downs[2]!=1||ups[2]!=1)return 132;
  step(true,-1,0,204);if(downs[2]!=1)return 133;
  step(true,0,0,205);step(true,1,1,206);if(downs[0]!=1||downs[3])return 134;
  step(true,0,-1,207);step(true,0,0,208);step(true,1,0,209);step(false,0,0,210);
  if(downs[1]!=1||ups[1]!=1||downs[3]!=1||ups[3]!=1)return 135;
  puts("PASS: four menu directions, neutral arming, no repeats, context-loss release, diagonal rejection.");
 }
 {
  DownStickGesture gesture;ControllerButton button;int downs=0,ups=0;
  auto step=[&](bool enabled,float x,float y,ULONGLONG time){bool p=gesture.update(enabled,x,y);button.update(enabled,p,time,[&](bool down){if(down)++downs;else ++ups;return true;});};
  step(true,0,-1,0);if(downs)return 120;
  step(true,0,0,1);step(true,0,-1,2);step(true,0,-1,100);step(true,0,-1,200);
  if(downs!=1||ups!=1)return 121;
  step(true,0,-0.5f,201);step(true,0,-1,202);if(downs!=1)return 122;
  step(true,0,0,203);step(true,0,-1,204);step(false,0,-1,205);
  if(downs!=2||ups!=2)return 123;
  step(true,0,-1,206);if(downs!=2)return 124;
  step(true,0,0,207);step(true,0.9f,-0.8f,208);if(downs!=2)return 125;
  puts("PASS: crouch gesture neutral arming, timed release, no held/jitter repeats, context-loss release and diagonal rejection.");
 }
 if(PanelInterfaceMode(0)||PanelInterfaceMode(1)||PanelInterfaceMode(4)||PanelInterfaceMode(~0u))return 90;
 for(unsigned mode:{2u,3u,5u})if(!PanelInterfaceMode(mode))return 91;
 {float p[3]={100,200,300},d[3]={7,-14,21},out[3]{};
  if(!OffsetShotOrigin(p,d,out)||out[0]!=107||out[1]!=186||out[2]!=321||p[0]!=100)return 70;
  d[0]=100;if(OffsetShotOrigin(p,d,out)||out[0]!=107)return 71;
  float camera[3]={100,200,300},muzzle[3]={100,220,300},r[9]={0,-1,0,1,0,0,0,0,1},t[3]={7,0,0};
  if(!TransformShotOrigin(muzzle,camera,r,t,out)||out[0]!=87||out[1]!=200||out[2]!=300)return 175;
  // A displaced raycast start is not the pivot of the rendered weapon.
  // With a 90-degree turn it introduces a lateral error despite correct aim.
  float pick[3]={105,200,300},wrong[3];
  if(!TransformShotOrigin(muzzle,pick,r,t,wrong)||wrong[0]!=92||wrong[1]!=195||wrong[2]!=300)return 177;
  if(out[0]!=87||out[1]!=200)return 178;
  muzzle[0]=1000;if(TransformShotOrigin(muzzle,camera,r,t,out)||out[0]!=87)return 176;
 }
 {
  // RC22 log: world camera ~36k/-54k, first-person camera ~0/0/118.
  // Native weapon origins differ, but both shots must start at the tracked
  // grip, independently of those incompatible first-person coordinates.
  float camera[3]={36329.676f,-53869.070f,125.089f};
  float reference[16]={1,0,0,0,0,0,1,0,0,1,0,0,0,0,0,1};
  float local[3]={18,-24,30},tracked[3],out[3];
  if(!TrackedShotOrigin(camera,reference,local,tracked)||tracked[0]!=camera[0]+18||tracked[1]!=camera[1]+30||tracked[2]!=camera[2]-24)return 215;
  for(float weaponX:{-15.f,20.f}){
   float native[3]={camera[0]+weaponX,camera[1]-39,camera[2]-10};
   if(!CopyTrackedShotOrigin(native,tracked,out)||memcmp(out,tracked,sizeof(out)))return 216;
   unsigned char beam[0xa0]{};memcpy(beam+0x58,native,sizeof(native));
   if(!MoveBeamNodeOrigin(beam,native,tracked)||memcmp(beam+0x58,tracked,sizeof(tracked)))return 217;
  }
  // Recenter/turn basis: grip must rotate with the reference, not head yaw.
  float turned[16]={0,0,-1,0,1,0,0,0,0,1,0,0,0,0,0,1};
  if(!TrackedShotOrigin(camera,turned,local,out)||out[0]!=camera[0]-30||out[1]!=camera[1]+18||out[2]!=camera[2]-24)return 218;
  local[0]=200;if(!TrackedShotOrigin(camera,reference,local,out))return 219;
  float saved[3];memcpy(saved,out,sizeof(saved));local[0]=300;
  if(TrackedShotOrigin(camera,reference,local,out)||memcmp(out,saved,sizeof(out)))return 220;
  local[0]=18;reference[0]=2;if(TrackedShotOrigin(camera,reference,local,out))return 221;
  float distant[3]={camera[0]+500,camera[1],camera[2]};if(CopyTrackedShotOrigin(distant,tracked,out)||memcmp(out,saved,sizeof(out)))return 222;
  if(!ShotSnapshotFresh(true,1050,1000)||ShotSnapshotFresh(true,1051,1000)||ShotSnapshotFresh(false,1001,1000)||ShotSnapshotFresh(true,999,1000)||ShotSnapshotFresh(true,1,0))return 223;
  puts("PASS: captured world coordinates, two weapon origins and beam follow use one tracked grip; room movement, reference turn, invalid/stale data and untouched rejection.");
 }
 {
  const float identity[9]={1,0,0,0,1,0,0,0,1};float angles[2];
  if(!RotateShotAngles(0.7f,-0.4f,identity,angles)||std::fabs(angles[0]-0.7f)>0.00001f||std::fabs(angles[1]+0.4f)>0.00001f)return 72;
  float upward[9]={1,0,0,0,0,-1,0,1,0};
  if(!RotateShotAngles(0,0,upward,angles)||std::fabs(angles[1]+1.570796327f)>0.00001f)return 73;
  upward[5]=1;upward[7]=-1;
  if(!RotateShotAngles(0,0,upward,angles)||std::fabs(angles[1]-1.570796327f)>0.00001f)return 74;
  float view[16]={1,0,0,0,0,0,1,0,0,1,0,0,0,0,0,1};
  float hand[9]={1,0,0,0,0,-1,0,1,0},rotation[9];
  ShotRotation(view,hand,hand,rotation);
  for(int i=0;i<9;i++)if(std::fabs(rotation[i]-identity[i])>0.00001f)return 75;
  ShotRotation(view,hand,identity,rotation);
  if(!RotateShotAngles(0,0,rotation,angles)||std::fabs(angles[1]-1.570796327f)>0.00001f)return 76;
  rotation[0]=2;float before=angles[0];if(RotateShotAngles(0,0,rotation,angles)||angles[0]!=before)return 77;
 }
 puts("PASS: trajectory identity, up/down poles, view-basis correction, equal rotations cancel and invalid matrix rejected.");
 puts("PASS: shot translation preserves input, shifts XYZ and rejects excessive offset without partial output.");
 {ControllerButton button;int downs=0,ups=0;
  auto send=[&](bool down){if(down)++downs;else ++ups;return true;};
  button.update(true,true,1000,send);if(downs)return 93;
  button.update(true,false,1010,send);button.update(true,true,1020,send);
  button.update(true,true,1070,send);if(downs!=1||ups)return 94;
  button.update(true,true,1080,send);button.update(true,true,1200,send);if(downs!=1||ups!=1)return 95;
  button.update(true,false,1210,send);button.update(true,true,1220,send);
  button.update(false,true,1230,send);button.update(true,true,1240,send);if(downs!=2||ups!=2)return 96;
  button.update(true,false,1250,send);button.update(true,true,1260,send);
  button.update(false,false,1270,[](bool){return false;});
  button.update(false,false,1280,send);if(downs!=3||ups!=3)return 97;
 }
 puts("PASS: button release-to-arm, timed pulse, no held repeats, context-loss release, failed-release retry; no OS keys sent.");
 {ControllerMove move;bool keys[4]{};int events=0;
  auto send=[&](int i,bool down){keys[i]=down;++events;return true;};
  move.update(true,0,1,send);if(events)return 80;
  move.update(true,0,0,send);move.update(true,1,1,send);if(!keys[0]||!keys[3]||events!=2)return 81;
  move.update(true,1,1,send);if(events!=2)return 82;
  move.update(false,0,0,send);if(keys[0]||keys[3])return 83;
  move.update(true,0,1,send);if(keys[0])return 84;
  move.update(true,0,0,send);move.update(true,0,1,send);
  auto failRelease=[&](int i,bool down){if(!down)return false;return send(i,down);};
  move.update(true,0,-1,failRelease);if(keys[1])return 85;
  move.update(true,0,-1,send);if(keys[0]||!keys[1])return 86;
  move.update(false,0,0,send);if(keys[1])return 87;
  CameraMotion m;float axes[2];
  if(!HeadRelativeStick(m,0,1,axes)||std::fabs(axes[0])>0.001f||std::fabs(axes[1]-1)>0.001f)return 88;
  m.rotation[1]=std::sin(0.785398163f);m.rotation[3]=std::cos(0.785398163f);
  if(!HeadRelativeStick(m,0,1,axes)||std::fabs(axes[0]-1)>0.001f||std::fabs(axes[1])>0.001f)return 89;
  m.independentAim=true;m.cameraRebase[0]=0;m.cameraRebase[6]=-1;
  if(!HeadRelativeStick(m,0,1,axes)||std::fabs(axes[0])>0.001f||std::fabs(axes[1]-1)>0.001f)return 90;
 }
 puts("PASS: movement neutral arming, diagonals, release on disable, failed-release retry, head/engine direction compensation; no OS keys sent.");
 {ControllerMove move;bool keys[4]{};auto send=[&](int i,bool down){keys[i]=down;return true;};
  move.updateInput(true,true,0,0,1000,send);move.updateInput(true,true,0,1,1010,send);if(!keys[0])return 140;
  move.updateInput(true,false,0,1,1020,send);if(keys[0])return 141;
  move.updateInput(true,true,0,1,1050,send);if(!keys[0])return 142;
  move.updateInput(true,false,0,1,1060,send);move.updateInput(true,true,0,1,1400,send);if(keys[0])return 143;
  move.updateInput(true,true,0,0,1410,send);move.updateInput(true,true,0,1,1420,send);
  move.updateInput(true,false,0,1,1430,send);move.updateInput(false,true,0,1,1440,send);move.updateInput(true,true,0,1,1450,send);if(keys[0])return 144;
  move.updateInput(true,true,0,0,1460,send);move.updateInput(true,true,0,1,1470,send);if(!keys[0])return 145;
 }
 {LocomotionHeading heading;float q[4]={0,0,0,1},base[16]={1,0,0,0,0,0,1,0,0,1,0,0,0,0,0,1},out[2];
  for(float yaw:{0.f,.4f,1.570796327f,-2.f}){
   heading.reset();if(!heading.transform(q,base,yaw,0,1,out)||std::fabs(out[0]+std::sin(yaw))>.001f||std::fabs(out[1]-std::cos(yaw))>.001f)return 146;
  }
  // Head looking east while the actor points north; then look vertically.
  q[1]=q[3]=std::sqrt(.5f);heading.reset();if(!heading.transform(q,base,0,0,1,out)||std::fabs(out[0]-1)>.001f)return 147;
  q[1]=0;q[0]=std::sqrt(.5f);if(!heading.transform(q,base,0,0,1,out)||std::fabs(out[0]-1)>.001f||std::fabs(out[1])>.001f)return 148;
  heading.reset();if(!heading.transform(q,base,0,0,1,out)||std::fabs(out[1]-1)>.001f)return 149;
  q[0]=0;q[3]=1;TurnViewBasis(base,.7f);
  if(!heading.transform(q,base,.7f,0,1,out)||std::fabs(out[0])>.001f||std::fabs(out[1]-1)>.001f)return 150;
  q[0]=NAN;if(heading.transform(q,base,0,0,1,out))return 151;
 }
 if(PointerMenuTrigger(true,.9f,0,false)!=.9f||PointerMenuTrigger(true,0,.8f,false)!=.8f||PointerMenuTrigger(true,0,0,true)!=1||PointerMenuTrigger(false,1,0,false)!=0)return 152;
 if(!DefaultTwoHandWeapon(0x119df17f)||DefaultTwoHandWeapon(0x12345678))return 153;
 puts("PASS: brief input gaps release/resume, long loss and menus require neutral; world/actor movement heading, vertical poles, pointer click/drag and minigun profile.");
 {TriggerFire fire;int downs=0,ups=0;auto send=[&](bool down){if(down)++downs;else ++ups;return true;};
  fire.update(true,1,send);if(downs)return 60;
  fire.update(true,0,send);fire.update(true,1,send);fire.update(true,1,send);if(downs!=1||ups)return 61;
  fire.update(false,1,send);if(ups!=1)return 62;
  fire.update(true,1,send);if(downs!=1)return 63;
  fire.update(true,0,send);fire.update(true,1,send);fire.update(true,0.1f,send);if(downs!=2||ups!=2)return 64;
 }
 puts("PASS: trigger requires release to arm, no repeated down, releases on disable, no shot on reconnect while held.");
 {
  HandLink writer,reader;SharedHands sent,received;
  if(!writer.writer())return 50;
  sent.hands[0].valid=sent.hands[1].valid=1;sent.hands[0].trigger=0.25f;sent.hands[1].trigger=0.75f;
  sent.hands[1].buttonsActive=3;sent.hands[1].buttons=2;
  sent.hands[0].stickValid=1;sent.hands[0].stick[0]=0.6f;sent.hands[0].stick[1]=-0.5f;
  sent.hands[1].aim.position[0]=0.3f;
  if(!writer.publish(sent)||!reader.reader()||!reader.read(received)||received.hands[1].trigger!=0.75f||received.hands[1].aim.position[0]!=0.3f)return 51;
  if(received.hands[1].buttonsActive!=3||received.hands[1].buttons!=2)return 98;
  sent.hands[1].buttonsActive=1;writer.publish(sent);if(reader.read(received))return 99;sent.hands[1].buttonsActive=3;
  if(received.hands[0].stickValid!=1||received.hands[0].stick[0]!=0.6f||received.hands[0].stick[1]!=-0.5f)return 91;
  sent.hands[0].stick[0]=2;writer.publish(sent);if(reader.read(received))return 92;sent.hands[0].stick[0]=0;
  sent.hands[0].trigger=2;writer.publish(sent);if(reader.read(received))return 52;
  sent.hands[0].trigger=0;sent.hands[0].aim.orientation[3]=0;writer.publish(sent);if(reader.read(received))return 53;
  sent=SharedHands{};writer.publish(sent);if(!reader.read(received)||received.hands[0].valid)return 54;
  Sleep(220);if(reader.read(received))return 55;
 }
 puts("PASS: hand IPC preserves independent poses/triggers, rejects invalid values and stale packets, clears tracking.");
 for(uintptr_t base: {uintptr_t(0x400000),uintptr_t(0x12000000)}){
  unsigned char code[]={0xa1,0,0,0,0,0x83,0x78,0x0c,1};uint32_t address=static_cast<uint32_t>(base+0xe39ca4);
  memcpy(code+1,&address,4);if(!MenuModeSignature(code,base))return 43;
  code[1]^=1;if(MenuModeSignature(code,base))return 44;
 }
 puts("PASS: menu mode signature accepts relocated image and rejects wrong operand.");
 float readA=0.125f,readB=-0.25f,inputSnapshot[2]{};
 if(!readShotInputs(&readA,&readB,inputSnapshot)||inputSnapshot[0]!=readA||inputSnapshot[1]!=readB)return 41;
 if(readShotInputs(nullptr,&readB,inputSnapshot))return 42;
 puts("PASS: shot input snapshot preserves signed angles and rejects missing outputs.");
 originalShotOrientation=reinterpret_cast<ShotOrientationFn>(&fakeShotOrientation);
 int shotToken=1;float shotOrigin[3]={1,2,3},ax=0,ay=0;
 observeShotOrientation(&shotToken,nullptr,&shotToken,nullptr,&ax,&ay,shotOrigin,0x800000,17);
 if(shotMockCalls!=1||ax!=0.25f||ay!=-0.125f||shotOrigin[2]!=3)return 40;
 puts("PASS: orientation observer preserves seven arguments and both engine output angles.");
 NativeReticleTile state;int tileA=0,tileB=0,calls=0;void* seen=nullptr;float visible=-1;
 auto setter=[&](void* tile,unsigned trait,float value,bool propagate){
  if(trait!=0xfa3||!propagate)std::abort();++calls;seen=tile;visible=value;
 };
 state.update(&tileA,64,true,setter);if(calls!=1||visible!=0||seen!=&tileA)return 30;
 state.update(&tileA,0,false,setter);if(calls!=2||visible!=0)return 31;
 state.update(&tileA,64,true,setter);state.update(&tileA,64,false,setter);if(calls!=4||visible!=64)return 32;
 state.update(&tileA,64,true,setter);state.update(&tileB,64,false,setter);if(calls!=5)return 33;
 state.update(nullptr,0,false,setter);if(calls!=5)return 34;
 puts("PASS: reticle tile visibility uses native trait, restores current engine state and drops replaced HUD pointers.");
 originalPick=reinterpret_cast<PickFn>(&fakePick);
 float origin[3]={1,2,3},direction[3]={0,0,1},distance=0;bool picked=false;unsigned token=42;
 if(observePick(&token,nullptr,origin,direction,100,&distance,&picked)!=&token||distance!=50||!picked)return 20;
 if(observePick(&token,nullptr,origin,direction,0,&distance,&picked)!=nullptr||distance!=0||picked)return 21;
 puts("PASS: pick observer preserves origin/direction/length and hit/no-hit outputs (mock engine).");
 void* table[119]{};table[17]=reinterpret_cast<void*>(&fakePresent);table[44]=reinterpret_cast<void*>(&fakeTransform);
 table[45]=reinterpret_cast<void*>(&fakeGet);table[94]=reinterpret_cast<void*>(&fakeConstants);
 table[82]=reinterpret_cast<void*>(&fakeDraw);
 table[16]=reinterpret_cast<void*>(&fakeReset);
 table[81]=reinterpret_cast<void*>(&fakePrimitive);table[83]=reinterpret_cast<void*>(&fakePrimitiveUP);table[84]=reinterpret_cast<void*>(&fakeIndexedUP);
 struct Mock {void** table;} mock{table};
 auto device=reinterpret_cast<IDirect3DDevice9*>(&mock);
 if(MH_Initialize()!=MH_OK || !attachDevice(device))return 1;
 auto positionTarget=reinterpret_cast<void*>(&fakeSetPosition);
 if(MH_CreateHook(positionTarget,reinterpret_cast<void*>(&observeSetPosition),reinterpret_cast<void**>(&originalSetPosition))!=MH_OK||MH_EnableHook(positionTarget)!=MH_OK)return 215;
 float beamResult[3]{},beamInput[3]={1,2,3};auto positionCall=reinterpret_cast<SetPositionFn>(positionTarget);
 for(unsigned n=0;n<1000;n++)positionCall(beamResult,beamInput);
 if(positionMockCalls!=1000||memcmp(beamResult,beamInput,sizeof(beamInput)))return 216;
 puts("PASS: position hook trampoline preserves thiscall stack and bypasses unrelated callers.");
 D3DMATRIX matrix{};matrix._11=1;matrix._22=2;matrix._33=3;matrix._44=1;matrix._41=4;
 float data[16]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
 unsigned diagnosticCalls=0;
 for(unsigned i=0;i<65;i++) {
  if(headActive||shiftEnabled.load()||budget.load())++diagnosticCalls;
  expectedResult=i%2?D3DERR_INVALIDCALL:S_OK;
  if(device->SetTransform(D3DTS_VIEW,&matrix)!=expectedResult)return 2;
  if(memcmp(&matrix,&savedMatrix,sizeof(matrix)))return 3;
  if(device->SetVertexShaderConstantF(0,data,4)!=expectedResult)return 4;
  if(memcmp(data,savedConstants,sizeof(data)))return 5;
  if(device->Present(nullptr,nullptr,nullptr,nullptr)!=expectedResult)return 6;
  if(device->DrawIndexedPrimitive(D3DPT_TRIANGLELIST,0,0,3,0,1)!=expectedResult)return 8;
  if(device->DrawPrimitive(D3DPT_TRIANGLELIST,0,1)!=expectedResult)return 9;
  if(device->DrawPrimitiveUP(D3DPT_TRIANGLELIST,1,nullptr,12)!=expectedResult)return 10;
  if(device->DrawIndexedPrimitiveUP(D3DPT_TRIANGLELIST,0,3,1,nullptr,D3DFMT_INDEX16,nullptr,12)!=expectedResult)return 11;
 }
 if(frame.load()!=65 || presentCount!=325 || constantCalls.load()!=(diagnosticCalls/256)*256 || transformCalls.load()!=(diagnosticCalls/256)*256 || captures.load()!=1)return 7;
 if(diagnosticCalls>=65)return 92; // Disabled VR must actually take the fast path.
 if(device->Reset(nullptr)!=expectedResult||presentCount!=326)return 12;
 MH_DisableHook(MH_ALL_HOOKS);MH_Uninitialize();
 puts("PASS: live MinHook trampolines; all arguments and success/error HRESULTs preserved; frame capture triggered. Mock device, not GPU rendering.");return 0;
}









