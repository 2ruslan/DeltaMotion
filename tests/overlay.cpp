// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "../components/deltamotion/overlay.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstring>

int main() {
  static uint8_t frame[240][320];
  uint16_t queue[DM_AB_CELLS];
  uint8_t mask[DM_AB_BYTES] = {};
  auto mark = [&](int x, int y) {
    int pos = y * DM_AB_SIDE + x;
    mask[pos / 8] |= 1 << (pos % 8);
  };
  auto draw = [&]() {
    memset(frame, 99, sizeof(frame));
    return esphome::deltamotion::draw_boxes(&frame[0][0], 320, 240, mask, queue);
  };
  assert(draw() == 0 && frame[0][0] == 99);
  mark(0, 0);
  mark(1, 1);  // diagonal neighbours form one box
  mark(27, 27);
  assert(draw() == 2);
  assert(frame[0][0] == 0 && frame[1][1] == 255);
  assert(frame[17][22] == 0 && frame[18][22] == 99);
  assert(frame[239][319] == 0 && frame[238][318] == 255);
  assert(frame[120][160] == 99);
  memset(mask, 255, sizeof(mask));
  assert(draw() == 1 && frame[0][319] == 0 && frame[239][0] == 0);
  assert(frame[120][160] == 99);
  for (int i = 0; i < 28; i += 2)
    for (int j = 0; j < 28; j += 2) mark(i,j);
  assert(draw() == 32);
  static uint8_t color[320 * 240 * 2];
  memset(color, 128, sizeof color);
  memset(mask, 0, sizeof mask);
  mark(0, 0);
  mark(27, 27);
  assert(esphome::deltamotion::draw_boxes(color, 320, 240, mask, queue, true) == 2);
  const uint8_t red[] = {58, 110, 58, 255};
  assert(!memcmp(color, red, 4) && !memcmp(color + sizeof color - 4, red, 4));
  assert(color[24] == 128 && color[320 * 240] == 128);
}
