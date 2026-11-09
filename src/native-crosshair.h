#pragma once
class NativeReticleTile {
 void* hidden=nullptr;
public:
 template<class Setter> bool update(void* tile,unsigned effective,bool hide,Setter setter){
  if(hidden!=tile)hidden=nullptr;
  if(!tile)return false;
  bool transition=(hide&&!hidden)||(!hide&&hidden);
  if(hide||hidden){setter(tile,0xfa3,hide?0.0f:static_cast<float>(effective&0x40u),true);hidden=hide?tile:nullptr;}
  return transition;
 }
};
