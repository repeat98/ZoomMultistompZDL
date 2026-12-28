/* Tide23 0.10. Independent dual-clock analogue delay model for the MS-70CDR.
 * Circuit references, inferred values and test conditions in README.md. */
#include "zfx.h"
#include "tide23_picture.h"

enum { RANGE, DELAY, REGEN, MODE, TONE, RETURN, RATE, DEPTH, DRIVE, KNOBS };
static const char *const taps[]={"50ms","100ms","200ms","400ms"};
static const char *const modes[]={"Echo","Verb"};
#define CONTROL(label,init) { .name=label, .max=100, .initial=init, .law=ZFX_LINEAR(0,1), .expression_max=100 }
static const struct zfx_knob knobs[KNOBS]={
    [RANGE]={.name="RANGE", .max=3, .initial=1, .labels=taps, .law=ZFX_STEPS},
    [DELAY]=CONTROL("DELAY",58),
    [REGEN]=CONTROL("REGEN",90),
    [MODE]={.name="MODE", .max=1, .initial=1, .labels=modes, .law=ZFX_STEPS},
    [TONE]=CONTROL("TONE",78),
    [RETURN]=CONTROL("RTN",62),
    [RATE]=CONTROL("RATE",26),
    [DEPTH]=CONTROL("DEPTH",35),
    [DRIVE]=CONTROL("DRIVE",50)
};
enum { LONG=32768, SHORT=16384, HISTORY=4096 };
struct memory { float a[LONG], b[SHORT], clock[HISTORY]; };
struct pair { float x,y; };
struct lane {
    float in_dc,out_dc,compress,expand,tone;
    struct pair pre,post;
};
struct filter { float g,h,k; };
struct state {
    struct lane a,b;
    float value[KNOBS];
    float da,db,phase,first,speed,emphasis,fade;
    unsigned stamp,blocks,write,valid,program;
};
static const float echo_ms[]={49.95122f,99.90244f,202.10526f,404.21053f};
static const float reverb_ms[]={24.97561f,49.95122f,161.68421f,202.10526f};
#define INV(x) zfx_reciprocalf_fast(x)
ZFX_INLINE float clamp(float x,float lo,float hi) { return x<lo?lo:x>hi?hi:x; }
ZFX_INLINE float follow(float x,float goal,float k) { return x+(goal-x)*k; }

/* An analogue BBD reads the charge that entered a fixed number of clock
 * pulses ago. Integrate the modulated clock, then solve for the age of
 * that charge using the slope at the old read position, once per block.
 * Times and distances here are in blocks. Phase wraps after 4096 blocks
 * at normal speed. The oldest requested tap is less than 2230 ticks. */
static float flight(const struct state *s,const struct memory *m,float age,float distance,float speed) {
    unsigned n=(unsigned)(int)age;
    float dt,passed;
    if(n>=s->blocks) {
        dt=s->first;
        passed=(float)s->stamp*(1.0f/1048576.0f)+(age-(float)s->blocks)*dt;
    } else {
        unsigned i=(s->write-n)&(HISTORY-1);
        float then=m->clock[i],before=m->clock[(i-1u)&(HISTORY-1)];
        dt=(then-before)*4096.0f;
        if(dt<0.0f)dt+=4096.0f;
        passed=(float)s->stamp*(1.0f/1048576.0f)-then*4096.0f;
        if(passed<0.0f)passed+=4096.0f;
        passed+=(age-(float)n)*dt;
    }
    return clamp(age+1.0f-(passed+speed-distance)*INV(dt),4.0f,3500.0f);
}

/* Read behind the write head. No clearing of the pedal's delay pool on
 * startup. The four samples must all belong to this program. */
ZFX_INLINE float tap(const float *ring,unsigned mask,unsigned at,float d,unsigned valid) {
    unsigned k=(unsigned)(int)d;
    if(k+2u>valid)return 0.0f;
    float f=d-(float)k;
    unsigned j=at-k;
    float a=ring[(j+1u)&mask],b=ring[j&mask],c=ring[(j-1u)&mask],e=ring[(j-2u)&mask];
    return b+0.5f*f*(c-a+f*(2.0f*a-5.0f*b+4.0f*c-e+f*(3.0f*(b-c)+e-a)));
}
/* Two equivalent filter sections fitted to the measured effect path.
 * The high-frequency loss depends on the clock and the number of transfers. */
ZFX_INLINE struct filter pole(float hz,float k) {
    float w=hz*(3.14159265f/44100.0f);
    float g=w*(1.0f+w*w*(0.33333333f+0.14f*w*w));
    struct filter p={g,INV(1.0f+g*(k+g)),k};
    return p;
}
ZFX_INLINE float lowpass(float x,struct pair *s,struct filter p) {
    float v=(s->x+p.g*(x-s->y))*p.h;
    float o=s->y+p.g*v;
    s->x=2.0f*v-s->x;
    s->y=2.0f*o-s->y;
    return o;
}
/* Rounded overload knee in the compressed domain. */
ZFX_INLINE float knee(float x) {
    float a=zfx_fabsf(x);
    if(a<=0.65f)return x;
    float extra=a-0.65f;
    float y=0.65f+extra*INV(1.0f+extra*1.65f);
    return x<0.0f?-y:y;
}
/* NE570-style output-sensing compressor and input-sensing expander.
 * 10 uF rectifier capacitors at 10 kOhm. A finite gain floor also keeps
 * the gain well-defined between notes. */
ZFX_INLINE float send(struct lane *s,float x,struct filter p) {
    s->in_dc+=0.0062f*(x-s->in_dc);
    float y=knee((x-s->in_dc)*INV(0.039f+s->compress));
    s->compress+=0.00022673f*(zfx_fabsf(y)-s->compress);
    return lowpass(y,&s->pre,p);
}
ZFX_INLINE float receive(struct lane *s,float x,struct filter p) {
    float y=lowpass(x,&s->post,p);
    s->expand+=0.00022673f*(zfx_fabsf(y)-s->expand);
    float u=y*(0.039f+s->expand);
    s->out_dc+=0.004f*(u-s->out_dc);
    return u-s->out_dc;
}
ZFX_INLINE float tone(struct lane *s,float x,float t) {
    /* Complement the input lead, then load the return with the tone RC. */
    s->tone+=0.072f*(x-s->tone);
    /* The quiet response rises before the final lowpass rolloff. */
    t+=(t-0.025f)*1.5f*clamp(1.0f-s->expand*4.68f,0.0f,1.0f);
    return s->tone+t*(x-s->tone);
}

static void process(const struct zfx_io *io) {
    struct state *s=io->state;
    struct memory *m=(struct memory*)io->delay;
    const float *v=io->knob_value;
    unsigned frames=io->frames;
    float n=(float)(int)frames,step=frames==8u?0.125f:0.0625f;
    unsigned wanted=io->knob_position[RANGE]+4u*io->knob_position[MODE];
    int fresh=io->restarted;
    if(wanted!=s->program && !fresh) {
        s->fade-=n*(1.0f/384.0f);
        if(s->fade<=0.0f)fresh=1;
    } else s->fade=clamp(s->fade+n*(1.0f/384.0f),0.0f,1.0f);
    if(fresh) {
        s->valid=s->write=s->stamp=s->blocks=0;
        s->program=wanted;
        s->fade=io->restarted?1.0f:0.0f;
        s->emphasis=0.0f;
        s->a=(struct lane){0};
        s->b=(struct lane){0};
    }
    float *u=s->value;
    for(unsigned j=0;j<KNOBS;++j)
        u[j]=fresh?v[j]:follow(u[j],v[j],n*(1.0f/600.0f));
    unsigned range=s->program&3u,rev=s->program>>2;
    /* R050 and C016+C017 triangle oscillator with a logarithmic speed pot.
     * Both clocks follow its control voltage. */
    float hz=0.101f*zfx__exp2(6.65f*u[RATE]);
    s->phase+=n*(1.0f/44100.0f)*hz;
    if(s->phase>=1.0f)s->phase-=1.0f;
    float tri=1.0f-4.0f*zfx_fabsf(s->phase-0.5f);
    float speed=zfx__exp2(1.32f*u[DELAY]+0.31f*u[DEPTH]*u[DEPTH]*tri);
    float base=(rev?reverb_ms[range]:echo_ms[range])*44.1f*step;
    float aa=rev?base*(19.0f/30.75f):base,bb=rev?base:0.5f*base;
    if(fresh) {
        s->speed=s->first=speed;
        s->da=aa*INV(speed); s->db=bb*INV(speed);
    }
    s->speed=follow(s->speed,speed,0.008f*n);
    speed=s->speed;
    unsigned head=s->write;
    m->clock[head&(HISTORY-1)]=(float)s->stamp*(1.0f/4294967296.0f);
    float end_a=flight(s,m,s->da,aa,speed),end_b=flight(s,m,s->db,bb,speed);
    float da=s->da*n,db=s->db*n;
    float delta_a=end_a-s->da,delta_b=end_b-s->db;
    s->da=end_a;s->db=end_b;
    s->stamp+=(unsigned)(int)(speed*1048576.0f);
    s->blocks+=s->blocks<HISTORY-1;
    s->write=head+1u;

    /* Gang R024 is loaded by two parallel 39k resistors. R023 and R039
     * introduce 10k in Reverb. The 39k inverter on the second wiper
     * returns it to line one with the opposite sign to line two. */
    float r=u[REGEN],fraction=r*(0.23f+0.77f*r);
    float lower=47.0f*fraction;
    float load=lower*19.5f*INV(19.5f+lower);
    float g=load*INV(load+47.0f-lower+(rev?10.0f:0.24f));
    /* Leave a small decay margin at the reverb end stop. At REGEN 99
     * the loaded pot is already below this value. */
    if(rev && g>0.574f)g=0.574f;
    float level=u[RETURN]*1.3f*s->fade;
    float drive=zfx__exp2(4.0f*u[DRIVE]-2.0f);
    float ret=level*INV(drive);
    float color=0.025f+0.252f*u[TONE]*u[TONE];
    struct filter pre=pole(4680.0f,1.282f);
    float loss=clamp((base*n)*(1.0f/17826.0f)*INV(speed),0.0f,1.0f);
    struct filter pa=pole(5710.0f-3380.0f*loss*(rev?0.618f:1.0f),1.4493f);
    struct filter pb=pole(5710.0f-3380.0f*loss,1.4493f);
    unsigned start=head*frames;
    ZFX_FRAME_LOOP
    for(unsigned j=0;j<frames;j++) {
        unsigned i=start+j;
        float x=io->left[j],y=io->right[j],dry=(x+y)*0.5f;
        if(!(dry>=-8.0f && dry<=8.0f))dry=0.0f;
        s->emphasis+=0.211f*(dry-s->emphasis);
        float input=(dry+2.6f*(dry-s->emphasis))*drive;
        float a=receive(&s->a,tap(m->a,LONG-1,i,da,s->valid+j),pa);
        float b=rev?receive(&s->b,tap(m->b,SHORT-1,i,db,s->valid+j),pb):0.0f;
        da+=delta_a;db+=delta_b;
        m->a[i&(LONG-1)]=send(&s->a,input+g*(b-a),pre);
        if(rev)m->b[i&(SHORT-1)]=send(&s->b,-a-g*b,pre);
        float right=tone(&s->a,a,color);
        float left=rev?tone(&s->b,b,color):right;
        io->left[j]=x+ret*left;
        io->right[j]=y+ret*right;
    }
    if(s->valid<LONG)s->valid+=frames;
}
static const struct zfx_dial dials[]={
    {11,33,ZFX_DIAL_KNOB(RANGE)},{54,33,ZFX_DIAL_KNOB(DELAY)},{97,33,ZFX_DIAL_KNOB(REGEN)}
};
static const struct zfx_icon icon={.screen={screen,.dial_style=ZFX_DIAL_SOLID,.dials=dials}};
const struct zfx_effect zfx_effect={
    .name="Tide23",.category="DLY",.id=949,.version="0.10",
    .description="Dual-clock echo and reverb with a modulated stereo return.",
    .knobs=knobs,.knob_count=KNOBS,.icon=&icon,.process=process,
    .state_bytes=sizeof(struct state),.delay_floats=sizeof(struct memory)/sizeof(float),
    .dsp_cost=110.0f,.bypass=ZFX_BYPASS_TAILS
};
