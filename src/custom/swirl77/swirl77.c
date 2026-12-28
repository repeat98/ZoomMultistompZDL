/* Swirl77 0.10 | MS-70CDR | four swept OTA sections, Issue J topology.
 * Original DSP. The measured sweep targets, model assumptions and credits are in README.md.
 * A single oscillator drives two independent signal paths. No delay storage or firmware math.
 */
#include "zfx.h"
#include "swirl77_picture.h"

enum { RATE, COLOR, LEVEL, KNOBS };
static const char *const colors[] = { "DOWN", "UP" };
static const struct zfx_knob knobs[KNOBS] = {
    [RATE]  = { .name="RATE", .max=100, .initial=50, .expression_max=100, .law=ZFX_STEPS },
    [COLOR] = { .name="COLOR", .max=1, .initial=0, .law=ZFX_STEPS, .labels=colors },
    [LEVEL] = { .name="LEVEL", .max=100, .initial=50, .expression_max=100, .law=ZFX_LINEAR(0,2) }
};

/* RATE 20, 50, 80 stand for 9, 12 and 3 o'clock. The shape of the current
 * sweep changes with speed. Fit log2(gm / (2 pi C)) as a curved ramp in
 * triangle position. Each tuple gives log2(cycles/sec), floor, slope, bend.
 * The two outside regions are musical extensions of the observed range. */
struct curve { float speed, floor, slope, bend; };
static const struct curve down[] = {
    { -4.644f, 3.92f, 7.76f,-0.75f },
    { -3.515f, 4.29f, 7.36f,-0.69f },
    { -0.708f, 6.55f, 4.78f,-0.50f },
    {  1.221f, 7.99f, 2.93f,-0.29f },
    {  2.678f, 8.29f, 2.32f,-0.24f }
};
static const struct curve up[] = {
    { -5.322f, 0.05f,16.15f,-4.41f },
    { -4.161f, 0.19f,15.94f,-4.36f },
    { -1.360f, 5.14f, 8.06f,-1.44f },
    {  0.475f, 7.49f, 4.84f,-0.69f },
    {  1.898f, 7.96f, 4.19f,-0.62f }
};
struct lane {
    float a, b, c, d;                 /* integrator memories */
    float dc, bass, last, tone;
};
struct coefficients { float pole, loop, color, gain; };
struct state {
    struct lane l, r;
    struct coefficients prev;
    float phase, rate, color, level;
};

ZFX_INLINE float mix(float a, float b, float u) { return a + u*(b-a); }
ZFX_INLINE float follow(float a, float b, float step) {
    float d = b-a;
    return (d < step && d > -step) ? b : a + (d > 0.0f ? step : -step);
}
ZFX_INLINE struct curve interpolate(struct curve a, struct curve b, float u) {
    struct curve c;
    c.speed=mix(a.speed,b.speed,u); c.floor=mix(a.floor,b.floor,u);
    c.slope=mix(a.slope,b.slope,u); c.bend=mix(a.bend,b.bend,u);
    return c;
}
/* Three Newton steps after a quadratic starting estimate on [0.38,1.27]. */
ZFX_INLINE float inverse(float d) {
    float x=4.0f-d*(5.0f-2.0f*d);
    x *= 2.0f-d*x;
    x *= 2.0f-d*x;
    return x*(2.0f-d*x);
}

static struct coefficients sweep(struct state *s, float frames) {
    float r=s->rate, c=s->color;
    int i=r<20.0f?0:r<50.0f?1:r<80.0f?2:3;
    float w=i==0?r*0.05f:i==3?(r-80.0f)*0.05f:(r-(i==1?20.0f:50.0f))*(1.0f/30.0f);
    struct curve m=interpolate(interpolate(down[i],down[i+1],w),interpolate(up[i],up[i+1],w),c);
    s->phase += frames*(1.0f/ZFX_SAMPLE_RATE)*zfx__exp2(m.speed);
    if (s->phase>=1.0f) s->phase-=1.0f;
    float t=1.0f-zfx_fabsf(2.0f*s->phase-1.0f);
    float hz=zfx__exp2(m.floor+t*(m.slope+t*m.bend));
    if (hz<6.0f) hz=6.0f;           /* below the probe's useful range */
    float v=hz*(3.14159265f/ZFX_SAMPLE_RATE);
    v *= 1.0f+1.05f*v*v;           /* partial prewarp between the notch frequencies */
    float k=(1.0f-v)*inverse(1.0f+v);
    float kk=k*k;
    float direct=0.603f*c;
    struct coefficients b;
    b.pole=k;
    b.loop=direct*inverse(1.0f-direct*kk*kk);
    b.color=c;
    b.gain=s->level*(0.5f-0.218f*c);
    return b;
}

ZFX_INLINE float clean(float x) { return (x>-1.0e-18f && x<1.0e-18f)?0.0f:x; }
ZFX_INLINE float safe(float x) { return (x>=-8.0f && x<=8.0f)?x:0.0f; }
ZFX_INLINE float section(float x, float k, float *s) {
    float y=k*x-(1.0f+k)*(*s);
    *s=x-y-*s;
    return y;
}
ZFX_INLINE float channel(struct lane *s, float in, struct coefficients p) {
    float x=safe(in)-s->dc;
    s->dc += 0.00348f*x;             /* input coupling, about 24.5 Hz */
    float k=p.pole, k2=k*k;
    /* Stage four is k^4*u + memory. Solve the direct path of the
     * AC-coupled positive return before updating any integrator. */
    float memory=-(1.0f+k)*(k2*(k*s->a+s->b)+(k*s->c+s->d));
    float drive=x+p.color*(0.097f*s->last+s->bass);
    float u=drive+p.loop*(k2*k2*drive+memory);
    float y=section(u,k,&s->a);
    y=section(y,k,&s->b);
    y=section(y,k,&s->c);
    y=section(y,k,&s->d);
    /* One shared RC state for loading at the input and the AC feedback return.
     * With COLOR up the low shelf and the feedback roll-off meet near 165 Hz. */
    s->bass += 0.0232f*(1.14f*x-0.738f*y-s->bass);
    s->last=y;
    float sum=u+(0.971f+0.081f*p.color)*y;
    s->tone+=(0.96f-0.022f*p.color)*(sum-s->tone);
    return p.gain*s->tone;
}

static void settle(struct lane *s) {
    s->a=clean(s->a); s->b=clean(s->b); s->c=clean(s->c); s->d=clean(s->d);
    s->bass=clean(s->bass); s->last=clean(s->last); s->dc=clean(s->dc); s->tone=clean(s->tone);
}
static void process(const struct zfx_io *io) {
    struct state *s=(struct state *)io->state;
    float n=(float)io->frames, h=io->frames==8u ? 0.125f : 0.0625f;
    const float *v=io->knob_value;
    if (io->restarted) {
        s->rate=v[RATE]; s->color=v[COLOR]; s->level=v[LEVEL];
        s->prev=sweep(s,0.0f);
    }
    s->rate=follow(s->rate,v[RATE],0.025f*n);
    s->color=follow(s->color,v[COLOR],0.0007f*n);
    s->level=follow(s->level,v[LEVEL],0.0015f*n);
    struct coefficients p=s->prev, q=sweep(s,n);
    s->prev=q;
    float dk=(q.pole-p.pole)*h, df=(q.loop-p.loop)*h;
    float dc=(q.color-p.color)*h, dg=(q.gain-p.gain)*h;
    ZFX_FRAME_LOOP
    for (unsigned int j=0; j<io->frames; ++j) {
        io->left[j]=channel(&s->l,io->left[j],p);
        io->right[j]=channel(&s->r,io->right[j],p);
        p.pole+=dk; p.loop+=df; p.color+=dc; p.gain+=dg;
    }
    settle(&s->l); settle(&s->r);
}
static const struct zfx_dial dials[] = {
    {11,33,ZFX_DIAL_KNOB(RATE)}, {54,33,ZFX_DIAL_KNOB(COLOR)}, {97,33,ZFX_DIAL_KNOB(LEVEL)}
};
static const struct zfx_icon icon={.screen={screen,.dial_style=ZFX_DIAL_SOLID,.dials=dials}};
const struct zfx_effect zfx_effect={
    .name="Swirl77", .category="DLY", .id=948, .version="0.10",
    .dsp_cost=50.0f, /* provisional patch reservation pending a hardware load measurement */
    .description="Four-stage stereo OTA phaser with a speed-dependent sweep.",
    .knobs=knobs, .knob_count=KNOBS, .icon=&icon,
    .process=process, .state_bytes=sizeof(struct state), .bypass=ZFX_BYPASS_CONTINUE
};
