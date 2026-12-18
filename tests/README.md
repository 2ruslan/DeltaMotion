# DeltaMotion test suite

Run from the repository root with Python 3.11+, CMake 3.20+, a C99 and C++17 toolchain, and JDK 17.

```sh
python -m pip install numpy
python tests/run.py
```

This builds the C and overlay tests in Release mode, checks copies of the ESPHome core and tests Python and Java. NumPy is optional locally and installed in CI. To refresh the two ESPHome files after deliberately changing src, run `python tools/sync_core.py --sync`.

## Cross-language regression cases

The runner writes a temporary stream of 159 deterministic frames. Each record begins with an ASCII width, height, byte stride and elapsed milliseconds, separated by spaces and terminated by LF. The following Y8 buffer ends at the last visible pixel. Timestamp zero starts a new detector. Cases cover padding, uneven cell sizes, both signs of brightness changes, the warm-up boundary, confirmation, minimum dimensions, 320×240 and UINT32_MAX.

Each line in ab1_slow.txt contains count, motion (0/1), next delay in ms and 98 mask bytes in hexadecimal, low bit first per byte. Expected values were captured from the C implementation at fa15c87, checked against Java and Python and anchored by hand-checked transitions. Java also checks a direct ByteBuffer with offset 3. On even widths the C runner checks YUYV against Y8, including the model state. These synthetic inputs are separate from the historical CDnet comparison.

Only when intentionally changing behavior, run `python tests/run.py --write-reference` and review the changes. The option requires all ports to agree. CI never updates expectations.

## ESPHome

In a separate Python 3.12 environment with ESPHome 2026.12.0, run `python tests/test_esphome.py -v`. This validates the local component in sensor, grayscale preview and color preview configurations and rejects invalid settings. No board or Wi-Fi credentials are needed. Configuration validation does not compile firmware.

## Optional ESP32-CAM benchmark

[MemoryBench](../extras/MemoryBench/MemoryBench.ino) targets AI Thinker ESP32-CAM with PSRAM, Arduino-ESP32 3.2.0. Serial output is numeric at 115200 baud. It requires one contiguous 76,800-byte internal buffer and two independent detector states. The same camera frame and timestamp go to both detectors in alternating order. The sketch stops after 128 frames or a mismatch. It transmits no images.

Exclude samples before 2400 ms. Compare medians and p95 separately by ps_first, then compare ps_us against dram_us and total_dram_us (including copy_us). Verify match=1 for every frame. A faster internal update alone does not establish a benefit for the entire pipeline.
