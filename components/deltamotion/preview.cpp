// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "preview.h"
#ifdef USE_DM_PREVIEW
#include "overlay.h"
#include "esphome/core/log.h"
#include <esp_camera.h>
#include <esp_timer.h>
#include <esp_heap_caps.h>
#include <img_converters.h>

namespace esphome::deltamotion {
static const char *const TAG = "deltamotion";
static constexpr size_t CAPACITY = 48 * 1024;
static constexpr unsigned W = 320, H = 240;

class Reader final : public camera::CameraImageReader {
 public:
  void set_image(std::shared_ptr<camera::CameraImage> image) override {
    image_ = std::move(image);
    pos_ = 0;
  }
  size_t available() const override { return image_ ? image_->get_data_length() - pos_ : 0; }
  uint8_t *peek_data_buffer() override { return image_ ? image_->get_data_buffer() + pos_ : nullptr; }
  void consume_data(size_t n) override { pos_ += std::min(n, available()); }
  void return_image() override { image_.reset(); }
 private:
  std::shared_ptr<camera::CameraImage> image_;
  size_t pos_{0};
};

camera::CameraImageReader *MotionCamera::create_image_reader() { return new Reader(); }

void MotionCamera::start_stream(camera::CameraRequester r) {
  streams_ |= 1U << r;
  for (auto *listener : listeners_) listener->on_stream_start();
}
void MotionCamera::stop_stream(camera::CameraRequester r) {
  streams_ &= ~(1U << r);
  for (auto *listener : listeners_) listener->on_stream_stop();
}

void MotionCamera::dump_config() {
  ESP_LOGCONFIG(TAG, "DeltaMotion " DM_DETECTOR_VERSION " preview: %ux%u %s, grid %dx%d",
                W, H, color_ ? "YUYV" : "grayscale", DM_AB_SIDE, DM_AB_SIDE);
  ESP_LOGCONFIG(TAG, "  Idle %u ms, confirm %u ms, threshold %d cells", idle_, confirm_, threshold_);
  ESP_LOGCONFIG(TAG, "  Boxes %s, JPEG ceiling %d, buffer %u bytes in PSRAM",
                boxes_ ? "on" : "off", quality_, unsigned(CAPACITY));
  ESP_LOGCONFIG(TAG, "  Camera D0-D7: %d,%d,%d,%d,%d,%d,%d,%d", DM_PIN_D0, DM_PIN_D1, DM_PIN_D2,
                DM_PIN_D3, DM_PIN_D4, DM_PIN_D5, DM_PIN_D6, DM_PIN_D7);
  ESP_LOGCONFIG(TAG, "  XCLK %d SDA %d SCL %d VSYNC %d HREF %d PCLK %d PWDN %d RESET %d",
                DM_PIN_XCLK, DM_PIN_SDA, DM_PIN_SCL, DM_PIN_VSYNC, DM_PIN_HREF,
                DM_PIN_PCLK, DM_PIN_POWER_DOWN, DM_PIN_RESET);
  if (worker_handle_)
    ESP_LOGCONFIG(TAG, "  dm_cam minimum free stack: %u of 6144 bytes",
                  unsigned(uxTaskGetStackHighWaterMark(worker_handle_)));
}

// Called by ESPHome automations on the main loop. Only the loop consumes
// this flag, after the worker has relinquished the detector.
void MotionCamera::reset_detector() {
  reset_pending_ = true;
}

void MotionCamera::setup() {
  camera_config_t cfg{};
  cfg.pin_pwdn = DM_PIN_POWER_DOWN;
  cfg.pin_reset = DM_PIN_RESET;
  cfg.pin_xclk = DM_PIN_XCLK;
  cfg.pin_sccb_sda = DM_PIN_SDA;
  cfg.pin_sccb_scl = DM_PIN_SCL;
  cfg.pin_d0 = DM_PIN_D0; cfg.pin_d1 = DM_PIN_D1;
  cfg.pin_d2 = DM_PIN_D2; cfg.pin_d3 = DM_PIN_D3;
  cfg.pin_d4 = DM_PIN_D4; cfg.pin_d5 = DM_PIN_D5;
  cfg.pin_d6 = DM_PIN_D6; cfg.pin_d7 = DM_PIN_D7;
  cfg.pin_vsync = DM_PIN_VSYNC;
  cfg.pin_href = DM_PIN_HREF;
  cfg.pin_pclk = DM_PIN_PCLK;
  cfg.xclk_freq_hz = 20000000;
  cfg.ledc_timer = LEDC_TIMER_0;
  cfg.ledc_channel = LEDC_CHANNEL_0;
  cfg.pixel_format = color_ ? PIXFORMAT_YUV422 : PIXFORMAT_GRAYSCALE;
  cfg.frame_size = FRAMESIZE_QVGA;
  cfg.fb_count = 2;
  cfg.fb_location = CAMERA_FB_IN_PSRAM;
  cfg.grab_mode = CAMERA_GRAB_LATEST;
  image_ = std::make_shared<PreviewFrame>();
  image_->data = static_cast<uint8_t *>(heap_caps_malloc(CAPACITY, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (!image_->data || esp_camera_init(&cfg) != ESP_OK) {
    ESP_LOGE(TAG, "Camera or PSRAM initialization failed");
    image_.reset();
    mark_failed();
    return;
  }
  if (xTaskCreatePinnedToCore(worker_, "dm_cam", 6144, this, 1, &worker_handle_, 1) != pdPASS) {
    ESP_LOGE(TAG, "Camera task allocation failed");
    esp_camera_deinit();
    image_.reset();
    mark_failed();
    return;
  }
  last_ = esp_timer_get_time() / 1000;
}

void MotionCamera::capture_() {
  valid_ = jpeg_ready_ = false;
  detect_us_ = jpeg_us_ = drawn_ = 0;
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) return;
  const unsigned stride = color_ ? 2 * W : W;
  if (fb->buf && fb->format == (color_ ? PIXFORMAT_YUV422 : PIXFORMAT_GRAYSCALE) &&
      fb->width == W && fb->height == H && fb->len == stride * H) {
    const int64_t t = esp_timer_get_time();
    if (!detector_.initialized) {
      if (!detector_.width) dm_ab_init(&detector_, W, H);
      start_ = t;
      previous_ = false;
    }
    uint8_t mask[DM_AB_BYTES];
    const int64_t ms = (t - start_) / 1000;
    const auto update = color_ ? dm_ab_update_yuyv_excluding : dm_ab_update_excluding;
    const int count = update(&detector_, fb->buf, fb->len, stride,
                             ms > UINT32_MAX ? UINT32_MAX : uint32_t(ms), excluded_,
                             request_ && boxes_ ? mask : nullptr);
    const bool high = count >= threshold_;
    moving_ = high && previous_;
    due_ = t / 1000 + (high && !previous_ ? confirm_ : idle_);
    previous_ = high;
    valid_ = count >= 0;
    const int64_t detected = esp_timer_get_time();
    detect_us_ = detected - t;
    // Only explicit snapshots or active streams request JPEG output.
    if (request_ && valid_) {
      if (boxes_ && moving_)
        drawn_ = draw_boxes(fb->buf, W, H, mask, reinterpret_cast<uint16_t *>(image_->data), color_);
      image_->recipients = request_;
      image_->length = jpeg_.encode(image_->data, CAPACITY, quality_, [fb](uint8_t quality, JpegSink &sink) {
        return frame2jpg_cb(fb, quality, JpegSink::write, &sink);
      });
      jpeg_ready_ = image_->length != 0;
      jpeg_us_ = esp_timer_get_time() - detected;
    }
  }
  esp_camera_fb_return(fb);
}

void MotionCamera::worker_(void *arg) {
  auto *self = static_cast<MotionCamera *>(arg);
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    if (self->phase_.load() == CAPTURING) {
      self->capture_();
      self->phase_.store(COMPLETE);
    }
  }
}

void MotionCamera::loop() {
  const int64_t now = esp_timer_get_time() / 1000;
  const Phase phase = phase_.load();
  if (!timed_out_ && now - last_ > 3000) {
    timed_out_ = true;
    status_set_warning("Camera timeout");
    motion_->invalidate_state();
  }
  if (phase == CAPTURING) return;
  if (reset_pending_) {
    reset_pending_ = false;
    if (phase == COMPLETE) pending_ |= request_;
    if (detector_.width) dm_ab_reset(&detector_);
    previous_ = moving_ = false;
    due_ = 0;
    motion_->invalidate_state();
    ESP_LOGD(TAG, "Detector reset, waiting for baseline");
  } else if (phase == COMPLETE) {
    // ESP-IDF reports the lifetime minimum free stack in bytes.
    const unsigned available = uxTaskGetStackHighWaterMark(worker_handle_);
    if (available < stack_min_) {
      const bool low = available < 1024 && stack_min_ >= 1024;
      stack_min_ = available;
      if (low)
        ESP_LOGW(TAG, "Low dm_cam stack: %u bytes free", available);
      else
        ESP_LOGI(TAG, "dm_cam minimum free stack: %u of 6144 bytes", available);
    }
    if (!valid_ || timed_out_) {
      pending_ |= request_;
      motion_->invalidate_state();
      if (detector_.width) dm_ab_reset(&detector_);
      previous_ = moving_ = false;
      status_set_warning("No camera frame");
      due_ = now + 100;
      timed_out_ = false;
      last_ = now;
    } else {
      last_ = now;
      motion_->publish_state(moving_);
      if (request_ && jpeg_.overflows) {
        ESP_LOGD(TAG, "JPEG overflow x%u, last quality %u, next %u", jpeg_.overflows, jpeg_.used, jpeg_.current);
      }
      if (jpeg_ready_) {
        for (auto *listener : listeners_) listener->on_camera_image(image_);
      }
      if (request_ && !jpeg_ready_) {
        status_set_warning("JPEG encoding failed");
        pending_ |= request_;
      } else {
        status_clear_warning();
      }
      ESP_LOGV(TAG, "Motion %u boxes %u detector %u us preview %u us", moving_, drawn_, detect_us_, jpeg_us_);
    }
    phase_.store(READY);
  }
  if (reset_pending_ || now < due_) return;
  // Never overwrite bytes held by a slow API client. Detection continues.
  request_ = image_.use_count() == 1 ? (pending_.exchange(0) | streams_.load()) : 0;
  phase_.store(CAPTURING);
  xTaskNotifyGive(worker_handle_);
}
}  // namespace esphome::deltamotion
#endif
