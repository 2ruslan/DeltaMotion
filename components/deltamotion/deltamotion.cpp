// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "esphome/core/defines.h"
#ifndef USE_DM_PREVIEW
#include "deltamotion.h"
#include <esp_timer.h>
#include "esphome/core/log.h"

namespace esphome::deltamotion {

static const char *const TAG = "deltamotion";

void DeltaMotion::dump_config() {
  ESP_LOGCONFIG(TAG, "DeltaMotion " DM_DETECTOR_VERSION " sensor: grayscale, grid %dx%d", DM_AB_SIDE, DM_AB_SIDE);
  ESP_LOGCONFIG(TAG, "  Idle %u ms, confirm %u ms, threshold %u cells",
                unsigned(idle_), unsigned(confirm_), unsigned(threshold_));
}

void DeltaMotion::reset_detector() {
  if (detector_.width) dm_ab_reset(&detector_);
  previous_ = false;
  due_ = 0;
  invalidate_state();
  ESP_LOGD(TAG, "Detector reset, waiting for baseline");
}

void DeltaMotion::setup() {
  camera_->add_listener(this);
  // Drain the camera queue continuously: a single request can return a frame
  // captured before the idle interval, delaying confirmation by another cycle.
  last_frame_ = esp_timer_get_time() / 1000;
  camera_->start_stream(camera::IDLE);
}

void DeltaMotion::loop() {
  if (!timed_out_ && esp_timer_get_time() / 1000 - last_frame_ > 3000) {
    timed_out_ = true;
    status_set_warning("Camera timeout");
    reset_detector();
  }
}

void DeltaMotion::on_camera_image(const std::shared_ptr<camera::CameraImage> &image) {
  const int64_t now = esp_timer_get_time() / 1000;
  last_frame_ = now;
  timed_out_ = false;
  if (now < due_) return;
  due_ = now + idle_;
  // The listener is registered on a typed ESP32Camera only. Borrow its frame
  // for this call; ESPHome owns both the image and the driver buffer.
  auto *frame = static_cast<esp32_camera::ESP32CameraImage *>(image.get())->get_raw_buffer();
  if (!frame || !frame->buf || frame->format != PIXFORMAT_GRAYSCALE ||
      frame->width < DM_AB_SIDE || frame->height < DM_AB_SIDE ||
      frame->width > 16384 || frame->height > 16384 ||
      frame->len != frame->width * frame->height) {
    status_set_warning("Expected packed grayscale");
    reset_detector();
    return;
  }
  if (detector_.width != frame->width || detector_.height != frame->height) {
    dm_ab_init(&detector_, frame->width, frame->height);
  }
  if (!detector_.initialized) {
    previous_ = false;
    start_ = now;
  }
  const int64_t elapsed = now - start_;
  const int count = dm_ab_update_excluding(&detector_, frame->buf, frame->len, frame->width,
                                 elapsed > UINT32_MAX ? UINT32_MAX : uint32_t(elapsed), excluded_, nullptr);
  status_clear_warning();
  const bool high = count >= threshold_;
  if (high && !previous_) due_ = now + confirm_;
  publish_state(high && previous_);
  previous_ = high;
}

}  // namespace esphome::deltamotion
#endif
