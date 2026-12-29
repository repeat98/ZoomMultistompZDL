/* Desktop test only. Drive the delay with hot synthetic signals and then
 * silence. Never monitor these levels through loudspeakers or headphones. */
#include <stdio.h>
#include <math.h>
#include "dusk24.c"
#include "zfx_entry.h"
unsigned long long zfx__effect_state[128];
static float pool[SIZE];

int main(void) {
    unsigned seed=24;
    unsigned long long total=0;
    float peak=0,residual=0;
    float x[8],y[8],ctl[ZFX_MAX_KNOBS]={0};
    for(int test=0;test<202+256;++test) {
        zfx__entry_reset(pool);
        for(int i=0;i<SIZE;++i)pool[i]=NAN;
        int echo=test>=202,ms=echo?test-202:185;
        ctl[PAT]=(test%16)/15.0f;
        ctl[FDBK]=ctl[RTN]=1;
        ctl[MODE]=echo?1:(test/101)*0.5f;
        ctl[TAPS]=(test%3)*0.5f;
        ctl[MOVE]=(test%101)*.01f;
        ctl[TIME]=ms/255.0f;
        const struct state *s=(const struct state*)zfx__effect_state;
        /* 1/4 s hot, then 15 s for reverb or up to 45 s for Echo. */
        int stop=1378+5513*(echo?(4+ms/6):15);
        for(int i=0;i<stop;++i) {
            for(int j=0;j<8;++j){
                seed=1664525u*seed+1013904223u;
                x[j]=i<1378?(seed>>8)*(1.0f/8388608.0f)-1.0f:0.0f;
                y[j]=i<1378?(i%61<30?.98f:-.98f):0.0f;
            }
            zfx__entry_audio(x,y,8,ctl,pool,1);
            if(s->write>=SIZE || s->valid>SIZE || s->clock>=441 ||
               s->echo!=(unsigned)(ms?ms:1)*16u || zfx__guarded)return 2;
            for(int j=0;j<8;j++){
                float p=fmaxf(fabsf(x[j]),fabsf(y[j]));
                if(!isfinite(x[j])||!isfinite(y[j])||p>6.0f)return 3;
                peak=fmaxf(peak,p);
                if (i>=stop-5512) residual=fmaxf(residual,p);
            }
            total+=8;
        }
    }
    printf("458 settings, %llu frames, peak %.6f FS, final second %.9g FS\n",
           total,peak,residual);
    return residual>0.00001f;
}
