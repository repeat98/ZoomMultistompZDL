/* Dusk24 0.10. Independent 16 kHz multi-tap processor for MS-70CDR.
 * See README.md for the SST-282 drawings, patent and inferred parameters. */
#include "zfx.h"
#include "dusk24_picture.h"

enum { PAT, FDBK, RTN, LOCUT, HICUT, TAPS, MOVE, MODE, TIME, KNOBS };
enum { MEDIUM, LONG, ECHO };
enum { SIZE=4096, MASK=SIZE-1 };
static const char *const patterns[]={
    "Room1","Room2","Room3","Room4","Comb6","Cb10","Cb22","Cb38",
    "Thick","Cloud","Slap1","Slap2","Late","Rpt2","Rpt3","Rpt4"
};
static const char *const modes[]={"Med","Long","Echo"};
#define POT(s,v) { .name=s, .max=100, .initial=v, .law=ZFX_LINEAR(0,1), .expression_max=100 }
static const struct zfx_knob knobs[KNOBS]={
    [PAT]={.name="PAT",.max=15,.initial=3,.labels=patterns,.law=ZFX_STEPS},
    [FDBK]=POT("FDBK",89), [RTN]=POT("RTN",65),
    [LOCUT]=POT("LOcut",12), [HICUT]=POT("HIcut",12), [TAPS]=POT("TAPS",25),
    [MOVE]=POT("MOVE",50),
    [MODE]={.name="MODE",.max=2,.initial=LONG,.labels=modes,.law=ZFX_STEPS},
    [TIME]={.name="TIME",.max=255,.initial=185,.law=ZFX_LINEAR(0,255),.expression_max=255}
};

/* Stereo pairs, in ms. Original layouts based on the owner's descriptions.
 * The third room uses Moore's published example of eight fixed heads. */
static const unsigned char layout[16][8]={
    {  6, 11, 24, 16, 33, 47, 69, 58}, { 15, 23, 52, 37, 76, 91,129,111},
    { 60, 77,137,112,175,160,190,212}, { 37, 59,108, 87,149,181,255,219},
    {  6,  9, 12, 15, 18, 21, 24, 27}, { 10, 15, 20, 25, 30, 35, 40, 45},
    { 22, 33, 44, 55, 66, 77, 88, 99}, { 38, 57, 76, 95,114,133,152,171},
    {  7, 12, 19, 16, 23, 31, 39, 34}, { 32, 39, 54, 43, 61, 69, 83, 75},
    { 77, 85, 98, 91,103,112,121,116}, {139,148,162,153,167,174,189,181},
    {230,234,242,237,245,251,255,249}, {116,126,122,130,248,238,255,244},
    { 77, 88, 82, 91,165,164,255,244}, { 57, 65,127,119,182,190,255,247}
};
/* 15 feedback heads, plus one dedicated to Echo on the production unit.
 * Long adapts the example in US4268717A. Medium has a denser onset. */
static const unsigned char base_ms[2][15]={
    {17,33,49,61,73,82,91,100,107,115,123,128,134,141,148},
    {47,120,134,146,158,169,180,190,200,209,217,225,233,240,244}
};
#define STEP(period) (254.0f/(16000.0f*(period)))
static const float rate[8]={
    STEP(1.5f),STEP(1.6f),STEP(1.8f),STEP(2.1f),
    STEP(2.3f),STEP(3.3f),STEP(5.5f),STEP(8.2f)
};
struct pair { float l,r; };
struct biquad { float d1,d2; };
struct history { float a,b,c,d; };
struct state {
    struct biquad in[3],out_l[3],out_r[3];
    struct history input,left,right;
    float phase[8],gain[4],smooth[KNOBS];
    float low,high,dc,fb_low,fb_high,boost,last,older;
    float fxgain,pattern_mix;
    unsigned clock,write,valid,mode,echo,pattern,from;
};

ZFX_INLINE float limit(float a,float lo,float hi) { return a<lo?lo:a>hi?hi:a; }
ZFX_INLINE float approach(float a,float b,float k) { return a+(b-a)*k; }
ZFX_INLINE void push(struct history *s,float x) {
    s->a=s->b; s->b=s->c; s->c=s->d; s->d=x;
}
ZFX_INLINE float cubic(const struct history *s,float t) {
    float a=s->a,b=s->b,c=s->c,d=s->d;
    return b+0.5f*t*(c-a+t*(2.0f*a-5.0f*b+4.0f*c-d+t*(3.0f*(b-c)+d-a)));
}
ZFX_INLINE float section(struct biquad *s,float x,float mid,float a1,float a2) {
    float y=x+s->d1;
    s->d1=mid*x+a1*y+s->d2;
    s->d2=x-a2*y;
    return y;
}
/* Equivalent anti-alias and reconstruction paths at 44.1 kHz.
 * Sixth order elliptic, 6.9 kHz knee, 0.17 dB ripple, 56 dB stopband. */
ZFX_INLINE float filter(struct biquad *s,float x) {
    x=section(s,x*0.01158891f,1.45449f,1.16206468f,0.39478701f);
    x=section(s+1,x,-0.01626460f,1.05552812f,0.64742102f);
    return section(s+2,x,-0.49263055f,1.00725229f,0.89348653f);
}
/* ADA-1 chord converter. A sign, two range bits and an eight-bit
 * mantissa. Approximate segment boundaries from the level indicators. */
ZFX_INLINE float convert(float x) {
    float a=limit(zfx_fabsf(x),0.0f,1.0f);
    float start,step,inv;
    if(a<0.03125f) { start=0;step=1.0f/8192;inv=8192.0f; }
    else if(a<0.1875f) { start=0.03125f;step=5.0f/8192;inv=8192.0f/5; }
    else if(a<0.5f) { start=0.1875f;step=10.0f/8192;inv=8192.0f/10; }
    else { start=0.5f;step=16.0f/8192;inv=512.0f; }
    int code=(int)((a-start)*inv+0.5f);
    float y=start+step*(float)(code>255?255:code);
    return x<0?-y:y;
}
ZFX_INLINE float read_at(const struct state *s,const float *m,unsigned n) {
    return n<=s->valid?m[(s->write-n)&MASK]:0.0f;
}
static struct pair listen(const struct state *s,const float *m,unsigned pattern) {
    const unsigned char *p=layout[pattern];
    struct pair y={0,0};
    for(int j=0;j<4;++j) {
        y.l+=s->gain[j]*read_at(s,m,(unsigned)p[2*j]*16u);
        y.r+=s->gain[j]*read_at(s,m,(unsigned)p[2*j+1]*16u);
    }
    return y;
}
/* Integer address steps are intentional: the original glides one cell
 * at a time in opposite directions within each feedback pair. */
static float diffuse(struct state *s,const float *m,float move) {
    const unsigned char *p=base_ms[s->mode];
    float sum=0;
    for(int j=0;j<8;++j) {
        float a=s->phase[j]+rate[j]*move;
        if(a>=254.0f)a-=254.0f;
        s->phase[j]=a;
        unsigned d=(unsigned)(int)(127.5f-zfx_fabsf(a-127.0f));
        sum+=read_at(s,m,(unsigned)p[2*j]*16u+d);
        if(j!=7)sum+=read_at(s,m,(unsigned)p[2*j+1]*16u+127u-d);
    }
    /* The dedicated reverb sum passes through fixed LF and HF cuts
     * before it reaches the common input shelves. */
    s->fb_low+=0.197f*(sum-s->fb_low);
    sum-=0.30f*s->fb_low;
    s->fb_high+=0.74f*(sum-s->fb_high);
    return s->fb_high;
}
static void tick(struct state *s,float *m,float x,float gain,float move) {
    struct pair y=listen(s,m,s->pattern);
    if(s->pattern_mix<1.0f) {
        struct pair old=listen(s,m,s->from);
        y.l=approach(old.l,y.l,s->pattern_mix);
        y.r=approach(old.r,y.r,s->pattern_mix);
        s->pattern_mix+=1.0f/128.0f;
    }
    push(&s->left,y.l);
    push(&s->right,y.r);
    float loop;
    if(s->mode==ECHO) {
        float e=read_at(s,m,s->echo);
        /* Bleed half a converter step on recirculation. Otherwise a
         * quiet echo can round to the same code on every pass. */
        e-=limit(e,-0.000067f,0.000067f);
        s->fb_high+=0.90f*(e-s->fb_high);
        loop=s->fb_high;
    } else loop=diffuse(s,m,move);
    x+=loop*gain;
    /* Front panel cuts affect new signals and all subsequent trips. */
    s->low+=0.065f*(x-s->low);
    x-=0.69f*s->smooth[LOCUT]*s->low;
    s->high+=0.45f*(x-s->high);
    x-=0.94f*s->smooth[HICUT]*(x-s->high);
    s->dc+=0.0016f*(x-s->dc);
    m[s->write]=convert(x-s->dc);
    s->write=(s->write+1u)&MASK;
    if(s->valid<SIZE)++s->valid;
}
static void process(const struct zfx_io *io) {
    struct state *s=io->state;
    const unsigned *k=io->knob_position;
    unsigned ms=k[TIME]?k[TIME]:1u;
    float n=(float)(int)io->frames;
    if(io->restarted) {
        s->pattern=s->from=k[PAT]; s->pattern_mix=1;
        s->mode=k[MODE]; s->echo=ms*16u; s->fxgain=1;
        for(int j=0;j<8;++j)s->phase[j]=(float)((j*97+21)%254);
    }
    if(s->pattern_mix>=1.0f && s->pattern!=k[PAT]) {
        s->from=s->pattern;s->pattern=k[PAT];s->pattern_mix=0;
    }
    if(s->mode!=k[MODE] || (s->mode==ECHO && ms*16u!=s->echo)) {
        s->fxgain-=n*(1.0f/192.0f);
        if(s->fxgain<=0.0f) {
            s->mode=k[MODE];s->echo=ms*16u;s->fxgain=0;
            s->fb_low=s->fb_high=0;
        }
    } else s->fxgain=limit(s->fxgain+n*(1.0f/192.0f),0,1);
    float *u=s->smooth;
    for(int j=0;j<KNOBS;++j)
        u[j]=io->restarted?io->knob_value[j]:approach(u[j],io->knob_value[j],n*(1.0f/640.0f));
    float tilt=2.0f*u[TAPS]-1.0f;
    float slope=zfx_fabsf(tilt);
    /* At 25 the four pairs step down in 3 dB increments. */
    float r=1.0f-slope*(0.17f+0.83f*slope);
    float r2=r*r;
    float w=u[RTN]*zfx__rsqrt((1.0f+r2)*(1.0f+r2*r2));
    for(int j=0;j<4;++j) {
        s->gain[tilt>0?3-j:j]=w;
        w*=r;
    }
    float move=4.0f*u[MOVE]*u[MOVE];
    float strength=s->mode==ECHO?0.947f:0.225f*limit(0.28f+0.76f*move,0.28f,1.0f);
    float gain=strength*s->fxgain*u[FDBK];
    ZFX_FRAME_LOOP
    for(unsigned j=0;j<io->frames;++j) {
        float l=io->left[j],rgt=io->right[j],x=(l+rgt)*0.5f;
        if(!(x>=-16 && x<=16))x=0;
        float in=filter(s->in,x);
        s->boost+=0.45f*(in-s->boost);
        float bright=in+0.29f*(in-s->boost);
        push(&s->input,s->last+0.106f*(2.0f*s->last-s->older-bright));
        s->older=s->last;s->last=bright;
        /* One 16 kHz memory tick per 441/160 audio frames, exactly.
         * Fractional interpolation is only for the two sample-rate boundaries. */
        s->clock+=160u;
        if(s->clock>=441u) {
            s->clock-=441u;
            float t=1.0f-(float)(int)s->clock*(1.0f/160.0f);
            tick(s,io->delay,cubic(&s->input,t),gain,move);
        }
        float t=(float)(int)s->clock*(1.0f/441.0f);
        io->left[j]=l+filter(s->out_l,cubic(&s->left,t));
        io->right[j]=rgt+filter(s->out_r,cubic(&s->right,t));
    }
}
static const struct zfx_dial dials[]={
    {11,33,ZFX_DIAL_KNOB(PAT)},{54,33,ZFX_DIAL_KNOB(FDBK)},{97,33,ZFX_DIAL_KNOB(RTN)}
};
static const struct zfx_icon icon={.screen={screen,.dial_style=ZFX_DIAL_SOLID,.dials=dials}};
const struct zfx_effect zfx_effect={
    .name="Dusk24",.category="DLY",.id=924,.version="0.10",
    .description="Stereo tap patterns with moving reverb or a single echo in the feedback path.",
    .knobs=knobs,.knob_count=KNOBS,.icon=&icon,.process=process,
    .state_bytes=sizeof(struct state),.delay_floats=SIZE,
    .dsp_cost=110.0f,.bypass=ZFX_BYPASS_TAILS
};
