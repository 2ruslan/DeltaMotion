# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Generate independent C translation units for a 2^4 direct PSRAM experiment."""
from pathlib import Path
import subprocess
import sys
root = Path(__file__).resolve().parents[1]
out = root/'build'/'ScanBench'
out.mkdir(parents=True,exist_ok=True)
# Pin the unoptimized reference so the experiment is reproducible.
base = subprocess.check_output(['git','show','6a91758:src/deltamotion_ab.c'],cwd=root).decode().replace('\r','')
(out/'deltamotion_ab.h').write_bytes((root/'src/deltamotion_ab.h').read_bytes())
def variant(n):
    s=base
    if n&2:
        s=s.replace('static inline int update_plane', '''#if defined(__GNUC__)
__attribute__((always_inline))
#endif
static inline int update_plane''')
    loop='for (unsigned x=left;x<right;x++) sum+=p[(x-left)*step];'
    if n&1:
        s=s.replace('        for (unsigned c=1;', '''        uint32_t acc[DM_AB_SIDE]={0};
        for (unsigned row=top;row<bottom;row++) {
            unsigned start=0;
            for (unsigned col=1;col<=DM_AB_SIDE;col++) {
                unsigned end=(col*d->width+27)/28;
                const uint8_t *p=y+row*stride+start*step;
                uint32_t sum=0;
                '''+loop+'''
                acc[col-1]+=sum;
                start=end;
            }
        }
        for (unsigned c=1;''')
        a=s.index('            uint32_t sum=0;\n            for (unsigned row')
        s=s[:a]+'            uint32_t sum=acc[c-1];\n'+s[s.index('            int v=',a):]
    code=loop
    if n&4:
        code='''unsigned x=0, width=right-left;
                for (;x+4<=width;x+=4) {
                    const uint8_t *q=p+x*step;
                    sum+=q[0]+q[step]+q[2*step]+q[3*step];
                }
                for (;x<width;x++) sum+=p[x*step];'''
    if n&1:
        code=code.replace('right','end').replace('left','start')
    s=s.replace(loop,code)
    if n&8:
        s=s.replace('    unsigned i=0,top=0;', '''    unsigned i=0,top=0;
    unsigned w0=d->width/28, h0=d->height/28;
    uint32_t inv[2][2];
    for (unsigned a=0;a<2;a++) for (unsigned b=0;b<2;b++)
        inv[a][b]=UINT32_MAX/((w0+a)*(h0+b));''').replace('int v=(int)(sum/((bottom-top)*(right-left)))*16;', '''unsigned area=(bottom-top)*(right-left);
            uint32_t factor=inv[right-left-w0][bottom-top-h0];
            uint32_t q=(uint32_t)(((uint64_t)sum*factor)>>32);
            int v=(int)(q+(sum-q*area>=area))*16;''')
    return s
for n in range(16):
    prefix=''.join(f'#define dm_ab_{fn} v{n}_{fn}\n' for fn in ['init','update','moving','update_yuyv'])
    (out/f'v{n}.c').write_text(prefix+variant(n))
header='#include "deltamotion_ab.h"\n#ifdef __cplusplus\nextern "C" {\n#endif\n'
header+='typedef int (*update_fn)(dm_ab_detector*,const uint8_t*,size_t,size_t,uint32_t,uint8_t*);\n'
for name in ['update','update_yuyv']:
    for n in range(16):
        header+=f'int v{n}_{name}(dm_ab_detector*,const uint8_t*,size_t,size_t,uint32_t,uint8_t*);\n'
    header+=f'static update_fn const {name}_list[]={{'+','.join(f'v{n}_{name}' for n in range(16))+'};\n'
(out/'variants.h').write_text(header+'#ifdef __cplusplus\n}\n#endif\n')
mem=(root/'extras/MemoryBench/MemoryBench.ino').read_text()
cam=mem[mem.index('static bool startCamera'):mem.index('void setup()')]
sketch=(mem[:mem.index('static dm_ab_detector')]+cam+r'''
#include "variants.h"
static dm_ab_detector state, work, expected;
static uint8_t mask[98], ref[98];
static unsigned frame;
static int64_t start;
static bool ready;
void setup(){
    Serial.begin(115200);
    delay(500);
    ready=psramFound() && startCamera() && !dm_ab_init(&state,W,H);
    if (!ready) Serial.println("FAIL init");
}
void loop(){
    if (!ready){delay(100);return;}
    auto fb=esp_camera_fb_get();
    if (!fb || fb->len!=N || fb->format!=PIXFORMAT_GRAYSCALE || !esp_ptr_external_ram(fb->buf)){
        if (fb) esp_camera_fb_return(fb);
        ready=false;Serial.println("FAIL frame");return;
    }
    if (!frame) start=esp_timer_get_time();
    unsigned ms=(esp_timer_get_time()-start)/1000, us[16],first=frame%16;
    int count=-1;
    for(unsigned k=0;k<16;k++){
        unsigned n=(first+k*(1+2*((frame/16)%8)))%16;
        work=state;
        int64_t t=esp_timer_get_time();
        int c=update_list[n](&work,fb->buf,N,W,ms,mask);
        us[n]=esp_timer_get_time()-t;
        if (!k){expected=work;memcpy(ref,mask,98);count=c;}
        if(c<0 || count!=c || memcmp(mask,ref,98) || memcmp(&expected,&work,sizeof work)){
            Serial.printf("FAIL %u %u\n",frame,n);
            esp_camera_fb_return(fb);ready=false;return;
        }
    }
    state=expected;
    esp_camera_fb_return(fb);
    Serial.printf("%u,%u,%d",frame,ms,count);
    for(unsigned u:us) Serial.printf(",%u",u);
    Serial.println();
    if(++frame==272){ready=false;Serial.println("DONE");}
    delay(5);
}
''')

if sys.argv[1:]==['--yuyv']:
    sketch=(sketch.replace('PIXFORMAT_GRAYSCALE','PIXFORMAT_YUV422')
            .replace('W * H;', 'W * H * 2;').replace(' gray',' YUYV')
            .replace('update_list[n](&work,fb->buf,N,W,','update_yuyv_list[n](&work,fb->buf,N,W*2,'))
elif sys.argv[1:]:
    raise SystemExit('Expected --yuyv or no options')
(out/'ScanBench.ino').write_text(sketch)
