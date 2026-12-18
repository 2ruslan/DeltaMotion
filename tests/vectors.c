// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#ifdef _MSC_VER
#define _CRT_SECURE_NO_WARNINGS
#endif
#include "deltamotion_ab.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Fixture records contain an ASCII header followed by the minimum valid Y8
 * buffer, including padding between rows but none after the last row. */
int main(int argc, char **argv) {
    FILE *in = argc == 2 ? fopen(argv[1], "rb") : NULL;
    if (!in) return 1;
    dm_ab_detector d = {0}, packed = {0};
    unsigned w, h, stride, ms;
    char line[128];
    while (fgets(line, sizeof line, in)) {
        if (sscanf(line, "%u %u %u %u", &w, &h, &stride, &ms) != 4 ||
            stride < w || stride > 4096 || h < 28 || h > 4096) return 2;
        size_t n = (h - 1) * (size_t)stride + w;
        uint8_t *y = malloc(n), *pair = malloc(2*n);
        uint8_t mask[DM_AB_BYTES], other[DM_AB_BYTES];
        if (!y || !pair || fread(y, 1, n, in) != n) return 3;
        if (ms == 0 && (dm_ab_init(&d,w,h) || dm_ab_init(&packed,w,h))) return 4;
        int count = dm_ab_update(&d,y,n,stride,ms,mask);
        if (count < 0) return 5;
        if (!(w & 1)) {
            for (size_t i=0; i<n; ++i) {
                pair[2*i] = y[i];
                pair[2*i+1] = (uint8_t)(31*i + ms);
            }
            if (dm_ab_update_yuyv(&packed,pair,2*n,2*stride,ms,other) != count ||
                memcmp(mask,other,sizeof mask) || memcmp(&d,&packed,sizeof d)) return 6;
        }
        int moving = dm_ab_moving(&d);
        printf("%d %d %d ", count, moving, count>=DM_AB_THRESHOLD && !moving ? 100 : 400);
        for (unsigned i=0; i<sizeof mask; ++i) printf("%02x", (unsigned)mask[i]);
        putchar('\n');
        free(pair);
        free(y);
    }
    return ferror(in) || fclose(in);
}
