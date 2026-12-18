// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "../components/deltamotion/jpeg_control.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
using namespace esphome::deltamotion;

int main() {
  uint8_t data[9]{};
  data[8] = 42;
  const uint8_t jpeg[] = {0xff,0xd8,1,2,3,4,0xff,0xd9};
  JpegQuality q{90};
  unsigned calls = 0;
  auto stress = [&](unsigned quality, JpegSink &sink) {
    ++calls;
    assert(JpegSink::write(&sink,0,jpeg,8)==8);
    if (quality > 60) {
      assert(!JpegSink::write(&sink,8,jpeg,1));
      assert(!JpegSink::write(&sink,8,nullptr,0));
    }
    return true;
  };
  assert(q.encode(data,8,90,stress)==8);
  assert(q.used==60 && q.current==60 && calls==2 && q.overflows==1 && data[8]==42);
  auto small = [](unsigned, JpegSink &s) {
    const uint8_t bytes[] = {0xff,0xd8,0xff,0xd9};
    JpegSink::write(&s,0,bytes,2);
    JpegSink::write(&s,2,bytes+2,2);
    JpegSink::write(&s,4,nullptr,0);
    return true;
  };
  for (int i=0;i<15;i++) assert(q.encode(data,8,63,small)==4 && q.current==60);
  assert(q.encode(data,8,63,small)==4 && q.current==63);
  calls=0;
  auto fail = [&](unsigned, JpegSink &s) {
    ++calls;
    JpegSink::write(&s,0,jpeg,9);
    return false;
  };
  assert(q.encode(data,8,63,fail)==0 && calls==2 && q.current==33);
  assert(q.encode(data,8,63,fail)==0 && calls==4 && q.current==30);
  assert(q.encode(data,8,63,fail)==0 && calls==5 && q.current==30);
  assert(q.encode(data,8,63,small)==4 && data[8]==42);
  q.current=70;
  assert(!q.encode(data,8,70,[](unsigned,JpegSink &){ return false; }));
  assert(q.current==70 && !q.overflows);
  JpegSink s{data,8};
  assert(!JpegSink::write(&s,0,nullptr,1) && s.invalid);
  JpegSink truncated{data,8};
  JpegSink::write(&truncated,0,jpeg,5);
  assert(!truncated.complete());
  assert(!JpegSink::write(&truncated,7,jpeg,1) && truncated.invalid);
}
