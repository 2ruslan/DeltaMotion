// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#pragma once
#include "esphome/core/defines.h"
#ifdef USE_DM_PREVIEW
#include "esphome/components/camera/camera.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "deltamotion_ab.h"
#include <atomic>
#include "jpeg_control.h"

namespace esphome::deltamotion {
class PreviewFrame : public camera::CameraImage {
 public:
  uint8_t *data{nullptr};
  size_t length{0};
  uint8_t recipients{0};
  uint8_t *get_data_buffer() override { return data; }
  size_t get_data_length() override { return length; }
  bool was_requested_by(camera::CameraRequester r) const override { return recipients & (1U << r); }
  ~PreviewFrame() override { free(data); }
};

class MotionCamera final : public camera::Camera {
 public:
  void configure(binary_sensor::BinarySensor *motion, unsigned idle, unsigned confirm,
                 int threshold, bool boxes, int quality, bool color) {
    motion_ = motion;
    idle_ = idle;
    confirm_ = confirm;
    threshold_ = threshold;
    boxes_ = boxes;
    quality_ = quality;
    jpeg_.current = quality;
    color_ = color;
  }
  void set_excluded(const uint8_t *mask) { excluded_ = mask; }
  void setup() override;
  void dump_config() override;
  void reset_detector();
  void loop() override;
  void add_listener(camera::CameraListener *listener) override { listeners_.push_back(listener); }
  camera::CameraImageReader *create_image_reader() override;
  void request_image(camera::CameraRequester r) override { pending_ |= 1U << r; }
  void start_stream(camera::CameraRequester r) override;
  void stop_stream(camera::CameraRequester r) override;

 protected:
  static void worker_(void *arg);
  void capture_();
  std::vector<camera::CameraListener *> listeners_;
  binary_sensor::BinarySensor *motion_{nullptr};
  std::shared_ptr<PreviewFrame> image_;
  dm_ab_detector detector_{};
  const uint8_t *excluded_{nullptr};
  unsigned idle_{400}, confirm_{100};
  int threshold_{4}, quality_{70};
  bool color_{false}, boxes_{true}, previous_{false}, moving_{false}, valid_{false};
  int64_t start_{0}, due_{0}, last_{0};
  std::atomic<uint8_t> pending_{0}, streams_{0};
  uint8_t request_{0};
  enum Phase { READY, CAPTURING, COMPLETE };
  std::atomic<Phase> phase_{READY};
  TaskHandle_t worker_handle_{nullptr};
  bool reset_pending_{false};
  bool jpeg_ready_{false}, timed_out_{false};
  uint32_t detect_us_{0}, jpeg_us_{0};
  JpegQuality jpeg_{};
  unsigned stack_min_{6144};
  unsigned drawn_{0};
};
}  // namespace esphome::deltamotion
#endif
