/* T-Res: two cross-coupled ladder filters woven into a stereo delay network, for the Zoom MS-70CDR. MIT, Jannik Assfalg.
 *
 * The idea is the Jomox T-Resonator's, taken from its public manual only: the delay plays into the filters, the filters
 * play back into the delay, and each filter can disturb the other. Twenty controls are folded into nine. Every loop
 * passes a tanh and a high-pass, so it can scream but not run away or stick at DC. Its own code throughout. */
#include "zfx.h"
#include "tres_picture.h"

enum { CUT, RESO, TIME, PROG, WEAVE, CROSS, SPLIT, MOD, RATE, KNOBS };
enum { LINES = 8, LONG = 65536, SHORT = 4096, PROGRAMS = 8 };
#define DRIVE 2.0f                                          /* the ladders limit at 1 / DRIVE */
#define COUPLING 0.00085f                                   /* 12 Hz high-pass in every feedback path, at 88.2 kHz */
#define SHORTEST 20.0f                                      /* samples: more than a block, so a block is read before it is written */
#define TINY 1e-18f

/* What a delay line follows: a fixed length in samples, or the left or right time as a ratio. */
enum { FIXED, LEFT, RIGHT };
struct line { float length; signed char sway; unsigned char follows; };  /* lines go left, right in turn; sway: hundredths of its length the modulation moves */
struct program {
    unsigned char lines, sum_from;                          /* lines from sum_from on feed each other as one reverb */
    float low, high, right;                                 /* TIME's range (samples, Hz or seconds) and the right side's ratio */
    float keep, damp, out, reverb_out, depth;               /* a line's own feedback, its highs, levels, chorus depth in samples */
    struct line line[LINES];
};
#define REVERB(a, b, c, d, e, f) { a, 0, FIXED }, { b, 0, FIXED }, { c, 0, FIXED }, { d, 0, FIXED }, { e, 0, FIXED }, { f, 0, FIXED }
static const struct program programs[PROGRAMS] = {
    { 8, 2, 0.1f, 8.0f, 1.0f, 0.0f, 0.8f, 1.0f, 0.35f, 180.0f, { { 620, 0, FIXED }, { 620, 0, FIXED }, REVERB(1327, 1523, 1801, 1999, 2239, 2477) } },
    { 8, 2, 0.05f, 5.0f, 1.0f, 0.6f, 0.9f, 0.9f, 0.3f, 110.0f, { { 140, 0, FIXED }, { 140, 0, FIXED }, REVERB(1327, 1523, 1801, 1999, 2239, 2477) } },
    { 4, 8, 26.5f, 1323.0f, 1.0f, 0.85f, 0.8f, 0.9f, 0, 0, { { 1, 0, LEFT }, { 1, 0, RIGHT }, { 0.7937f, 30, LEFT }, { 0.7937f, -30, RIGHT } } },
    { 6, 8, 26.5f, 1323.0f, 0.5f, 0.85f, 0.8f, 0.8f, 0, 0, { { 1, 4, LEFT }, { 1, -4, RIGHT }, { 0.5f, 4, LEFT }, { 0.5f, -4, RIGHT },
        { 0.6667f, 4, LEFT }, { 0.6667f, -4, RIGHT } } },
    { 2, 8, 132.3f, 22050.0f, 1.0f, 0.0f, 0.8f, 1.0f, 0, 0, { { 1, 0, LEFT }, { 1, 0, RIGHT } } },
    { 2, 8, 132.3f, 44100.0f, 0.06f, 0.0f, 0.8f, 1.0f, 0, 0, { { 1, 0, LEFT }, { 1, 0, RIGHT } } },
    { 8, 0, 0.3f, 6.0f, 1.0f, 0.0f, 0.55f, 0, 0.6f, 0, { { 887, 0, FIXED }, { 1013, 0, FIXED }, REVERB(1151, 1277, 1429, 1607, 1777, 1951) } },
    { 8, 0, 0.8f, 20.0f, 1.0f, 0.0f, 0.35f, 0, 0.6f, 0, { { 2053, 0, FIXED }, { 2281, 0, FIXED }, REVERB(2549, 2797, 3061, 3329, 3613, 3889) } },
};

static void signed_text(const struct zfx_value_text *v)
{
    unsigned int p = v->position, n = p > 100u ? p - 100u : 100u - p, tens = n * 205u >> 11;     /* n / 10, up to 100 */
    char *to = v->text;
    if (n) *to++ = p > 100u ? '+' : '-';
    n -= 10u * tens;
    if (tens > 9u) { *to++ = '1'; tens = 0; *to++ = '0'; }
    else if (tens) *to++ = (char)('0' + tens);
    *to++ = (char)('0' + n);
    *to = 0;
}
static const char *const program_labels[] = { "CHOR", "FLANG", "PIPE4", "PIPE6", "DLY 1", "DLY 2", "REV 1", "REV 2" };
#define CENTRED(called, start, words) { .name = called, .max = 200, .initial = 100 + (start), .law = ZFX_LINEAR(-1, 1), .value_text = signed_text, .explanation = words }
static const struct zfx_knob knobs[KNOBS] = {
    [CUT]   = { .name = "CUT", .max = 100, .initial = 62, .expression_max = 100, .law = ZFX_LINEAR(0, 1), .explanation = "Both filters' cutoff." },
    [RESO]  = CENTRED("RESO", 30, "Right: resonance. Left: deep unstable bass."),
    [TIME]  = { .name = "TIME", .max = 100, .initial = 70, .expression_max = 100, .law = ZFX_LINEAR(0, 1), .explanation = "Delay time, chorus rate or reverb time." },
    [PROG]  = { .name = "PROG", .max = PROGRAMS - 1, .initial = 4, .law = ZFX_STEPS, .labels = program_labels, .explanation = "The delay network." },
    [WEAVE] = CENTRED("WEAVE", 45, "Delay and filters into each other, either phase."),
    [CROSS] = CENTRED("CROSS", 0, "Right: filters fight. Left: they shake each other."),
    [SPLIT] = CENTRED("SPLIT", 25, "Shifts the right side's cutoff and time."),
    [MOD]   = CENTRED("MOD", 0, "Left: envelope times LFO. Right: LFO alone."),
    [RATE]  = { .name = "RATE", .max = 100, .initial = 25, .law = ZFX_LOG(0.15, 22), .explanation = "LFO speed." },
};

struct state {
    unsigned int write, valid, program, phase, sweep_phase, hold;
    float follow, duck, cut[2], g[2], k, in, back, mix, fm;
    float at[LINES], length[LINES], damp[LINES], keep[LINES], share, ranged, right;    /* keep to right change with a knob only */
    float ladder[2][5], y[2], half[2][6], before[2];        /* four stages and the coupling capacitor; half-band; last input */
};
struct memory {                                             /* the slot's delay memory */
    float lines[2 * LONG + (LINES - 2) * SHORT];
    float out[LINES][ZFX_MAX_FRAMES], sum[ZFX_MAX_FRAMES], wet[2][ZFX_MAX_FRAMES], send[2][ZFX_MAX_FRAMES];
};

ZFX_INLINE float held(float x, float most) { x = x > most ? most : x; return x < -most ? -most : x; }
ZFX_INLINE float inverse(float x) { float r = zfx__reciprocal_seed(x); return r * (2.0f - x * r); }
/* tanh(x) / x from x squared, within 0.1 % where it is used; the caller holds x at 3.646. */
ZFX_INLINE float bend(float s) { return (945.0f + s * (105.0f + s)) * inverse(945.0f + s * (420.0f + 15.0f * s)); }

/* Reads a block of one line, its delay moving by step a sample, and adds it to its side and to the reverb's sum. */
ZFX_INLINE void read_line(float *restrict out, float *restrict wet, float *restrict sum, float level, float share, const float *restrict ring, unsigned int mask, unsigned int write, float from, float step, float gain, unsigned int frames)
{
    ZFX_FRAME_LOOP
    for (unsigned int i = 0; i < frames; i++) {
        float d = from + step * (float)(int)(i + 1u);
        int whole = (int)d;
        unsigned int n = (write + i - (unsigned int)whole) & mask, o = (n - 1u) & mask;
        float a = ring[n], b = ring[o];
        a = gain * (a + (d - (float)whole) * (b - a));
        out[i] = a; wet[i] += level * a; sum[i] += share * a;
    }
}
#define RING(j) ((j) < 2u ? (j) * LONG : 2u * LONG + ((j) - 2u) * SHORT)
#define MASK(j) ((j) < 2u ? LONG - 1u : SHORT - 1u)

/* One half-sample of one ladder. x in, y out without DC; z: four stages, coupling capacitor; d and kd hold DRIVE. The stages are not run one
 * after another: stage n gives g^n u + rest p_n, with p_n the sum the stages before it hold, so all four are ready at once. */
#define LADDER(x, y, z1, z2, z3, z4, dc, g, g2, g3, g4, rest, kd, d) do { \
    float p2_ = z1 * (g) + z2, p3_ = p2_ * (g) + z3, s_ = ((z1 * (g3) + z2 * (g2)) + (z3 * (g) + z4)) * (rest); \
    float u_ = held((x) * (d) - (kd) * (s_ - dc), 3.646f), r_ = 2.0f * (rest); \
    u_ *= (2.0f / DRIVE) * bend(u_ * u_);                   /* twice the first stage's input */ \
    z1 = (g) * u_ + (r_ * z1 - z1);  z2 = (g2) * u_ + (r_ * p2_ - z2);  z3 = (g3) * u_ + (r_ * p3_ - z3); \
    z4 = (g4) * u_ + (2.0f * s_ - z4);  u_ = 0.5f * (g4) * u_ + (s_ - dc); \
    dc += COUPLING * u_; (y) = (1.0f - COUPLING) * u_; } while (0)
/* Two samples in, one out: two allpass paths, 51 dB down from 24 kHz. */
#define DOWN(early, late, out, h) do { \
    float a_ = 0.12723416f * ((late) - h[1]) + h[0], b_ = 0.40729437f * ((early) - h[4]) + h[3]; \
    h[2] = 0.68107068f * (a_ - h[2]) + h[1]; h[5] = 0.89874399f * (b_ - h[5]) + h[4]; \
    h[0] = (late); h[1] = a_; h[3] = (early); h[4] = b_; (out) = 0.5f * (h[2] + h[5]); } while (0)

static void process(const struct zfx_io *io)
{
    struct state *restrict s = io->state;
    struct memory *restrict m = (struct memory *)io->delay;
    float *restrict left = io->left, *restrict right = io->right;
    const float *v = io->knob_value;
    unsigned int frames = io->frames, wanted = io->knob_position[PROG], restarted = io->restarted, i, j;
    float n = (float)(int)frames, per_frame = inverse(n), pace = restarted ? 1.0f : n * (1.0f / 256.0f);
    wanted = wanted < PROGRAMS ? wanted : 0u;

    if (restarted) {
        float *z = &s->follow;
        for (i = 0; i < (sizeof(struct state) - 6u * sizeof(unsigned int)) / sizeof(float); i++) z[i] = 0.0f;
        s->write = s->phase = s->sweep_phase = s->hold = 0;
    }
    /* A new program fades the network out, then starts empty: memory not yet written is silent. */
    if (wanted != s->program || restarted) {
        s->duck -= n * (1.0f / 256.0f);
        if (s->duck <= 0.0f || restarted) { s->duck = 0.0f; s->program = wanted; s->valid = 0; }
    } else s->duck = zfx_fminf(1.0f, s->duck + n * (1.0f / 256.0f));
    const struct program *p = &programs[s->program];
    unsigned int fresh = !s->valid;

    /* Envelope of the louder side; an attack restarts the LFO at its top while the envelope shapes it. */
    float peak = 0.0f;
    ZFX_FRAME_LOOP
    for (i = 0; i < frames; i++) {
        float l = zfx_output_guard(left[i]), r = zfx_output_guard(right[i]);
        left[i] = l; right[i] = r;
        l = zfx_fabsf(l); r = zfx_fabsf(r); l = l > r ? l : r;
        peak = peak > l ? peak : l;
    }
    s->phase += frames * (unsigned int)(int)(v[RATE] * (4294967296.0f / ZFX_SAMPLE_RATE));
    if (s->hold) s->hold--;
    else if (peak > 2.0f * s->follow + 0.01f && v[MOD] < 0.0f) { s->phase = 0; s->hold = 256; }
    s->follow += (peak + TINY - s->follow) * (peak > s->follow ? 0.12f : 0.0015f);
    float swing = zfx_cospif(zfx_phase_half_turns(s->phase)), depth = v[MOD], other;
    if (depth < 0.0f) { swing *= -1.5f * depth * s->follow * inverse(s->follow + 0.25f); other = swing; }
    else { swing *= depth; other = -swing; }                /* alone, the LFO moves the two filters apart */

    /* Knobs glide with a time constant of about 6 ms, never quite to 0: no denormals. */
    float w = v[WEAVE], amount = zfx_fabsf(w), cross = v[CROSS], split = v[SPLIT];
    float cut = 9.1f * v[CUT] + 4.9f;                       /* octaves: 30 Hz to 16 kHz */
    s->cut[0] += (cut - s->cut[0]) * pace;
    s->cut[1] += (cut + 3.0f * split - s->cut[1]) * pace;
    s->k += (v[RESO] * (v[RESO] > 0.0f ? 5.2f : 1.8f) + TINY - s->k) * pace;
    s->in += (w * (2.0f - amount) + TINY - s->in) * pace;
    s->back += (1.6f * amount * zfx__sqrt(amount + TINY) + TINY - s->back) * pace;
    s->mix += (1.6f * zfx_fmaxf(cross, TINY) - s->mix) * pace;
    s->fm += (-6.0f * zfx_fminf(cross, -TINY) - s->fm) * pace;
    float g[2], step_g[2];
    for (j = 0; j < 2u; j++) {
        float x = zfx_fmaxf(4.3f, zfx_fminf(14.0f, s->cut[j] + 3.0f * (j ? other : swing))), x2;
        x = zfx__exp2(x) * (ZFX_PI / (2.0f * ZFX_SAMPLE_RATE)); x2 = x * x;
        x *= 1.0f + x2 * (0.333333333f + x2 * 0.133333333f);
        g[j] = restarted ? x : s->g[j]; step_g[j] = (x - g[j]) * per_frame; s->g[j] = x;
    }

    /* The network: where each line is read, and all of the block's delayed sound. */
    if (fresh || (io->knob_changed & ((1u << TIME) | (1u << SPLIT)))) {
        s->ranged = p->low * zfx_powf(p->high * inverse(p->low), v[TIME]);
        s->right = s->ranged * p->right * zfx__exp2(-split);
        s->share = 2.0f * inverse((float)(int)(LINES - p->sum_from) + TINY);
        float rate = -9.96578428f * inverse((p->sum_from ? 1.5f : s->ranged) * ZFX_SAMPLE_RATE);   /* 60 dB in so many seconds */
        for (j = 0; j < LINES; j++) s->keep[j] = j >= p->sum_from ? zfx__exp2(rate * p->line[j].length) : p->keep;
    }
    float ranged = s->ranged, times[3] = { 1.0f, ranged, s->right }, chorus[2] = { 0.0f, 0.0f };
    if (p->depth > 0.0f) {
        s->sweep_phase += frames * (unsigned int)(int)(ranged * (4294967296.0f / ZFX_SAMPLE_RATE));
        chorus[0] = p->depth * zfx_sinpif(zfx_phase_half_turns(s->sweep_phase));
        chorus[1] = p->depth * zfx_cospif(zfx_phase_half_turns(s->sweep_phase));
    }
    float *restrict wet_l = m->wet[0], *restrict wet_r = m->wet[1], *restrict sum = m->sum;
    for (i = 0; i < frames; i++) wet_l[i] = wet_r[i] = sum[i] = 0.0f;
    for (j = 0; j < p->lines; j++) {
        const struct line *line = &p->line[j];
        unsigned int mask = MASK(j), joined = j >= p->sum_from;
        float longest = (float)(int)(mask - 40u), slope = 0.5f * n, to, level = s->duck * (joined ? p->reverb_out : p->out);
        /* All the diffuse lines have fixed integer lengths. They start at
         * that length on reset, have no sway or chorus, and never glide. */
        if (joined && line->follows == FIXED && !line->sway && (j >= 2u || !p->depth)
            && line->length >= SHORTEST && line->length <= longest && (float)(int)line->length == line->length) {
            unsigned int delay = (unsigned int)(int)line->length, read = s->write - delay;
            const float *restrict ring = m->lines + RING(j);
            float *restrict out = m->out[j], *restrict wet = j & 1u ? wet_r : wet_l;
            float gain = delay + 2u <= s->valid ? 1.0f : 0.0f;
            if (j & 2u) level = -level;
            ZFX_FRAME_LOOP
            for (i = 0; i < frames; i++) {
                float a = gain * ring[(read + i) & mask];
                out[i] = a; wet[i] += level * a; sum[i] += a;
            }
            continue;
        }
        float target = line->length * times[line->follows];
        s->length[j] = fresh ? target : s->length[j] + held((target - s->length[j]) * n * (1.0f / 2048.0f), slope);
        to = s->length[j] * (1.0f + 0.01f * (float)line->sway * swing) + (j < 2u ? chorus[j] : 0.0f);
        to = zfx_fmaxf(SHORTEST, zfx_fminf(longest, to));
        if (fresh) s->at[j] = to;
        to = s->at[j] + held(to - s->at[j], slope);
        if (joined && (j & 2u)) level = -level;
        read_line(m->out[j], j & 1u ? wet_r : wet_l, sum, level, joined ? 1.0f : 0.0f, m->lines + RING(j), mask, s->write, s->at[j], (to - s->at[j]) * per_frame, zfx_fmaxf(to, s->at[j]) + 2.0f <= (float)(int)s->valid ? 1.0f : 0.0f, frames);
        s->at[j] = to;
    }

    /* The two filters, twice a sample, each hearing the other's last half-sample. Half of the bass a ladder
     * loses to resonance is given back, or the loop through the delay would die with RESO up. */
    {
        float *restrict send_l = m->send[0], *restrict send_r = m->send[1], *restrict a = s->ladder[0], *restrict b = s->ladder[1];
        float *restrict ha = s->half[0], *restrict hb = s->half[1];
        float k = s->k, lift = 1.0f + 0.5f * zfx_fmaxf(k, 0.0f), in = s->in, back = s->back, mix = s->mix, fm = s->fm * 0.25f, ya = s->y[0], yb = s->y[1], la = s->before[0], lb = s->before[1];
        float a1 = a[0] + TINY, a2 = a[1], a3 = a[2], a4 = a[3], a5 = a[4], b1 = b[0] + TINY, b2 = b[1], b3 = b[2], b4 = b[3], b5 = b[4], ga = g[0], gb = g[1];
        ZFX_FRAME_LOOP
        for (i = 0; i < frames; i++) {
            float xa = lift * (left[i] + in * wet_l[i]), xb = lift * (right[i] + in * wet_r[i]), ea, eb, ra, rb, da, db, ta, tb, a_1, b_1, a_2, b_2, ta2, ta3, ta4, tb2, tb3, tb4, ka, kb;
            ga += step_g[0]; gb += step_g[1];
            ta = zfx_fmaxf(0.2f, 1.0f + fm * yb); ta *= ta; ta = zfx_fminf(1.5f, ga * ta * ta);     /* the other filter on the cutoff */
            tb = zfx_fmaxf(0.2f, 1.0f + fm * ya); tb *= tb; tb = zfx_fminf(1.5f, gb * tb * tb);
            ra = inverse(1.0f + ta); rb = inverse(1.0f + tb); ta *= ra; tb *= rb; ra = 1.0f - ta; rb = 1.0f - tb;    /* they must add up to 1, or a low filter drifts */
            ta2 = ta * ta; ta3 = ta2 * ta; ta4 = ta2 * ta2; tb2 = tb * tb; tb3 = tb2 * tb; tb4 = tb2 * tb2;
            da = DRIVE * inverse(1.0f + k * ta4); db = DRIVE * inverse(1.0f + k * tb4); ka = k * da; kb = k * db;
            ea = 0.5f * (la + xa) + mix * yb; eb = 0.5f * (lb + xb) - mix * ya;
            LADDER(ea, a_1, a1, a2, a3, a4, a5, ta, ta2, ta3, ta4, ra, ka, da);
            LADDER(eb, b_1, b1, b2, b3, b4, b5, tb, tb2, tb3, tb4, rb, kb, db);
            ea = xa + mix * b_1; eb = xb - mix * a_1;
            LADDER(ea, a_2, a1, a2, a3, a4, a5, ta, ta2, ta3, ta4, ra, ka, da);
            LADDER(eb, b_2, b1, b2, b3, b4, b5, tb, tb2, tb3, tb4, rb, kb, db);
            ya = a_2; yb = b_2; la = xa; lb = xb;
            DOWN(a_1, a_2, ea, ha); DOWN(b_1, b_2, eb, hb);
            send_l[i] = left[i] + back * ea; send_r[i] = right[i] + back * eb;
            left[i] = ea; right[i] = eb;
        }
        a[0] = a1; a[1] = a2; a[2] = a3; a[3] = a4; a[4] = a5; b[0] = b1; b[1] = b2; b[2] = b3; b[3] = b4; b[4] = b5;
        s->y[0] = ya; s->y[1] = yb; s->before[0] = la; s->before[1] = lb;
    }

    /* Into the lines: the input, the filters' return, and the line's own or the whole reverb's echo. */
    float damp = p->damp * (p->sum_from ? 1.0f : 1.0f + 0.6f * swing);
    for (j = 0; j < p->lines; j += 2u) {
        unsigned int mask = MASK(j), write = s->write, joined = j >= p->sum_from;
        float keep_l = s->keep[j], keep_r = s->keep[j + 1u], share_l = joined ? keep_l * s->share : 0.0f, share_r = joined ? keep_r * s->share : 0.0f;
        float level = joined ? 0.35f : 1.0f - p->keep, zl = s->damp[j], zr = s->damp[j + 1u];
        const float *restrict send_l = m->send[0], *restrict send_r = m->send[1], *restrict out_l = m->out[j], *restrict out_r = m->out[j + 1u], *restrict all = m->sum;
        float *restrict ring_l = m->lines + RING(j), *restrict ring_r = m->lines + RING(j + 1u);
        ZFX_FRAME_LOOP
        for (i = 0; i < frames; i++) {
            zl += damp * (level * send_l[i] + keep_l * out_l[i] - share_l * all[i] + TINY - zl);
            zr += damp * (level * send_r[i] + keep_r * out_r[i] - share_r * all[i] + TINY - zr);
            ring_l[(write + i) & mask] = held(zl, 4.0f);
            ring_r[(write + i) & mask] = held(zr, 4.0f);
        }
        s->damp[j] = zl; s->damp[j + 1u] = zr;
    }
    s->write += frames;
    s->valid = s->valid + frames < LONG ? s->valid + frames : LONG;
}

static const struct zfx_dial dials[] = {
    { 11, 33, ZFX_DIAL_KNOB(CUT) }, { 54, 33, ZFX_DIAL_KNOB(RESO) }, { 97, 33, ZFX_DIAL_KNOB(TIME) },
};
static const struct zfx_icon icon = { .screen = { screen, .dial_style = ZFX_DIAL_SOLID, .dials = dials } };

const struct zfx_effect zfx_effect = {
    .name = "T-Res",
    .category = "DLY",
    .id = 445,
    .version = "1.02",
    .icon = &icon,
    .description = "Two ladder filters woven into a delay.",
    .knobs = knobs,
    .knob_count = KNOBS,
    .process = process,
    .state_bytes = sizeof(struct state),
    .delay_floats = sizeof(struct memory) / sizeof(float),
    .dsp_cost = 145,
    .bypass = ZFX_BYPASS_DRY,               /* a network that feeds itself would never fade as a tail */
};
