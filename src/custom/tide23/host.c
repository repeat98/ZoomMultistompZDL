/* Interleaved float32, stereo at 44100 Hz. Feed the same SDK entry as the DSP.
 * host RANGE DELAY REGEN MODE TONE RETURN RATE DEPTH DRIVE [frame:knob=value ...] < in.f32 > out.f32
 * Knobs are zero based. Index 9 is the footswitch. */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "tide23.c"
#include "zfx_entry.h"
unsigned long long zfx__effect_state[128];
_Static_assert(sizeof(struct state) <= sizeof zfx__effect_state, "short test buffer");
int main(int argc, char **argv) {
    if (argc < KNOBS+1) return 2;
    float frame[32], l[16], r[16], knobs_in[ZFX_MAX_KNOBS]={0}; static float empty[sizeof(struct memory)/4];
    int frames=getenv("FRAMES") ? atoi(getenv("FRAMES")) : 8;
    if (frames!=8 && frames!=16) return 2;
    int event=KNOBS+1, on=1;
    for (int k=0;k<KNOBS;k++) knobs_in[k]=strtof(argv[k+1],NULL)/knobs[k].max;
    zfx__entry_reset(empty);
    for (long i=0;;i+=frames) {
        size_t n=fread(frame,2*sizeof(float),frames,stdin);
        if (!n) break;
        while (event<argc) {
            long at; int index, pos;
            if (sscanf(argv[event],"%ld:%d=%d",&at,&index,&pos)!=3 || index<0 || index>KNOBS) return 2;
            if (at>i) break;
            if (index==KNOBS) on=pos;
            else knobs_in[index]=(float)pos/knobs[index].max;
            event++;
        }
        for (int j=0;j<frames;j++) {
            l[j]=j<(int)n?frame[j*2]:0; r[j]=j<(int)n?frame[2*j+1]:0;
        }
        zfx__entry_audio(l,r,frames,knobs_in,empty,on);
        for (int j=0;j<frames;j++) {
            if (!isfinite(l[j])||!isfinite(r[j])) return 3;
            frame[j*2]=l[j]; frame[j*2+1]=r[j];
        }
        if (fwrite(frame,2*sizeof(float),n,stdout)!=n) return 4;
    }
    return zfx__guarded || ferror(stdin);
}
