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
    /* Padded YUYV must agree with Y8 even if chroma changes every frame. */
    static dm_ab_detector color;
    uint8_t packed[28*64], other[DM_AB_BYTES];
    assert(dm_ab_init(&d,28,28)==0);
    assert(dm_ab_init(&color,28,28)==0);
    for (unsigned t=0;t<32;++t) {
        for (unsigned i=0;i<sizeof frame;++i) {
            frame[i]=(uint8_t)(100+((i+t)%23==0 ? 80 : 0));
            packed[i*2]=frame[i];
            packed[i*2+1]=(uint8_t)(i+37*t);
        }
        int n=dm_ab_update(&d,frame,sizeof frame,32,t*400,bits);
        assert(dm_ab_update_yuyv(&color,packed,sizeof packed,64,t*400,other)==n);
        assert(!memcmp(bits,other,sizeof bits) && !memcmp(&d,&color,sizeof d));
    }
    assert(dm_ab_update_yuyv(&color,packed,sizeof packed,55,0,NULL)==-1);
    assert(dm_ab_update_yuyv(&color,packed,64*27+55,64,0,NULL)==-1);
    /* Reset during confirmed motion must match a fresh detector. */
    static dm_ab_detector fresh, empty;
    assert(dm_ab_reset(NULL)==-1 && dm_ab_reset(&empty)==-1);
    assert(dm_ab_init(&fresh,28,28)==0);
    d=fresh;
    memset(frame,0,sizeof frame);
    assert(dm_ab_update(&d,frame,sizeof frame,32,0,bits)==0);
    memset(frame,180,sizeof frame);
    assert(dm_ab_update(&d,frame,sizeof frame,32,2500,bits)==784);
    assert(dm_ab_update(&d,frame,sizeof frame,32,2600,bits)==784 && dm_ab_moving(&d));
    assert(dm_ab_reset(&d)==0 && !dm_ab_moving(&d));
    assert(!memcmp(&d,&fresh,sizeof d));
    assert(dm_ab_reset(&d)==0 && dm_ab_reset(&color)==0);
    memset(frame,255,sizeof frame);
    memset(packed,255,sizeof packed);
    assert(dm_ab_update(&d,frame,sizeof frame,32,0,bits)==0);
    assert(dm_ab_update_yuyv(&color,packed,sizeof packed,64,0,other)==0);
    assert(!memcmp(&d,&color,sizeof d) && d.dev[0]==56 && d.mean[0]==4080);
    for (unsigned i=0;i<DM_AB_BYTES;i++) assert(bits[i]==0 && other[i]==0);
    memset(frame,0,sizeof frame);
    assert(dm_ab_update(&d,frame,sizeof frame,32,400,bits)==784 && !dm_ab_moving(&d));
    assert(dm_ab_update(&d,frame,sizeof frame,32,500,bits)==784 && dm_ab_moving(&d));
    assert(dm_ab_init(&empty,319,241)==0 && dm_ab_reset(&empty)==0);
    assert(empty.width==319 && empty.height==241);
    uint8_t excluded[DM_AB_BYTES]={0};
    assert(dm_ab_init(&empty,57,29)==0);
    assert(dm_ab_exclude_rect(&empty,excluded,2,0,4,1)==0 && excluded[0]==3);
    assert(dm_ab_exclude_rect(&empty,excluded,56,28,57,29)==0 && excluded[97]==128);
    assert(dm_ab_exclude_rect(&empty,excluded,0,0,58,29)==-1 && excluded[0]==3);
    assert(dm_ab_exclude_rect(&empty,excluded,0,0,0,1)==-1);
    assert(dm_ab_init(&d,28,28)==0 && dm_ab_init(&color,28,28)==0);
    memset(frame,0,sizeof frame);
    memset(packed,0,sizeof packed);
    assert(dm_ab_update_excluding(&d,frame,sizeof frame,32,0,excluded,excluded)==-1);
    assert(!d.initialized && excluded[0]==3);
    for (unsigned i=0;i<4;i++) {
        if (i) {
            memset(frame,200,i==1?5:6);
            memset(packed,200,i==1?10:12);
            frame[27*32+27]=packed[27*64+54]=200;
        }
        int expected=i==0?0:i==1?3:4;
        assert(dm_ab_update_excluding(&d,frame,sizeof frame,32,i*400,excluded,bits)==expected);
        assert(dm_ab_update_yuyv_excluding(&color,packed,sizeof packed,64,i*400,excluded,other)==expected);
        assert(!memcmp(bits,other,sizeof bits) && bits[97]==0);
        assert(bits[0]==(i==0?0:i==1?28:60));
        assert(!memcmp(&d,&color,sizeof d) && d.mean[0]==d.mean[2]);
        assert(dm_ab_moving(&d)==(i==3));
    }
    assert(dm_ab_exclude_rect(&d,excluded,0,0,28,28)==0);
    assert(dm_ab_update_excluding(&d,frame,sizeof frame,32,1600,excluded,NULL)==0);
    assert(!dm_ab_moving(&d));
    return 0;
}
