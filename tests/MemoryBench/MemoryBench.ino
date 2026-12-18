// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// AI Thinker ESP32-CAM with PSRAM, Arduino-ESP32 3.2.0.
// Open Serial Monitor at 115200 baud. Other boards need their own pin map.
#include <Arduino.h>
#include <esp_camera.h>
#include <esp_timer.h>
#include <DeltaMotion.h>
#include <esp_heap_caps.h>
#include <esp_memory_utils.h>

static constexpr unsigned W = 320, H = 240;
static constexpr size_t N = W * H;
static dm_ab_detector ps, dr;
static uint8_t *internal;
static unsigned indexFrame;
static uint8_t maskPS[DM_AB_BYTES], maskDR[DM_AB_BYTES];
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
    delay(500);
    if (!psramFound() || !startCamera()) {
        Serial.println("FAIL camera or PSRAM");
        return;
    }
    internal = (uint8_t*)heap_caps_malloc(N, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!internal || !esp_ptr_internal(internal)) {
        Serial.printf("FAIL internal allocation, largest=%u\n",
                      (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
        return;
    }
    ready = !dm_ab_init(&ps,W,H) && !dm_ab_init(&dr,W,H);
    Serial.println("frame,ms,ps_first,ps_us,copy_us,dram_us,total_dram_us,changed,match");
}

void loop() {
    if (!ready || esp_timer_get_time()/1000 < nextMs) {
        delay(5);
        return;
    }
    camera_fb_t *fb = esp_camera_fb_get();
    if (!fb || fb->width!=W || fb->height!=H || fb->format!=PIXFORMAT_GRAYSCALE ||
        fb->len!=N || !esp_ptr_external_ram(fb->buf)) {
        if (fb) esp_camera_fb_return(fb);
        Serial.println("FAIL expected 320x240 grayscale in PSRAM");
        ready=false;
        return;
    }
    int64_t now=esp_timer_get_time()/1000;
    if (startMs<0) startMs=now;
    uint32_t ms=(uint32_t)(now-startMs);
    int psCount=-1, drCount=-1;
    unsigned psUs=0, drUs=0, copyUs=0;
    const bool psFirst=(indexFrame%2==0);
    for (int pass=0;pass<2;pass++) {
        int64_t t=esp_timer_get_time();
        if ((pass==0)==psFirst) {
            psCount=dm_ab_update(&ps,fb->buf,N,W,ms,maskPS);
            psUs=esp_timer_get_time()-t;
        } else {
            memcpy(internal,fb->buf,N);
            int64_t copied=esp_timer_get_time();
            drCount=dm_ab_update(&dr,internal,N,W,ms,maskDR);
            drUs=esp_timer_get_time()-copied;
            copyUs=copied-t;
        }
    }
    esp_camera_fb_return(fb);
    bool match=psCount>=0 && psCount==drCount && !memcmp(&ps,&dr,sizeof ps)
               && !memcmp(maskPS,maskDR,sizeof maskPS);
    Serial.printf("%u,%u,%u,%u,%u,%u,%u,%d,%u\n",indexFrame,ms,(unsigned)psFirst,
                  psUs,copyUs,drUs,copyUs+drUs,psCount,(unsigned)match);
    if (!match) {
        Serial.println("FAIL mismatch");
        ready=false;
        return;
    }
    nextMs=now+(psCount>=DM_AB_THRESHOLD && !dm_ab_moving(&ps)?100:400);
    if (++indexFrame==128) {
        Serial.println("DONE 128");
        ready=false;
    }
}
