/* Runs gloaming.c on this computer: host IN.f32 OUT.f32 BPM knob0..knob7 [SECONDS=knob,value ...]
 * (stereo float; environment BLOCK=16 for 16-frame blocks, RESTART=SECONDS to restart there).
 * As on the pedal, the effect runs a moment before the input starts. Prints the largest magnitude in delay memory and the smallest
 * above zero in delay memory and filters. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "gloaming.c"
static float bpm;
unsigned int zfx__division_centi_ms(unsigned int d, unsigned int max_ms) {
    static const float beats[] = {.25f, 1/3.f, .375f, .5f, 2/3.f, .75f, 1, 1.5f};
    float ms = 60000.0f / bpm * (d < 8 ? beats[d] : (float)(d - 6)); while (ms > max_ms) ms /= 2; return (unsigned)(ms * 100 + .5f);   /* halves like the pedal */
}
unsigned int zfx__division_phase(unsigned int r) { return r; }
int main(int c, char **a) {
    static float ring[RING + 2 * PRE], l[16], r[16], f[32], value[KNOBS]; static struct state st; unsigned pos[KNOBS];
    FILE *in = fopen(a[1], "rb"), *out = fopen(a[2], "wb"); bpm = atof(a[3]);
    int block = getenv("BLOCK") ? atoi(getenv("BLOCK")) : 8; double restart = getenv("RESTART") ? atof(getenv("RESTART")) : -1, now = 0;
    if (!in || !out || c < 4 + KNOBS) return 2;
#define SET(k, p) (pos[k] = (p), value[k] = knobs[k].law.kind == ZFX_LAW_STEPS ? pos[k] : knobs[k].law.low + (knobs[k].law.high - knobs[k].law.low) * pos[k] / knobs[k].max)
    for (int k = 0; k < KNOBS; k++) SET(k, atoi(a[4 + k]));
    for (int i = 0; i < RING + 2 * PRE; i++) ring[i] = getenv("NANS") ? NAN : 0.9f;       /* what an earlier effect left must never sound */
    memset(&st, 0x7f, sizeof st);
    struct zfx_io io = { l, r, block, value, pos, 0, &st, ring, 1, 0, 1 };
    for (int i = 0; i < 4096; i += block) { memset(l, 0, sizeof l); memset(r, 0, sizeof r); process(&io); io.restarted = 0; }
    float most = 0, least = 1; unsigned step = 0;
    while (fread(f, 4, 2 * block, in) == 2u * block) {
        for (int i = 4 + KNOBS; i < c; i++) {
            double t; char name[8]; float x;
            if (sscanf(a[i], "%lf=%7[a-z0-9],%f", &t, name, &x) == 3 && t <= now) { if (!strcmp(name, "bpm")) bpm = x; else { SET(atoi(name), (unsigned)x); io.knob_changed |= 1u << atoi(name); } a[i] = ""; }
        }
        for (int i = 0; i < block; i++) l[i] = f[2*i], r[i] = f[2*i+1];
        io.restarted = restart >= 0 && now >= restart; if (io.restarted) restart = -1;
        process(&io); io.knob_changed = 0; now += block / 44100.0;
        if (st.wiped == RING && st.now[SWAY] > 4.001f * modes[st.mode].depth) return fputs("a line sways past its end\n", stderr), 3;
        for (int i = 0; i < block; i++) f[2*i] = l[i], f[2*i+1] = r[i];
        fwrite(f, 4, 2 * block, out);
#define LOOK(p, n) for (int i = 0; i < (int)(n); i++) { float m = fabsf((p)[i]); if ((p) == ring && m > most) most = m; if (m > 0 && m < least) least = m; }
        if (step++ % 512 == 0) { LOOK(ring, RING + 2 * PRE) LOOK(&st.work[0][0][0], sizeof(st.work) / 4) LOOK(&st.down[0][0], 14) LOOK((float *)&st.tail, sizeof(st.tail) / 4) }
    }
    fprintf(stderr, "%g %g\n", most, least);
    return fclose(out);
}
