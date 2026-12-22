// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "deltamotion_ab.h"
#include <string.h>

int dm_ab_init(dm_ab_detector *d,unsigned w,unsigned h) {
    if (!d || w<28 || h<28 || w>16384 || h>16384) return -1;
    memset(d,0,sizeof *d);
    d->width=(uint16_t)w; d->height=(uint16_t)h;
    return 0;
}

int dm_ab_reset(dm_ab_detector *d) {
    return d ? dm_ab_init(d,d->width,d->height) : -1;
}

int dm_ab_exclude_rect(const dm_ab_detector *d,uint8_t *excluded,
                       unsigned x0,unsigned y0,unsigned x1,unsigned y1) {
    if (!d || !excluded || x0>=x1 || y0>=y1 || x1>d->width || y1>d->height) return -1;
    unsigned last_row=(y1-1)*DM_AB_SIDE/d->height;
    unsigned last_col=(x1-1)*DM_AB_SIDE/d->width;
    for (unsigned row=y0*DM_AB_SIDE/d->height;row<=last_row;row++)
        for (unsigned col=x0*DM_AB_SIDE/d->width;col<=last_col;col++) {
            unsigned i=row*DM_AB_SIDE+col;
            excluded[i>>3]|=(uint8_t)(1u<<(i&7));
        }
    return 0;
}

/* Exact floor((x+rate/2)/rate), including negative values, without
 * depending on signed right shift. Q4 inputs stay within +/-16320. */
static inline int rounded(int x,unsigned shift) {
    return (int)(((unsigned)(x+32768)+(1u<<(shift-1)))>>shift)-(32768>>shift);
}

/* Keep step constant inside the pixel loop even with size optimization. */
#if defined(__GNUC__)
__attribute__((always_inline))
#endif
static inline int update_plane(dm_ab_detector *d,const uint8_t *y,size_t length,size_t stride,
                               uint32_t elapsed_ms,const uint8_t *excluded,uint8_t *mask,unsigned step) {
    if (!d || !y || !d->width || (mask && mask==excluded)) return -1;
    size_t row_bytes=(size_t)d->width*step;
    if (stride<row_bytes || length<row_bytes ||
        (length-row_bytes)/stride < (size_t)d->height-1) return -1;
    if (mask) memset(mask,0,DM_AB_BYTES);
    int count=0;
    unsigned i=0,top=0;
    for (unsigned r=1;r<=DM_AB_SIDE;r++) {
        unsigned bottom=(r*d->height+27)/28,left=0;
        for (unsigned c=1;c<=DM_AB_SIDE;c++,i++) {
            unsigned right=(c*d->width+27)/28;
            uint32_t sum=0;
            for (unsigned row=top;row<bottom;row++) {
                const uint8_t *p=y+row*stride+left*step;
                unsigned x=0, width=right-left;
                for (;x+4<=width;x+=4) {
                    const uint8_t *q=p+x*step;
                    sum+=q[0]+q[step]+q[2*step]+q[3*step];
                }
                for (;x<width;x++) sum+=p[x*step];
            }
            int v=(int)(sum/((bottom-top)*(right-left)))*16;
            left=right;
            if (!d->initialized) {
                /* Include the initial zero residual in the deviation estimate. */
                d->mean[i]=(uint16_t)v; d->dev[i]=(uint16_t)(elapsed_ms<2400?56:62);
                continue;
            }
            int diff=v-d->mean[i],absdiff=diff<0?-diff:diff;
            int limit=d->dev[i]*4;
            if (limit<192) limit=192;
            int changed=absdiff>=limit;
            if (changed) {
                if (!excluded || !(excluded[i>>3] & (1u<<(i&7)))) {
                    if (mask) mask[i>>3]|=(uint8_t)(1u<<(i&7));
                    count++;
                }
                absdiff=limit;
                diff=diff<0?-limit:limit;
            }
            unsigned shift=elapsed_ms<2400?3:(changed?7:5);
            d->mean[i]=(uint16_t)(d->mean[i]+rounded(diff,shift));
            d->dev[i]=(uint16_t)(d->dev[i]+rounded(absdiff-d->dev[i],shift));
        }
        top=bottom;
    }
    d->initialized=1;
    if (count<DM_AB_THRESHOLD) d->streak=0;
    else if (d->streak<2) d->streak++;
    return count;
}

int dm_ab_update(dm_ab_detector *d,const uint8_t *y,size_t length,size_t stride,
                 uint32_t elapsed_ms,uint8_t *mask) {
    return dm_ab_update_excluding(d,y,length,stride,elapsed_ms,NULL,mask);
}

int dm_ab_update_excluding(dm_ab_detector *d,const uint8_t *y,size_t length,size_t stride,
                           uint32_t elapsed_ms,const uint8_t *excluded,uint8_t *mask) {
    return update_plane(d,y,length,stride,elapsed_ms,excluded,mask,1);
}

int dm_ab_update_yuyv(dm_ab_detector *d,const uint8_t *data,size_t length,size_t stride,
                      uint32_t elapsed_ms,uint8_t *mask) {
    return dm_ab_update_yuyv_excluding(d,data,length,stride,elapsed_ms,NULL,mask);
}

int dm_ab_update_yuyv_excluding(dm_ab_detector *d,const uint8_t *data,size_t length,size_t stride,
                                uint32_t elapsed_ms,const uint8_t *excluded,uint8_t *mask) {
    if (!d || (d->width & 1)) return -1;
    return update_plane(d,data,length,stride,elapsed_ms,excluded,mask,2);
}

int dm_ab_moving(const dm_ab_detector *d) { return d && d->streak==2; }
