// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include <deltamotion_ab.h>
#include <string.h>

static dm_ab_detector detector;
static uint8_t frame[28 * 28];

void setup() {
    Serial.begin(115200);
    dm_ab_init(&detector, 28, 28);
    for (unsigned i = 0; i < 4; ++i) {
        memset(frame, 100, sizeof frame);
        if (i == 1 || i == 2) memset(frame, 200, 4);
        const uint32_t times[] = {0, 2400, 2500, 2900};
        int changed = dm_ab_update(&detector, frame, sizeof frame, 28, times[i], NULL);
        if (changed >= 0) Serial.println(dm_ab_moving(&detector));
    }
}
void loop() {}
