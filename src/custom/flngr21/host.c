/* Runs flngr21.c on this computer through the SDK's own entry code (knob laws, bypass fade, output guard):
 *   host IN.f32 OUT.f32 BPM knob0..knob7 [seconds:knob=position ...]    knob 8 = BPM, 9 = effect on (1) or off (0)
 * Stereo float, 44.1 kHz, blocks of 8 frames or of $FRAMES. Fails if any state value was ever denormal or not finite.
 * Prints the share of blocks in which one line was copied from the other, the most steps a search took in a block, and
 * how many blocks ended before their search did. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "flngr21.c"
#include "zfx_entry.h"
unsigned long long zfx__effect_state[1024];
static float bpm;
unsigned int zfx__division_phase(unsigned int r) {          /* a turn per note; r is the division + 1 */
    static const float beats[] = {.125f, .25f, 1/3.f, .375f, .5f, 2/3.f, .75f, 1, 1.5f};
    return (unsigned int)(4294967296.0 * bpm / 60 / (r < 9 ? beats[r] : (float)(r - 7)) / 44100);
}
int main(int c, char **a) {
    static float l[16], r[16], f[32], ctl[ZFX_MAX_KNOBS], memory[DELAY_FLOATS];
    int n = getenv("FRAMES") ? atoi(getenv("FRAMES")) : 8, ev = 4 + KNOBS, on = 1, k, v, bad = 0, most = 0; long i = 0, copied = 0, cut = 0; double at;
    if (c < 4 + KNOBS || sizeof(struct state) > sizeof zfx__effect_state) return 2;
    FILE *in = fopen(a[1], "rb"), *out = fopen(a[2], "wb"); if (!in || !out) return 2;
    for (k = 0; k < DELAY_FLOATS; k++) memory[k] = NAN;         /* what an earlier effect left must never sound */
    bpm = atof(a[3]); for (k = 0; k < KNOBS; k++) ctl[k] = atof(a[4 + k]) / knobs[k].max;
    for (zfx__entry_reset(memory); fread(f, 8, n, in) == (size_t)n; i += n) {
        for (; ev < c && sscanf(a[ev], "%lf:%d=%d", &at, &k, &v) == 3 && at * 44100 <= i; ev++)
            if (k == KNOBS) bpm = v; else if (k > KNOBS) on = v; else ctl[k] = (float)v / knobs[k].max;
        for (int j = 0; j < n; j++) l[j] = f[2*j], r[j] = f[2*j+1];
        struct state *s = (struct state *)zfx__effect_state; unsigned int tail[2] = { s->tail[0], s->tail[1] };
        zfx__entry_audio(l, r, n, ctl, memory, on);
        for (int j = 0; j < n; j++) f[2*j] = l[j], f[2*j+1] = r[j];
        fwrite(f, 8, n, out);
        copied += s->head - 1 - s->apart > HISTORY; cut += s->seeking;
        for (k = 0; k < 2; k++) if (abs((int)(s->tail[k] - tail[k])) > most) most = abs((int)(s->tail[k] - tail[k]));
        for (float *p = s->clock; p < (float *)(s + 1); p++) bad |= fpclassify(*p) == FP_SUBNORMAL || !isfinite(*p);
        for (k = 0; k < DELAY_FLOATS; k++) if (i % 4096 == 0) bad |= fpclassify(memory[k]) == FP_SUBNORMAL || !isfinite(memory[k]);
    }
    fclose(out); printf("%g %d %ld\n", (double)copied * n / i, most, cut);
    if (bad || zfx__guarded) fprintf(stderr, "denormal, NaN or guarded output\n");
    return bad || zfx__guarded;
}
