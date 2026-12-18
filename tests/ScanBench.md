## Direct PSRAM scan experiment

AI Thinker ESP32-CAM, OV2640, 240 MHz, Arduino-ESP32 3.2.0, QVGA, two PSRAM buffers, Wi-Fi off. Each row reports median / nearest-rank p95 update time in microseconds. Bits in the variant ID select row traversal (1), forced specialization of the luma stride (2), four-pixel unrolling (4), and reciprocal multiplication with exact correction (8). Variant 6 is used in the C core.

| ID | Y8 | YUYV |
|---:|---:|---:|
|0|9801 / 9959|11871 / 13995|
|1|9718 / 10142|12104.5 / 14217|
|2|6841 / 7521|11406.5 / 13446|
|3|8278.5 / 8966|11171 / 13220|
|4|7300.5 / 7539|9496.5 / 11341|
|5|8128.5 / 8462|10527 / 12362|
|**6**|**6083.5 / 6678**|**8859 / 10493**|
|7|6545 / 7101|9271 / 10989|
|8|9903.5 / 10057|11967.5 / 14118|
|9|9838 / 10248|12159.5 / 14339|
|10|6953.5 / 7649|11442.5 / 13494|
|11|8366 / 9078|10828 / 12883|
|12|7386 / 7617|9588 / 11404|
|13|8169.5 / 8503|10573 / 12427|
|14|6161.5 / 6771|8912 / 10547|
|15|6594 / 7155|9330.5 / 11107|

All 16 variants matched on count, mask and detector state for 272 frames per format. Timing excludes the first 32 frames. Each variant ran first 15 times in the remaining 240. First-position medians for 0 and 6 were 9898 and 6071 µs (Y8), 11850 and 8848 µs (YUYV). No timed frame reached the motion threshold. These wall times include scheduling delays and exclude capture, rendering, JPEG and network costs. The selected change adds no frame buffer or persistent detector storage.

### Reproduction

Use a Git checkout containing commit 6a91758. From the repository root run the commands below with Python 3, pyserial, a C compiler and Arduino CLI. Repeat with `--yuyv` on the generator for color. Replace COM12 with the board port. Upload replaces the board firmware. The sketch stops after 272 frames and restarts on reset.

```sh
python tests/scan_bench.py
cc -O2 -std=c11 -Ibuild/ScanBench build/ScanBench/v*.c tests/scan_check.c -o build/scan_check
./build/scan_check
arduino-cli compile --fqbn esp32:esp32:esp32cam --library . --output-dir build/scan-out build/ScanBench
arduino-cli upload --fqbn esp32:esp32:esp32cam --port COM12 --input-dir build/scan-out build/ScanBench
python tests/scan_collect.py COM12
```
