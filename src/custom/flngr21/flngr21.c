/* FLNGR-21: a stereo BBD flanger and double tracker for the Zoom MS-70CDR. MIT, Jannik Assfalg.
 *
 * The voice follows Jannik's own circuit model of the Dynacord TAM-21 . Dynacord
 * has no part in it, and none of its code or data is used. What makes it that
 * machine: the lopsided clock curve, charge that keeps its place in the line while the clock moves, inverted
 * regeneration and the 55 Hz corner in front of the chips. */
#include "zfx.h"
#include "flngr21_picture.h"

#ifdef __TI_COMPILER_VERSION__                              /* called where the compiler would copy them: file size */
#pragma FUNC_CANNOT_INLINE(aim)
#pragma FUNC_CANNOT_INLINE(zfx__clear)
#pragma FUNC_CANNOT_INLINE(zfx__value)
#endif

enum { RATE, DEPTH, REGEN, MIX, MANU, MODE, SYNC, DELAY, KNOBS };

#define RING 4096                        /* a line; the longest read is 2,480 back */
#define HISTORY 512                      /* blocks of clock history; the longest delay is 309 */
#define CYCLE 1048576.0f                 /* the clock is counted in cycles / 2^20 and may wrap */
#define CENTRE 24.888889f                /* 10.5 V of the clock driver, in steps of clock_cycles */
#define SWING 21.971556f                 /* the sweep amplifier's 13.5 V limit, in the same steps */
#define LEVEL 1.06f                      /* what the compander adds */
#define TINY 1e-9f                       /* adding and taking it away again leaves 0 of anything below 1e-16: no denormals */
#define SLEW 0.0019f                     /* how fast DEPTH, MANU and the right line's direction follow, steps of clock_cycles a sample */
#define SIDE 12.5f                       /* the right line's sweep is with (-) or against (+) the left; SLEW turns it round in 0.3 s */
#define STEPS 50                         /* search steps a block; a sweep needs 48 at most, the clock spans 1 to 47.5 */
#define SETTLE 2.8f                      /* samples the circuit's filters add to the delay */

/* Clock cycles per sample at 0..13.5 V of the driver, 33 points of the model's diode curve; the chip's driver stops
 * at 500 kHz. */
static const float clock_cycles[33] = {
    0.23894751f, 0.28927825f, 0.34483320f, 0.42134325f, 0.50239687f, 0.58436618f, 0.66670707f, 0.74921240f, 0.84643608f,
    0.97385645f, 1.1067674f, 1.2549753f, 1.4552781f, 1.6695323f, 1.9057188f, 2.2277586f, 2.5782492f, 2.9349377f,
    3.3302120f, 3.8453896f, 4.3968554f, 5.0366882f, 5.8806927f, 6.7772200f, 7.6818109f, 8.5846676f, 9.5727105f,
    10.831273f, 11.337868f, 11.337868f, 11.337868f, 11.337868f, 11.337868f,
};

static const char *const mode_labels[] = { "FL1", "FL2", "DT1", "DT2", "JET" };
static const char *const delay_labels[] = { "LONG", "SHRT", "LNG+", "SHR+" };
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
    [RATE]  = { .name = "RATE", .max = 100, .initial = 30, .expression_max = 100, .law = ZFX_LINEAR(0, 1), .explanation = "Sweep speed while SYNC is off, 0.1 to 10 Hz." },
    [DEPTH] = { .name = "DEPTH", .max = 100, .initial = 70, .expression_max = 100, .law = ZFX_LINEAR(0, 1), .explanation = "How far the triangle swoops." },
    [REGEN] = { .name = "F.B", .max = 100, .initial = 35, .expression_max = 100, .law = ZFX_LINEAR(0, 1), .explanation = "Regeneration. The top of the range runs away." },
    [MIX]   = { .name = "MIX", .max = 100, .initial = 50, .expression_max = 100, .law = ZFX_LINEAR(0, 1), .explanation = "Dry and effect equal at 50, effect alone at 100." },
    [MANU]  = { .name = "MANU", .max = 100, .initial = 0, .expression_max = 100, .law = ZFX_LINEAR(0, 1), .explanation = "Resting delay: longer. The right line goes shorter in FL2, DT1 and JET." },
    [MODE]  = { .name = "MODE", .max = 4, .initial = 0, .law = ZFX_STEPS, .labels = mode_labels, .explanation = "Flangers 1 and 2, double trackers 1 and 2, FL1 with opposed lines." },
    [SYNC]  = { .name = "SYNC", .max = 15, .initial = 0, .law = ZFX_STEPS, .tap_tempo = 1, .labels = sync_labels, .explanation = "One sweep out and back lasts this note at the tapped tempo." },
    [DELAY] = { .name = "DELAY", .max = 3, .initial = 0, .law = ZFX_STEPS, .labels = delay_labels, .explanation = "Long or short line; + flips the effect's polarity." },
};

#ifdef ZFX_FRAMES                                           /* the pedal's block length is known when the file is built */
#define FRAMES (unsigned int)ZFX_FRAMES
#define LONGEST_BLOCK ZFX_FRAMES
#else
#define FRAMES io->frames
#define LONGEST_BLOCK ZFX_MAX_FRAMES
#endif

enum { MANUAL, SWEEP, TWIST, DRY, LOOP, WET, GLIDES };      /* the last two are silent while a mode changes */
enum { ADD = 8, SHORT = 16, ON = 32 };                      /* beside the mode in `playing` */

struct state {
    unsigned int phase, pace, head, playing;                /* head counts blocks */
    unsigned int tail[2], sum[2], seeking, apart;           /* apart: the last block in which the lines differed */
    float clock[2], place[2], rate;
    float goal[GLIDES], now[GLIDES], step[GLIDES];
    float turn, cross, back, direct;                        /* the modes are only signs and shares */
    float z[2][3];                                          /* the high-pass and treble filter in front of each line */
    float line[2][LONGEST_BLOCK];                           /* what comes out of each line, then what goes in next */
};

/* The delay memory: two lines, then two histories of the running clock counts. A count keeps its top 23 bits as the
 * fraction of a float from 1 to 2, because that memory may only hold ordinary floats; shifting left by 9 gives it back. */
#define DELAY_FLOATS (2 * RING + 2 * HISTORY)
ZFX_INLINE unsigned int count(const float *h, unsigned int at) { zfx__bits v = { .f = h[at % HISTORY] }; return v.u << 9; }

ZFX_INLINE float bound(float x, float most) { return zfx_fminf(zfx_fmaxf(x, -most), most); }     /* this order turns a NaN into -most */

/* Knobs and mode to targets, only when one of them changes. */
static void aim(const float *restrict v, struct state *restrict s)
{
    float p = 100.0f * v[DEPTH], q = 220.0f * p * zfx_reciprocalf_fast(p + 220.0f);      /* the 100k pot, loaded with 220k */
    unsigned int mode = s->playing & 7u, tracks = mode == 2u || mode == 3u;
    float r = v[REGEN], load = 1100.0f * r * zfx_reciprocalf_fast(100.0f * r + 11.0f), wet = tracks ? LEVEL : 0.5f * LEVEL, x;
    s->turn = mode & 1u ? -1.0f : 1.0f;
    s->goal[TWIST] = mode == 0u || mode == 3u ? -SIDE : SIDE;
    s->cross = tracks ? 0.0f : 1.0f; s->back = tracks ? -1.0f : 1.0f;
    s->direct = tracks ? 1.0f : 0.47f;
    /* 0.1 * 100^RATE Hz as a phase step: e^x of an eighth of the exponent, squared three times. */
    x = 0.57564627f * (v[RATE] - 0.5f); x = 1.0f + x * (1.0f + x * (0.5f + x * (0.16666667f + x * 0.041666667f)));
    x *= x; x *= x; s->rate = 97391.549f * x * x;
    s->goal[MANUAL] = 25.152633f * v[MANU];                 /* volts times 680k / 220k, in steps of clock_cycles */
    s->goal[SWEEP] = 25.152633f * q * zfx_reciprocalf_fast(101.0f - p + q);
    s->goal[DRY] = s->playing & ON ? zfx_fminf(1.0f, 2.0f - 2.0f * v[MIX]) : 1.0f;
    s->goal[WET] = (s->playing & ADD ? wet : -wet) * zfx_fminf(1.0f, 2.0f * v[MIX]);
    s->goal[LOOP] = (tracks ? 1.1322727f : 2.2645454f) * load * zfx_reciprocalf_fast((tracks ? 106.0f : 127.0f) - 100.0f * r + load);
}

static void process(const struct zfx_io *io)
{
    struct state *restrict s = io->state;
    float *restrict left = io->left, *restrict right = io->right;
    unsigned int frames = FRAMES, i, k, note = io->knob_position[SYNC], delay_knob = io->knob_position[DELAY], changed = io->knob_changed, open, twins;
    unsigned int wanted = io->knob_position[MODE] + (delay_knob & 1u) * SHORT + (delay_knob >> 1) * ADD + io->engaged * ON;
    float n = (float)(int)frames, u;

    /* A new mode, line or bypass waits for the effect to fade out, 6 ms, and a new line until its place is found. The
     * lines run on in bypass: nothing old after it. */
    open = s->playing == wanted && wanted & ON && !s->seeking;
    if (s->playing != wanted && s->now[LOOP] == 0.0f && s->now[WET] == 0.0f) { s->playing = wanted; changed = 1; }
    if (changed) aim(io->knob_value, s);

    /* Knob glides: 0.3 s from end to end for the sweep, or its jump would squeal; 6 ms for the levels. */
    for (k = 0; k < GLIDES; k++) {
        float goal = k < LOOP || open ? s->goal[k] : 0.0f, now = io->restarted ? goal : s->now[k];
        float d = bound(goal - now, k < DRY ? n * SLEW : n * (1.0f / 256.0f)), next = now + d;
        s->now[k] = zfx_fabsf(goal - next) < 1e-6f ? goal : next;
        s->step[k] = d * (1.0f / n);
    }

    if (s->head % 16u == 0u) s->pace = note ? zfx_division_phase_step(note - 1u) : (unsigned int)(int)s->rate;     /* the division costs 800 cycles */
    s->phase += frames * s->pace;
    u = 2.0f * zfx_fabsf(zfx_phase_half_turns(s->phase)) - 1.0f;
    u = bound(s->now[MANUAL] + u * s->now[SWEEP], SWING);

    /* In FL1 both lines get the same input and clock. Once all they hold is the same, the right one is copied. */
    if (s->playing & 7u || s->now[TWIST] != -SIDE) s->apart = s->head;
    twins = s->head - s->apart > HISTORY;

    s->head++; s->seeking = 0;
    for (k = 0; k < 2; k++) {
        /* The clock. A sample leaves its line once the clock has run 1024 (256) cycles since it went in, so the delay is
         * the time back to where the running count was that much less, and a moving clock bends pitch as a real BBD does. */
        float x = zfx_fminf(31.999f, CENTRE + (k ? s->now[TWIST] : -SIDE) * (1.0f / SIDE) * u), clock, delay, last = s->place[k];
        float *restrict ring = io->delay + k * RING, *restrict line = s->line[k], *restrict z = s->z[k];
        float *restrict h = io->delay + 2 * RING + k * HISTORY;
        unsigned int tail = s->tail[k], steps = STEPS, want, by, at = (unsigned int)(int)x, write = (s->head - 1u) * frames;
        zfx__bits sum;
        clock = clock_cycles[at] + (x - (float)(int)at) * (clock_cycles[at + 1] - clock_cycles[at]);
        s->sum[k] += (unsigned int)(int)((clock + s->clock[k]) * (n * 0.5f * CYCLE));
        s->clock[k] = clock;
        sum.u = s->sum[k] >> 9 | 0x3f800000u;
        h[s->head % HISTORY] = sum.f;
        if (k && twins) {
            const float *restrict from = io->delay, *restrict out = s->line[0], *restrict y = s->z[0];
            s->tail[1] = s->tail[0]; s->place[1] = s->place[0];
            z[0] = y[0]; z[1] = y[1]; z[2] = y[2];
            at = (write - frames) % RING;                       /* a block never wraps inside the ring */
            ZFX_FRAME_LOOP
            for (i = 0; i < frames; i++) { ring[at + i] = from[at + i]; line[i] = out[i]; }
            break;
        }
        want = s->sum[k] - (s->playing & SHORT ? 256u << 20 : 1024u << 20);
        /* The count wraps at 4096 cycles, so the search goes on from the last place. */
        for (; steps && (int)(count(h, tail + 1u) - want) <= 0; steps--) tail++;
        for (; steps && tail && (int)(count(h, tail) - want) > 0; steps--) tail--;
        s->tail[k] = tail; s->seeking |= !steps;
        at = count(h, tail);
        delay = n * ((float)(int)(s->head - tail)
                     - (float)(int)(want - at) * zfx_reciprocalf_fast((float)(int)(count(h, tail + 1u) - at))) + SETTLE;
        s->place[k] = delay = zfx_fminf(delay, RING - 64.0f);   /* longer while a line fills; it must not read round the ring */

        /* The last block goes in: 55 Hz high-pass and the three-tap treble filter. */
        {
            float x0 = z[0], h0 = z[1], a0 = z[2];
            ZFX_FRAME_LOOP
            for (i = 0; i < frames; i++) {
                float y = line[i] + TINY - TINY, v = 0.99209f * h0 + 0.99209f * (y - x0);
                ring[(write - frames + i) % RING] = 0.21858f * (v + a0) + 0.56284f * h0;
                x0 = y; a0 = h0; h0 = v;
            }
            z[0] = x0; z[1] = zfx_fabsf(h0) < TINY ? 0.0f : h0; z[2] = a0;
        }

        /* This block comes out, four-point Hermite: a straight line and two bends. The place counts samples / 2^20 and
         * wraps with the ring. */
        at = ((write - 1u) << 20) - ((unsigned int)(int)(last * 524288.0f) << 1);
        by = (1u << 20) - ((unsigned int)(int)((delay - last) * (524288.0f / n)) << 1);
        ZFX_FRAME_LOOP
        for (i = 0; i < frames; i++) {
            float t, w, a, b, c, d;
            at += by;
            a = ring[((at >> 20) - 1u) % RING]; b = ring[at >> 20]; c = ring[((at >> 20) + 1u) % RING]; d = ring[((at >> 20) + 2u) % RING];
            t = (float)(int)(at & 0xfffffu) * (1.0f / 1048576.0f); w = 0.5f * t * (1.0f - t);
            line[i] = (b + t * (c - b)) - (w * (1.0f - t) * ((a - b) + (c - b)) + w * t * ((d - c) - (c - b)));
        }
    }

    /* Regeneration and mix. */
    {
        float *restrict line0 = s->line[0], *restrict line1 = s->line[1];
        float turn = s->turn, cross = s->cross, back = s->back, direct = s->direct, other = cross * direct;
        float d_dry = s->step[DRY], d_wet = s->step[WET], d_loop = s->step[LOOP];
        float dry = s->now[DRY] - d_dry * (n - 1.0f), wet = s->now[WET] - d_wet * (n - 1.0f), loop = s->now[LOOP] - d_loop * (n - 1.0f);
        ZFX_FRAME_LOOP
        for (i = 0; i < frames; i++) {
            float l = left[i], r = right[i], j = turn * line0[i], m = line1[i], regen = loop * (j + back * m);
            line0[i] = bound(direct * l + other * r - regen, 0.943f);              /* the first preamp clips */
            line1[i] = bound(direct * r + other * l - regen, 0.943f);
            left[i] = l * dry + wet * (j + cross * m);
            right[i] = r * dry + wet * (cross * (turn * j) + m);
            dry += d_dry; wet += d_wet; loop += d_loop;
        }
    }
}

static const struct zfx_dial dials[] = {
    { 11, 33, ZFX_DIAL_KNOB(RATE) }, { 54, 33, ZFX_DIAL_KNOB(DEPTH) }, { 97, 33, ZFX_DIAL_KNOB(REGEN) },
};
static const struct zfx_icon icon = { .screen = { screen, .dial_style = ZFX_DIAL_SOLID, .dials = dials } };

const struct zfx_effect zfx_effect = {
    .name = "FLNGR-21",
    .category = "DLY",
    .id = 444,
    .version = "1.00",
    .icon = &icon,
    .description = "BBD flanger and double tracker with tap tempo.",
    .knobs = knobs,
    .knob_count = KNOBS,
    .process = process,
    .state_bytes = sizeof(struct state),
    .delay_floats = DELAY_FLOATS,
    .dsp_cost = 30,                         /* ten times the average load in percent on a real MS-70CDR: 2.2 in FL1, 2.8 in the other modes */
    .bypass = ZFX_BYPASS_CUSTOM,            /* process() fades itself, and is bounded by its own clip: smaller file */
    .output_guard = ZFX_OUTPUT_UNGUARDED,
};

/* No knob here has a logarithmic or decibel law, so the SDK's entry code (included after this file) need not carry them. */
#define zfx__exp2(x) (x)
#define zfx__log2(x) (x)
