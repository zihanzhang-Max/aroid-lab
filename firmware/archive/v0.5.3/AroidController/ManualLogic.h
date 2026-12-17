#pragma once
#include <stdint.h>
#include <math.h>
#include "ManualConfig.h"
struct ManualLogic {
  int light=0,heat=0;
  bool fan=false,mist=false,valid=false;
  uint32_t sampled=0,heatStart=0,mistStart=0,beat=0;
  float temp=0;
  const char *notice="启动后各路关闭";
  void sense(uint32_t now,float t,bool good){
    sampled=now;temp=t;valid=good&&isfinite(t);
  }
  bool healthy(uint32_t now) const {return valid && now-sampled<6000U && temp<BOX_LIMIT_C;}
  void stop(const char *why){light=heat=0;mist=fan=false;notice=why;}
  void tick(uint32_t now){
    if(heat && !healthy(now)){heat=0;notice="箱内温度超限或传感器异常，加热已关";}
    if(heat && now-heatStart>=HEAT_SECONDS*1000U){heat=0;notice="加热计时结束";}
    if(mist && now-mistStart>=MIST_SECONDS*1000U){mist=false;notice="加湿计时结束";}
    if((heat||mist)&&now-beat>=12000U){heat=0;mist=false;notice="网页心跳超时，加热与加湿已关";}
  }
  bool command(char k,int v,uint32_t now){
    tick(now);
    if(v<0||v>100)return false;
    if(k=='X' && v==0){stop("已发送全部关闭指令");return true;}
    if(k=='B' && v==0){beat=now;return true;}
    if(k=='L' && (AL_LAMP_PWM||v==0||v==100))light=v;
    else if(k=='F' && (v==0||v==100))fan=v!=0;
    else if(k=='M' && (v==0||v==100)){
      if(v&&heat)return false;
      if(v&&!mist){mistStart=now;beat=now;}
      mist=v!=0;
    }else if(k=='H'){
      if(v&&(!AL_HEAT_ENABLE||!healthy(now)||mist))return false;
      if(v&&!heat){heatStart=now;beat=now;}
      heat=v;
    }else return false;
    notice="指令已接受";return true;
  }
  // 2 s time-proportioning for the separate heater, independent of fan power.
  bool heatLevel(uint32_t now)const{
    return AL_HEAT_ENABLE && heat>0 && healthy(now) && ((now-heatStart)%2000U)<(unsigned)heat*20U;
  }
};
