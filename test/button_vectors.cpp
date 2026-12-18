#include "remote_buttons.h"
#include <cassert>
#include <cstdio>
using namespace bridge;

int main() {
#ifdef LH_RUST_CONFIG
  ButtonBinding b;
  assert(lh_button_parse(-1,"disabled",&b) && b.pin==-1 && b.action==ButtonAction::Disabled);
  assert(lh_button_parse(3,"all_on",&b) && b.pin==3 && b.action==ButtonAction::AllOn);
  assert(lh_button_parse(48,"all_off",&b) && b.pin==48 && b.action==ButtonAction::AllOff);
  assert(!lh_button_parse(-2,"all_on",&b) && !lh_button_parse(49,"all_off",&b));
  assert(!lh_button_parse(3,"unknown",&b) && !lh_button_parse(3,nullptr,&b));
#endif
  ButtonBinding pair[2];
  for(int p=-1;p<=48;++p) for(int q=-1;q<=48;++q)
    for(unsigned a=0;a<4;++a) for(unsigned b=0;b<4;++b) {
      pair[0].pin=p; pair[1].pin=q;
      pair[0].action=ButtonAction(a); pair[1].action=ButtonAction(b);
      std::putchar(validButtonBindings(pair) | (validRemoteButtons(pair)<<1));
    }
  const uint32_t steps[]={0,1,39,40,41,199,200,4999,5000,5001};
  for(unsigned wake=0; wake<4; ++wake) for(unsigned seq=0;seq<1024;++seq) {
    for(auto step:steps) {
      uint32_t now=UINT32_MAX-100;
      RemotePress press(wake,now);
      ButtonDebouncer button;
      for(unsigned j=0;j<5;++j) {
        unsigned mask=(seq>>(2*j))&3;
        std::putchar(unsigned(press.poll(mask,now)) | (button.poll(!(mask&1),now)<<3));
        now+=step;
      }
    }
  }
}
