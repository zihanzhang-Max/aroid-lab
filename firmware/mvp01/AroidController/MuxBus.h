#pragma once
#include <stdint.h>

// TCA9548A: write a one-hot mask, verify readback, never select two channels.
template<class Bus> class MuxBus {
  Bus &bus_;
  uint8_t address_;
  bool setMask(uint8_t mask) {
    bus_.beginTransmission(address_);
    bus_.write(mask);
    if(bus_.endTransmission()!=0) return false;
    if(bus_.requestFrom(address_,(uint8_t)1)!=1) {
      while(bus_.available()) bus_.read();
      return false;
    }
    return bus_.read()==mask;
  }
public:
  MuxBus(Bus &bus,uint8_t address):bus_(bus),address_(address){}
  bool clear(){ return setMask(0); }
  bool select(uint8_t channel){
    if(channel>=8) { clear(); return false; }
    // Always break before make; fail closed on unsuccessful write/readback.
    if(!clear()) return false;
    if(!setMask((uint8_t)(1u<<channel))) { clear(); return false; }
    return true;
  }
};
