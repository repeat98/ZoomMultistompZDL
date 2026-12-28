#include <stdio.h>
#include <math.h>
#include <string.h>
#include "swirl77.c"
#include "zfx_entry.h"
unsigned long long zfx__effect_state[128];
int main(void) {
    unsigned long long total=0;
    float empty[1]={0},x[16],y[16],controls[ZFX_MAX_KNOBS]={0},pk=0.0f,worst=0.0f;
    unsigned seed=77;
    for(int c=0;c<2;++c) for (int r=0;r<=100;++r) {
        zfx__entry_reset(empty);
        controls[0]=r*.01f;
        controls[1]=c;
        controls[2]=1.0f;
        const struct state *s=(const struct state*)zfx__effect_state;
        float old=0.0f;
        int wraps=0,tail=0;
        for(int i=0; i<650000; ++i) {
            for(int j=0;j<8;++j){
                seed=1664525u*seed+1013904223u;
                x[j]=(wraps<2)?((seed>>8)*(1.0f/8388608.0f)-1.0f):0.0f;
                y[j]=(wraps<2)?(i%61<30?.98f:-.98f):0.0f;
            }
            zfx__entry_audio(x,y,8,controls,empty,1);
            if(s->phase<old)++wraps;
            old=s->phase;
            if(wraps>=2)tail++;
            for(int j=0;j<8;++j){
                float p=fmaxf(fabsf(x[j]),fabsf(y[j]));
                if(!isfinite(x[j])||!isfinite(y[j])||p>10.0f||zfx__guarded){fprintf(stderr,"unbounded at %d %d %d\n",r,c,i); return 1;}
                pk=fmaxf(p,pk);
                if (tail>=11025) worst=fmaxf(worst,p);
            }
            total+=8;
            if(tail>=11025) break;
        }
        if(tail<11025) return 2;
    }
    printf("202 settings, %llu frames, peak %.6f at full LEVEL, largest residual after two seconds %.9f\n",total,pk,worst);
    return worst>0.0001f;
}
