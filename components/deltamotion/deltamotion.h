// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "esphome/core/defines.h"
#ifndef USE_DM_PREVIEW
#pragma once

#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/esp32_camera/esp32_camera.h"
#include "deltamotion_ab.h"

namespace esphome::deltamotion {

class DeltaMotion final : public binary_sensor::BinarySensor,
                          public Component, public camera::CameraListener {
 public:
  void configure(esp32_camera::ESP32Camera *cam, uint32_t idle, uint32_t confirm, uint16_t threshold) {
    camera_ = cam;
    idle_ = idle;
    confirm_ = confirm;
    threshold_ = threshold;
  }
  void set_excluded(const uint8_t *mask) { excluded_ = mask; }
  void setup() override;
  void dump_config() override;
  void reset_detector();
  void loop() override;
  void on_camera_image(const std::shared_ptr<camera::CameraImage> &image) override;

 protected:
  esp32_camera::ESP32Camera *camera_{nullptr};
  dm_ab_detector detector_{};
  const uint8_t *excluded_{nullptr};
  uint32_t idle_{400}, confirm_{100};
  uint16_t threshold_{DM_AB_THRESHOLD};
  int64_t start_{0}, due_{0}, last_frame_{0};
  bool previous_{false}, timed_out_{false};
};

}  // namespace esphome::deltamotion
#endif
