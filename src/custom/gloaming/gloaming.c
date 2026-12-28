/* Gloaming: a 1970s-style digital reverb for the Zoom MS-70CDR. MIT, Jannik Assfalg.
 *
 * Own code on Dattorro's published figure-eight structure (JAES 1997), tuned by measuring the audio output of a commercial
 * vintage reverb. The whole reverb runs at half rate (22.05 kHz): four all-passes a side smear the input, then two halves of
 * a ring feed each other, each an all-pass, a swaying line, damping, a second all-pass and a second swaying line. A mode is
 * a row of lengths and output taps. */
#include "zfx.h"

#define TAPS 10
struct line { short write, read; };          /* offsets from the common write position in the ring */
struct tap { short at, gain; };              /* gain in 1/2048 */
struct mode {
    struct line in[8];                       /* left, right, left, right ... */
    float in_gain[4];
    struct line half[2][4];                  /* all-pass, line, all-pass, line */
    float ring_gain[2], depth;               /* depth: samples of sway at MOD 100 */
    float seconds, damp, air;                /* delay in one half; what moves the corners of the damping and of the output filter */
    struct tap tap[2][TAPS];
};
#include "gloaming_tables.h"
#include "gloaming_picture.h"

enum { DECAY, MIX, MODE, PRED, TONE, MOD, BASS, SYNC, KNOBS };

#define RING 32768                           /* all reverb lines */
#define MASK (RING - 1)
#define PRE 71800                            /* pre-delay in half-rate stereo frames: 3.26 s, the rest of the slot */
#define LONGEST (PRE - 8)
#define FULL 8u                              /* frames in a step */
#define HALF 4                               /* the same at half rate */
#define SHARE 0.125f                         /* of the input into the ring: 18 dB more headroom before it levels off */
#define FADE_STEP (SHARE / 256.0f)           /* a half-rate sample; from one pre-delay to the next takes 11.6 ms */
#define WIPE 1024                            /* ring floats cleared in a step after a restart or a new mode */

/* Kept out of line, and loops kept rolled up: a pedal file has 20,000 bytes, a call 300 of stack. */
#define APART __attribute__((noinline))
#ifdef __TI_COMPILER_VERSION__
#define SMALL__(x) _Pragma(#x)
#define SMALL(f) SMALL__(FUNCTION_OPTIONS(f, "--opt_level=1"))      /* shorter code, for what runs little per block */
#else
#define SMALL(f)
#endif

/* 2^x for x from -100 to 100, to 3 ppm: half the size of zfx_exp2f. */
APART static float power(float x)
{
    int whole = (int)(x + 128.0f) - 128;
    float f = x - (float)whole;
    return (1.0f + f * (0.69303212f + f * (0.24137976f + f * (0.05203237f + f * 0.01355575f)))) * zfx__pow2(whole);
}

APART static void clear(float *restrict x, int n)
{
    int i;
    #pragma MUST_ITERATE(14)
    for (i = 0; i < n; i++) x[i] = 0.0f;
}

#define DECAY_OCTAVES 6.6438562f             /* DECAY is 0.3 s x 100^x */
SMALL(decay_text)
static void decay_text(const struct zfx_value_text *v)
{
    unsigned int tenths = (unsigned int)(int)(power((float)(int)v->position * (0.01f * DECAY_OCTAVES)) * 3.0f + 0.5f), at = 0, unit = 100u, digit;
    for (; unit; unit = unit == 100u ? 10u : unit == 10u ? 1u : 0u) {
        for (digit = 0; tenths >= unit; tenths -= unit) digit++;
        if (unit == 1u) v->text[at++] = '.';
        if (digit || at || unit != 100u) v->text[at++] = (char)('0' + digit);
    }
    v->text[at++] = 's'; v->text[at] = 0;
}
static const char *const mode_labels[] = { "HALL", "PLATE", "ROOM", "SPACE" };
static const char *const sync_labels[] = {
    "OFF", ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_16TH, "1/16"), ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_8TH " 3", "1/8T"),
    ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_16TH ".", "1/16."), ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_8TH, "1/8"),
    ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_4TH " 3", "1/4T"), ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_8TH ".", "1/8."),
    ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_4TH, "1/4"), ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_4TH ".", "1/4."),
    ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_4TH "x2", "1/4x2"), ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_4TH "x3", "1/4x3"),
    ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_4TH "x4", "1/4x4"), ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_4TH "x5", "1/4x5"),
    ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_4TH "x6", "1/4x6"), ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_4TH "x7", "1/4x7"),
    ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_4TH "x8", "1/4x8"),
};

static const struct zfx_knob knobs[KNOBS] = {
    [DECAY] = { .name = "DECAY", .max = 100, .initial = 50, .expression_max = 100, .law = ZFX_LINEAR(0, 1), .value_text = decay_text, .explanation = "Time to fade by 60 dB, the same in every mode." },
    [MIX]  = { .name = "MIX", .max = 100, .initial = 35, .expression_max = 100, .law = ZFX_LINEAR(0, 1), .explanation = "Full dry up to 50, reverb alone at 100." },
    [MODE] = { .name = "MODE", .max = 3, .initial = 0, .law = ZFX_STEPS, .labels = mode_labels, .explanation = "HALL is quick and grainy, PLATE dense, ROOM fills up, SPACE swells." },
    [PRED] = { .name = "PreD", .max = 200, .initial = 20, .law = ZFX_LINEAR(0, 200), .explanation = "Pre-delay in ms while SYNC is off." },
    [TONE] = { .name = "TONE", .max = 100, .initial = 60, .law = ZFX_LINEAR(0, 1), .explanation = "Highs in the reverb. 100 takes the damping out." },
    [MOD]  = { .name = "MOD", .max = 100, .initial = 40, .law = ZFX_LINEAR(0, 1), .explanation = "Slow movement in the tail." },
    [BASS] = { .name = "BASS", .max = 100, .initial = 75, .law = ZFX_LINEAR(0, 1), .explanation = "Decay of the lows: 50 as the rest, 100 up to twice as long." },
    [SYNC] = { .name = "SYNC", .max = 15, .initial = 0, .law = ZFX_STEPS, .tap_tempo = 1, .labels = sync_labels, .explanation = "Pre-delay as a note value at the tapped tempo." },
};

/* Values that follow the knobs in about 23 ms. */
#define FOLLOW 0.0078125f                    /* of the way in a step */
enum { GAIN, BASS_GAIN, SMEAR, DAMP, TOP, FILTER, SWAY, WET, DRY, VALUES };
struct state {
    unsigned int write, pre_write, valid, delay, from, mode, wiped, rng, steps;
    float fade, open, now[VALUES], want[VALUES];
    float in[2][HALF], work[2][2][HALF], down[7][2];      /* down: five sections of the half-band filter, then the low cut */
    struct {                                 /* cleared with the ring */
        float up[5][2], top[2], bass[2], damp[2], sway[4], back[2][HALF], out[2][HALF];
    } tail;
};

/* One Schroeder all-pass over a step. Every line is longer than a step, so reads and writes never meet. */
APART static void allpass(float *restrict x, float *restrict ring, const float *restrict old, int w, const struct line *restrict l, float g)
{
    int i, write = w + l->write, read = w + l->read;
    #pragma UNROLL(1)
    for (i = 0; i < HALF; i++) {
        float d = old[(read + i) & MASK], v = x[i] - g * d;
        ring[(write + i) & MASK] = v; x[i] = d + g * v;
    }
}

/* A line whose length sways, each of the four at its own rate, 0.7 to 1.3 Hz: takes x, returns what comes out in x.
 * Linear interpolation, which also dulls the tail a little. */
APART static void sway(float *restrict x, float *restrict ring, const float *restrict old, struct state *restrict s, unsigned int number, const struct line *restrict l)
{
    float turn = zfx_phase_half_turns(s->steps * (545000u + 156000u * number)), from = s->tail.sway[number];
    float to = s->now[SWAY] * turn * (1.0f - zfx_fabsf(turn));                  /* close to a sine */
    float p = 64.0f - from, step = (from - to) * 0.25f;
    int i, write = (int)s->write + l->write, at = (int)s->write + l->read - 64;
    s->tail.sway[number] = to;
    #pragma UNROLL(1)
    for (i = 0; i < HALF; i++) {
        int k;
        float a, b;
        p += step; k = (int)p;
        a = old[(at + i + k) & MASK]; b = old[(at + i + k + 1) & MASK];
        ring[(write + i) & MASK] = x[i];
        x[i] = a + (p - (float)k) * (b - a);
    }
}

/* First-order low-pass on two channels; `on` 0 takes it out. */
APART static void lowpass(float *restrict l, float *restrict state, float corner, float on)
{
    float *restrict r = l + HALF, a = state[0], b = state[1], twice = 2.0f * corner, keep = 1.0f - twice;
    int i;
    #pragma UNROLL(1)
    for (i = 0; i < HALF; i++) {
        float x = l[i], y = r[i];
        l[i] = x + on * (a + corner * (x - a) - x); a = keep * a + twice * x;
        r[i] = y + on * (b + corner * (y - b) - y); b = keep * b + twice * y;
    }
    state[0] = a; state[1] = b;
}

/* The output taps of one side. */
APART static void collect(float *restrict x, const float *restrict old, const struct tap *restrict t, int w)
{
    float a = 0.0f, b = 0.0f, c = 0.0f, d = 0.0f;
    int i;
    #pragma UNROLL(1)
    for (i = 0; i < TAPS; i++) {
        int at = w + t[i].at;
        float g = (float)t[i].gain * (1.0f / 2048.0f);
        a += g * old[at & MASK]; b += g * old[(at + 1) & MASK]; c += g * old[(at + 2) & MASK]; d += g * old[(at + 3) & MASK];
    }
    x[0] = a; x[1] = b; x[2] = c; x[3] = d;
}

/* The half-band filter: first-order all-passes at half rate, three on work[0] and two on work[1], left and right at once. */
APART static void half_band_filter(float (*restrict work)[2][HALF], float (*restrict state)[2])
{
    int i, k;
    #pragma UNROLL(1)
    for (k = 0; k < 5; k++) {
        float *restrict l = work[k & 1][0], *restrict r = work[k & 1][1], *restrict z = state[k];
        float a = half_band[k][0], b = half_band[k][1], zl = z[0], zr = z[1];    /* a and 1 - a x a */
        #pragma UNROLL(1)
        for (i = 0; i < HALF; i++) {
            float x = l[i], y = r[i];
            l[i] = a * x + zl; zl = b * x - a * zl;
            r[i] = a * y + zr; zr = b * y - a * zr;
        }
        z[0] = zl; z[1] = zr;
    }
}

/* Input to half rate and into the pre-delay, with a 30 Hz low cut. Hiss at -180 dB keeps every filter clear of denormals. */
APART static void record(struct state *restrict s, float *restrict pre, const float *restrict left, const float *restrict right)
{
    float *restrict al = s->work[0][0], *restrict ar = s->work[0][1], *restrict bl = s->work[1][0], *restrict br = s->work[1][1], *restrict to = pre + 2u * s->pre_write;
    float l5 = s->down[5][0], r5 = s->down[5][1], l6 = s->down[6][0], r6 = s->down[6][1];
    unsigned int rng = s->rng;
    int i;
    #pragma UNROLL(1)
    for (i = 0; i < HALF; i++) {
        float hiss;
        rng = rng * 1664525u + 1013904223u; hiss = (float)(int)rng * 4.7e-19f;
        bl[i] = left[2*i] + hiss; al[i] = left[2*i+1] + hiss; br[i] = right[2*i] - hiss; ar[i] = right[2*i+1] - hiss;
        s->in[0][i] = SHARE * hiss; s->in[1][i] = -SHARE * hiss;               /* the pre-delay may have nothing yet */
    }
    s->rng = rng;
    half_band_filter(s->work, s->down);
    #pragma UNROLL(1)
    for (i = 0; i < HALF; i++) {
        float x = 0.5f * (al[i] + bl[i]), y = 0.5f * (ar[i] + br[i]);
        l6 = 0.99149f * l6 + (x - l5); l5 = x; to[2*i] = l6;
        r6 = 0.99149f * r6 + (y - r5); r5 = y; to[2*i+1] = r6;
    }
    s->down[5][0] = l5; s->down[5][1] = r5; s->down[6][0] = l6; s->down[6][1] = r6;
    s->pre_write = s->pre_write + HALF == PRE ? 0u : s->pre_write + HALF;
    s->valid = s->valid < PRE ? s->valid + HALF : PRE;
}

/* Adds `gain` times the input of `delay` half-rate samples ago; what was not recorded yet is silent. */
APART static void replay(struct state *restrict s, const float *restrict pre, unsigned int delay, float gain, float step)
{
    unsigned int at = s->pre_write + PRE - delay;
    float *restrict l = s->in[0], *restrict r = s->in[1];
    int i;
    if (delay + HALF > s->valid) return;
    at = at >= PRE ? at - PRE : at;
    #pragma UNROLL(1)
    for (i = 0; i < HALF; i++) {
        l[i] += gain * pre[2u * at]; r[i] += gain * pre[2u * at + 1u];
        gain += step; at = at + 1u == PRE ? 0u : at + 1u;
    }
}

/* The last loss before a half feeds the other one: it sets the decay, above and below 230 Hz. Being last, it leaves the
 * first pass at full level when DECAY is short. */
APART static void decay(float *restrict l, float *restrict back, float *restrict state, float gain, float bass_gain)
{
    float *restrict r = l + HALF, *restrict back_r = back + HALF, a = state[0], b = state[1], more = 0.0634f * (bass_gain - gain);
    int i;
    #pragma UNROLL(1)
    for (i = 0; i < HALF; i++) {
        a = 0.9366f * a + l[i]; back[i] = gain * l[i] + more * a;
        b = 0.9366f * b + r[i]; back_r[i] = gain * r[i] + more * b;
    }
    state[0] = a; state[1] = b;
}

/* s->in to s->tail.out: the reverb itself, one step. Two halves of a ring feed each other: all-pass, swaying line, damping,
 * all-pass, swaying line, loss. */
APART static void reverb(struct state *restrict s, float *restrict ring)
{
    const struct mode *restrict m = &modes[s->mode];
    float *restrict x = (float *)s->in, *restrict back = (float *)s->tail.back, smear = s->now[SMEAR];
    int w = (int)s->write, i;
    for (i = 0; i < 8; i++) allpass(x + (i & 1) * HALF, ring, ring, w, &m->in[i], m->in_gain[i >> 1] * smear);
    for (i = 0; i < 2 * HALF; i++) {                                            /* the loop levels off at 4 */
        float y = zfx_fmaxf(-6.0f, zfx_fminf(6.0f, x[i] + back[i ^ HALF]));
        x[i] = y - y * y * y * (1.0f / 108.0f);
    }
    for (i = 0; i < 4; i++) {
        float *restrict half = x + (i & 1) * HALF;
        const struct line *restrict l = &m->half[i & 1][i & 2];
        if (i == 2) lowpass(x, s->tail.damp, s->now[DAMP], s->now[FILTER]);
        allpass(half, ring, ring, w, l, m->ring_gain[i >> 1] * smear);
        sway(half, ring, ring, s, (unsigned int)i, l + 1);
    }
    decay(x, back, s->tail.bass, s->now[GAIN], s->now[BASS_GAIN]);
    collect(s->tail.out[0], ring, m->tap[0], w);
    collect(s->tail.out[1], ring, m->tap[1], w);
    s->write = (s->write + HALF) & MASK; s->steps++;
}

/* TONE's low-pass, back to the full rate, and the mix. */
APART static void play(struct state *restrict s, float *restrict left, float *restrict right, float wet, float dry)
{
    float *restrict a = (float *)s->work[0], *restrict b = (float *)s->work[1], *restrict out = (float *)s->tail.out;
    float wet_step = (s->now[WET] * s->open - wet) * 0.125f, dry_step = (s->now[DRY] - dry) * 0.125f;
    int i;
    lowpass(out, s->tail.top, s->now[TOP], s->now[FILTER]);
    #pragma UNROLL(1)
    for (i = 0; i < 2 * HALF; i++) a[i] = b[i] = out[i];
    half_band_filter(s->work, s->tail.up);
    #pragma UNROLL(1)
    for (i = 0; i < (int)FULL; i++) {
        const float *restrict from = i & 1 ? b : a;
        wet += wet_step; dry += dry_step;
        left[i] = left[i] * dry + zfx_fmaxf(-3.0f, zfx_fminf(3.0f, from[i >> 1] * wet));
        right[i] = right[i] * dry + zfx_fmaxf(-3.0f, zfx_fminf(3.0f, from[(i >> 1) + HALF] * wet));
    }
}

/* The coefficient of a low-pass k x 2^octaves up. */
APART static float corner(float octaves, float k)
{
    k *= power(octaves);
    return k * zfx_reciprocalf_fast(1.0f + k);
}

APART static void read_knobs(struct state *restrict s, const float *restrict v, const struct mode *restrict m)
{
    float *restrict want = s->want, mix = v[MIX];
    float seconds = 0.3f * power(DECAY_OCTAVES * v[DECAY]) + 0.04f;
    float loss = -9.9657843f * m->seconds * zfx_reciprocalf_fast(seconds);      /* log2 of what one half keeps */
    want[GAIN] = power(loss);
    want[BASS_GAIN] = power(loss * power(1.0f - 2.0f * v[BASS]));
    want[SMEAR] = zfx_fminf(1.0f, 0.3f + 0.7f * seconds);                       /* or the all-passes would outlast a short DECAY */
    want[TOP] = corner(4.3219281f * v[TONE], 0.142476f * m->air);               /* 1000 x 20^TONE Hz: pi x 1000 over the half rate */
    want[DAMP] = corner(5.2172f * v[TONE], 0.09817f * m->damp);                 /* the loop's: the same at 60, steeper */
    want[FILTER] = zfx_fminf(1.0f, 10.0f - 10.0f * v[TONE]);                    /* the last tenth of TONE takes both filters out */
    want[SWAY] = 4.0f * m->depth * v[MOD];
    want[WET] = mix * (1.5702429f + mix * mix * (-0.6417109f + mix * mix * 0.071468f));    /* a quarter sine */
    want[DRY] = mix < 0.5f ? 1.0f : 2.0f - 2.0f * mix;
}

APART static void follow(float *restrict now, const float *restrict want)
{
    int i;
    #pragma UNROLL(1)
    for (i = 0; i < VALUES; i++) {                                              /* in the end exactly there */
        float d = want[i] - now[i];
        now[i] += d * d < 1e-8f ? d : d * FOLLOW;
    }
}

SMALL(process)
static void process(const struct zfx_io *io)
{
    struct state *restrict s = io->state;
    float *restrict ring = io->delay, *restrict pre = io->delay + RING;
    unsigned int sync = io->knob_position[SYNC], mode = io->knob_position[MODE] & 3u, at, i, delay;

    if (io->restarted) { clear((float *)s, sizeof *s / sizeof(float)); s->mode = mode; }
    if (io->knob_changed & ~(1u << PRED | 1u << SYNC) || s->wiped < RING) read_knobs(s, io->knob_value, &modes[s->mode]);     /* or a new mode */
    if (s->wiped < RING) for (i = 0; i < (io->restarted ? VALUES : WET); i++) s->now[i] = s->want[i];    /* or a line could sway past its new end */
    delay = s->delay;
    if (s->fade == 0.0f) {                   /* not needed in a cross-fade, which costs enough by itself */
        delay = sync ? zfx_division_samples(sync - 1u, 2u * LONGEST) >> 1 : (unsigned int)(int)(io->knob_value[PRED] * 22.05f);
        delay = delay > LONGEST ? LONGEST : delay < HALF ? HALF : delay;
    }

    for (at = 0; at < io->frames; at += FULL) {
        float wet = s->now[WET] * s->open, dry = s->now[DRY], step;
        follow(s->now, s->want);

        /* A new mode has other lengths: fade the old one out, wipe the lines, then fade the input in from nothing. A knob
         * that returns before that fades it back in. */
        if (s->wiped == RING) {
            s->open = zfx_fminf(1.0f, s->mode != mode ? s->open - 0.02f : s->open + 0.02f);
            if (s->open < 0.0f) { s->mode = mode; s->wiped = 0; }
        }
        record(s, pre, io->left + at, io->right + at);
        if (s->wiped < RING) {
            clear(ring + s->wiped, WIPE); clear((float *)&s->tail, sizeof s->tail / sizeof(float));
            s->wiped += WIPE; s->open = 1.0f; s->from = PRE; s->fade = SHARE; s->delay = delay;
        } else {
            step = 0.0f;
            if (s->fade > 0.0f) { step = FADE_STEP; replay(s, pre, s->from, s->fade, -step); }
            replay(s, pre, s->delay, SHARE - s->fade, step);
            s->fade -= HALF * step;
            if (s->fade == 0.0f && s->delay != delay) { s->from = s->delay; s->delay = delay; s->fade = SHARE; }
            reverb(s, ring);
        }
        play(s, io->left + at, io->right + at, wet, dry);
    }
}

static const struct zfx_dial dials[] = {
    { 11, 33, ZFX_DIAL_KNOB(DECAY) }, { 54, 33, ZFX_DIAL_KNOB(MIX) }, { 97, 33, ZFX_DIAL_KNOB(MODE) },
};
static const struct zfx_icon icon = { .screen = { screen, .dial_style = ZFX_DIAL_SOLID, .dials = dials } };

const struct zfx_effect zfx_effect = {
    .name = "Gloaming",
    .category = "DLY",
    .id = 443,
    .version = "1.00",
    .icon = &icon,
    .description = "Lush 1970s-style digital reverb with tap-tempo pre-delay.",
    .knobs = knobs,
    .knob_count = KNOBS,
    .process = process,
    .state_bytes = sizeof(struct state),
    .delay_floats = RING + 2 * PRE,
    .dsp_cost = 80,                      /* ten times the average load in percent on a real MS-70CDR: 6.9 at the defaults, 7.8 at worst */
    .bypass = ZFX_BYPASS_TAILS,
};
