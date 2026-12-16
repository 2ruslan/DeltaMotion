// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "deltamotion_ab.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <string.h>

int main(void) {
    static dm_ab_detector d;
    uint8_t frame[28*32], bits[DM_AB_BYTES];
    assert(dm_ab_init(&d,27,28)==-1);
    assert(dm_ab_init(&d,28,28)==0);
    memset(frame,100,sizeof frame);
    memset(bits,255,sizeof bits);
    assert(dm_ab_update(&d,frame,sizeof frame,32,0,bits)==0);
    assert(d.dev[0]==56 && bits[0]==0 && bits[97]==0);
    memset(frame,200,4);
    assert(dm_ab_update(&d,frame,sizeof frame,32,2400,bits)==4);
    assert(d.mean[0]==1602 && d.dev[0]==57 && d.mean[4]==1600);
    assert(!dm_ab_moving(&d) && bits[0]==15);
    assert(dm_ab_update(&d,frame,25,32,2500,bits)==-1);
    assert(bits[0]==15 && !dm_ab_moving(&d));
    assert(dm_ab_update(&d,frame,sizeof frame,32,2500,NULL)==4);
    assert(dm_ab_moving(&d));
    memset(frame,100,4);
    frame[27*32+27]=0;
    assert(dm_ab_update(&d,frame,sizeof frame,32,2900,bits)==1);
    assert(bits[97]==128 && !dm_ab_moving(&d));
    return 0;
}
