#include <cassert>
#include <cstdint>
#include <vector>
#include "../firmware/mvp01/AroidController/MuxBus.h"
struct MockBus {
  uint8_t reg=0, pending=0;
  bool nack=false, noRead=false, wrongRead=false;
  std::vector<uint8_t> masks;
  void beginTransmission(uint8_t a){ assert(a==0x70); }
  void write(uint8_t v){ pending=v; }
  int endTransmission(){ if(nack)return 2; reg=pending; masks.push_back(reg); return 0; }
  int requestFrom(uint8_t a,uint8_t n){ assert(a==0x70 && n==1);return noRead?0:1; }
  int available(){return 0;}
  int read(){return wrongRead?(reg^1):reg;}
};
int main(){
  MockBus bus;
  MuxBus<MockBus> mux(bus,0x70);
  assert(mux.clear() && bus.reg==0);
  assert(mux.select(0) && bus.reg==1);
  assert(mux.select(1) && bus.reg==2);
  assert(mux.select(2) && bus.reg==4);
  assert(!mux.select(8) && bus.reg==0);
  bus.nack=true;assert(!mux.select(0));bus.nack=false;
  bus.noRead=true;assert(!mux.select(1));bus.noRead=false;
  bus.wrongRead=true;assert(!mux.select(2));bus.wrongRead=false;
  assert(mux.select(2) && bus.reg==4);
  assert(mux.clear() && bus.reg==0);
  for(auto m:bus.masks) assert(!m || !(m&(m-1)));
}
