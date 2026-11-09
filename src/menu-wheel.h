#pragma once
#include <windows.h>
#include <cmath>
// Neutral-to-arm and a bounded repeat rate; no accumulated events after a stall.
class MenuWheel {
 bool armed=false;int direction=0;ULONGLONG last=0;
public:
 int update(bool enabled,float axis,ULONGLONG now){
  if(!enabled||!std::isfinite(axis)||std::fabs(axis)>1){armed=false;direction=0;last=0;return 0;}
  if(std::fabs(axis)<.25f){armed=true;direction=0;last=now;return 0;}
  if(!armed||std::fabs(axis)<.65f)return 0;
  int next=axis>0?1:-1;
  if(direction&&next!=direction)return 0;
  if(!direction||now<last||now-last>=180){direction=next;last=now;return next;}
  return 0;
 }
};
