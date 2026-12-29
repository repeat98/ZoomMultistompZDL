/* Ferric: a mono tape echo with stereo dry for the Zoom MS-70CDR. MIT, Jannik Assfalg.
 *
 * The voice follows UA's Galaxy Tape Echo, measured from its audio output only: three playback heads at 1 : 1.89 : 2.735,
 * a low-pass that follows tape speed and age, a mid-emphasised tanh tape curve, and wow that turns with the capstan.
 * RecLv, WOW and AGE at 50 are Galaxy's own centre settings. The first six knobs keep the stock TapeEcho3's order,
 * ranges and SYNC steps. Its own code throughout. */
#include "zfx.h"
#include "ferric_tables.h"
#include "ferric_picture.h"

enum { FB, MIX, TIME, REC, SYNC, PRE, WOW, AGE, HEADS, KNOBS };

#define RING 176000                      /* a slot holds 176,400: 4 s */
#define REACH 200                        /* wow, flutter and the interpolation's neighbour, in samples */
#define LONGEST (RING - REACH - 64)
#define FADE 512                         /* 11.6 ms from one SYNC time to the next */

static void time_text(const struct zfx_value_text *v)
{
    unsigned int ms = v->position + 10u, at = 0, unit = 1000u, digit;
    for (; unit; unit = unit == 1000u ? 100u : unit == 100u ? 10u : unit == 10u ? 1u : 0u) {
        for (digit = 0; ms >= unit; ms -= unit) digit++;
        if (digit || at || unit == 1u) v->text[at++] = (char)('0' + digit);
    }
    v->text[at] = 0;
}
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
static const char *const switch_labels[] = { "OFF", "ON" };
static const char *const head_labels[] = { "1", "2", "3", "1+2", "2+3", "1+3", "1+2+3" };

static const unsigned char head_masks[] = { 1, 2, 4, 3, 6, 5, 7 };
static const float head_ratio[3] = { 1.0f, 1.89f, 2.735f }, head_gain[3] = { 1.0f, 1.12f, 0.97f };
/* By how many heads play: their level, and how far the feedback is held back. */
static const float head_share[4] = { 0.0f, 1.0f, 0.70710678f, 0.57735027f }, head_loop[4] = { 0.0f, 1.0f, 0.76f, 0.66f };

static const struct zfx_knob knobs[KNOBS] = {
    [FB]   = { .name = "F.B", .max = 100, .initial = 50, .expression_max = 100, .law = ZFX_LINEAR(0, 1), .explanation = "Repeats. The top of the range runs away." },
    [MIX]  = { .name = "MIX", .max = 100, .initial = 45, .expression_max = 100, .law = ZFX_LINEAR(0, 1), .explanation = "Full dry up to 50, echo alone at 100." },
    [TIME] = { .name = "TIME", .max = 990, .initial = 350, .law = ZFX_LINEAR(10, 1000), .value_text = time_text, .explanation = "Delay in ms while SYNC is off." },
    [REC]  = { .name = "RecLv", .max = 100, .initial = 50, .law = ZFX_LINEAR(-14, 14), .explanation = "Level onto the tape: higher is dirtier." },
    [SYNC] = { .name = "SYNC", .max = 15, .initial = 0, .law = ZFX_STEPS, .tap_tempo = 1, .labels = sync_labels, .explanation = "Note value at the tapped tempo." },
    [PRE]  = { .name = "P-Amp", .max = 1, .initial = 0, .law = ZFX_SWITCH, .labels = switch_labels, .explanation = "Warm preamp on dry and echo." },
    [WOW]  = { .name = "WOW", .max = 100, .initial = 50, .law = ZFX_LINEAR(0, 2), .explanation = "Slow drift and flutter." },
    [AGE]  = { .name = "AGE", .max = 100, .initial = 50, .law = ZFX_LINEAR(0, 1), .explanation = "Darker, less steady tape." },
    [HEADS] = { .name = "HEADS", .max = 6, .initial = 0, .law = ZFX_STEPS, .labels = head_labels, .explanation = "Playback heads. The first one lands on TIME or SYNC." },
};

struct state {
    unsigned int write, valid, mode, fade, heads, from_heads;
    int position, from;                                     /* the first playing head's delay in samples / 256 */
    unsigned int wow_phase, flutter_phase, rng;
    float speed, wow_rate, flutter_rate, flutter_target, wobble[3];
    float drive, feedback, wet, dry, age;
    float target_drive, target_feedback, target_wet, target_dry;
    float corner[3], worn[3];
    float z[9][2];                                          /* the filters in signal order: five playback, four record */
    float head[ZFX_MAX_FRAMES], old[ZFX_MAX_FRAMES];
};

ZFX_INLINE float curve(float x)
{
    float a = zfx_fminf(zfx_fabsf(x), 4.0f) * 64.0f;
    int i = (int)a;
    float t = tape_curve[i] + (a - (float)i) * (tape_curve[i + 1] - tape_curve[i]);
    return x < 0.0f ? -t : t;
}

/* Adds one head's samples for a block: position/256 + offset samples behind the record head, moving by step a sample. */
ZFX_INLINE void read_head(float *restrict out, const float *restrict ring, const struct state *s, int position,
                          float offset, float step, float gain, unsigned int frames)
{
    float at = (float)(position & 255) * (1.0f / 256.0f) + offset + (float)REACH;
    int newest = (int)s->write - (position >> 8) + REACH;
    gain = (unsigned int)(position >> 8) + REACH <= s->valid ? gain : 0.0f;      /* tape not recorded yet is silent */
    ZFX_FRAME_LOOP
    for (unsigned int i = 0; i < frames; i++) {
        float d = at + step * (float)(int)(i + 1u);
        int k = (int)d, n = newest + (int)i - k, o, p, m;
        float f = d - (float)k, a, b, c, e;
        n = n < 0 ? n + RING : n; n = n >= RING ? n - RING : n;
        o = n ? n - 1 : RING - 1; p = o ? o - 1 : RING - 1; m = n + 1 == RING ? 0 : n + 1;
        a = ring[m]; b = ring[n]; c = ring[o]; e = ring[p];                       /* four-point Hermite */
        out[i] += gain * (b + 0.5f * f * (c - a + f * (2.0f * a - 5.0f * b + 4.0f * c - e + f * (3.0f * (b - c) + e - a))));
    }
}

ZFX_INLINE unsigned int head_count(unsigned int mask) { return (mask & 1u) + (mask >> 1 & 1u) + (mask >> 2); }
ZFX_INLINE unsigned int first_head(unsigned int mask) { return mask & 1u ? 0u : mask & 2u ? 1u : 2u; }

/* All playing heads; `position` is the first one's, the others keep the machine's spacing. */
ZFX_INLINE void play(float *restrict out, const float *restrict ring, const struct state *s, unsigned int choice,
                     int position, int moved, const float *restrict swing, unsigned int frames, float per_frame)
{
    unsigned int mask = head_masks[choice], first = first_head(mask), h, i;
    float share = head_share[head_count(mask)];
    for (i = 0; i < frames; i++) out[i] = 0.0f;
    for (h = first; h < 3u; h++) {
        float ratio = head_ratio[h] * zfx_reciprocalf_fast(head_ratio[first]), at = (float)position * ratio;
        if (!(mask >> h & 1u) || at > (float)LONGEST * 256.0f) continue;           /* a head beyond the 4 s of tape is silent */
        read_head(out, ring, s, h == first ? position : (int)at, s->wobble[h],
                  (swing[h] + (float)moved * ratio * (1.0f / 256.0f)) * per_frame, share * head_gain[h], frames);
    }
}

/* One filter step, transposed direct form II: b0 b1 b2, then the negated a1 a2. */
#define FILTER(x, y, z, b0, b1, b2, a1, a2) do { \
    float in_ = (x), out_ = (b0) * in_ + z##1; \
    z##1 = (b1) * in_ + (a1) * out_ + z##2; z##2 = (b2) * in_ + (a2) * out_; (y) = out_; } while (0)

static void process(const struct zfx_io *io)
{
    struct state *restrict s = io->state;
    float *restrict left = io->left, *restrict right = io->right, *restrict ring = io->delay;
    const float *v = io->knob_value;
    unsigned int frames = io->frames, sync = io->knob_position[SYNC], i, j;
    float n = (float)(int)frames, per_frame = zfx_reciprocalf_fast(n);
    float swing[3];

    /* Knobs. */
    unsigned int heads = io->knob_position[HEADS] > 6u ? 0u : io->knob_position[HEADS], h;
    int target = sync ? (int)zfx_division_samples(sync - 1u, LONGEST) : (int)(v[TIME] * 44.1f);
    target = (target > LONGEST ? LONGEST : target) * 256;
    /* Only these four knobs change the gain targets. Keep the motor,
     * tempo lookup and sample-by-sample gain smoothing running as before. */
    if (io->restarted || (io->knob_changed & ((1u << FB) | (1u << MIX) | (1u << REC) | (1u << HEADS)))) {
        float fb = v[FB], mix = v[MIX];
        float level = zfx_exp10f(v[REC] * 0.05f);
        float makeup = zfx_exp10f(v[REC] * -0.03f);             /* the Octatrack Tape Echo's: hotter tape comes back 0.4 dB a dB louder */
        s->target_drive = 1.870684f * level;                        /* RecLv 50 is Galaxy's Input 5 */
        s->target_feedback = 2.36f * zfx_powf(fb, 2.26f)            /* Galaxy's Feedback knob: one head runs away from about 69 */
                       * head_loop[head_count(head_masks[heads])];
        s->target_wet = 1.412538f * mix * mix * (1.3f - 0.3f * mix * mix * mix * mix * mix) * makeup * (1.0f / 1.870684f);
        s->target_dry = mix < 0.5f ? 1.0f : 2.0f - 2.0f * mix;
    }
    float drive = s->target_drive, feedback = s->target_feedback, wet = s->target_wet, dry = s->target_dry;

    if (io->restarted) {
        s->write = 0; s->valid = 0; s->mode = sync; s->fade = 0; s->position = s->from = target; s->heads = s->from_heads = heads;
        s->wow_phase = 0; s->flutter_phase = 751934170u; s->rng = 0x6d2b79f5u;
        s->flutter_rate = s->flutter_target = 973915.0f; s->wobble[0] = s->wobble[1] = s->wobble[2] = 0.0f; s->wow_rate = 65252.0f;
        s->drive = drive; s->feedback = feedback; s->wet = wet; s->dry = dry; s->age = v[AGE];
        for (i = 0; i < 9; i++) s->z[i][0] = s->z[i][1] = 0.0f;
    }

    /* The motor: TIME glides; a new SYNC time, tapped tempo or head choice crossfades instead. */
    int moved = 0;
    if (!s->fade && (sync || s->mode != sync || s->heads != heads)) {
        if (s->position != target || s->heads != heads) {
            s->from = s->position; s->from_heads = s->heads; s->position = target; s->heads = heads; s->fade = FADE;
        }
        s->mode = sync;
    } else if (!s->fade && s->position != target) {
        int most = (int)frames * 128, error = target - s->position;
        moved = (int)((float)error * n * (1.0f / 2048.0f));
        moved = moved ? moved : error > 0 ? 1 : -1;
        moved = moved > most ? most : moved < -most ? -most : moved;
    }

    /* Tape speed, held inside the machine's own range for tone and wow: slower tape is darker. */
    float speed = 17640.0f * 256.0f * head_ratio[first_head(head_masks[s->heads])] * zfx_reciprocalf_fast((float)s->position);
    speed = zfx_fmaxf(TAPE_SLOWEST, zfx_fminf(TAPE_FASTEST, speed));
    s->speed += (speed - s->speed) * (io->restarted ? 1.0f : n * (1.0f / 512.0f));
    s->age += (v[AGE] - s->age) * n * (1.0f / 512.0f);
    {
        float a = zfx_fminf(s->age * 8.0f, 7.999f), b = zfx_fmaxf(0.0f, (s->speed - TAPE_SLOWEST) * TAPE_SPEED_STEPS);
        int ai = (int)a, bi = (int)b;
        a -= (float)ai; b -= (float)bi;
        for (j = 0; j < 3; j++) {
            s->corner[j] = tape_corner[bi][j] + b * (tape_corner[bi + 1][j] - tape_corner[bi][j]);
            s->worn[j] = tape_worn[ai][j] + a * (tape_worn[ai + 1][j] - tape_worn[ai][j]);
        }
    }

    /* Wow turns with the capstan, 0.67 Hz per unit of speed, each turn at a slightly different rate; flutter is random
     * around 9 Hz. A head hears the speed error collected since the record head, so its delay sways by the difference of
     * the capstan's position now and one travel time ago. */
    unsigned int before = s->wow_phase;
    s->wow_phase += (unsigned int)(int)((float)(int)frames * s->wow_rate * s->speed);
    if (s->wow_phase < before) {
        s->rng ^= s->rng << 13; s->rng ^= s->rng >> 17; s->rng ^= s->rng << 5;
        s->wow_rate = 65252.0f * (0.97f + 0.06f * (1.0f / 4096.0f) * (float)(int)(s->rng >> 20));
    }
    s->flutter_rate += (s->flutter_target - s->flutter_rate) * n * (1.0f / 256.0f);
    before = s->flutter_phase;
    s->flutter_phase += frames * (unsigned int)(int)s->flutter_rate;
    if (s->flutter_phase < before) {
        s->rng ^= s->rng << 13; s->rng ^= s->rng >> 17; s->rng ^= s->rng << 5;
        s->flutter_target = (float)(int)(779132u + (s->rng & 0x3ffffu));
    }
    {
        float slow = 2.99f * zfx_reciprocalf_fast(s->speed);                      /* 1 at 134 ms on head 1 */
        float depth = v[WOW] * 14.75f * slow * (0.4f + 0.6f * slow);              /* close to slow^1.6 on 2.25..5.67 */
        float flutter = v[WOW] * 0.6f * (1.0f + s->age * (0.2f + 0.8f * s->age)) * zfx_sinpif(zfx_phase_half_turns(s->flutter_phase));
        float now = zfx_sinpif(zfx_phase_half_turns(s->wow_phase)), limit = 0.125f * n;
        float travel = s->speed * (float)s->position * (0.67f / (256.0f * 44100.0f)) * zfx_reciprocalf_fast(head_ratio[first_head(head_masks[s->heads])]);
        now = now + 0.1f * (2.0f * now * now - 1.0f);
        for (h = 0; h < 3u; h++) {
            float lag = zfx_fminf(travel * head_ratio[h], 0.734f);                /* longer than head 3's path would cancel out */
            float then = zfx_sinpif(zfx_phase_half_turns(s->wow_phase - ((unsigned int)(int)(lag * 65536.0f) << 16)));
            then = then + 0.1f * (2.0f * then * then - 1.0f);
            swing[h] = zfx_fmaxf(-limit, zfx_fminf(limit, depth * (then - now) + flutter - s->wobble[h]));
        }
    }

    play(s->head, ring, s, s->heads, s->position, moved, swing, frames, per_frame);
    if (s->fade) {
        float g = (float)(int)s->fade * (1.0f / (float)FADE);
        play(s->old, ring, s, s->from_heads, s->from, 0, swing, frames, per_frame);
        for (i = 0; i < frames; i++) s->head[i] += (g - (float)(int)i * (1.0f / (float)FADE)) * (s->old[i] - s->head[i]);
        s->fade = s->fade > frames ? s->fade - frames : 0;
    }
    s->position += moved;
    for (h = 0; h < 3u; h++) s->wobble[h] += swing[h];

    /* Playback: undo the emphasis, low cut, a slight low-mid lift that sets where a runaway settles, speed and age. */
    {
        const float *restrict d = tape_flat, *restrict m = tape_lift;
        float *restrict x = s->head;
        float hg = tape_low_cut[0], h1 = tape_low_cut[1], h2 = tape_low_cut[2];
        float cg = s->corner[0], c1 = s->corner[1], c2 = s->corner[2], wg = s->worn[0], w1 = s->worn[1], w2 = s->worn[2];
        float p1 = s->z[0][0], p2 = s->z[0][1], q1 = s->z[1][0], q2 = s->z[1][1], r1 = s->z[2][0], r2 = s->z[2][1];
        float s1 = s->z[3][0], s2 = s->z[3][1], t1 = s->z[4][0], t2 = s->z[4][1];
        ZFX_FRAME_LOOP
        for (i = 0; i < frames; i++) {
            float y = x[i];
            FILTER(y, y, p, d[0], d[1], d[2], d[3], d[4]);
            FILTER(y, y, q, hg, -2.0f * hg, hg, h1, h2);
            FILTER(y, y, r, m[0], m[1], m[2], m[3], m[4]);
            FILTER(y, y, s, cg, 2.0f * cg, cg, c1, c2);
            FILTER(y, y, t, wg, 2.0f * wg, wg, w1, w2);
            x[i] = y;
        }
        s->z[0][0] = p1; s->z[0][1] = p2; s->z[1][0] = q1; s->z[1][1] = q2; s->z[2][0] = r1; s->z[2][1] = r2;
        s->z[3][0] = s1; s->z[3][1] = s2; s->z[4][0] = t1; s->z[4][1] = t2;
    }

    /* Knob ramps have a time constant of about 6 ms. */
    float pace = n * (1.0f / 256.0f) * per_frame;
    float d_drive = (drive - s->drive) * pace, d_fb = (feedback - s->feedback) * pace;
    float d_wet = (wet - s->wet) * pace, d_dry = (dry - s->dry) * pace;
    float c_drive = s->drive, c_fb = s->feedback, c_wet = s->wet, c_dry = s->dry;
    float hiss = (1e-6f + 4e-6f * s->age * s->age) * (1.0f / 2147483648.0f);
    const float *restrict head = s->head, *restrict e = tape_emphasis;
    float ag = tape_top[0][0], a1 = tape_top[0][1], a2 = tape_top[0][2], bg = tape_top[1][0], b1 = tape_top[1][1];
    float b2 = tape_top[1][2], cg = tape_top[2][0], c1 = tape_top[2][1], c2 = tape_top[2][2];
    float p1 = s->z[5][0], p2 = s->z[5][1], q1 = s->z[6][0], q2 = s->z[6][1], r1 = s->z[7][0], r2 = s->z[7][1];
    float t1 = s->z[8][0], t2 = s->z[8][1];
    unsigned int rng = s->rng, write = s->write, pre = io->knob_position[PRE];

    ZFX_FRAME_LOOP
    for (i = 0; i < frames; i++) {
        float l = left[i], r = right[i], w = head[i], rec;
        if (pre) {                                          /* a little gain, rounded peaks, some second harmonic */
            float a = zfx_fmaxf(-1.0f, zfx_fminf(1.0f, l)), b = zfx_fmaxf(-1.0f, zfx_fminf(1.0f, r));
            l = a * (1.25f - a * (0.08f + 0.35f * a)); r = b * (1.25f - b * (0.08f + 0.35f * b));
        }
        c_drive += d_drive; c_fb += d_fb; c_wet += d_wet; c_dry += d_dry;
        rng = rng * 1664525u + 1013904223u;
        rec = 0.5f * (l + r) * c_drive + w * c_fb + (float)(int)rng * hiss;
        FILTER(rec, rec, p, e[0], e[1], e[2], e[3], e[4]);   /* mids meet the tape first, and nothing near Nyquist does */
        FILTER(rec, rec, q, ag, 2.0f * ag, ag, a1, a2);
        FILTER(rec, rec, r, bg, 2.0f * bg, bg, b1, b2);
        FILTER(rec, rec, t, cg, 2.0f * cg, cg, c1, c2);
        ring[write] = curve(rec);
        write = write + 1u == RING ? 0u : write + 1u;
        left[i] = l * c_dry + w * c_wet;
        right[i] = r * c_dry + w * c_wet;
    }
    s->z[5][0] = p1; s->z[5][1] = p2; s->z[6][0] = q1; s->z[6][1] = q2; s->z[7][0] = r1; s->z[7][1] = r2;
    s->z[8][0] = t1; s->z[8][1] = t2;
    s->drive = c_drive; s->feedback = c_fb; s->wet = c_wet; s->dry = c_dry;
    s->rng = rng; s->write = write;
    s->valid = s->valid + frames < RING ? s->valid + frames : RING;
}

static const struct zfx_dial dials[] = {
    { 11, 33, ZFX_DIAL_KNOB(FB) }, { 54, 33, ZFX_DIAL_KNOB(MIX) }, { 97, 33, ZFX_DIAL_KNOB(TIME) },
};
static const struct zfx_icon icon = { .screen = { screen, .dial_style = ZFX_DIAL_SOLID, .dials = dials } };

const struct zfx_effect zfx_effect = {
    .name = "Ferric",
    .category = "DLY",
    .id = 441,
    .version = "1.02",
    .icon = &icon,
    .description = "Tape echo with wow, wear and tap tempo.",
    .knobs = knobs,
    .knob_count = KNOBS,
    .process = process,
    .state_bytes = sizeof(struct state),
    .delay_floats = RING,
    .dsp_cost = 66,
    .bypass = ZFX_BYPASS_TAILS,
};
