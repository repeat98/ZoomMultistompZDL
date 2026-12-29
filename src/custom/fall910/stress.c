/* Offline destructive-level stimuli. Never route this test to monitors. */
#include <stdio.h>
#include <math.h>
#include "fall910.c"
#include "zfx_entry.h"
unsigned long long zfx__effect_state[128];
static float pool[SIZE];

int main(void) {
    unsigned seed=910;
    unsigned long long frames=0;
    float peak=0,residual=0;
    float x[8],y[8],ctl[ZFX_MAX_KNOBS]={0};
    const int blocks=9*5513;
    const int runs=151+16+202+1;
    for(int test=0;test<runs;++test) {
        zfx__entry_reset(pool);
        for(int i=0;i<SIZE;++i)pool[i]=NAN;
        int mode=test<151?MANUAL:test<167?FIXED:test<268?AUTO:ENVELOPE;
        ctl[RATIO]=test<151?test/150.0f:(test&1);
        ctl[FDBK]=ctl[RTN]=1;
        ctl[DELAY]=(test%3)*.5f;
        ctl[FINE]=.5f;
        ctl[DRIVE]=(test%3)*.5f;
        ctl[MODE]=mode/3.0f;
        ctl[TIME]=mode==FIXED?(test-151)/15.0f:1.0f;
        ctl[AMT]=test<167?.5f:((test-167)%101)*.01f;
        const struct state *s=(const struct state*)zfx__effect_state;
        for(int i=0;i<blocks;++i) {
            /* The last instance also scrubs the controls during regeneration. */
            if(test==runs-1 && i<12000 && !(i%47)) {
                ctl[MODE]=((i/47)%4)/3.0f;
                ctl[DELAY]=((i/47)%3)*.5f;
                ctl[TIME]=(i%16)/15.0f;
                ctl[FINE]=(i%101)*.01f;
                ctl[RATIO]=(i%151)/150.0f;
            }
            for(int j=0;j<8;++j) {
                seed=1664525u*seed+1013904223u;
                x[j]=i<1378?(seed>>8)*(1.0f/8388608.0f)-1.0f:0;
                y[j]=i<1378?(i%61<30?.98f:-.98f):0;
            }
            zfx__entry_audio(x,y,8,ctl,pool,i<3*5513);
            if(s->write>=MAIN || s->valid>MAIN || s->clock>=441 || s->offset>=BANK ||
               s->head>=LAT || s->filled>LAT || !(s->phase>=0 && s->phase<1) ||
               s->ramp>1024 || !(fabsf(s->loop)<=1) || zfx__guarded)return 2;
            for(int j=0;j<8;j++){
                float p=fmaxf(fabsf(x[j]),fabsf(y[j]));
                if(!isfinite(x[j])||!isfinite(y[j])||p>2.68f)return 3;
                peak=fmaxf(peak,p);
                if(i>=blocks-5513)residual=fmaxf(residual,p);
            }
            frames+=8;
        }
    }
    printf("%d runs, %llu frames, peak %.6f FS, final bypass second %.9g FS\n",
           runs,frames,peak,residual);
    return residual>0.00001f;
}
