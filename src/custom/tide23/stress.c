/* Desktop only. Exercise cold reads, wrapped clocks, overload and long decay.
 * These are deliberately hot test signals. Do not monitor the output. */
#include <stdio.h>
#include <math.h>
#include "tide23.c"
#include "zfx_entry.h"
unsigned long long zfx__effect_state[128];
static float pool[sizeof(struct memory)/sizeof(float)];

int main(void) {
    unsigned seed=23;
    unsigned long long total=0;
    float peak=0.0f, residual[2]={0};
    for (int rev=0;rev<=1;++rev) for (int r=0;r<4;++r) for(int test=0;test<4;++test) {
        float c[ZFX_MAX_KNOBS]={0},x[8],y[8];
        for(unsigned j=0;j<sizeof(pool)/sizeof(float);++j)pool[j]=NAN;
        zfx__entry_reset(pool);
        const struct state *s=(const struct state*)zfx__effect_state;
        c[RANGE]=r/3.0f;
        c[MODE]=rev;
        c[TONE]=c[RETURN]=c[REGEN]=1.0f;
        c[DRIVE]=test&1;
        c[DEPTH]=test==0?0.0f:1.0f;
        c[RATE]=test>=2?1.0f:0.0f;
        c[DELAY]=test==2?1.0f:0.0f;
        /* 4 s of input, then up to 120 s of silence at maximum feedback.
         * Values are in blocks of 8. The clock accumulator wraps many times. */
        int stop=22050+(rev?110250:661500);
        for(int i=0;i<stop;++i) {
            if(test==3 && i<22050 && !(i%274))c[DELAY]=1.0f-c[DELAY];
            for(int j=0;j<8;++j) {
                seed=1664525u*seed+1013904223u;
                x[j]=i<22050?(seed>>8)*(1.0f/8388608.0f)-1.0f:0.0f;
                y[j]=i<22050?(i%61<30?.98f:-.98f):0.0f;
            }
            zfx__entry_audio(x,y,8,c,pool,1);
            if(!(s->da>=4 && s->da*8<LONG-3 && s->db>=4 && s->db*8<SHORT-3))return 2;
            for(int j=0;j<8;++j) {
                float p=fmaxf(fabsf(x[j]),fabsf(y[j]));
                if(!isfinite(x[j])||!isfinite(y[j])||p>16 || zfx__guarded) {
                    fprintf(stderr,"unsafe value at %d %d %d %d\n",rev,r,test,i);
                    return 1;
                }
                peak=fmaxf(peak,p);
                if (i>=stop-5512) residual[rev]=fmaxf(residual[rev],p);
            }
            total+=8;
        }
    }
    printf("32 settings, %llu frames, peak %.6f FS, final second Echo %.8f FS, Verb %.8f FS\n",
           total,peak,residual[0],residual[1]);
    return residual[0]>.001f || residual[1]>.001f;
}
