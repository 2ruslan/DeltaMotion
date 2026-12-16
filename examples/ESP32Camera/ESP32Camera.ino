// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// AI Thinker ESP32-CAM with PSRAM, Arduino-ESP32 3.2.0.
// Open Serial Monitor at 115200 baud. Other boards need their own pin map.
#include <Arduino.h>
#include <esp_camera.h>
#include <esp_timer.h>
#include <DeltaMotion.h>

static constexpr unsigned W = 320, H = 240;
static dm_ab_detector detector;
static bool ready;
static int64_t startMs = -1, nextMs;

static bool startCamera() {
    camera_config_t config = {};
    config.pin_pwdn = 32; config.pin_reset = -1;
    config.pin_xclk = 0; config.pin_sccb_sda = 26; config.pin_sccb_scl = 27;
    config.pin_d0 = 5;  config.pin_d1 = 18; config.pin_d2 = 19; config.pin_d3 = 21;
    config.pin_d4 = 36; config.pin_d5 = 39; config.pin_d6 = 34; config.pin_d7 = 35;
    config.pin_vsync = 25; config.pin_href = 23; config.pin_pclk = 22;
    config.xclk_freq_hz = 20000000;
    config.ledc_timer = LEDC_TIMER_0; config.ledc_channel = LEDC_CHANNEL_0;
    config.pixel_format = PIXFORMAT_GRAYSCALE;
    config.frame_size = FRAMESIZE_QVGA;
    config.fb_count = 2;
    config.fb_location = CAMERA_FB_IN_PSRAM;
    config.grab_mode = CAMERA_GRAB_LATEST;
    esp_err_t err = esp_camera_init(&config);
    if (err != ESP_OK) {
        Serial.printf("CAM init failed 0x%x\n", (unsigned)err);
        return false;
    }
    Serial.printf("CAM pid=0x%04x %ux%u gray\n", esp_camera_sensor_get()->id.PID, W, H);
    return true;
}

void setup() {
    Serial.begin(115200);
    if (!psramFound()) {
        Serial.println("PSRAM required. Check the board selection.");
        return;
    }
    ready = dm_ab_init(&detector, W, H) == 0 && startCamera();
}

void loop() {
    if (!ready) {
        delay(1000);
        return;
    }
    if (esp_timer_get_time() / 1000 < nextMs) {
        delay(5);
        return;
    }

    camera_fb_t *frame = esp_camera_fb_get();
    const int64_t now = esp_timer_get_time() / 1000;
    nextMs = now + 400;
    if (!frame) {
        Serial.println("Camera capture failed");
        return;
    }

    int changed = -1;
    if (frame->format == PIXFORMAT_GRAYSCALE && frame->width == W &&
        frame->height == H && frame->len == W * H) {
        if (startMs < 0) startMs = now;
        const int64_t elapsed = now - startMs;
        const uint32_t ms = elapsed > UINT32_MAX ? UINT32_MAX : (uint32_t)elapsed;
        changed = dm_ab_update(&detector, frame->buf, frame->len, W, ms, nullptr);
    }
    esp_camera_fb_return(frame);
    if (changed < 0) {
        Serial.println("Expected a 320x240 grayscale frame");
        return;
    }

    const bool moving = dm_ab_moving(&detector);
    if (changed >= DM_AB_THRESHOLD && !moving) nextMs = now + 100;
    Serial.printf("changed=%d motion=%s\n", changed, moving ? "ON" : "OFF");
}
