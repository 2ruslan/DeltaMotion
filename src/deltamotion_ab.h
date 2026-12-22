// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#ifndef DELTAMOTION_AB_H
#define DELTAMOTION_AB_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define DM_DETECTOR_VERSION "AB1 Slow"
#define DM_AB_SIDE 28
#define DM_AB_CELLS 784
#define DM_AB_BYTES 98
#define DM_AB_THRESHOLD 4
typedef struct {
    uint16_t mean[DM_AB_CELLS], dev[DM_AB_CELLS]; /* Q4 */
    uint16_t width, height;
    uint8_t initialized, streak;
} dm_ab_detector;
/* One state per stream. Both dimensions must be in [28, 16384]. */
int dm_ab_init(dm_ab_detector *d,unsigned w,unsigned h);
/* Reset a previously initialized detector, retaining width and height.
 * Returns 0 on success, -1 for NULL or invalid dimensions. Restart elapsed_ms
 * at zero on the next frame. Caller-owned masks are updated on that frame. */
int dm_ab_reset(dm_ab_detector *d);
/* elapsed_ms is relative to the first frame. Optional mask: 98 bytes, LSB first.
 * Returns number of changed cells, -1 on invalid input, 0 on initialization. */
int dm_ab_update(dm_ab_detector *d,const uint8_t *y,size_t length,size_t stride,
                 uint32_t elapsed_ms,uint8_t *mask);
/* Packed Y0 U Y1 V with even width. Stride and length are in bytes. */
int dm_ab_update_yuyv(dm_ab_detector *d,const uint8_t *data,size_t length,size_t stride,
                      uint32_t elapsed_ms,uint8_t *mask);
/* Add cells touching pixels in [x0,x1) x [y0,y1) to a zero-initialized
 * DM_AB_BYTES map. Returns -1 for invalid bounds, 0 on success. */
int dm_ab_exclude_rect(const dm_ab_detector *d,uint8_t *excluded,
                       unsigned x0,unsigned y0,unsigned x1,unsigned y1);
/* Set bits in excluded suppress counts, output bits and confirmation, while
 * background learning continues. Use separate DM_AB_BYTES maps, row-major,
 * LSB first. NULL excluded enables all cells. */
int dm_ab_update_excluding(dm_ab_detector *d,const uint8_t *y,size_t length,size_t stride,
                           uint32_t elapsed_ms,const uint8_t *excluded,uint8_t *mask);
int dm_ab_update_yuyv_excluding(dm_ab_detector *d,const uint8_t *data,size_t length,size_t stride,
                                uint32_t elapsed_ms,const uint8_t *excluded,uint8_t *mask);
int dm_ab_moving(const dm_ab_detector *d);
#ifdef __cplusplus
}
#endif
#endif
