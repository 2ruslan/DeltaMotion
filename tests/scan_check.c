#include "variants.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    unsigned dims[][2]={{28,28},{29,33},{30,31},{56,41},{320,240},{640,480},{16384,28},{28,16384},{16384,16384}};
    unsigned seed=117,tests=0;
    for(unsigned j=0;j<sizeof dims/sizeof dims[0];j++) for(unsigned step=1;step<=2;step++){
        unsigned w=dims[j][0],h=dims[j][1];
        if(step==2 && w%2) continue;
        size_t stride=w*step+5,len=(h-1)*stride+w*step;
        unsigned char *buf=malloc(len+1);
        if(!buf)return 2;
        dm_ab_detector prev={0},ref,work;
        prev.width=w;prev.height=h;
        for(unsigned f=0;f<(j==8?1:18);f++){
            if(!f) memset(buf,255,len+1);
            else for(size_t i=1;i<=len;i++){seed=1664525*seed+1013904223;buf[i]=seed>>24;}
            int count=0;
            unsigned char mask[98],expected[98];
            for(int n=0;n<16;n++){
                work=prev;
                int k=(step==1?update_list:update_yuyv_list)[n](&work,buf+1,len,stride,400*f,mask);
                if(!n){ref=work;count=k;memcpy(expected,mask,98);}
                if(k<0 || k!=count || memcmp(mask,expected,98) || memcmp(&work,&ref,sizeof work)){printf("FAIL j=%u step=%u f=%u n=%d k=%d count=%d mean=%d ref=%d\n",j,step,f,n,k,count,work.mean[0],ref.mean[0]);return 3;}
                if(!f) for(int i=0;i<784;i++)if(work.mean[i]!=4080)return 4;
                tests++;
            }
            prev=ref;
        }
        free(buf);
    }
    printf("PASS %u updates\n",tests);
}
