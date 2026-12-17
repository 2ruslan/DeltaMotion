// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#pragma once
#include "deltamotion_ab.h"

namespace esphome::deltamotion {

// Consume the change mask. Scratch is borrowed from the unused JPEG buffer.
inline unsigned draw_boxes(uint8_t *pixels, unsigned width, unsigned height,
                           uint8_t *mask, uint16_t *queue, bool color = false) {
  if (width < 8 * DM_AB_SIDE || height < 8 * DM_AB_SIDE || (color && (width & 1))) return 0;
  constexpr int N = DM_AB_SIDE;
  unsigned drawn = 0;
  auto take = [mask](int i) {
    const uint8_t bit = 1U << (i & 7);
    if (!(mask[i >> 3] & bit)) return false;
    mask[i >> 3] &= ~bit;
    return true;
  };
  for (int seed = 0; seed < N * N; ++seed) {
    if (!take(seed)) continue;
    int left = N, top = N, right = 0, bottom = 0;
    unsigned tail = 1;
    queue[0] = static_cast<uint16_t>(seed);
    for (unsigned head = 0; head < tail; ++head) {
      int x = queue[head] % N, y = queue[head] / N;
      if (x < left) left = x;
      if (x >= right) right = x + 1;
      if (y < top) top = y;
      if (y >= bottom) bottom = y + 1;
      for (int v = y ? y - 1 : 0; v <= y + 1 && v < N; ++v)
        for (int u = x ? x - 1 : 0; u <= x + 1 && u < N; ++u)
          if (take(v * N + u)) queue[tail++] = static_cast<uint16_t>(v * N + u);
    }
    // Match the detector's ceil-based cell boundaries. Use black/white/black
    // edges for contrast on both dark and bright backgrounds.
    unsigned x0 = (left * width + N - 1) / N, x1 = (right * width + N - 1) / N - 1;
    unsigned y0 = (top * height + N - 1) / N, y1 = (bottom * height + N - 1) / N - 1;
    if (color) {
      // YUYV shares chroma between two horizontal pixels. Align both sides
      // to pairs so the box cannot tint a neighbouring pixel. Red tuned for the esp32-camera 2.1.7 YUV conversion.
      x0 &= ~1U;
      x1 |= 1U;
      auto red_pair = [pixels, width](unsigned x, unsigned y) {
        auto *p = pixels + 2 * (y * width + x);
        p[0] = 58; p[1] = 110; p[2] = 58; p[3] = 255;
      };
      for (unsigned y = y0; y <= y1; ++y) {
        if (y < y0 + 3 || y > y1 - 3) {
          for (unsigned x = x0; x < x1; x += 2) red_pair(x, y);
        } else {
          red_pair(x0, y);
          red_pair(x0 + 2, y);
          red_pair(x1 - 3, y);
          red_pair(x1 - 1, y);
        }
      }
    } else for (unsigned k = 0; k < 4; ++k) {
      uint8_t value = (k == 1 || k == 2) ? 255 : 0;
      for (unsigned x = x0 + k; x <= x1 - k; ++x)
        pixels[(y0 + k) * width + x] = pixels[(y1 - k) * width + x] = value;
      for (unsigned y = y0 + k; y <= y1 - k; ++y)
        pixels[y * width + x0 + k] = pixels[y * width + x1 - k] = value;
    }
    if (++drawn == 32) break;
  }
  return drawn;
}

}  // namespace esphome::deltamotion
