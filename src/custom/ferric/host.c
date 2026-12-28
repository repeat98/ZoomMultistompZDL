/* Runs ferric.c on this computer: host IN.f32 OUT.f32 BPM knob0..knob8 (stereo float, 8-frame blocks). */
#include <stdio.h>
#include <stdlib.h>
#include "ferric.c"
static float bpm;
unsigned int zfx__division_centi_ms(unsigned int d, unsigned int max_ms) {
    static const float beats[] = {.25f, 1/3.f, .375f, .5f, 2/3.f, .75f, 1, 1.5f};
    float ms = 60000.0f / bpm * (d < 8 ? beats[d] : (float)(d - 6)); while (ms > max_ms) ms /= 2; return (unsigned)(ms * 100 + .5f);   /* halves like the pedal */
}
unsigned int zfx__division_phase(unsigned int r) { return r; }
int main(int c, char **a) {
    static float ring[RING], l[8], r[8], f[16], value[KNOBS]; static struct state st; unsigned pos[KNOBS];
    FILE *in = fopen(a[1], "rb"), *out = fopen(a[2], "wb"); bpm = atof(a[3]);
    if (!in || !out || c != 4 + KNOBS) return 2;
    for (int k = 0; k < KNOBS; k++) { pos[k] = atoi(a[4 + k]); value[k] = knobs[k].law.low + (knobs[k].law.high - knobs[k].law.low) * pos[k] / knobs[k].max; }
    for (int i = 0; i < RING; i++) ring[i] = 0.9f;          /* what an earlier effect left on the tape must never sound */
    struct zfx_io io = { l, r, 8, value, pos, 0, &st, ring, 1, 0, 1 };
    while (fread(f, 4, 16, in) == 16) {
        for (int i = 0; i < 8; i++) l[i] = f[2*i], r[i] = f[2*i+1];
        process(&io); io.restarted = 0;
        for (int i = 0; i < 8; i++) f[2*i] = l[i], f[2*i+1] = r[i];
        fwrite(f, 4, 16, out);
    }
    return fclose(out);
}
