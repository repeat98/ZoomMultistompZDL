/* Fall910 0.20. A mono, dual-clock pitch loop for MS-70CDR.
 * See README.md for sources and the assumptions at the splice. */
#include "zfx.h"
#include "fall910_picture.h"

enum { RATIO, FDBK, RTN, DELAY, FINE, DRIVE, MODE, TIME, AMT, KNOBS };
enum { MANUAL, FIXED, AUTO, ENVELOPE };
enum { BANK=1024, MAIN=4096, LAT=512, SIZE=MAIN+LAT };
static const char *const modes[]={"Man","Delay","A-F","Env"};
static const char *const lengths[]={
    "0","7.5","15","22.5","30","37.5","45","52.5",
    "60","67.5","75","82.5","90","97.5","105","112.5"
};
static const char *const times[]={"0ms","30ms","60ms"};

static void ratio_text(const struct zfx_value_text *v) {
    unsigned n=v->position+50, whole=n>=200?2:n>=100?1:0;
    n-=whole*100;
    unsigned tens=n*205u>>11;
    char *t=v->text;
    t[0]=(char)('0'+whole);t[1]='.';t[2]=(char)('0'+tens);
    t[3]=(char)('0'+n-10*tens);t[4]=0;
}
static void fine_text(const struct zfx_value_text *v) {
    unsigned p=v->position, n=p>=50?p-50:50-p, tens=n*205u>>11;
    char *t=v->text;
    if(n)*t++=p>50?'+':'-';
    if(tens)*t++=(char)('0'+tens);
    *t++=(char)('0'+n-10*tens);*t=0;
}
#define POT(s,v) { .name=s, .max=100, .initial=v, .law=ZFX_LINEAR(0,1), .expression_max=100 }
static const struct zfx_knob knobs[KNOBS]={
    [RATIO]={.name="RATIO",.max=150,.initial=47,.law=ZFX_LINEAR(0.50,2.00),
             .value_text=ratio_text,.expression_max=150},
    [FDBK]=POT("FDBK",48),[RTN]=POT("RTN",65),
    [DELAY]={.name="DELAY",.max=2,.initial=2,.law=ZFX_STEPS,.labels=times},
    [FINE]={.name="FINE",.max=100,.initial=50,.law=ZFX_LINEAR(-50,50),
            .value_text=fine_text,.expression_max=100},
    [DRIVE]=POT("DRIVE",40),
    [MODE]={.name="MODE",.max=3,.initial=MANUAL,.law=ZFX_STEPS,.labels=modes},
    [TIME]={.name="TIME",.max=15,.initial=14,.law=ZFX_STEPS,.labels=lengths},
    [AMT]=POT("AMT",50)
};

struct pole_pair {float d1,d2;};
struct state {
    struct pole_pair in[2],out;
    float adc[4],dac[6];
    float feedback,level,drive,rate,phase,mix;
    float amount,envelope,drift,gate,colour;
    float dc,pre,de,compress,expand,loop;
    unsigned clock,write,valid,offset,head,filled,delay,old;
    int ramp;
    unsigned mode,lfo;
};
ZFX_INLINE float approach(float a,float b,float k) {return a+(b-a)*k;}
ZFX_INLINE float limit(float x,float lo,float hi) {return x<lo?lo:x>hi?hi:x;}
ZFX_INLINE float cubic(const float *h,float t) {
    float a=h[0],b=h[1],c=h[2],d=h[3];
    return b+0.5f*t*(c-a+t*(2*a-5*b+4*c-d+t*(3*(b-c)+d-a)));
}
ZFX_INLINE float lp(struct pole_pair *s,float x,float a1,float a2) {
    float y=x+s->d1;
    s->d1=2*x-a1*y+s->d2;
    s->d2=x-a2*y;
    return y;
}
ZFX_INLINE float detector(float env,float signal) {
    float x=zfx_fabsf(signal);
    return approach(env,x,x>env?0.013f:0.00092f);
}
ZFX_INLINE float tap(const struct state *s,const float *m,unsigned delay) {
    unsigned age=s->offset+delay;
    return age<s->valid?m[(s->write-age)&(MAIN-1)]:0.0f;
}
/* The splice lasts 1024 read clocks. B is A delayed by 512 reads.
 * A is quiet at its own wrap and reaches full level at B's wrap. */
ZFX_INLINE void read_word(struct state *s,float *m) {
    float a=tap(s,m,s->delay);
    if(s->mix<1) {
        a=approach(tap(s,m,s->old),a,s->mix);
        s->mix+=1.0f/256;
    }
    float y=a;
    if(s->mode!=FIXED) {
        float b=s->filled<LAT?0.0f:m[MAIN+s->head];
        if(s->filled<LAT)++s->filled;
        m[MAIN+s->head]=a;
        s->head=(s->head+1u)&(LAT-1);
        y=b;
        if(s->ramp<1024) {
            float w=1.0f-zfx_fabsf((float)(s->ramp-512))*(1.0f/512);
            y=approach(b,a,w);
            ++s->ramp;
        }
    }
    for(int i=0;i<5;++i)s->dac[i]=s->dac[i+1];
    s->dac[5]=y;
}
ZFX_INLINE void tick(struct state *s,float *m,float x,float rate) {
    /* Signed ten-bit code. Truncate toward silence inside the loop. */
    m[s->write]=(float)(int)limit(x*512,-512,511)*(1.0f/512);
    if(s->valid<MAIN)++s->valid;
    float p=limit(s->phase+rate,0,2.99999976f);
    if(p<1) {
        if(++s->offset==BANK) {s->offset=0;s->ramp=0;}
    } else {
        read_word(s,m);p-=1;
        if(p>=1) {
            if(!s->offset) {s->offset=BANK;s->ramp=0;}
            --s->offset;
            read_word(s,m);p-=1;
        }
    }
    s->phase=p;
    if(++s->write==MAIN)s->write=0;
}
static void process(const struct zfx_io *io) {
    struct state *s=io->state;
    const unsigned *k=io->knob_position;
    const float *v=io->knob_value;
    int units=4950+100*(int)k[RATIO]+(int)k[FINE];
    float ratio=limit((float)units*0.0001f,0.5f,2);
    float drive=0.60f+v[DRIVE]*v[DRIVE]*2.50f;
    unsigned mode=k[MODE];
    unsigned delay=mode==FIXED?k[TIME]*256u+4u:(k[DELAY]==2?2013u:k[DELAY]*1023u);
    float dt=(float)(int)io->frames*(1.0f/480);
    if(io->restarted) {
        s->rate=ratio;s->drive=drive;s->level=v[RTN];s->feedback=v[FDBK];
        s->amount=v[AMT];s->gate=1;
    }
    /* Leave the input ring running across mode changes. Fade the old
     * return out before changing clocks and discard stale read history. */
    if(!io->restarted && mode!=s->mode)s->gate-=dt*3;
    else s->gate=limit(s->gate+dt*3,0,1);
    if(io->restarted || s->gate<=0) {
        if(!io->restarted)s->gate=0;
        s->mode=mode;s->mix=1;s->delay=delay;
        s->offset=mode==FIXED?0:mode==AUTO?513:mode==MANUAL?309:305;
        s->ramp=1024;s->drift=0;s->envelope=0;
        s->lfo=285;s->head=0;s->filled=0;s->phase=0;s->loop=0;
        for(int j=0;j<6;++j)s->dac[j]=0;
    }
    if(s->mode==mode && s->mix>=1 && s->delay!=delay) {
        s->old=s->delay;s->delay=delay;s->mix=0;
    }
    s->level=approach(s->level,v[RTN],dt);
    s->drive=approach(s->drive,drive,dt);
    s->feedback=approach(s->feedback,v[FDBK],dt);
    s->rate=approach(s->rate,ratio,dt);
    s->amount=approach(s->amount,v[AMT],dt);
    if(zfx_fabsf(s->rate-ratio)<0.00001f)s->rate=ratio;
    float ret=s->gate*s->level*zfx_reciprocalf_fast(s->drive);
    /* Let a sustained feedback tone decay after bypass. */
    float fb=1.422f*s->feedback*s->gate;
    if(!io->engaged && fb>0.69f)fb=0.69f;
    float sensitivity=s->mode==ENVELOPE?0.355f*zfx__exp2(5.315f*s->amount):0;
    ZFX_FRAME_LOOP
    for(unsigned i=0;i<io->frames;++i) {
        float l=io->left[i],r=io->right[i],x=0.5f*(l+r);
        if(!(x>=-16 && x<=16))x=0;
        float rate=s->rate;
        x*=s->drive;
        if(s->mode==FIXED)rate=1;
        else if(s->mode==AUTO) {
            /* 147 frames per half-cycle at 44.1 kHz. */
            if(++s->lfo==294)s->lfo=0;
            rate=1.0f+(s->lfo<147?0.1507f:-0.1493f)*s->amount;
        } else if(s->mode==ENVELOPE) {
            float level=zfx_fabsf(x);
            s->envelope=approach(s->envelope,level,level>s->envelope?0.002265f:0.0002267f);
            rate=1+(s->rate-1)*limit(s->envelope*sensitivity,0,1);
        } else {
            s->drift+=0.0000063f;
            if(s->drift>=1)s->drift-=1;
            rate=limit(rate+0.00125f*(4*zfx_fabsf(s->drift-.5f)-1),0.5f,2);
        }
        x+=s->loop*fb;
        s->dc=approach(s->dc,x,0.00282f);
        x-=s->dc;
        /* Emphasis, output-sensing 2:1 compressor and four-pole
         * anti-alias filter before the fixed clock converter. */
        s->pre=approach(s->pre,x,0.36f);
        x+=0.42f*(x-s->pre);
        x=limit(x*zfx_reciprocalf_fast(0.32f+1.2f*s->compress),-1.3f,1.3f);
        s->compress=detector(s->compress,x);
        x=lp(s->in,x*0.13262500f,0.23034558f,0.02768903f);
        x=lp(s->in+1,x,0.26466838f,0.47820397f);
        s->adc[0]=s->adc[1];s->adc[1]=s->adc[2];s->adc[2]=s->adc[3];s->adc[3]=x;
        /* 33.5 kHz writes, up to two read strobes per write. */
        s->clock+=335u;
        if(s->clock>=441u) {
            s->clock-=441u;
            float t=1-(float)(int)s->clock*(1.0f/335);
            tick(s,io->delay,cubic(s->adc,t),rate);
        }
        /* Four read words of reconstruction latency. At most three
         * fractional read cycles have elapsed since the last latch. */
        float t=s->phase+(float)(int)s->clock*(1.0f/441)*rate;
        int n=(int)t;
        if(n>2)n=2;
        float y=cubic(s->dac+n,t-(float)n);
        y=lp(&s->out,y*0.51990387f,0.79423950f,0.28537597f);
        s->expand=detector(s->expand,y);
        y*=0.32f+1.2f*s->expand;
        s->de=approach(s->de,y,0.2837f);
        y-=0.21185f*(y-s->de);
        s->colour=approach(s->colour,y,0.78f);
        /* Keep regenerative feedback bounded, with a soft knee.
         * Dry audio never passes through this limiter. */
        float out=1.105f*s->colour;
        float knee=limit((zfx_fabsf(out)-0.65f)*(1.0f/0.70f),0,1);
        float ceiling=0.65f+0.35f*knee*(2.0f-knee);
        s->loop=limit(out,-ceiling,ceiling);
        float wet=limit(s->loop*ret,-1,1);
        io->left[i]=l+wet;io->right[i]=r+wet;
    }
}
static const struct zfx_dial dials[]={
    {11,33,ZFX_DIAL_KNOB(RATIO)},{54,33,ZFX_DIAL_KNOB(FDBK)},{97,33,ZFX_DIAL_KNOB(RTN)}
};
static const struct zfx_icon icon={.screen={screen,.dial_style=ZFX_DIAL_SOLID,.dials=dials}};
const struct zfx_effect zfx_effect={
    .name="Fall910",.category="DLY",.id=925,.version="0.20",
    .description="Ten-bit pitch echo with fixed delay, automatic modulation and envelope control.",
    .knobs=knobs,.knob_count=KNOBS,.icon=&icon,.process=process,
    .state_bytes=sizeof(struct state),.delay_floats=SIZE,
    .dsp_cost=110.0f,.bypass=ZFX_BYPASS_TAILS
};
