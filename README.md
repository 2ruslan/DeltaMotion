# DeltaMotion

**Detector version: AB1 Slow** · [Українською](README.uk.md) · [PolyForm Noncommercial 1.0.0](LICENSE)

DeltaMotion detects changes in a fixed camera view using an adaptive 28×28 background model. Cells with large changes learn more slowly after warm-up. The C99 library borrows an 8-bit grayscale or Y plane for one call and allocates no heap memory. Use one detector per stream. A stationary object can eventually become part of the background.

## Integration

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

The package version for build tools is 0.1.0. The detector version is available as `DM_DETECTOR_VERSION`. DeltaMotion originated in the delta2system project.
