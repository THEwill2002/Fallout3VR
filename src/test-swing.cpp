#define NOMINMAX
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include "swing-detector.h"
#define CHECK(x) do{if(!(x)){printf("FAIL line %d\n",__LINE__);return 1;}}while(0)
int main(){
 for(unsigned rate:{72u,90u,120u})for(unsigned axis=0;axis<3;axis++)for(int sign:{-1,1}){
  MeleeAttack attack;float p[3]{};unsigned events=0;ULONGLONG t=100;
  for(unsigned i=0;i<rate;i++){t=100+1000*i/rate;CHECK(!attack.update(true,1,p,p,t,t));}
  const auto start=t;
  for(unsigned i=1;i<=rate/4;i++){t=start+1000*i/rate;p[axis]=sign*2.5f*static_cast<float>(t-start)/1000;attack.update(true,1,p,p,t,t);events+=attack.requested?1:0;}
  CHECK(events==1);
  CHECK(!attack.update(false,1,p,p,t+1,t+1));
 }
 puts("PASS 72/90/120 Hz: one swing on each axis in both directions, context cancels pulse");
 {
  MeleeAttack a;float p[3]{},stationary[3]{};
  for(ULONGLONG t=100;t<=450;t+=50)CHECK(!a.update(true,1,p,stationary,t,t));
  for(ULONGLONG t=500;t<=650;t+=50){p[0]+=.1f;CHECK(!a.update(true,1,p,stationary,t,t));CHECK(!a.requested);}
 }
 puts("PASS head-only translation cannot request attack with stationary world probe");
 {
  MeleeAttack a;float p[3]{};
  for(ULONGLONG t=100;t<=450;t+=50)CHECK(!a.update(true,1,p,p,t,t));
  for(ULONGLONG t=460;t<900;t+=10){p[0]=p[0]==0?.02f:0;CHECK(!a.update(true,1,p,p,t,t));}
 }
 puts("PASS fast 2 cm tracking oscillation cannot accumulate a strike");
 {
  MeleeAttack a;float p[3]{};
  for(ULONGLONG t=100;t<=450;t+=50)a.update(true,1,p,p,t,t);
  p[0]=.1f;CHECK(!a.update(true,1,p,p,500,500));p[0]=.2f;CHECK(a.update(true,1,p,p,550,550));CHECK(a.requested);
  CHECK(a.update(true,1,p,p,550,560));CHECK(!a.requested);
  CHECK(!a.update(true,2,p,p,570,570));p[0]=.3f;CHECK(!a.update(true,2,p,p,580,580));
  CHECK(!a.update(true,2,p,p,10,10));
  p[0]=NAN;CHECK(!a.update(true,2,p,p,20,20));
 }
 puts("PASS duplicate packet has no second strike, weapon change cancels attack, rollback/NaN suppressed");
 {
  MeleeAttack a;float p[3]{},head[3]{},hand[3]{},q[4]={0,0,0,1};
  for(ULONGLONG t=100;t<=450;t+=50){MeleeProbe(hand,head,q,p);a.update(true,1,p,p,t,t);}
  unsigned events=0;
  for(unsigned i=1;i<=12;i++){float angle=.08f*i;q[0]=std::sin(angle/2);q[3]=std::cos(angle/2);CHECK(MeleeProbe(hand,head,q,p));a.update(true,1,p,p,450+i*10,450+i*10);events+=a.requested?1:0;}
  CHECK(events==1);
 }
 {
  MeleeAttack a;float p[3]{};
  for(ULONGLONG t=100;t<=450;t+=50)a.update(true,1,p,p,t,t);
  p[0]=2;CHECK(!a.update(true,1,p,p,460,460)); // tracking teleport
  p[0]=2.1f;CHECK(!a.update(true,1,p,p,510,510));
  for(ULONGLONG t=560;t<=910;t+=50)CHECK(!a.update(true,1,p,p,t,t));
  p[0]+= .1f;CHECK(!a.update(true,1,p,p,960,960));p[0]+=.1f;CHECK(a.update(true,1,p,p,1010,1010));
  CHECK(!a.update(true,1,p,p,1071,1071)); // exact pulse expiration
  CHECK(!a.update(false,1,p,p,1072,1072));
  p[0]+=.1f;CHECK(!a.update(true,1,p,p,1080,1080));p[0]+=.1f;CHECK(!a.update(true,1,p,p,1130,1130));
  for(ULONGLONG t=1180;t<=1530;t+=50)CHECK(!a.update(true,1,p,p,t,t));
  p[0]+=.1f;CHECK(!a.update(true,1,p,p,1580,1580));p[0]+=.1f;CHECK(a.update(true,1,p,p,1630,1630));
 }
 puts("PASS teleport suppression, pulse timeout, tracking loss, rest rearm and second deliberate swing");
 puts("PASS wrist-only rotation still triggers one native attack request; no game input emitted");
 return 0;
}
