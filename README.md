# DeltaMotion

**Detector version: AB1 Slow** · [Українською](README.uk.md) · [PolyForm Noncommercial 1.0.0](LICENSE)

DeltaMotion detects changes in a fixed camera view using an adaptive 28×28 background model. Cells with large changes learn more slowly after warm-up. The C99 library borrows an 8-bit grayscale or Y plane for one call and allocates no heap memory. Use one detector per stream. A stationary object can eventually become part of the background.

[Arduino IDE](#arduino-ide) · [ESPHome](#esphome) · [Android](#android) · [Python](#python) · [31-video benchmark](#cdnet-2014) · [ESP32-CAM](#esp32-cam)

## Arduino IDE

Install [DeltaMotion ZIP (main)](https://github.com/2ruslan/DeltaMotion/archive/refs/heads/main.zip) via **Sketch → Include Library → Add .ZIP Library**. Include `<DeltaMotion.h>` in your sketch. The [Basic](examples/Basic/Basic.ino) example runs without a camera.

For [ESP32Camera](examples/ESP32Camera/ESP32Camera.ino), install **esp32 by Espressif Systems** (tested with 3.2.0), select **AI Thinker ESP32-CAM** with PSRAM, then open **File → Examples → DeltaMotion → ESP32Camera**. Other boards need a different pin map. After uploading, open Serial Monitor at **115200 baud**. The sketch processes 320×240 grayscale frames locally. It prints the changed cell count and confirmed motion state. No Wi-Fi is required.

## ESPHome

### Live camera with motion boxes

For a [color preview with red boxes](esphome/esp32-cam-color.yaml), set `color: true` under `deltamotion:`. The default is grayscale. Both modes accept `draw_boxes: false`. Rebuild and flash after changing YAML. The detector reads brightness directly from YUYV before drawing. Two 320×240 color buffers need 150 KiB more PSRAM than grayscale. Only stream requests and explicit snapshots trigger JPEG compression, including snapshots requested automatically by a dashboard. Detection continues with no viewer.

Use [esp32-cam-preview.yaml](esphome/esp32-cam-preview.yaml) for an AI Thinker ESP32-CAM with OV2640 and PSRAM. Keep your node name, network, API key and existing OTA settings. The top-level `deltamotion:` section owns the camera and the detection sensor. Remove the previous `esp32_camera:`, its dedicated camera I²C bus and the `platform: deltamotion` sensor when switching. This mode uses ESP-IDF. On classic ESP32, omitting `camera_pins` selects AI Thinker wiring.

For another parallel camera, set `deltamotion.camera_pins` as in the [AI Thinker example](esphome/esp32-cam-color.yaml) or [XIAO ESP32S3 Sense example](esphome/xiao-esp32s3-sense.yaml). ESP32-S3 requires an explicit map. Match the board and PSRAM settings to your module. List all eight data pins in D0–D7 order (sensor Y2–Y9), plus `xclk`, `sda`, `scl`, `vsync`, `href` and `pclk`. Omit `power_down` or `reset` if disconnected. A custom map replaces the entire default. The camera owns its SCCB pins and uses a 20 MHz clock. Check the [Espressif pin maps](https://github.com/espressif/arduino-esp32/blob/master/libraries/ESP32/examples/Camera/CameraWebServer/camera_pins.h) against your board revision.

Home Assistant exposes **DeltaMotion Camera** and **Camera Motion**. Open the live view to request JPEG frames. In grayscale mode the camera samples at 320×240 every 400 ms and confirms a change after 100 ms. On confirmed motion, each group of adjacent changed cells gets a black and white outline (up to 32 groups). Boxes indicate changes in the image, not recognized people. Set `draw_boxes: false` for a clean preview. JPEG quality ranges from 30 to 90. Sending frames is optional and only happens on request. A slow reader may skip frames while detection continues.

For the combined camera, `quality` sets the starting value and ceiling (30–90, default 70). If a JPEG exceeds 48 KiB, the encoder drops quality by 15 points per overflow, clamping the result to 30–60. It retries the same frame at most once. An incomplete image is discarded and detection continues. After 16 consecutive images at or below 80% of capacity, quality rises by 5 points up to the ceiling.

The ESPHome log reports new minimum free stack values for the 6144-byte `dm_cam` task at INFO and warns when the minimum first falls below 1024 bytes. DEBUG shows JPEG overflows and the next quality setting. These diagnostics require no extra YAML.

### Motion sensor only

The [AI Thinker ESP32-CAM example](esphome/esp32-cam.yaml) exposes **Camera Motion** to Home Assistant over the encrypted ESPHome API. Raw frames stay on the board. This configuration requires PSRAM and does not provide a JPEG stream.

1. Copy the YAML into ESPHome. Set `wifi_ssid`, `wifi_password` and the node's unique `api_encryption_key` in `secrets.yaml`.
2. Validate and install the firmware. Add the device through the ESPHome integration in Home Assistant.
3. For an existing node, keep its network and API settings. Set `internal: true`, `pixel_format: grayscale`, `jpeg_quality: 0` and `max_framerate: 10 fps` on your `esp32_camera`. Merge the sections below, replacing `cam` with its ID.

```yaml
external_components:
  - source: github://2ruslan/DeltaMotion@main
    components: [deltamotion]

binary_sensor:
  - platform: deltamotion
    id: motion_detector
    camera_id: cam
    name: "Camera Motion"
    idle_interval: 400ms
    confirm_interval: 100ms
    threshold: 4
```

The camera runs continuously. The detector samples the next frame after the interval expires. Two consecutive samples with at least four changed cells confirm motion. The first positive schedules a faster confirmation. One negative turns motion off. Use the standard `delayed_off` binary sensor filter to hold the signal longer. Lowering `threshold` (1–784 cells) increases sensitivity. After three seconds without frames the state becomes unknown. The next valid frame initializes a fresh background.

Compiled with ESPHome 2026.12.0 and ESP-IDF 6.1.1. The Arduino measurements below exclude ESPHome and networking. For local development use `source: ../components` in the example and run `python tests/test_esphome.py` with ESPHome installed. Run `python tools/sync_core.py` to verify that the bundled AB1 Slow sources match `src/`.

### Diagnostics and background reset

With `logger.level: DEBUG`, ESPHome prints the DeltaMotion version, grid, intervals and threshold at startup. Combined preview also reports the pixel format, GPIO map, JPEG limit and worker stack. To relearn a scene after moving the camera, add this optional top-level button to the preview example.

```yaml
button:
  - platform: template
    name: "Relearn camera background"
    on_press:
      - lambda: 'id(cam).reset_detector();'
```

For the sensor-only example use `id(motion_detector).reset_detector();` instead. Call from an ESPHome automation on the main loop. Preview waits for the current capture to finish. Motion becomes unknown until the next valid frame sets a new baseline. Warm-up restarts and no reboot is needed.

## Exclusion zones

To ignore a moving branch in the top right of a 320×240 frame, add the rectangle below. Coordinates start at the top left in pixels. The right and bottom edges are exclusive. Every overlapping cell is excluded from the count, output mask and motion confirmation. Its background still learns. The camera image remains visible.

```c
// After dm_ab_init(&detector, 320, 240)
uint8_t excluded[DM_AB_BYTES] = {0};
dm_ab_exclude_rect(&detector, excluded, 240, 0, 320, 60);
// On each frame
int count = dm_ab_update_excluding(&detector, y, length, stride, elapsed_ms, excluded, NULL);
```

In C and Arduino, reuse the 98-byte map across frames. Add rectangles with repeated calls (0 on success, −1 on invalid bounds). Use a separate output buffer in place of `NULL` for the motion map. For packed YUYV use `dm_ab_update_yuyv_excluding`. Pass a null exclusion map or use the original update functions to process all cells.

In Python call `detector.exclude_rect(240, 0, 320, 60)` and in Java call `detector.excludeRect(240, 0, 320, 60)`. Rectangles accumulate and survive reset. Clear them with `clear_exclusions()` or `clearExclusions()`, respectively.

In ESPHome place this option alongside `threshold` in the preview or binary sensor configuration. Use zero-based **28×28 grid cells** for position and size. Each rectangle must fit inside the grid.

```yaml
exclude_zones:
  - {x: 21, y: 0, width: 7, height: 7}
```

## Android

Copy [DeltaMotion.java](android/deltamotion/DeltaMotion.java) into `app/src/main/java/deltamotion/`. The Java implementation needs no JNI. Reuse the detector and the camera buffers. The following example assumes tightly packed NV21.

```java
import deltamotion.DeltaMotion;

class Stream {
    final DeltaMotion detector = new DeltaMotion(320, 240);

    boolean sample(byte[] nv21, long elapsedMs) {
        detector.update(nv21, 320, elapsedMs, null);
        return detector.moving();
    }
}
```

Use `detector.nextDelayMs()` to schedule the next sample. See the [legacy Camera callback](android/example/MotionPreview.java) for NV21 buffer recycling. For Camera2, pass the Y plane's `getBuffer()` and `getRowStride()` to `update` with pixel stride 1. Match the buffer start and dimensions to the image region. Process before closing the image. The app manages permissions, preview and camera lifecycle.

## Python

Copy [deltamotion.py](python/deltamotion.py) next to your script. The standard-library implementation accepts contiguous 8-bit grayscale buffers, including C-contiguous NumPy uint8 arrays. Pass the row stride in bytes. The mask is optional.

```python
from deltamotion import DeltaMotion

detector = DeltaMotion(320, 240)
mask = bytearray(98)

def sample(gray, elapsed_ms):
    changed = detector.update(gray, 320, elapsed_ms, mask)
    return changed, detector.moving, detector.next_delay_ms
```

Both ports matched C on all 7,840 sampled frames across 31 videos, including changed-cell counts, masks and confirmed decisions. Java byte arrays and direct buffers were checked on a desktop JVM. The camera example was compiled to DEX for Android API 24. The earlier Nexus panel used Regional R3. AB1 Slow has yet to be measured on that tablet.

## C integration

Call `dm_ab_reset(&detector)` on an initialized detector to clear the learned background and motion streak while keeping the dimensions. It returns 0 on success or -1 for a null pointer or invalid dimensions. Restart `elapsed_ms` at zero. The next valid update refreshes the caller's mask. Serialize reset with updates and reads of the same detector.

Compile `src/deltamotion_ab.c` and add `src` to the include path, or use CMake with `add_subdirectory` and link the `deltamotion` target. The [Arduino example](examples/Basic/Basic.ino) prints 0, 0, 1, 0.

```c
#include "deltamotion_ab.h"

static dm_ab_detector detector;

int start_camera_stream(unsigned width, unsigned height) {
    return dm_ab_init(&detector, width, height);
}

int process_frame(const uint8_t *y, size_t length, size_t stride,
                  uint32_t elapsed_ms, unsigned *next_ms) {
    int count = dm_ab_update(&detector, y, length, stride, elapsed_ms, NULL);
    if (count < 0) return -1;
    int moving = dm_ab_moving(&detector);
    *next_ms = count >= DM_AB_THRESHOLD && !moving ? 100 : 400;
    return moving;
}
```

Initialize once and check for return value 0. Width and height each range from 28 to 16384 pixels. Reinitialize after moving the camera or resizing frames. Stride is the distance in bytes between row starts. Pass elapsed milliseconds since the first frame, saturating at UINT32_MAX. The first 2400 ms use faster background learning. Schedule the next capture in the caller.

Two consecutive samples with at least four changed cells confirm motion. An optional 98-byte buffer in place of NULL receives one bit per cell, row-major, least significant bit first. The caller owns all buffers. See the [C API](src/deltamotion_ab.h).

## Build and test

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

The package version for build tools is 0.2.0. The detector version is available as `DM_DETECTOR_VERSION`. DeltaMotion originated in the delta2system project.

## CDnet 2014

On 31 [CDnet 2014](https://changedetection.net/dataset2014/) videos, **AB1 Slow scored 87.12% F1 and 84.43% accuracy**. Of 59,808 labeled frames, 31,475 were true positives, 19,023 true negatives, 3,878 false positives and 5,432 misses. The first 21 scenes were used during development. On 10 additional scenes with settings held fixed, F1 was 88.00% for AB1 Slow and 87.26% for DVR-Scan. DVR-Scan had fewer false alarms there (12.72% vs 20.44% FPR).

| Profile | F1 % | Accuracy % | Recall % | FPR % | State B | Hz | µs/call | CPU % |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| **DeltaMotion AB1 Slow** | 87.12 | 84.43 | 85.28 | 16.93 | 3144 | 2.58 | 122 | 0.045 |
| DVR-Scan | 85.39 | 82.36 | 83.53 | 19.52 | 4684800 | 25.00 | 3733 | 7.669 |
| Frigate | 78.59 | 66.44 | 99.82 | 87.36 | 53300 | 5.01 | 773 | 0.342 |
| ViBe | 78.42 | 69.58 | 89.54 | 62.58 | 2311764 | 25.00 | 1421 | 3.135 |
| OpenCV KNN | 73.36 | 70.71 | 65.37 | 20.68 | 3686400 | 25.00 | 4573 | 9.532 |
| OpenCV MOG2 | 72.34 | 69.85 | 63.89 | 20.54 | 4684800 | 25.00 | 3394 | 6.951 |
| RunningAvg | 70.68 | 63.66 | 70.99 | 48.16 | 76800 | 25.00 | 304 | 0.848 |
| PixelDiff | 57.52 | 52.55 | 52.05 | 46.63 | 76800 | 25.00 | 226 | 0.679 |
| BlockDiff 40 | 49.19 | 57.47 | 33.36 | 3.66 | 1600 | 25.00 | 127 | 0.302 |
| ESP-DL example | 46.01 | 40.72 | 40.93 | 59.61 | 76800 | 25.00 | 596 | 0.496 |
| Eloquent proxy | 9.07 | 40.36 | 4.82 | 2.38 | 4800 | 25.00 | 198 | 0.432 |

- **Scoring.** The same grayscale frames and spatial masks were used for every profile. Each video starts with 60 unscored warm-up frames. Any foreground pixel in the evaluated region makes a frame positive. Ambiguous frames without foreground are excluded. Stationary objects may still be labeled foreground. Metrics pool frames across scenes. FPR is the percentage of negative frames triggering a signal.
- **Scheduling.** The PC harness replays one profile at a time on a 25 Hz timeline. Adaptive profiles sample every 400 ms with a 100 ms confirmation check. The previous decision is held between samples. Frigate uses its motion stage at 5 Hz. DVR-Scan uses a frame score threshold of 0.15 with two consecutive hits before clip padding. ESP-DL example and Eloquent proxy are desktop comparisons. Only AB1 Slow ships here.
- **Resources.** State is measured or estimated for 320×240 and excludes camera buffers, exported masks and runtime overhead. OpenCV and DVR-Scan use model estimates. Frigate counts primary arrays. Mean wall time per call excludes warm-up. CPU % is measured process CPU seconds divided by 2,961.6 seconds of nominal video, expressed as a percentage of one core, including warm-up and map compression. Different sampling rates affect this comparison. These are desktop C and comparison harness results on an Intel Core i7-4790K. Java and Python performance will differ.

## ESP32-CAM

C AB1 Slow on ESP32-CAM at 240 MHz, 2 MiB PSRAM, 320×240 grayscale. Four 16-second runs from the repeat session. The last column divides total detector time by run duration, excluding camera acquisition.

| Sampling | Calls | Mean ms | Max ms | Detector time |
|---|---:|---:|---:|---:|
| 400/100 ms | 40 | 8.091 | 8.196 | 2.023% |
| 400/100 ms + 64×64 | 41 | 7.923 | 8.231 | 2.030% |
| 10 Hz (1) | 160 | 8.089 | 8.249 | 8.088% |
| 10 Hz (2) | 160 | 7.960 | 8.249 | 7.959% |

The controlled test added a moving 64×64 patch to camera frames for eight seconds. The first confirmed sample came 100 ms after onset. Across 401 calls there were no frame errors or missed deadlines. The C state occupied 3,144 bytes. With the camera running, free internal heap fell from 224,972 to 221,768 bytes on allocation. These short runs measure execution cost and timing. They do not establish accuracy on real-world ESP scenes.
