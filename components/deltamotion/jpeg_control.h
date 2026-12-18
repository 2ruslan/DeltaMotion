// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace esphome::deltamotion {
struct JpegSink {
  uint8_t *data;
  size_t capacity;
  size_t size{0};
  bool overflow{false}, invalid{false};

  // esp32-camera can continue calling the sink after a short write.
  static size_t write(void *arg, size_t offset, const void *src, size_t len) {
    auto &s = *static_cast<JpegSink *>(arg);
    if (s.invalid || s.overflow) return 0;
    if (offset != s.size || (!src && len)) {
      s.invalid = true;
      return 0;
    }
    if (len > s.capacity - s.size) {
      s.overflow = true;
      return 0;
    }
    if (len) std::memcpy(s.data + offset, src, len);
    s.size += len;
    return len;
  }

  bool complete() const {
    return !invalid && !overflow && size >= 4 && data[0] == 0xff && data[1] == 0xd8 &&
           data[size - 2] == 0xff && data[size - 1] == 0xd9;
  }
};

struct JpegQuality {
  uint8_t current{70}, headroom{0}, used{0}, overflows{0};

  template<class Encoder>
  size_t encode(uint8_t *data, size_t capacity, unsigned ceiling, Encoder encoder) {
    overflows = 0;
    // One retry per frame limits delays to the motion detector.
    for (unsigned attempt = 0; attempt < 2; ++attempt) {
      JpegSink sink{data, capacity};
      used = current;
      bool ok = encoder(used, sink);
      if (sink.overflow) {
        ++overflows;
        headroom = 0;
        if (current <= 30) break;
        // Q75 can still exceed 48 KiB on a noisy QVGA YUYV frame.
        current = current > 75 ? 60 : (current > 45 ? current - 15 : 30);
        continue;
      }
      if (!ok || !sink.complete()) {
        headroom = 0;
        break;
      }
      if (current < ceiling && sink.size <= capacity * 4 / 5) {
        if (++headroom == 16) {
          current = current + 5u < ceiling ? current + 5u : ceiling;
          headroom = 0;
        }
      } else {
        headroom = 0;
      }
      return sink.size;
    }
    return 0;
  }
};
}  // namespace esphome::deltamotion
