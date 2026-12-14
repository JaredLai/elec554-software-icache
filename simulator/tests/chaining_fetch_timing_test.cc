#include <cassert>
#include <sstream>
#include "riscv/fetch_timing.h"
using mpact::sim::riscv::FetchTiming;
int main() {
 FetchTiming::Config c; c.mode="software"; c.manager_begin=0x1000; c.manager_end=0x2000;
 c.slots_begin=0x3000; c.slots_end=0x3100; c.backing_begin=0x4000; c.backing_end=0x5000;
 c.chain_write_begin=0x1100; c.chain_write_end=0x110c; c.sram=2;
 FetchTiming t(c);
 for(int b=0;b<13;b++) for(int w=0;w<8;w++) {
  t.Fetch(0x1000); t.Memory(0x4000+b*32+w*4,4,false);
  t.Fetch(0x1004); t.Memory(0x3000+w*4,4,true);
 }
 for(int i=0;i<15;i++) {t.Fetch(0x1100);t.Memory(0x3000,4,true);}
 t.ValidateRetirement(223); assert(t.valid());
 assert(t.estimated(223)==223+223+13*19+119);
 std::ostringstream out; t.Write(out,223,223);
 assert(out.str().find("\"copy_word_stores\":104")!=std::string::npos);
 assert(out.str().find("\"chain_word_stores\":15")!=std::string::npos);
 FetchTiming bad(c); bad.Fetch(0x1000);bad.Memory(0x3000,4,true);bad.ValidateRetirement(1);assert(!bad.valid());
 FetchTiming old(c);old.ValidateRetirement(0);assert(old.valid());
}
