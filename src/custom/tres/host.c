/* Runs tres.c on this computer through the SDK's own entry code (knob laws, bypass fade, output guard):
 *   host IN.f32 OUT.f32 BPM knob0..knob8 [seconds:knob=position ...]    knob 9 = BPM, knob 10 = effect on (1) or bypassed (0)
 * Stereo float, 44.1 kHz, 8-frame blocks. Says on stderr how many state values were ever
 * denormal, and how many not finite or too big for delay memory (which it scans every 256 blocks). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "tres.c"
#include "zfx_entry.h"
unsigned long long zfx__effect_state[4096];
static float bpm;
static float beats(unsigned int d) { static const float b[] = {.25f, 1/3.f, .375f, .5f, 2/3.f, .75f, 1, 1.5f}; return d < 8 ? b[d] : (float)(d - 6); }
unsigned int zfx__division_centi_ms(unsigned int d, unsigned int max_ms) { float ms = 60000 / bpm * beats(d); while (ms > max_ms) ms *= .5f; return (unsigned int)(ms * 100); }
unsigned int zfx__division_phase(unsigned int r) { return (unsigned int)(4294967296.0 * bpm / 60 / (r ? beats(r - 1) : .125) / 44100); }
int main(int c, char **a)
{
    int n = (int)zfx_effect.knob_count, ev = 4 + n, on = 1; static float l[8], r[8], f[16], ctl[ZFX_MAX_KNOBS]; long i = 0;
    unsigned long tiny = 0, broken = 0;
    if (c < 4 + n || zfx_effect.state_bytes > sizeof zfx__effect_state) return 2;
    FILE *in = fopen(a[1], "rb"), *out = fopen(a[2], "wb"); if (!in || !out) return 2;
    float *memory = malloc(sizeof(float) * (zfx_effect.delay_floats + 1)); for (unsigned int k = 0; k < zfx_effect.delay_floats; k++) memory[k] = .9f;
    bpm = (float)atof(a[3]); for (int k = 0; k < n; k++) ctl[k] = (float)atoi(a[4 + k]) / (float)zfx_effect.knobs[k].max;
    zfx__entry_reset(memory);
    for (; fread(f, 4, 16, in) == 16; i += 8) {
        double at; int k, v;
        for (; ev < c; ev++) {
            if (sscanf(a[ev], "%lf:%d=%d", &at, &k, &v) != 3) return 2;
            if (at * 44100 > i) break;
            if (k == n) bpm = (float)v; else if (k == n + 1) on = v; else if (k < n) ctl[k] = (float)v / (float)zfx_effect.knobs[k].max;
        }
        for (int j = 0; j < 8; j++) l[j] = f[2*j], r[j] = f[2*j+1];
        zfx__entry_audio(l, r, 8, ctl, memory, on);
        for (int j = 0; j < 8; j++) f[2*j] = l[j], f[2*j+1] = r[j];
        fwrite(f, 4, 16, out);
        const struct state *s = (const struct state *)zfx__effect_state;
        for (const float *p = &s->follow; p < (const float *)(s + 1); p++) tiny += fpclassify(*p) == FP_SUBNORMAL, broken += !isfinite(*p);
        if (i % 2048 == 0) for (unsigned int k = 0; k < zfx_effect.delay_floats; k++) tiny += fpclassify(memory[k]) == FP_SUBNORMAL, broken += !(fabsf(memory[k]) <= ZFX_DELAY_BOUND);
    }
    fprintf(stderr, "denormal %lu broken %lu\n", tiny, broken);
    return fclose(out);
}
