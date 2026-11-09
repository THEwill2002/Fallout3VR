#pragma once
#include <cmath>
class TriggerFire {
 bool held=false,armed=false;
public:
 template<class Send> void update(bool enabled,float value,Send send){
  if(!enabled||!std::isfinite(value)||value<0||value>1){
   armed=false;if(held&&send(false))held=false;return;
  }
  if(value<=0.2f){armed=true;if(held&&send(false))held=false;}
  else if(value>=0.8f&&armed&&!held){if(send(true))held=true;}
 }
};
