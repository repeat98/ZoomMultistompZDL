/* Reference model for SweepFlt, the target a pedal build is measured against. Whole file, double precision, not real time.
 * ref IN.f32 OUT.f32 BPM FREQ RESO TYPE ENV LFO RATE DRIVE DECAY SHAPE [seconds:knob=position ...]   (knob 9 = BPM)
 * stereo float 44.1 kHz. OS=8 in the environment sets the oversampling (1, 2, 4, 8). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
enum { FREQ, RESO, TYPE, ENV, LFO, RATE, DRIVE, DECAY, SHAPE, KNOBS };
static const double FS = 44100;
static double clampd(double x, double a, double b) { return x < a ? a : x > b ? b : x; }

/* Everything a knob position means. Ramped one by one, so every law is in one place. */
struct set { double lgf, pre, dA, dB, wA, wB, blend, ml, mb, mh, beta, bias, drive, makeup, env, lfo; };
static struct set laws(const int *k)
{
    struct set s; double r = k[RESO] / 100.0, d = k[DRIVE] / 100.0; int t = k[TYPE];
    double q = 0.70710678 * pow(40 / 0.70710678, r);                    /* Q 0.707 to 40, straight in dB */
    s.lgf = log2(27.5) + k[FREQ] / 12.0;                                /* semitones from A0 */
    s.pre = pow(10, -4 * r / 20); s.wA = s.wB = 1; s.dA = 1.847759; s.dB = 1 / q; s.blend = 1; s.bias = 0; s.beta = 0.5;
    s.ml = 1; s.mb = s.mh = 0;
    double u = pow(.0125, r), v = sqrt(1 - u * u);                      /* GRIT and LADR: Q 0.5 to 40, straight in dB */
    if (t == 0) { s.blend = 0; s.dB = 2 * u; s.beta = 2.5; s.bias = 0.15; }   /* GRIT: Sallen-Key LP12, soft asymmetric clip */
    else if (t == 1) {                                                  /* LADR: (s+1)^4 + k as two sections */
        double a = v / (u + v), k4 = 4 * a * a * a * a;
        s.wB = sqrt((1 - a) * (1 - a) + a * a); s.dB = 2 * u;
        s.wA = sqrt((1 + a) * (1 + a) + a * a); s.dA = 2 * (1 + a) / s.wA;
        s.pre = 1 / sqrt(1 + k4); s.beta = 0.2;                         /* half of the ladder's bass loss, in dB */
    } else {
        double p = (t - 2) % 16 / 4.0; int i = (int)p; double f = p - i;  /* LP > BP > HP > notch > LP */
        static const double m[5][3] = { {1,0,0}, {0,1,0}, {0,0,1}, {1,0,1}, {1,0,0} };
        s.ml = m[i][0] + f * (m[i+1][0] - m[i][0]); s.mb = m[i][1] + f * (m[i+1][1] - m[i][1]); s.mh = m[i][2] + f * (m[i+1][2] - m[i][2]);
        double lift = 1 + 1.6 * s.mb * (1 - s.mb); s.ml *= lift; s.mb *= lift; s.mh *= lift;   /* no hole beside the band-pass */
        s.blend = t < 18;
        if (!s.blend) s.dB = 1 / q; else s.dB = 1 / (1.306563 * pow(40 / 1.306563, r));
    }
    s.drive = pow(10, 24 * d / 20) - 1; s.beta *= 1 + 2 * d;
    s.makeup = s.drive > 1e-6 ? s.drive * 0.2 / tanh(s.drive * 0.2) : 1;  /* level kept for peaks at 0.2 */
    s.env = (k[ENV] - 100) / 100.0; s.lfo = k[LFO] / 100.0;
    return s;
}
static double lfo_hz(int p, double bpm)
{
    static const double beats[15] = { .25, 1/3., .375, .5, 2/3., .75, 1, 1.5, 2, 3, 4, 5, 6, 7, 8 };
    return p > 100 ? bpm / 60 / beats[p - 101] : 0.05 * pow(400, p / 100.0);
}
static double shape(int s, double p, double held)
{
    p -= floor(p);
    return s == 0 ? sin(2 * M_PI * p) : s == 1 ? (p < .25 ? 4*p : p < .75 ? 2 - 4*p : 4*p - 4) : s == 2 ? 2*p - 1 : s == 3 ? 1 - 2*p : s == 4 ? (p < .5 ? 1 : -1) : held;
}
static unsigned rng = 0x6d2b79f5u;
static double rnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (int)rng / 2147483648.0; }

struct svf { double z1, z2; };
static double tick(struct svf *z, double x, double w, double d, double beta, double bias, const struct set *s, double mb)
{
    double q = z->z1 + bias, dd = fmin(2, d + beta * (q * q - bias * bias));
    dd = fmax(dd, d);
    double g = w, a = 1 / (1 + g * (g + dd)), hp = (x - (g + dd) * z->z1 - z->z2) * a, bp = z->z1 + g * hp, lp = z->z2 + g * bp;
    z->z1 = bp + g * hp; z->z2 = lp + g * bp;
    return s->ml * lp + mb * s->mb * bp + s->mh * hp;
}
static double ceiling(double x) { double a = fabs(x); return a < .65 ? x : copysign(.65 + .3 * tanh((a - .65) / .3), x); }

int main(int c, char **v)
{
    if (c < 4 + KNOBS) return 2;
    int k[KNOBS + 1], OS = getenv("OS") ? atoi(getenv("OS")) : 8, ev = 4 + KNOBS;
    for (int i = 0; i < KNOBS; i++) k[i] = atoi(v[4 + i]);
    k[KNOBS] = atoi(v[3]);
    FILE *f = fopen(v[1], "rb"), *o = fopen(v[2], "wb"); if (!f || !o) return 2;
    fseek(f, 0, SEEK_END); long n = ftell(f) / 8; rewind(f);
    float *x = malloc(n * 8 + 8), *y = malloc(n * 8 + 8); if (fread(x, 8, n, f) != (size_t)n) return 2;
    int T = 32 * OS; double *h = malloc(sizeof(double) * (2 * T + 1)), sum = 0;      /* linear phase, delay taken out */
    for (int i = -T; i <= T; i++) { double u = i * 0.92 / OS; h[i+T] = (i ? sin(M_PI*u)/(M_PI*u) : 1) * (.42 + .5*cos(M_PI*i/T) + .08*cos(2*M_PI*i/T)); sum += h[i+T]; }
    double *hot[2]; for (int ch = 0; ch < 2; ch++) hot[ch] = calloc((n + 1) * OS, sizeof(double));
    struct set now = laws(k), to = now; struct svf A[2] = {{0}}, B[2] = {{0}}; double e = 0, phase = 0, held[2], ls[2] = {0}, cyc = 0, last[2] = {0};
    held[0] = rnd(); held[1] = rnd();
    for (long i = 0; i < n; i++) {
        while (ev < c) {
            double at; int kn, val; if (sscanf(v[ev], "%lf:%d=%d", &at, &kn, &val) != 3 || kn > KNOBS) return 2;
            if (at * FS > i) break;
            k[kn] = val; to = laws(k); ev++;
        }
        double *p = (double *)&now, *q = (double *)&to; for (unsigned j = 0; j < sizeof now / 8; j++) p[j] += (q[j] - p[j]) * (1 - exp(-1 / (.008 * FS)));
        double rel = .010 * pow(300, k[DECAY] / 100.0), att = clampd(rel / 35, .0005, .1);     /* 1 time constant; 10-90 % */
        double level = fmax(fabs(x[2*i]), fabs(x[2*i+1]));
        e += (level - e) * (1 - exp(-(level > e ? 2.1972246 / att : 1 / rel) / FS));
        double octaves = 6 * now.env * 2 * e / (e + .25);
        phase += lfo_hz(k[RATE], k[KNOBS]) / FS; if (phase >= 1) phase -= 1, cyc++, held[0] = rnd(), held[1] = rnd();
        int sh = k[SHAPE] % 6, wide = k[SHAPE] > 5;
        for (int ch = 0; ch < 2; ch++) {
            double l = shape(sh, phase + (ch && wide && sh != 5 ? .5 : 0), held[ch && wide]);
            ls[ch] = i ? ls[ch] + (l - ls[ch]) * (1 - exp(-1 / (.0015 * FS))) : l;
            double oc = clampd(now.lgf + octaves + 4 * now.lfo * ls[ch], log2(20), log2(18000));
            if (!i) last[ch] = oc;
            for (int u = 0; u < OS; u++) {
                double in = 0; for (int j = -32; j <= 32; j++) { long at = i + j; int t = u - j * OS; if (at >= 0 && at < n && abs(t) <= T) in += x[2*at+ch] * h[t+T]; }
                in *= OS / sum;
                double fc = exp2(last[ch] + (oc - last[ch]) * (u + 1) / OS), dr = now.drive;
                in *= now.pre; if (dr > 1e-6) in = now.makeup * tanh(dr * in) / dr;
                double gA = tan(M_PI * fmin(fc * now.wA, .45 * FS * fmin(OS, 2)) / FS / OS), gB = tan(M_PI * fc * now.wB / FS / OS);
                double y1 = tick(&A[ch], in, gA, now.dA, 0, 0, &now, now.dA);
                y1 = in + now.blend * (y1 - in);
                hot[ch][i*OS+u] = ceiling(tick(&B[ch], y1, gB, now.dB, now.beta, now.bias, &now, sqrt(1.41421356 * now.dB)));
            }
            last[ch] = oc;
        }
    }
    for (long i = 0; i < n; i++) for (int ch = 0; ch < 2; ch++) {
        double a = 0; for (int j = -T; j <= T; j++) { long at = i * OS + j; if (at >= 0 && at < n * OS) a += hot[ch][at] * h[j+T]; }
        a /= sum; y[2*i+ch] = fabs(a) < 1e-20 ? 0 : (float)a;
    }
    fwrite(y, 8, n, o); return fclose(o);
}
