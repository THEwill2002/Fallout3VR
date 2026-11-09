#pragma once
#include <cmath>
#include <algorithm>
// Menu navigation is one arrow pulse per deliberate tilt, with centre-to-arm.
class MenuStickGesture {
 bool armed=false;int direction=-1;
public:
 int update(bool enabled,float x,float y){
  if(!enabled||!std::isfinite(x)||!std::isfinite(y)||std::fabs(x)>1||std::fabs(y)>1){armed=false;direction=-1;return -1;}
  if(std::hypot(x,y)<0.25f){armed=true;direction=-1;}
  if(armed&&std::max(std::fabs(x),std::fabs(y))>0.65f&&std::fabs(std::fabs(x)-std::fabs(y))>0.15f){
   direction=std::fabs(y)>std::fabs(x)?(y>0?0:1):(x<0?2:3);armed=false;
  }
  return direction;
 }
};
// One downward gesture per return to centre; reconnecting while tilted is inert.
class DownStickGesture {
 bool armed=false,pressed=false;
public:
 bool update(bool enabled,float x,float y){
  if(!enabled||!std::isfinite(x)||!std::isfinite(y)||std::fabs(x)>1||std::fabs(y)>1){armed=pressed=false;return false;}
  if(std::hypot(x,y)<0.25f){armed=true;pressed=false;}
  if(armed&&y< -0.7f&&std::fabs(x)<0.45f){pressed=true;armed=false;}
  return pressed;
 }
};
#include <windows.h>
// One short keyboard pulse per physical press. Release is retried on send failure.
class ControllerButton {
 bool armed=false,held=false;
 ULONGLONG pressedAt=0;
public:
 template<class Send> void update(bool enabled,bool pressed,ULONGLONG now,Send send){
  if(!enabled){armed=false;if(held&&send(false))held=false;return;}
  if(!pressed)armed=true;
  if(held){if((!pressed||now<pressedAt||now-pressedAt>=60)&&send(false))held=false;return;}
  if(pressed&&armed&&send(true)){held=true;armed=false;pressedAt=now;}
 }
};

class RecenterGesture {
 bool armed=false,fired=false;ULONGLONG started=0;
public:
 bool update(bool enabled,bool both,ULONGLONG now){
  if(!enabled){armed=false;started=0;return false;}
  if(!both){armed=true;fired=false;started=0;return false;}
  if(!armed||fired)return false;
  if(!started||now<started){started=now;return false;}
  if(now-started<1000)return false;
  fired=true;return true;
 }
};
