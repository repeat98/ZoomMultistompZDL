/* SweepFlt: a stereo sweeping filter for the Zoom MS-70CDR. MIT, Jannik Assfalg.
 *
 * An auto filter in nine knobs: two self-limiting state-variable stages a side at twice the
 * sample rate, moved in octaves by an envelope follower and a tap-synced LFO. Every type, slope and morph step is only a
 * set of coefficients, so TYPE glides. ref.c is the slow, exact model of the same filter. */
#include "zfx.h"
#include "sweepflt_picture.h"

enum { FREQ, RESO, TYPE, ENV, LFO, RATE, DRIVE, DECAY, SHAPE, KNOBS };
enum { FREE = 100 };                                        /* RATE: up to here in Hz, above it the 15 SYNC notes */
/* What the knobs mean to the filter, all of it gliding at 8 ms: cutoff in octaves, drive, stage A, stage B. */
enum { TUNE, SWEEP, SWING, HEAT, GAIN, AT_A, DAMP_A, DRY, LOW_A, BAND_A, HIGH_A, AT_B, LEAST, REST, LIMIT, BIAS, LOW, BAND, HIGH, LAWS };

#define LOWEST 4.32192809f                                  /* log2 of 20 Hz */
#define HIGHEST 14.1357092f                                 /* log2 of 18 kHz */

/* The file is kept near 20,000 bytes to save pedal storage, so everything that runs only on a knob change is compiled for size, and so is
 * the SDK's entry code (the zfx__ names), which is compiled with this file. */
#if defined(__TI_COMPILER_VERSION__)
#define SMALL_1(text) _Pragma(#text)
#define SMALL(name) SMALL_1(FUNC_CANNOT_INLINE(name)) SMALL_1(FUNCTION_OPTIONS(name, "--opt_for_space=3"))
SMALL(two_to) SMALL(root) SMALL(inverse) SMALL(aim) SMALL(copy) SMALL(number)
SMALL(freq_text) SMALL(type_text) SMALL(env_text) SMALL(rate_text) SMALL(shape_text)
_Pragma("FUNC_CANNOT_INLINE(zfx__value)")
#endif
static float two_to(float x)                                /* within 4 parts in a million; x between -30 and 30 */
{
    int whole = (int)(x + 32.0f) - 32;
    float f = x - (float)whole;
    return (1.0f + f * (0.6930297f + f * (0.24138634f + f * (0.052030286f + f * 0.013553672f)))) * zfx__pow2(whole);
}
static float root(float x) { return zfx__sqrt(x); }
static float inverse(float x) { return zfx_reciprocalf_fast(x); }

/* Writes x with so many decimals and returns the end; at most five characters for what is shown here. */
static char *number(char *text, float x, unsigned int places)
{
    static const unsigned short units[4] = { 1000, 100, 10, 1 };
    unsigned int n = (unsigned int)(int)(x + 0.5f), i, begun = 0;
    for (i = 0; i < 4u; i++) {
        unsigned int digit = 0, left = 3u - i;
        for (; n >= units[i]; n -= units[i]) digit++;
        begun |= digit | (left <= places);
        if (begun) *text++ = (char)('0' + digit);
        if (left && left == places) *text++ = '.';
    }
    *text = 0;
    return text;
}
static void copy(char *to, const char *from) { while ((*to++ = *from++) != 0) { } }
static void freq_text(const struct zfx_value_text *v)
{
    float hz = two_to(4.78135971f + (float)(int)v->position * (1.0f / 12.0f));
    if (hz < 999.5f) number(v->text, hz, 0);
    else copy(number(v->text, hz * 0.01f, 1), "k");
}
static void type_text(const struct zfx_value_text *v)
{
    static const char fixed[2][5] = { "GRIT", "LADR" };
    unsigned int t = v->position, step, lower;
    char *to = v->text;
    if (t < 2u) { copy(to, fixed[t]); return; }
    t -= 2u; lower = t < 16u ? 0u : 32u; t &= 15u; step = t & 3u; t >>= 2;
    if (!step) { to[0] = "LBHN"[t]; to[1] = "PPPT"[t]; to[2] = lower ? '1' : '2'; to[3] = lower ? '2' : '4'; }
    else {                                                  /* between two types: per cent of the second; small letters: 12 dB */
        to[0] = (char)("LBHNL"[t] + lower); to[1] = (char)("LBHNL"[t + 1u] + lower);
        to[2] = "0257"[step]; to[3] = "0505"[step];
    }
    to[4] = 0;
}
static void env_text(const struct zfx_value_text *v)
{
    int p = (int)v->position - 100;
    char *to = v->text;
    if (p) *to++ = p > 0 ? '+' : '-';
    number(to, zfx_fabsf((float)p), 0);
}
static void rate_text(const struct zfx_value_text *v)
{
    static const char notes[15][6] = {
        ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_16TH, "1/16"), ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_8TH " 3", "1/8T"),
        ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_16TH ".", "1/16."), ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_8TH, "1/8"),
        ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_4TH " 3", "1/4T"), ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_8TH ".", "1/8."),
        ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_4TH, "1/4"), ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_4TH ".", "1/4."),
        ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_4TH "x2", "1/4x2"), ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_4TH "x3", "1/4x3"),
        ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_4TH "x4", "1/4x4"), ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_4TH "x5", "1/4x5"),
        ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_4TH "x6", "1/4x6"), ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_4TH "x7", "1/4x7"),
        ZFX_NOTE_GLYPH_OR(ZFX_GLYPH_4TH "x8", "1/4x8"),
    };
    unsigned int p = v->position > 115u ? 115u : v->position, coarse = p > 88u;         /* from 10 Hz on, tenths are enough */
    if (p > FREE) { copy(v->text, notes[p - FREE - 1u]); return; }
    number(v->text, two_to((coarse ? -1.0f : 2.32192809f) + 0.0864385619f * (float)(int)p), coarse ? 1u : 2u);
}
static void shape_text(const struct zfx_value_text *v)
{
    static const char names[12][6] = { "SINE", "TRI", "UP", "DOWN", "SQR", "S&H", "SIN W", "TRI W", "UP W", "DWN W", "SQR W", "S&H W" };
    copy(v->text, names[v->position < 12u ? v->position : 11u]);
}

static const struct zfx_knob knobs[KNOBS] = {
    [FREQ]  = { .name = "FREQ", .max = 114, .initial = 60, .expression_max = 114, .law = ZFX_STEPS, .value_text = freq_text },
    [RESO]  = { .name = "RESO", .max = 100, .initial = 35, .expression_max = 100, .law = ZFX_LINEAR(0, 1) },
    [TYPE]  = { .name = "TYPE", .max = 33, .initial = 2, .law = ZFX_STEPS, .value_text = type_text },
    [ENV]   = { .name = "ENV", .max = 200, .initial = 135, .law = ZFX_LINEAR(-1, 1), .value_text = env_text },
    [LFO]   = { .name = "LFO", .max = 100, .initial = 20, .law = ZFX_LINEAR(0, 1) },
    [RATE]  = { .name = "RATE", .max = 115, .initial = 111, .law = ZFX_LOG(0.05, 20), .tap_tempo = 1, .numeric_max = FREE, .value_text = rate_text },
    [DRIVE] = { .name = "DRIVE", .max = 100, .initial = 40, .law = ZFX_LINEAR(0, 1) },
    [DECAY] = { .name = "DECAY", .max = 100, .initial = 40, .law = ZFX_LINEAR(0, 1) },
    [SHAPE] = { .name = "SHAPE", .max = 11, .initial = 0, .law = ZFX_STEPS, .value_text = shape_text },
};

struct state {
    unsigned int phase, free_step, rng, settled_frames;
    float attack, release, follow, held[2], sway[2], g[2];
    float path[2][21];                                      /* half-bands, filters and what passes between them */
};
/* Lives in the slot's delay memory, because state counts as file size. No value here passes 15, as the SDK asks. */
struct laws { float now[LAWS], to[LAWS], move[LAWS], glide[ZFX_MAX_FRAMES][LAWS]; };

/* Half-band filter as two allpass paths, 0.13/0.68 and 0.41/0.90: flat to 20 kHz, 51 dB down from 24 kHz. */
#define PATH_A0 0.12723416f
#define PATH_A1 0.68107068f
#define PATH_B0 0.40729437f
#define PATH_B1 0.89874399f
#define MOST 1.2f                                           /* full-scale noise can pile up in the half-band's phase */
#define TICKLE 1e-18f                                       /* keeps the filters out of denormals in silence */

/* tanh(x) / x from x squared, within 0.1 % up to x = 3.646, where tanh may stop. No division by the drive is left. */
#define TANH_END 3.646f
ZFX_INLINE float bend(float s)
{
    float den = 945.0f + s * (420.0f + 15.0f * s), r = zfx__reciprocal_seed(den);
    return (945.0f + s * (105.0f + s)) * (r * (2.0f - den * r));
}
ZFX_INLINE float held_to(float x, float most) { x = x > most ? most : x; return x < -most ? -most : x; }
/* Straight to 0.65, then a cubic that lands flat on 0.95. */
ZFX_INLINE float ceiling(float x)
{
    float straight = held_to(x, 0.65f), over = held_to((x - straight) * (1.0f / 0.3f), 1.5f);
    return straight + over * (0.3f - 0.0444444444f * over * over);
}
/* One sample in, two out, through the drive. Beyond most the drive is flat. */
#define UP(in, early, late, x1, a1, a2, b1, b2, heat, gain) do { \
    float x = (in), a = PATH_A0 * (x - a1) + x1, b = PATH_B0 * (x - b1) + x1, p_, q_; \
    a2 = PATH_A1 * (a - a2) + a1; b2 = PATH_B1 * (b - b2) + b1; x1 = x; a1 = a; b1 = b; \
    a = held_to(a2, most); p_ = a * (heat); b = held_to(b2, most); q_ = b * (heat); \
    (early) = a * (gain) * bend(p_ * p_); (late) = b * (gain) * bend(q_ * q_); } while (0)
/* Two samples in, through the ceiling, one out. */
#define DOWN(early, late, out, x1, a1, a2, y1, b1, b2) do { \
    float y = ceiling(early), x = ceiling(late), a = PATH_A0 * (x - a1) + x1, b = PATH_B0 * (y - b1) + y1; \
    a2 = PATH_A1 * (a - a2) + a1; b2 = PATH_B1 * (b - b2) + b1; x1 = x; a1 = a; y1 = y; b1 = b; \
    (out) = held_to(0.5f * (a2 + b2), MOST); } while (0)
/* One filter section: out = low, band and high mixed; TPT state-variable, w = tan(), d = w + damping, i = 1 / (1 + w d). */
#define SECTION(in, out, z1, z2, w, d, i, low, band, high) do { \
    float x_ = (in), hp, bp, lp; \
    hp = (x_ - ((d) * z1 + z2)) * (i); bp = z1 + (w) * hp; lp = z2 + (w) * bp; z1 = bp + (w) * hp; z2 = lp + (w) * bp; \
    (out) = (low) * lp + ((band) * bp + (high) * hp); } while (0)

static void aim(const float *restrict v, const unsigned int *restrict position, struct state *restrict s, float *restrict to)
{
    static const float mix[5][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 1, 0, 1 }, { 1, 0, 0 } };   /* low band high */
    float reso = v[RESO], heat = two_to(3.98631371f * v[DRIVE]) - 1.0f;                     /* 0 to 24 dB */
    float u = two_to(-6.32192809f * reso), trim = two_to(-0.664385619f * reso), limit = 0.5f, bias = 0.0f;
    float at_a = 1.0f, at_b = 1.0f, damp_a = 1.847759f, damp_b = 2.0f * u, blend = 1.0f, part = 0.0f, low, band, high;
    unsigned int type = position[TYPE], step = (type - 2u) & 15u;
    const float *m = mix[0];

    if (type == 0u) { blend = 0.0f; limit = 2.5f; bias = 0.15f; }                           /* GRIT: Sallen-Key low-pass, uneven soft clip */
    else if (type == 1u) {                                                                  /* LADR: (s+1)^4 + k is two sections */
        float w = root(1.0f - u * u), a = w * inverse(u + w), a2 = 2.0f * a * a;
        at_b = root(1.0f - 2.0f * a + a2); at_a = root(1.0f + 2.0f * a + a2);
        damp_a = (2.0f + 2.0f * a) * inverse(at_a);
        trim = inverse(root(1.0f + a2 * a2));                                               /* half of the ladder's bass loss, in dB */
        limit = 0.2f;
    } else {
        m = mix[step >> 2]; part = (float)(int)(step & 3u) * 0.25f;
        if (type < 18u) damp_b = 0.765367f * two_to(-4.93617847f * reso);                   /* Q 1.31, 0.71 or else 0.5 up to 40, */
        else { damp_b = 1.41421356f * two_to(-5.82192809f * reso); blend = 0.0f; }          /* straight in dB */
    }
    low = m[0] + part * (m[3] - m[0]); band = m[1] + part * (m[4] - m[1]); high = m[2] + part * (m[5] - m[2]);
    part = 1.0f + 1.6f * band * (1.0f - band); low *= part; band *= part; high *= part;     /* no hole beside the band-pass */
    limit += 2.0f * limit * v[DRIVE];
    to[TUNE] = 4.78135971f + (float)(int)position[FREQ] * (1.0f / 12.0f);
    to[SWEEP] = 12.0f * v[ENV]; to[SWING] = 4.0f * v[LFO];
    to[HEAT] = trim * heat; to[GAIN] = trim * inverse(bend(0.04f * heat * heat));           /* keeps the level of peaks at 0.2 */
    to[AT_A] = at_a; to[DAMP_A] = damp_a;
    to[DRY] = 1.0f - blend; to[LOW_A] = blend * low; to[BAND_A] = blend * band * damp_a; to[HIGH_A] = blend * high;
    to[AT_B] = at_b; to[LEAST] = damp_b; to[REST] = damp_b - limit * bias * bias; to[LIMIT] = limit; to[BIAS] = bias;
    to[LOW] = low; to[BAND] = band * root(1.41421356f * damp_b); to[HIGH] = high;
    s->release = two_to(-8.78463485f - 8.22881869f * v[DECAY]);                             /* 10 ms to 3 s */
    s->attack = zfx_fminf(0.095f, zfx_fmaxf(0.000498f, 76.9f * s->release));                /* a 35th of it, 0.5 to 86 ms */
    s->free_step = (unsigned int)(int)(v[RATE] * (4294967296.0f / ZFX_SAMPLE_RATE));
}

static void process(const struct zfx_io *io)
{
    struct state *restrict s = io->state;
    struct laws *restrict laws = (struct laws *)io->delay;
    float *restrict left = io->left, *restrict right = io->right, *restrict now = laws->now, *restrict move = laws->move;
    const float *restrict to = laws->to;
    unsigned int frames = io->frames, restarted = io->restarted, i, k;
    unsigned int rate = io->knob_position[RATE], shape = io->knob_position[SHAPE], wide = shape > 5u, before = s->phase;
    float n = (float)(int)frames, per_frame = inverse(n);
    float pace = restarted ? per_frame : 1.0f / 356.0f, soften = restarted ? 1.0f : n * (1.0f / 70.0f);

    if (io->knob_changed || restarted) aim(io->knob_value, io->knob_position, s, laws->to);
    /* Reuse the rows only after a whole block with no representable
     * movement. The envelope, filter and tempo keep advancing every block. */
    if (io->knob_changed || restarted || s->settled_frames != frames) {
        unsigned int moving = 0;
        for (i = 0; i < LAWS; i++) {
            float away = to[i] - now[i];
            move[i] = away * (zfx_fabsf(away) < 1e-9f ? per_frame : pace);                      /* arrives: no denormals */
            moving |= now[i] + move[i] != now[i];
        }
        for (k = 0; k < frames; k++) {
            float *restrict row = laws->glide[k];
            _Pragma("UNROLL(1)")
            for (i = 0; i < LAWS; i++) row[i] = now[i] += move[i];
        }
        s->settled_frames = moving ? 0u : frames;
    }

    /* The LFO keeps its phase whatever happens to RATE, SHAPE or the tempo. */
    s->phase += frames * (rate > FREE ? zfx_division_phase_step(rate - FREE - 1u) : s->free_step);
    if (s->phase < before || restarted) {
        s->rng = s->rng * 1664525u + 1013904223u; s->held[0] = zfx_phase_half_turns(s->rng);
        s->rng = s->rng * 1664525u + 1013904223u; s->held[1] = zfx_phase_half_turns(s->rng);
    }

    /* Follower on the louder side. Broken input stops here, before anything can remember it. */
    {
        float level = s->follow, attack = s->attack, release = s->release;
        ZFX_FRAME_LOOP
        for (i = 0; i < frames; i++) {
            float l = zfx_output_guard(left[i]), r = zfx_output_guard(right[i]), a = zfx_fabsf(l), b = zfx_fabsf(r);
            float d = (a > b ? a : b) + TICKLE - level;
            left[i] = l; right[i] = r;
            level += d * (d > 0.0f ? attack : release);
        }
        s->follow = level;
    }

    /* Both sides' cutoff in octaves, then as the filter's tan(pi f / 88200). */
    float step_g[2], centre = now[TUNE] + now[SWEEP] * s->follow * inverse(s->follow + 0.25f);
    if (wide) shape -= 6u;
    for (k = 0; k < 2u; k++) {
        unsigned int turned = k & wide;
        float h = zfx_phase_half_turns(s->phase + (turned << 31)), a = zfx_fabsf(h), l, x, x2;
        l = h >= 0.0f ? 1.0f : -1.0f;                                                       /* square */
        if (shape == 2u) l = h - l;                                                         /* up */
        if (shape == 3u) l = l - h;                                                         /* down */
        if (shape < 2u) l = a <= 0.5f ? 2.0f * h : 2.0f * (l - h);                          /* triangle */
        if (shape == 0u) l = zfx__sin_quarter_turn(l);
        if (shape == 5u) l = s->held[turned];
        s->sway[k] += (l - s->sway[k]) * soften;                                            /* 1.5 ms: soft edges */
        x = zfx_fmaxf(LOWEST, zfx_fminf(HIGHEST, centre + now[SWING] * s->sway[k]));
        x = two_to(x) * (ZFX_PI / (2.0f * ZFX_SAMPLE_RATE)); x2 = x * x;
        x *= 1.0f + x2 * (0.333333333f + x2 * (0.133333333f + x2 * 0.0539682540f));
        if (restarted) s->g[k] = x;
        step_g[k] = (x - s->g[k]) * per_frame;
    }

    /* Sample by sample: up to twice the rate and through the drive, twice through each stage, ceiling, back down. The four
     * parts work on four neighbouring samples, last one first, so the processor can run them side by side. That costs 3
     * samples of delay and saves half the time. */
    float most = TANH_END * inverse(zfx_fmaxf(now[HEAT], 1.0f));
    for (k = 0; k < 2u; k++) {
        float *restrict line = k ? right : left, *restrict p = s->path[k];
        float t = s->g[k], dt = step_g[k];
        _Pragma("UNROLL(1)")
        for (i = 0; i < 21u; i++) p[i] += TICKLE;           /* in every value: a high-pass would take it out of the input */
        ZFX_FRAME_LOOP
        for (i = 0; i < frames; i++) {
            const float *restrict c = laws->glide[i];
            float in = line[i], wa, wb, da, db, ia, ib, u;
            t += dt;
            wa = t * c[AT_A]; da = wa + c[DAMP_A]; u = 1.0f + wa * da; ia = zfx__reciprocal_seed(u); ia = ia * (2.0f - u * ia);
            /* Stage B limits itself: its damping grows with its own swing, once a sample. */
            wb = t * c[AT_B]; u = p[7] + c[BIAS]; db = c[REST] + c[LIMIT] * (u * u);
            db = db < c[LEAST] ? c[LEAST] : db; db = wb + (db > 2.0f ? 2.0f : db);
            u = 1.0f + wb * db; ib = zfx__reciprocal_seed(u); ib = ib * (2.0f - u * ib);
            DOWN(p[19], p[20], line[i], p[9], p[10], p[11], p[12], p[13], p[14]);
            SECTION(p[17], p[19], p[7], p[8], wb, db, ib, c[LOW], c[BAND], c[HIGH]);
            SECTION(p[18], p[20], p[7], p[8], wb, db, ib, c[LOW], c[BAND], c[HIGH]);
            SECTION(p[15], p[17], p[5], p[6], wa, da, ia, c[LOW_A], c[BAND_A], c[HIGH_A]);
            p[17] += c[DRY] * p[15];
            SECTION(p[16], p[18], p[5], p[6], wa, da, ia, c[LOW_A], c[BAND_A], c[HIGH_A]);
            p[18] += c[DRY] * p[16];
            UP(in, p[15], p[16], p[0], p[1], p[2], p[3], p[4], c[HEAT], c[GAIN]);
        }
        s->g[k] = t;
    }
}

static const struct zfx_dial dials[] = {
    { 11, 33, ZFX_DIAL_KNOB(FREQ) }, { 54, 33, ZFX_DIAL_KNOB(RESO) }, { 97, 33, ZFX_DIAL_KNOB(TYPE) },
};
static const struct zfx_icon icon = { .screen = { screen, .dial_style = ZFX_DIAL_SOLID, .dials = dials } };

const struct zfx_effect zfx_effect = {
    .name = "SweepFlt",
    .category = "DLY",
    .id = 442,
    .version = "1.02",
    .icon = &icon,
    .description = "Auto filter with envelope, tap-synced LFO and drive.",
    .knobs = knobs,
    .knob_count = KNOBS,
    .process = process,
    .state_bytes = sizeof(struct state),
    .delay_floats = sizeof(struct laws) / sizeof(float),
    .dsp_cost = 86,
    .output_guard = ZFX_OUTPUT_UNGUARDED,   /* DOWN bounds the output and the follower's loop keeps broken input out */
    .bypass = ZFX_BYPASS_CONTINUE,          /* the LFO keeps time while the effect is off */
};
