/* Exercise production code in a 32-bit process with private game globals.
 * No game process, game code or user files are required. */
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <assert.h>
#include <math.h>
static unsigned char host[0x1000000];
static const char *fail_method;
static int lost,failed,click_focused;
#include "under_test.c"
int mtw_kit_match(const wchar_t *path,const char *sha) {
    (void)path;
    (void)sha;
    return 0;
}
int mtw_verified_terrain_host(void) { return 0; }
static int __thiscall stock(BYTE *p) {
    if (!*(DWORD *)(p+28)) return -1;
    for (unsigned i=0;i<3;i++) ((float *)(p+0x74))[i]+=((float *)(p+0x68))[i];
    DWORD kind=*(DWORD *)(p+0x4c);
    if (kind>1 && kind!=5 && kind!=8) {
        *(float *)(p+0x44)+=*(float *)(p+0x84);
        *(float *)(p+0x48)+=*(float *)(p+0x88);
        return 1;
    }
    *(float *)(p+0x44)+=2.f;
    *(float *)(p+0x48)+=1.6f;
    return 1;
}
static unsigned emitted,drawn,moved;
static BYTE __thiscall fragment(BYTE *p,void *vertices) {
    assert(vertices==p+4);
    drawn++;
    moved+=!fragment_hold;
    emitted+=!!p[0x54];
    return 1;
}
static void cadence(void) {
    BYTE p[0x58]={0};
    p[0x54]=1;
    particle_fraction=0;
    assert(draw_fragment(p,NULL,p+4) && p[0x54] && emitted==1);
    for (int k=0;k<32;k++) {
        GAME(DWORD,0xb42768)++;
        particle_fraction=.25f;
        draw_fragment(p,NULL,p+4);
    }
    assert(emitted==9 && moved==9 && drawn==33 && p[0x54]);
    GAME(BYTE,0xb42778)=1;
    particle_fraction=1;
    draw_fragment(p,NULL,p+4);
    assert(moved==9 && emitted==9 && p[0x54] && GAME(BYTE,0xb42778)==1);
    GAME(BYTE,0xb42778)=0;
    particle_fraction=1;
    draw_fragment(p,NULL,p+4);
    assert(emitted==10 && moved==10);
    p[0x54]=0;
    particle_fraction=0;
    draw_fragment(p,NULL,p+4);
    assert(moved==11 && emitted==10 && drawn==36);
    /* Offset starts must not share one clock. A second fragment created
     * three quarters through the first period must still wait a full one. */
    BYTE a[0x58]={0},b[0x58]={0};
    a[0x54]=b[0x54]=1;
    particle_fraction=.25f;
    unsigned start=emitted;
    for (int i=0;i<8;i++) {
        GAME(DWORD,0xb42768)++;
        draw_fragment(a,NULL,a+4);
        if (i>=3) draw_fragment(b,NULL,b+4);
        assert(emitted==start+1+(i>=3)+(i>=4)+(i>=7));
    }
    /* Pause for more than the motion cache lifetime at a fractional step. */
    GAME(BYTE,0xb42778)=1;
    for (int i=0;i<6;i++) {
        GAME(DWORD,0xb42768)++;
        draw_fragment(b,NULL,b+4);
    }
    GAME(BYTE,0xb42778)=0;
    for (int i=1;i<=4;i++) {
        GAME(DWORD,0xb42768)++;
        draw_fragment(b,NULL,b+4);
        assert(emitted==start+4+(i==4));
    }
    GAME(DWORD,0xb42768)+=3;
    draw_fragment(b,NULL,b+4);
    assert(emitted==start+6);
    /* In the impact test most of the debris emits no smoke. Apply the same
     * physics rate to those fragments without dropping a single draw. */
    BYTE *cloud=calloc(1353,0x58);
    assert(cloud);
    unsigned n=drawn,steps=moved,births=emitted;
    memset(motions,0,sizeof motions);
    submitted_fragments=0;
    assert(visit_fraction(4,1920,1080,8220,2700)>.40f);
    for (int f=0;f<17;f++) {
        GAME(DWORD,0xb42768)++;
        submitted_fragments=0;
        for (unsigned i=0;i<1353;i++) {
            BYTE *p=cloud+0x58*i;
            p[0x54]=(i<15);
            *(DWORD *)(p+0x30)=i+1;
            assert(draw_fragment(p,NULL,p+4));
            assert(p[0x54]==(i<15));
        }
        assert(submitted_fragments==1353);
        assert(visit_fraction(4,1920,1080,8220,2700)<.41f);
    }
    assert(drawn-n==17*1353 && moved-steps==5*1353 && emitted-births==75);
    /* The counter saturates, the draw list does not. */
    for (int profile=0;profile<=1;profile++) {
        discrete_profile=profile;
        submitted_fragments=0;
        unsigned start=drawn;
        for (unsigned i=0;i<5000;i++) assert(draw_fragment(p,NULL,p+4));
        assert(submitted_fragments==(profile ? 4608u : 2048u));
        assert(drawn-start==5000);
    }
    discrete_profile=0;
    free(cloud);
    submitted_fragments=0;
    memset(motions,0,sizeof motions);
    puts("PASS all fragment visits, pause, resume, complete draws and isolated emission");
}
/* Fragments draw on paused frames. Other particles stop updating.
 * They still share collision slots, so their ages must use one clock. */
static void pause_collision(int first) {
    DWORD words[0x58/4]={0};
    BYTE *fragment_data=(BYTE *)words;
    fragment_data[0x54]=1;
    uintptr_t address=(uintptr_t)fragment_data | 1u;
    unsigned bucket=(address*2654435761u)>>17;
    uintptr_t particle=4;
    while (((particle*2654435761u)>>17)!=bucket) particle+=4;
    memset(motions,0,sizeof motions);
    int fresh;
    particle_frame_offset=0;
    GAME(DWORD,0xb42768)=30;
    if (first==1) draw_fragment(fragment_data,NULL,fragment_data+4);
    Motion *m=NULL;
    if (first!=1) {
        m=motion_for(particle,7,30,&fresh);
        assert(m && fresh);
        m->residual[0]=.25f;
    }
    GAME(BYTE,0xb42778)=1;
    for (int i=0;i<9;i++) {
        GAME(DWORD,0xb42768)++;
        particle_frame_offset++;
        if (first!=0) draw_fragment(fragment_data,NULL,fragment_data+4);
    }
    GAME(BYTE,0xb42778)=0;
    /* Use a new fragment after resume, an existing fragment, then one
     * first drawn while the simulation was stopped. */
    if (first==1) {
        /* Reverse order. A new particle must leave the live fragment alone. */
        m=motion_for(particle,7,31,&fresh);
        assert(m && fresh);
        m->residual[0]=.25f;
    }
    unsigned before=emitted;
    particle_fraction=.25f;
    for (DWORD i=1;i<=9;i++) {
        GAME(DWORD,0xb42768)++;
        draw_fragment(fragment_data,NULL,fragment_data+4);
        Motion *after=motion_for(particle,7,30+i,&fresh);
        assert(after==m && !fresh && after->residual[0]==.25f);
        assert(emitted==before+(first==1 ? i/4 : 1+(i-1)/4));
    }
    particle_frame_offset=0;
    memset(motions,0,sizeof motions);
}

/* Thirteen concurrent movement addresses, reduced from a 1080p battle.
 * No pointer is dereferenced. These values exercise an ordinary allocation
 * pattern that filled all eight consecutive slots for the last birth. */
static void motion_collisions(void) {
    static const uintptr_t keys[]={
        119562488,121625648,115835392,122885192,118125224,119603688,
        119109144,122926392,119338400,119874144,122390648,122431848,121087320
    };
    memset(motions,0,sizeof motions);
    int fresh;
    for (unsigned i=0;i<sizeof keys/sizeof *keys;i++) {
        Motion *m=motion_for(keys[i],100+i,0xfffffffeu,&fresh);
        assert(m && fresh);
        m->residual[0]=(float)(i+1);
    }
    for (unsigned frame=0xffffffffu;frame!=2;frame++) {
        for (unsigned i=0;i<sizeof keys/sizeof *keys;i++) {
            Motion *m=motion_for(keys[i],100+i,frame,&fresh);
            assert(m && !fresh && m->residual[0]==(float)(i+1));
        }
    }
    Motion *again=motion_for(keys[12],999,1,&fresh);
    assert(again && fresh && again->residual[0]==0.f);
    /* Consecutive births at the same address must not consume more
     * slots or lose the immediately preceding allocation's neighbours. */
    for (DWORD frame=2;frame<=260;frame++) {
        Motion *reused=motion_for(keys[12],1000+frame,frame,&fresh);
        assert(reused==again && fresh && reused->residual[0]==0.f);
        reused->residual[0]=42.f;
        assert(motion_for(keys[12],1000+frame,frame,&fresh)==again && !fresh);
    }
    /* The first slot is expired and the second is live. Looking up the
     * second object must skip that hole, even on a wrapped frame count. */
    memset(motions,0,sizeof motions);
    assert(motion_for(keys[2],100,0xffffffffu,&fresh) && fresh);
    Motion *b=motion_for(keys[4],101,0,&fresh);
    assert(b && fresh);
    b->residual[1]=.5f;
    assert(motion_for(keys[4],101,1,&fresh)==b && !fresh && b->residual[1]==.5f);
    assert(motion_for(keys[4],101,3,&fresh) && fresh);
    /* At capacity every occupied slot can be old. A full home chain
     * can still contain a live entry beyond many reusable slots. */
    memset(motions,0,sizeof motions);
    motion_peak=0;
    uintptr_t chain[129];
    unsigned found=0;
    for (uintptr_t p=1;found<129;p++)
        if ((p*2654435761u)>>17==111u) chain[found++]=p;
    for (unsigned i=0;i<128;i++)
        assert(motion_for(chain[i],i,41,&fresh) && fresh);
    assert(motion_peak==127 && !motion_for(chain[128],128,41,&fresh));
    Motion *tail=motion_for(chain[127],127,42,&fresh);
    assert(tail && !fresh);
    tail->residual[0]=.75f;
    assert(motion_for(chain[128],128,43,&fresh) && fresh);
    assert(motion_for(chain[127],127,43,&fresh)==tail && !fresh);
    assert(tail->residual[0]==.75f);
    motion_peak=0;
    memset(motions,0,sizeof motions);
}
/* Fix the original estimate high enough to saturate the negative term.
 * At two plain calls per indexed call, the two endpoints shift in opposite directions. */
static void dense_screen(void) {
    integrated_profile=1;
    discrete_profile=0;
    submitted_calls=200;
    submitted_plain=400;
    submitted_area=1000000.f;
    submitted_fragments=0;
    assert(fabsf(movement_period(100.f,2560,1440,65536,8000)-101.266893f)<.0001f);
    assert(fabsf(movement_period(100.f,1920,1080,65536,8000)-100.f)<.0001f);
    assert(fabsf(movement_period(100.f,1280,960,65536,8000)-98.733107f)<.0001f);
    assert(fabsf(movement_period(100.f,2560,1440,52768,7500)-100.316723f)<.0001f);
    assert(movement_period(100.f,2560,1440,40000,8000)==100.f);
    assert(movement_period(100.f,2560,1440,65536,7000)==100.f);
    assert(movement_period(100.f,2560,1440,65536,7001)>100.f);
    assert(movement_period(100.f,2560,1440,65536,8001)==100.f);
    assert(movement_period(100.f,1280,720,65536,8000)==100.f);
    assert(fabsf(movement_period(5.f,2560,1440,65536,8000)-17.f)<.0001f);
    submitted_plain=300;
    assert(fabsf(movement_period(100.f,2560,1440,65536,8000)-92.f)<.0001f);
    submitted_plain=350;
    assert(fabsf(movement_period(100.f,2560,1440,65536,8000)-96.633446f)<.0001f);
    submitted_plain=400;
    submitted_fragments=1;
    assert(movement_period(100.f,2560,1440,65536,8000)==100.f);
    submitted_fragments=0;
    submitted_area=0.f;
    assert(movement_period(100.f,2560,1440,65536,8000)==100.f);
    integrated_profile=0;
    discrete_profile=1;
    assert(movement_period(100.f,2560,1440,65536,8000)==100.f);
    /* Per-draw overhead still applies when raster work falls. The
     * smaller modes use both draw counts when estimating savings. */
    submitted_calls=450;
    /* Low geometry alone is not evidence of a cheap frame.
     * Keep the full estimate when batch cost covers hidden work. */
    assert(movement_period(10.f,1920,1080,8000,8000)==10.f);
    submitted_calls=280;
    assert(fabsf(movement_period(10.f,1280,960,8000,8000)-9.995f)<.0001f);
    submitted_calls=120;
    assert(fabsf(movement_period(10.f,1920,1080,8000,8000)-9.355f)<.0001f);
    assert(fabsf(movement_period(10.f,1280,960,4000,7500)-9.51625f)<.0001f);
    assert(movement_period(10.f,1920,1080,16000,8000)==10.f);
    assert(movement_period(10.f,2560,1440,8000,8000)==10.f);
    assert(movement_period(10.f,1920,1080,8000,7000)==10.f);
    assert(movement_period(10.f,1920,1080,8000,8001)==10.f);
    assert(movement_period(10.f,1920,1200,8000,8000)==10.f);
    submitted_fragments=1;
    assert(movement_period(10.f,1920,1080,8000,8000)==10.f);
    submitted_fragments=0;
    submitted_calls=450;
    assert(fabsf(movement_period(25.f,2560,1440,40000,8000)-25.77f)<.0001f);
    assert(fabsf(movement_period(25.f,1920,1080,40000,8000)-25.77f)<.0001f);
    assert(fabsf(movement_period(25.f,1280,960,40000,7500)-25.385f)<.0001f);
    assert(movement_period(25.f,1280,720,40000,8000)==25.f);
    assert(movement_period(25.f,1920,1200,40000,8000)==25.f);
    assert(movement_period(25.f,1920,1080,40000,7000)==25.f);
    assert(movement_period(25.f,1920,1080,22000,8000)==25.f);
    submitted_fragments=1;
    assert(movement_period(25.f,1920,1080,40000,8000)==25.f);
    submitted_fragments=0;
    submitted_calls=submitted_plain=200;
    assert(movement_period(25.f,2560,1440,40000,8000)<25.f);
    /* A low indexed count occurs both when looking away and in
     * dense formations. Require low overall submission cost. */
    submitted_calls=138;
    submitted_plain=313;
    assert(fabsf(movement_period(20.f,1920,1080,31000,8000)-19.804f)<.0001f);
    assert(fabsf(movement_period(20.f,1280,960,31000,7500)-19.902f)<.0001f);
    assert(movement_period(20.f,2560,1440,31000,8000)==20.f);
    assert(movement_period(20.f,1600,900,31000,8000)==20.f);
    assert(movement_period(20.f,1920,1080,31000,7000)==20.f);
    submitted_plain=440;
    assert(movement_period(25.f,1920,1080,40000,8000)==25.f);
    assert(movement_period(25.f,1280,960,40000,8000)==25.f);
    submitted_plain=362;
    assert(movement_period(25.f,1920,1080,40000,8000)==25.f);
    submitted_plain=361;
    assert(fabsf(movement_period(25.f,1920,1080,40000,8000)-24.992f)<.0001f);
    submitted_plain=1;
    assert(fabsf(movement_period(25.f,1920,1080,40000,8000)-24.f)<.0001f);
    submitted_plain=0;
    assert(movement_period(25.f,1920,1080,40000,8000)==25.f);
    discrete_profile=0;
    submitted_calls=submitted_plain=0;
}
static BYTE __thiscall admit(void *pool,DWORD kind) {
    assert(pool==host && (kind==9 || kind==10));
    return !GAME(BYTE,0xb42778) && GAME(DWORD,0xe78124)>0;
}
static void trails(void) {
    GAME(BYTE,0xb42778)=0;
    GAME(DWORD,0xe78124)=100;
    for (DWORD kind=9;kind<=10;kind++) {
        unsigned bursts=0;
        for (DWORD i=0;i<=240;i++) {
            recycle_clock(.25f,0xffffff80u+i,0);
            bursts+=admit_trail(host,NULL,kind);
        }
        printf("Flaming projectile %lu, %u bursts in 241 draws\n",(unsigned long)kind,bursts);
        assert(bursts==61);
        GAME(BYTE,0xb42778)=1;
        recycle_clock(.25f,113,1);
        assert(!admit_trail(host,NULL,kind));
        GAME(BYTE,0xb42778)=0;
        recycle_clock(1.f,114,0);
        assert(admit_trail(host,NULL,kind));
        GAME(DWORD,0xe78124)=0;
        assert(!admit_trail(host,NULL,kind));
        GAME(DWORD,0xe78124)=100;
    }
}
static void firing(void) {
    BYTE p[196]={0};
    float *width=(float *)(p+0x44),*launch=(float *)(p+0x5c);
    float *velocity=(float *)(p+0x68),*position=(float *)(p+0x74);
    *(DWORD *)(p+28)=3000;
    *(DWORD *)(p+0x4c)=4;
    *(float *)(p+0x84)=*(float *)(p+0x88)=1.1f;
    width[0]=width[1]=50;
    position[0]=27000;
    launch[0]=13.31f;
    launch[2]=-1.2f;
    movement_fraction=impact_fraction=1.f;
    const float fractions[]={0.f,0.f,.25f,.75f,.375f,.75f,.875f};
    for (unsigned i=0;i<7;i++) {
        GAME(DWORD,0xb42768)++;
        particle_fraction=fractions[i];
        for (unsigned j=0;j<3;j++) {
            launch[j]*=0.9090908765792847f;
            if (fabsf(launch[j])<1.f) launch[j]=0.f;
            velocity[j]=launch[j];
        }
        velocity[1]=-1.f; /* Wind and lift are not damped. */
        assert(advance_particle(p)==1);
        if (i==1) assert(fabsf(*width-51.1f)<.0001f);
        if (i==4) assert(fabsf(*position-27026.85f)<.003f);
        if (i==5) assert(fabsf(*position-27034.23636f)<.003f);
    }
    assert(fabsf(*width-54.4f)<.0001f && width[0]==width[1]);
    assert(fabsf(*position-27042.19091f)<.004f);
    assert(position[1]==-4.f && fabsf(position[2]+1.090909f)<.0001f);
    ++*(DWORD *)(p+32);
    *(DWORD *)(p+0x4c)=12;
    *(float *)(p+0x84)=*(float *)(p+0x88)=.5f;
    width[0]=width[1]=59;
    memset(velocity,0,12);
    particle_fraction=.25f;
    assert(advance_particle(p)==1 && *width==59.5f);
    assert(advance_particle(p)==1 && *width==59.625f);
    *(DWORD *)(p+28)=0;
    assert(advance_particle(p)==-1 && *width==59.625f);
    ++*(DWORD *)(p+32);
    *(DWORD *)(p+28)=2170;
    *(DWORD *)(p+0x4c)=2;
    *(float *)(p+0x84)=*(float *)(p+0x88)=1.5f;
    width[0]=width[1]=35;
    position[1]=0;
    velocity[1]=-1.f;
    assert(advance_particle(p)==1 && *width==36.5f);
    assert(advance_particle(p)==1 && *width==36.875f && position[1]==-1.25f);
    /* Other producers share the same stock position and size loop. */
    const unsigned kinds[]={3,6,9,10,11};
    for (unsigned i=0;i<5;i++) {
        ++*(DWORD *)(p+32);
        *(DWORD *)(p+0x4c)=kinds[i];
        float growth=kinds[i]==10 ? -1.f : 1.f;
        *(float *)(p+0x84)=*(float *)(p+0x88)=growth;
        width[0]=width[1]=50;
        position[1]=0;
        assert(advance_particle(p)==1 && *width==50+growth && position[1]==-1);
        assert(advance_particle(p)==1 && *width==50+growth*1.25f && position[1]==-1.25f);
        assert(width[1]==*width);
    }
    puts("PASS smoke drag, flash, signed growth, wind, address reuse and expiry");
}
/* Compare two visits, with the stock game's unscaled birth step first. */
static float smoke_growth(DWORD kind, int width, int height, unsigned vertices,
                          unsigned producers, unsigned ms) {
    BYTE p[196]={0};
    *(DWORD *)(p+28)=5000;
    *(DWORD *)(p+0x4c)=kind;
    *(float *)(p+0x84)=*(float *)(p+0x88)=1.f;
    GAME(DWORD,0xb42768)+=3;
    particle_fraction=visit_fraction(ms,width,height,vertices,producers);
    assert(advance_particle(p)==1 && *(float *)(p+0x44)==1.f);
    GAME(DWORD,0xb42768)++;
    assert(advance_particle(p)==1);
    return *(float *)(p+0x44)-1.f;
}
static void cannon_views(void) {
    integrated_profile=1;
    submitted_fragments=0;
    float rear=smoke_growth(4,1920,1080,30312,435,4);
    /* Bound the visit to the reference range for this firing view. */
    assert(rear>4.f/22.5f && rear<4.f/20.f);
    float oblique=smoke_growth(4,1920,1080,26500,436,4);
    assert(oblique>4.f/21.f && oblique<4.f/20.f);
    float high=smoke_growth(4,1920,1080,35564,436,4);
    assert(high>4.f/25.f && high<4.f/22.f);
    assert(smoke_growth(4,1280,960,30312,435,0)==0.f);
    assert(smoke_growth(4,1280,960,30312,435,150)==1.f);
    /* Measured low resolution Radeon artillery view. Leave the
     * reference interval alone for movement, sparse and crowded views. */
    float narrow=smoke_growth(4,1280,960,32000,2000,4);
    assert(fabsf((4.f/particle_fraction-4.f/narrow)-(1.6f+1.65f-.00000026f*1280*960))<.001f);
    float handgun=smoke_growth(2,1280,960,32000,2000,4);
    assert(fabsf(handgun-particle_fraction)<1.e-6f);
    for (int n=0;n<2;n++) {
        float outside=smoke_growth(4,1280,960,n?32000:4500,n?8000:2000,4);
        assert(fabsf(outside-particle_fraction)<1.e-6f);
    }
    float small=smoke_growth(4,1920,1080,15804,596,4);
    assert(fabsf(small-particle_fraction)<1.e-6f);
    float full=smoke_growth(4,2560,1440,66000,8000,3);
    assert(fabsf(full-particle_fraction)<1.e-6f);
    float hand=smoke_growth(2,1920,1080,30312,435,4);
    assert(fabsf(hand-particle_fraction)<1.e-6f);
    /* Additional Radeon firing views. Movement keeps its own calibration. */
    const unsigned modes[][2]={{1280,1024},{1680,1050},{1920,1200}};
    for (unsigned i=0;i<sizeof modes/sizeof modes[0];++i) {
        int w=modes[i][0], h=modes[i][1];
        float growth=smoke_growth(4,w,h,30312,435,4);
        assert(growth>4.f/22.5f && growth<4.f/20.f);
        assert(growth>particle_fraction);
        assert(!measured_viewport(w,h));
        float side=smoke_growth(4,w,h,15804,596,4);
        assert(fabsf(side-particle_fraction)<1.e-6f);
        float other_kind=smoke_growth(2,w,h,30312,435,4);
        assert(fabsf(other_kind-particle_fraction)<1.e-6f);
        float adjacent=smoke_growth(4,w,h+1,30312,435,4);
        assert(fabsf(adjacent-particle_fraction)<1.e-6f);
    }
    float outside=smoke_growth(4,1600,900,30312,435,4);
    assert(fabsf(outside-particle_fraction)<1.e-6f);
    integrated_profile=0;
    float other=smoke_growth(4,1920,1080,30312,435,4);
    assert(fabsf(other-particle_fraction)<1.e-6f);
    /* The same firing view while the producer count rises. The
     * reference time for smoke may fall by at most 1.6 ms. */
    for (int radeon=0;radeon<2;radeon++) {
        integrated_profile=radeon;
        discrete_profile=!radeon;
        float plume=smoke_growth(4,2560,1440,32000,2000,4);
        assert(fabsf((4.f/particle_fraction-4.f/plume)-1.6f)<.001f);
        assert(smoke_growth(4,2560,1440,32000,2000,0)==0.f);
        assert(smoke_growth(4,2560,1440,32000,2000,100)==1.f);
        float side=smoke_growth(4,2560,1440,16000,2000,4);
        assert(fabsf(side-particle_fraction)<1.e-6f);
        float full_pool=smoke_growth(4,2560,1440,32000,8000,4);
        assert(fabsf(full_pool-particle_fraction)<1.e-6f);
        float pistol=smoke_growth(2,2560,1440,32000,2000,4);
        assert(fabsf(pistol-particle_fraction)<1.e-6f);
        float wrong_mode=smoke_growth(4,1600,900,32000,2000,4);
        assert(fabsf(wrong_mode-particle_fraction)<1.e-6f);
    }
    integrated_profile=discrete_profile=0;
    puts("PASS cannon smoke, geometry load, handguns, other adapters and step bounds");
}

static void physics(void) {
    trails();
    firing();
    dense_screen();
    motion_collisions();
    cannon_views();
    float mid=visit_fraction(3,2560,1440,26000,5000);
    volatile float sparse=visit_fraction(3,2560,1440,9000,3700);
    volatile float full=visit_fraction(3,2560,1440,26000,8000);
    discrete_profile=1;
    assert(visit_fraction(3,2560,1440,26000,5000)>mid);
    assert(fabsf(3.f/mid-3.f/visit_fraction(3,2560,1440,26000,5000)-.96f)<.001f);
    /* Compare stored floats on x87, which can retain extra precision. */
    volatile float sparse_result=visit_fraction(3,2560,1440,9000,3700);
    volatile float full_result=visit_fraction(3,2560,1440,26000,8000);
    assert(sparse_result==sparse);
    assert(full_result==full);
    assert(visit_fraction(31,2560,1440,26000,5000)==1.f);
    float period=3.f/visit_fraction(3,2560,1440,18100,7940);
    assert(period>16.2f && period<16.6f);
    submitted_fragments=1;
    float with_debris=3.f/visit_fraction(3,2560,1440,18100,7940);
    assert(fabsf(with_debris-period-.0013f-.00013f*3760)<.001f);
    submitted_fragments=0;
    for (unsigned count=18000;count<=21000;count+=500) {
        float empty=3.f/visit_fraction(3,2560,1440,count,8000);
        submitted_fragments=1;
        float busy=3.f/visit_fraction(3,2560,1440,count,8000);
        submitted_fragments=0;
        float overlap=count<20000 ? .00026f*(20000-count) : 0.f;
        assert(fabsf(busy-empty-.0013f-overlap)<.001f);
    }
    assert(impact_step(.25f,1920,1080,9000,2800)==.25f);
    assert(impact_step(.25f,2560,1440,18000,4800)==.25f);
    assert(impact_step(.25f,1024,768,9000,3800)==.25f);
    assert(impact_step(.25f,2560,1440,0,3800)==.25f);
    assert(impact_step(.99f,1920,1080,9000,3800)==1.f);
    assert(fabsf(impact_step(.25f,1920,1080,9000,3800)-.25625f)<.00001f);
    assert(fabsf(impact_step(.25f,1280,960,9000,3800)-.25143f)<.00001f);
    discrete_profile=0;
    BYTE p[196]={0};
    float *x=(float *)(p+0x74), *w=(float *)(p+0x44);
    assert(visit_fraction(0,1920,1080,4000,0)==0);
    assert(visit_fraction(4,1920,1080,4000,8000)<visit_fraction(4,1920,1080,4000,100));
    integrated_profile=1;
    for (unsigned count=15500;count<=20500;count+=500) {
        float empty=3.f/visit_fraction(3,2560,1440,count,8000);
        submitted_fragments=1;
        float busy=3.f/visit_fraction(3,2560,1440,count,8000);
        submitted_fragments=0;
        float span=2000.f-fabsf(count-18000.f);
        float overlap=span>0 ? .00078f*span : 0.f;
        assert(fabsf(busy-empty-.0013f-overlap)<.001f);
    }
    assert(fabsf(2.f*1000.f*visit_fraction(1,2560,1440,39544,7150)-69.f)<2.f);
    assert(visit_fraction(40,1280,960,8500,3900)==1);
    assert(fabsf(2000.f*visit_fraction(1,2560,1440,22935,578)-89.f)<3.f);
    assert(fabsf(2000.f*visit_fraction(1,1280,960,8507,3915)-201.f)<6.f);
    integrated_profile=0;
    /* Original frame times for partially and heavily culled views,
     * measured with both GPUs idle outside this game. */
    assert(fabsf(1.f/visit_fraction(1,2560,1440,28645,7942)-21.1f)<.9f);
    assert(fabsf(1.f/visit_fraction(1,2560,1440,11499,7944)-15.1f)<.6f);
    assert(fabsf(1.f/visit_fraction(1,2560,1440,3768,7947)-11.8f)<.7f);
    integrated_profile=1;
    assert(fabsf(1.f/visit_fraction(1,2560,1440,12124,7942)-18.8f)<.7f);
    integrated_profile=0;
    assert(visit_fraction(40,2560,1440,27500,7999)==1.f);
    assert(fabsf(2000.f*visit_fraction(1,2560,1440,39000,7950)-80.f)<2.f);
    assert(visit_fraction(1,2560,1440,27500,7900)<
           visit_fraction(1,2560,1440,27500,5400));
    assert(visit_fraction(40,2560,1440,40000,0)==1);
    assert(visit_fraction(4,1280,960,4500,0)>visit_fraction(4,1920,1080,4500,0));
    assert(visit_fraction(4,1920,1080,4500,0)>visit_fraction(4,1920,1080,30000,0));
    assert(fabsf(visit_fraction(4,0,0,0,0)-0.36f)<0.00001f);
    assert(fabsf(2.f*1000.f*visit_fraction(1,2560,1440,39544,7150)-80.f)<1.5f);
    assert(fabsf(2.f*1000.f*visit_fraction(1,2560,1440,22935,578)-118.f)<1.f);
    *(float *)(p+0x68)=.004f;
    *(float *)(p+0x84)=2;
    *(float *)(p+0x88)=1.6f;
    *(DWORD *)(p+28)=9000;
    /* Deliberately different motion and impact periods under a dense load. */
    integrated_profile=1;
    submitted_calls=450;
    submitted_area=1800000.f;
    submitted_fragments=0;
    volatile float base_step=visit_fraction(3,2560,1440,45000,7900);
    assert(movement_fraction<base_step && impact_step(base_step,2560,1440,45000,7900)==base_step);
    submitted_fragments=1;
    base_step=visit_fraction(3,2560,1440,45000,7900);
    assert(movement_fraction==base_step);
    submitted_fragments=0;
    submitted_calls=0;
    submitted_area=0;
    integrated_profile=0;
    puts("PASS separate movement and impact steps when the producer pool is busy");
    *x=32768;
    movement_fraction=.125f;
    assert(advance_particle(p)==1 && *w==2);
    float origin=*x;
    for(unsigned i=0;i<1024;i++) {
        GAME(DWORD,0xb42768)++;
        advance_particle(p);
    }
    assert(fabsf((*x-origin)-.512f)<.002f && *w==258.f);
    (*(DWORD *)(p+32))++;
    advance_particle(p);
    assert(*w==260);
    movement_fraction=0;
    advance_particle(p);
    assert(*w==260);
    movement_fraction=1;
    advance_particle(p);
    assert(*w==262);
    *(DWORD *)(p+0x4c)=8;
    w[0]=w[1]=2;
    *(float *)(p+0x68)=0;
    particle_fraction=.125f;
    impact_fraction=.25f;
    advance_particle(p);
    assert(*w==4);
    advance_particle(p);
    assert(*w==4.5f);
    impact_fraction=1;
    particle_fraction=.25f;
    *(DWORD *)(p+0x4c)=5;
    advance_particle(p);
    assert(*w==6.5f);
    *(DWORD *)(p+28)=0;
    assert(advance_particle(p)==-1 && *w==6.5f);
    for (unsigned k=0;k<2;k++) {
        *(DWORD *)(p+0x4c)=k;
        *(float *)(p+0x18)=.02f;
        recycle_clock(.25f,1000,0);
        assert(advance_particle(p)==-1);
        for (unsigned i=1;i<4;i++) {
            recycle_clock(.25f,1000+i,0);
            assert(advance_particle(p)==1 && *(float *)(p+0x18)==0 && *w==6.5f);
        }
        recycle_clock(.25f,1004,0);
        assert(advance_particle(p)==-1);
        recycle_clock(.25f,1005,0);
        recycle_clock(.25f,1006,1);
        assert(advance_particle(p)==-1);
        recycle_clock(.25f,1007,0);
        recycle_clock(.25f,1,0);
        assert(advance_particle(p)==-1);
        recycle_clock(.25f,2,0);
        recycle_clock(1.f,3,0);
        assert(advance_particle(p)==-1);
    }
    recycle_clock(.25f,4,0);
    *(DWORD *)(p+0x4c)=8;
    assert(advance_particle(p)==-1);
    puts("PASS invisible expired movement, batched release, frame loss, pause, refight, impact isolation");
    puts("PASS time, density, first update, fractional drift, pooled reuse, delayed frames, expiry");
}
static void triangles(void) {
    TerrainVertex v[3]={{0,0,.125f},{20,0,.25f},{0,20,.5f}};
    float area=0;
    int edge=0;
    assert(intersect(v,v+1,v+2,5,5,&area,&edge)==.25f && area==400);
    assert(!intersect(v,v+1,v+2,15,15,&area,&edge));
    assert(!intersect(v,v,v,0,0,&area,&edge));
    IDirect3DDevice9 *dev=(IDirect3DDevice9 *)1;
    geometry_ready=1;
    GAME(DWORD,0xb42768)=5;
    Ground ref={dev,5,4,6,.125f,1,0};
    ground=ref; assert(current_ground(dev,4,6)==.125f);
    assert(!current_ground(dev,4,6));
    ground=ref; assert(!current_ground(dev,3,6));
    ground=ref; assert(!current_ground(NULL,4,6));
    ground=ref; GAME(DWORD,0xb42768)++; assert(!current_ground(dev,4,6));
    ground=ref; geometry_ready=0; assert(!current_ground(dev,4,6));
    puts("PASS barycentric, outside, degenerate, consumed, moved, stale, device, partial install");
}
#define OK(call) do { HRESULT check=(call); if(FAILED(check)){printf("FAIL %s 0x%08lx\n",#call,check);exit(2);} } while(0)
static int vp_soft,vp_switches,vp_draws,vp_seen,vp_reject;
static BOOL WINAPI soft_get(IDirect3DDevice9 *dev) {
    assert(dev==DEVICE);
    return vp_soft;
}
static HRESULT WINAPI soft_set(IDirect3DDevice9 *dev,BOOL enable) {
    assert(dev==DEVICE);
    if (++vp_switches==vp_reject) return D3DERR_INVALIDCALL;
    vp_soft=enable;
    return S_OK;
}
static HRESULT WINAPI soft_draw(IDirect3DDevice9 *dev,D3DPRIMITIVETYPE t,UINT n,
                                const void *v,UINT stride) {
    assert(dev==DEVICE && t==D3DPT_TRIANGLELIST && n==1 && v && stride==32);
    vp_draws++;vp_seen=vp_soft;
    return S_OK;
}
static int cleared,flattened;
static HRESULT WINAPI clear_indices(IDirect3DDevice9 *dev,IDirect3DIndexBuffer9 *index) {
    assert(dev==DEVICE && !index);
    cleared++;
    return S_OK;
}
static HRESULT WINAPI flat_draw(IDirect3DDevice9 *dev,D3DPRIMITIVETYPE t,UINT n,
                                const void *data,UINT stride) {
    const TerrainVertex *v=data;
    assert(dev==DEVICE && t==D3DPT_TRIANGLELIST && n==1 && stride==32);
    assert(cleared==1 && v[0].x==1265 && v[1].x==2938880 && v[2].y==-837);
    flattened++;
    return S_OK;
}
static int state_reads;
static D3DRENDERSTATETYPE unreadable_state;
static HRESULT WINAPI raster_state(IDirect3DDevice9 *dev,D3DRENDERSTATETYPE state,DWORD *value) {
    assert(dev==DEVICE);
    state_reads++;
    if (state==unreadable_state) return D3DERR_INVALIDCALL;
    *value=state==D3DRS_CULLMODE ? D3DCULL_NONE : state==D3DRS_ZFUNC ? D3DCMP_GREATEREQUAL :
        state==D3DRS_ZENABLE || state==D3DRS_ZWRITEENABLE;
    return S_OK;
}
static WORD pixel;
static HRESULT WINAPI depth_desc(IDirect3DSurface9 *surface,D3DSURFACE_DESC *desc) {
    (void)surface;
    desc->Format=D3DFMT_D16_LOCKABLE;
    desc->Width=desc->Height=1;
    return S_OK;
}
static HRESULT WINAPI depth_lock(IDirect3DSurface9 *surface,D3DLOCKED_RECT *r,const RECT *area,DWORD flags) {
    (void)surface; (void)area; (void)flags;
    r->Pitch=2;
    r->pBits=&pixel;
    return S_OK;
}
static HRESULT WINAPI depth_unlock(IDirect3DSurface9 *surface) { (void)surface; return S_OK; }
static HRESULT WINAPI healthy(IDirect3DDevice9 *dev) { assert(dev==DEVICE); return S_OK; }
/* Return-to-load must not reuse pixels or resources across Reset. */
static unsigned image_loads,image_frees,image_shown,image_case;
static BYTE background[3*1280*1024],bar[3*336*46];
static void * __thiscall image_load(LoadPicture *p,const char *name,int flags) {
    assert(!p->pixels && !flags);
    ++image_loads;
    if ((uintptr_t)name==0x8b9bcc) {
        memset(background,1,sizeof background);
        p->pixels=image_case==1 ? NULL : background;
        p->width=image_case==2 ? 800 : 1280;
        p->height=1024;
    } else {
        assert((uintptr_t)name==0x8b9bec);
        memset(bar,2,sizeof bar);
        p->pixels=bar;p->width=336;p->height=image_case==3 ? 40 : 46;
        if (image_case==4) click_focused=0;
    }
    return p;
}
static void __thiscall image_free(LoadPicture *p) {
    assert(p->pixels==background || p->pixels==bar || !p->pixels);
    p->pixels=NULL;
    ++image_frees;
}
static void image_show(LoadPicture *p) {
    assert(p->pixels==background && click_focused);
    for (int y=0;y<1024;y++) {
        for (int x=0;x<1280;x++) {
            int fill=image_case==0 && y>=702 && y<748 && x>=482 && x<818;
            for (int c=0;c<3;c++) assert(p->pixels[(y*1280+x)*3+c]==1+fill);
        }
    }
    ++image_shown;
}
static HRESULT WINAPI needs_reset(IDirect3DDevice9 *dev) {
    assert(dev==DEVICE);
    return D3DERR_DEVICENOTRESET;
}
static void loading_picture(void) {
    IDirect3DDevice9Vtbl m={0};
    IDirect3DDevice9 mock={&m};
    DEVICE=&mock;
    COLOUR=(IDirect3DSurface9 *)host;
    GAME(void *,0x8dcce4)=host;
    m.TestCooperativeLevel=needs_reset;
    click_focused=1;
    assert(!redraw_load());
    returning_to_load=1;
    assert(!redraw_load());
    m.TestCooperativeLevel=healthy;
    GAME(void *,0x95eb28)=host;
    assert(!redraw_load());
    GAME(void *,0x95eb28)=NULL;
    GAME(DWORD,0x8dcd08)=1;
    assert(!redraw_load() && !image_loads);
    GAME(DWORD,0x8dcd08)=0;
    GAME(DWORD,0xeeb3cc)=100;
    for (image_case=0;image_case<6;image_case++) {
        if (image_case==5) GAME(DWORD,0xeeb3cc)=97;
        click_focused=1;
        assert(redraw_load()==(image_case!=1 && image_case!=4));
        assert(image_loads==image_frees && GAME(DWORD,0xeeb3cc)==(image_case==5 ? 97u : 100u));
    }
    returning_to_load=0;
    assert(!redraw_load() && image_loads==9 && image_shown==4);
    click_focused=0;
    GAME(DWORD,0xeeb3cc)=0;
    GAME(void *,0x8dcce4)=NULL;
    DEVICE=NULL;COLOUR=NULL;
    puts("PASS recovered loading image, exact bounds, lost focus, incomplete and custom assets");
}
static unsigned accepted_draws;
static HRESULT WINAPI cpu_indexed(IDirect3DDevice9 *dev,D3DPRIMITIVETYPE type,UINT first,
        UINT n,UINT count,const void *ix,D3DFORMAT format,const void *v,UINT stride) {
    assert(dev==DEVICE && type==D3DPT_TRIANGLELIST && !first && n==12 &&
        count==2 && ix && (format==D3DFMT_INDEX16 || format==D3DFMT_INDEX32) && v && stride==32);
    accepted_draws++;
    return S_OK;
}
static HRESULT WINAPI cpu_plain(IDirect3DDevice9 *dev,D3DPRIMITIVETYPE type,UINT count,
        const void *v,UINT stride) {
    assert(dev==DEVICE && type==D3DPT_TRIANGLELIST && count==2 && v && stride==32);
    accepted_draws++;
    return S_OK;
}
static void depth_edges(void) {
    IDirect3DSurface9Vtbl surface_methods={0};
    IDirect3DDevice9Vtbl methods={0};
    IDirect3DSurface9 surface={&surface_methods};
    IDirect3DDevice9 mock={&methods};
    methods.GetRenderState=raster_state;
    methods.TestCooperativeLevel=healthy;
    surface_methods.GetDesc=depth_desc;
    surface_methods.LockRect=depth_lock;
    surface_methods.UnlockRect=depth_unlock;
    DEVICE=&mock;
    geometry_ready=1;
    GAME(int,0xf440c8)=GAME(int,0xf440cc)=1;
    GAME(DWORD,0xf440c4)=D3DFMT_D16_LOCKABLE;
    GAME(IDirect3DSurface9 *,0xf440dc)=&surface;
    Ground candidate={&mock,GAME(DWORD,0xb42768),0,0,.125f,1,1,0};
    ground=candidate; pixel=0;
    assert(!sample_depth(0,0) && projection_depth==0);
    ground=candidate; pixel=65535;
    assert(!sample_depth(0,0) && projection_depth==0);
    ground=candidate; pixel=77;
    assert(sample_depth(0,0)==77 && projection_depth==77);
    /* The real sky quad has z=0. Pixel 77 is a tripwire for a
     * synchronous surface read, not the value of the clear. */
    GAME(int,0x8d686c)=GAME(int,0x8d6868)=0;
    TerrainVertex sky[]={{-4,-4,0,1.f/200000},{9,-4,0,1.f/200000},{-4,9,0,1.f/200000}};
    TerrainVertex rim[]={{-4,.1f,.1f,1},{4,.1f,.1f,1},{4,9,.1f,1}};
    ground=(Ground){0};
    coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,sky,32,0,0);
    assert(!sample_depth(0,0) && !projection_depth);
    assert(sample_depth(0,0)==77); /* No stale miss on a second request. */
    for (int i=0;i<2;i++) {
        coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,i?sky:rim,32,0,0);
        coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,i?rim:sky,32,0,0);
        assert(sample_depth(0,0)==77); /* Let the GPU resolve the horizon. */
    }
    sky[0].rhw=1.f;
    coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,sky,32,0,0);
    assert(sample_depth(0,0)==77);
    sky[0].rhw=sky[2].rhw;
    coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,sky,32,0,0);
    coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,sky,36,0,0);
    assert(sample_depth(0,0)==77);
    sky[1].x=4; sky[2].y=4;
    coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,sky,32,0,0);
    assert(sample_depth(0,0)==77); /* Diagonal tie. */
    /* Adjacent horizontal bands of the zero-depth background meet on
     * this pixel. Neither raster ownership can produce a target. */
    TerrainVertex top[]={{-8,0,0,1.f/200000},{8,0,0,1.f/200000},{8,-6,0,1.f/200000}};
    TerrainVertex bottom[]={{-8,0,0,1.f/200000},{-8,6,0,1.f/200000},{8,0,0,1.f/200000}};
    for (int i=0;i<2;i++) {
        TerrainVertex *first=i?top:bottom, *last=i?bottom:top;
        coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,first,32,0,0);
        coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,last,32,0,0);
        assert(!sample_depth(0,0) && !projection_depth);
        assert(sample_depth(0,0)==77);
        coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,first,32,0,0);
        coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,first,32,0,0);
        assert(sample_depth(0,0)==77); /* Two copies of the same side. */
        if (i) coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,rim,32,0,0);
        coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,first,32,0,0);
        coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,last,32,0,0);
        if (!i) coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,rim,32,0,0);
        assert(sample_depth(0,0)==77);
        coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,first,32,0,0);
        coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,last,32,0,0);
        coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,sky,36,0,0);
        assert(sample_depth(0,0)==77);
    }
    top[0].rhw=1.f;
    coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,top,32,0,0);
    coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,bottom,32,0,0);
    assert(sample_depth(0,0)==77); /* Unrelated geometry. */
    sky[1].x=3; sky[2].y=3;
    coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,sky,32,0,0);
    assert(sample_depth(0,0)==77); /* In the box but outside the triangle. */
    puts("PASS zero-depth sky, horizon, partial list, stale and edge cases");
    ground=candidate; fail_method=NULL;
    GAME(IDirect3DSurface9 *,0xf440dc)=NULL;
    assert(sample_depth(0,0)==8192);
    GAME(int,0x8d686c)=GAME(int,0x8d6868)=0;
    TerrainVertex pair[]={{-4,-4,.25f,1},{9,-4,.25f,1},{-4,9,.25f,1},
                          {-4,-4,.5f,1},{9,-4,.5f,1},{-4,9,.5f,1}};
    coverage(DEVICE,D3DPT_TRIANGLELIST,2,NULL,pair,32,0,0);
    assert(ground.depth==.5f && !ground.uncertain && state_reads==6);
    GAME(int,0x8d686c)=1;
    coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,pair,32,0,0);
    assert(ground.depth==.25f && ground.uncertain && state_reads==12);
    /* The new pixel also covered the earlier, nearer triangle. A partial
     * list must never unproject through it when depth is unreadable. */
    GAME(int,0xf440c8)=2;
    GAME(DWORD,0xf440c4)=D3DFMT_D16;
    assert(!sample_depth(1,0) && !projection_depth);
    coverage(DEVICE,D3DPT_TRIANGLELIST,2,NULL,pair,32,0,0);
    assert(sample_depth(1,0)==32768);
    coverage(DEVICE,D3DPT_TRIANGLELIST,2,NULL,pair,32,0,0);
    GAME(int,0x8d686c)=0;
    coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,pair,32,0,0);
    GAME(DWORD,0xf440c4)=D3DFMT_D16_LOCKABLE;
    GAME(IDirect3DSurface9 *,0xf440dc)=&surface;
    pixel=32768;
    assert(sample_depth(0,0)==32768 && projection_depth==32768);
    GAME(IDirect3DSurface9 *,0xf440dc)=NULL;
    /* A nearer draw was accepted but its raster state could not be
     * read. Never substitute the earlier, farther surface on plain D16. */
    const D3DRENDERSTATETYPE states[]={D3DRS_ZENABLE,D3DRS_ZWRITEENABLE,
        D3DRS_ZFUNC,D3DRS_CULLMODE,D3DRS_ALPHATESTENABLE,D3DRS_SCISSORTESTENABLE};
    for (unsigned i=0;i<sizeof(states)/sizeof(states[0]);i++) {
        GAME(DWORD,0xf440c4)=D3DFMT_D16;
        coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,pair,32,0,0);
        unreadable_state=states[i];
        coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,pair+3,32,0,0);
        unreadable_state=0;
        assert(!sample_depth(0,0) && !projection_depth);
        coverage(DEVICE,D3DPT_TRIANGLELIST,2,NULL,pair,32,0,0);
        assert(sample_depth(0,0)==32768);
    }
    GAME(DWORD,0xf440c4)=D3DFMT_D16_LOCKABLE;
    coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,pair,32,0,0);
    coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,pair+3,36,0,0);
    assert(!sample_depth(0,0) && !projection_depth);
    const WORD bad_index[]={0,1,3};
    coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,pair,32,0,0);
    coverage(DEVICE,D3DPT_TRIANGLELIST,1,bad_index,pair+3,32,0,3);
    assert(!sample_depth(0,0) && !projection_depth);
    puts("PASS incomplete raster state, vertex layout, indices and following frame");
    /* Compare the same draw with and without measurement, including
     * partial cursor coverage, failure and counter saturation. */
    methods.DrawIndexedPrimitiveUP=cpu_indexed;
    methods.DrawPrimitiveUP=cpu_plain;
    TerrainVertex vertices[12]={0};
    memcpy(vertices,pair,sizeof(pair));
    const WORD indices[]={0,1,2,3,4,5};
    const DWORD wide[]={3,4,5,0,1,2};
    for (int readable=0;readable<=1;readable++) {
        GAME(DWORD,0xf440c4)=readable ? D3DFMT_D16_LOCKABLE : D3DFMT_D16;
        GAME(IDirect3DSurface9 *,0xf440dc)=readable ? &surface : NULL;
        pixel=32768;
        OK(ground_indexed(DEVICE,D3DPT_TRIANGLELIST,0,12,2,wide,D3DFMT_INDEX32,vertices,32));
        coverage(DEVICE,D3DPT_TRIANGLELIST,1,NULL,pair,32,0,0);
        assert(ground.partial && ground.uncertain);
        assert(sample_depth(0,0)==(readable ? 32768u : 0u));
        assert(projection_depth==(readable ? 32768.f : 0.f));
    }
    GAME(IDirect3DSurface9 *,0xf440dc)=NULL;
    for (int cursor=0;cursor<=1;cursor++) for (int collect=0;collect<=1;collect++) {
        Ground start={DEVICE,GAME(DWORD,0xb42768),cursor,0,.125f,1,0,0,0};
        Ground baseline[2];
        DWORD queries[2]={0};
        for (int measure=0;measure<=1;measure++) {
            accepted_draws=state_reads=0;
            ground=start;
            submitted_vertices=submitted_calls=submitted_plain=0;
            sample_footprint=collect;
            submitted_area=0;
            OK((measure ? measured_indexed : ground_indexed)(DEVICE,D3DPT_TRIANGLELIST,
                         0,12,2,indices,D3DFMT_INDEX16,vertices,32));
            assert(submitted_vertices==12 && accepted_draws==1);
            assert(submitted_calls==(unsigned)measure && !submitted_plain);
            assert(submitted_area==(collect && measure ? 84.5f : 0.f));
            assert(ground.depth==.5f && ground.partial==cursor);
            if (!measure) {baseline[0]=ground; queries[0]=state_reads;}
            else assert(!memcmp(&ground,&baseline[0],sizeof(ground)) && state_reads==queries[0]);
            OK((measure ? measured_plain : ground_plain)(DEVICE,D3DPT_TRIANGLELIST,2,vertices,32));
            assert(submitted_plain==(unsigned)measure && accepted_draws==2);
            if (!measure) {baseline[1]=ground; queries[1]=state_reads;}
            else assert(!memcmp(&ground,&baseline[1],sizeof(ground)) && state_reads==queries[1]);
        }
    }
    submitted_calls=submitted_plain=65536;
    OK(measured_indexed(DEVICE,D3DPT_TRIANGLELIST,0,12,2,indices,D3DFMT_INDEX16,vertices,32));
    OK(measured_plain(DEVICE,D3DPT_TRIANGLELIST,2,vertices,32));
    assert(submitted_calls==65536 && submitted_plain==65536 && accepted_draws==4);
    submitted_vertices=submitted_calls=submitted_plain=0;
    submitted_area=0;
    fail_method="DrawIndexedPrimitiveUP";failed=0;
    assert(FAILED(measured_indexed(DEVICE,D3DPT_TRIANGLELIST,0,12,2,indices,D3DFMT_INDEX16,vertices,32)));
    fail_method="DrawPrimitiveUP";failed=0;
    assert(FAILED(measured_plain(DEVICE,D3DPT_TRIANGLELIST,2,vertices,32)));
    assert(ground.uncertain && !submitted_vertices && !submitted_calls && !submitted_plain &&
            submitted_area==0 && accepted_draws==4);
    fail_method=NULL;failed=sample_footprint=0;
    puts("PASS identical coverage, query count, partial flag, draw count, failed draws and bounded meters");
    ground=(Ground){0};
    DEVICE=NULL; geometry_ready=0;
    puts("PASS D16 clear, far guard, missing surface, changed pixel and draw-local states");
}
static void sky_clip(void) {
    assert(needs_expanded_draws(0x80ee,0xbeef,0));
    assert(needs_expanded_draws(0x15ad,0x0405,1));
    assert(!needs_expanded_draws(0x15ad,0x0405,0));
    assert(!needs_expanded_draws(0x15ad,0x0406,1));
    assert(!needs_expanded_draws(0x1002,0x13c0,1));
    assert(!needs_expanded_draws(0x10de,0x2c05,1));
    IDirect3DDevice9Vtbl methods={0};
    methods.SetSoftwareVertexProcessing=soft_set;
    methods.GetSoftwareVertexProcessing=soft_get;
    methods.DrawPrimitiveUP=soft_draw;
    IDirect3DDevice9 mock={&methods};
    DEVICE=&mock;
    geometry_ready=0;
    TerrainVertex v[3]={{2938880,-2629800,1,.01f},{1261,-837,.00046f,.0000046f},
                       {1265,373,.00037f,.0000037f}};
    const WORD index[]={2,0,1};
    methods.SetIndices=clear_indices;
    methods.DrawPrimitiveUP=flat_draw;
    assert(FAILED(expanded_draw(&mock,D3DPT_TRIANGLELIST,1,index,v,32,2)));
    assert(FAILED(expanded_draw(&mock,D3DPT_TRIANGLELIST,1,index,v,28,3)));
    assert(FAILED(expanded_draw(&mock,D3DPT_TRIANGLELIST,0xffffffff,index,v,32,3)));
    expand_indexed=1;
    OK(ground_indexed(&mock,D3DPT_TRIANGLELIST,0,3,1,index,D3DFMT_INDEX16,v,32));
    assert(flattened==1 && cleared==1 && submitted_vertices==3);
    submitted_vertices=expand_indexed=0;
    methods.DrawPrimitiveUP=soft_draw;
    assert(extreme_triangle(D3DPT_TRIANGLELIST,1,v,32));
    assert(!extreme_triangle(D3DPT_TRIANGLEFAN,1,v,32));
    assert(!extreme_triangle(D3DPT_TRIANGLELIST,2,v,32));
    assert(!extreme_triangle(D3DPT_TRIANGLELIST,1,v,28));
    assert(!extreme_triangle(D3DPT_TRIANGLELIST,1,NULL,32));
    OK(ground_plain(&mock,D3DPT_TRIANGLELIST,1,v,32));
    assert(!vp_seen && !vp_switches);
    clip_extreme_triangles=1;
    OK(ground_plain(&mock,D3DPT_TRIANGLELIST,1,v,32));
    assert(vp_seen && !vp_soft && vp_switches==2);
    vp_soft=1;
    OK(ground_plain(&mock,D3DPT_TRIANGLELIST,1,v,32));
    assert(vp_seen && vp_soft && vp_switches==2);
    vp_soft=0;vp_switches=0;vp_reject=1;
    OK(ground_plain(&mock,D3DPT_TRIANGLELIST,1,v,32));
    assert(!vp_seen && !vp_soft && vp_switches==1);
    vp_switches=0;vp_reject=2;
    OK(ground_plain(&mock,D3DPT_TRIANGLELIST,1,v,32));
    assert(vp_seen && !vp_soft && vp_switches==3);
    vp_switches=0;vp_reject=0;fail_method="DrawPrimitiveUP";failed=0;
    assert(FAILED(ground_plain(&mock,D3DPT_TRIANGLELIST,1,v,32)));
    assert(failed && !vp_soft && vp_switches==2 && vp_draws==5);
    failed=0;fail_method=NULL;
    v[0].x=0;v[0].y=-16384;
    OK(ground_plain(&mock,D3DPT_TRIANGLELIST,1,v,32));
    assert(!vp_seen && vp_switches==2 && vp_draws==6);
    v[2].y=-16385;
    assert(extreme_triangle(D3DPT_TRIANGLELIST,1,v,32));
    DEVICE=NULL;clip_extreme_triangles=0;
    puts("PASS extreme sky triangle, device gate, failed draw and vertex mode recovery");
}
static unsigned draws;
static int hover_box[9]={0x7846e4,12,17,30,16,0,1,0,1};
static void __thiscall mock_text(int *box,DWORD colour,int shadow) {
    assert(box==hover_box && shadow==-1 && colour==0x7800 && LOCKED);
    WORD *line=(WORD *)(BITS+PITCH*box[2]);
    /* Preserve background bits as the antialiased game font does. */
    line[box[1]]=(WORD)(colour | (line[box[1]] & 0x03e0));
}
static void mock_cursor(void) {
    draws++;
    if (!LOCKED) return;
    GAME(DWORD,0x8d67cc)^=1;
    WORD *row=(WORD *)(BITS+PITCH*4);
    row[0]=0x0123;row[1]=0x0345;row[4]=0x0ffe;row[63]=0xf800;
    if (GAME(int,0xb42970)) cursor_text(hover_box,NULL,0x7800,-1);
}
static void sprite(void) {
    int icon[24]={64,9,1,2,1};
    icon[14]=1;
    RECT r;
    assert(sprite_bounds(&r,0,0,icon,96,96) && r.left==0 && r.right==63 && r.bottom==7);
    assert(sprite_bounds(&r,95,95,icon,96,96) && r.right==96 && r.bottom==96);
    assert(!sprite_bounds(&r,-1,0,icon,96,96));
    icon[21]=1;
    assert(!sprite_bounds(&r,10,10,icon,96,96));
    icon[21]=0;icon[0]=65;
    assert(!sprite_bounds(&r,10,10,icon,96,96));
    puts("PASS clipped bounds, invalid cursor and blended sprite guard");
}
/* On drivers without scaled 565 conversion the fallback draws a texture.
 * The game may have left wrap addressing active on either axis. */
static void gpu_canvas_edges(IDirect3DDevice9 *dev) {
    IDirect3DSurface9 *original=COLOUR,*src=NULL,*dst=NULL;
    DWORD u,v,mode;
    OK(D(GetSamplerState,0,D3DSAMP_ADDRESSU,&u));
    OK(D(GetSamplerState,0,D3DSAMP_ADDRESSV,&v));
    OK(D(SetSamplerState,0,D3DSAMP_ADDRESSU,D3DTADDRESS_WRAP));
    OK(D(SetSamplerState,0,D3DSAMP_ADDRESSV,D3DTADDRESS_WRAP));
    OK(D(CreateRenderTarget,96,96,D3DFMT_R5G6B5,D3DMULTISAMPLE_NONE,0,TRUE,&src,NULL));
    OK(D(CreateRenderTarget,224,192,D3DFMT_X8R8G8B8,D3DMULTISAMPLE_NONE,0,TRUE,&dst,NULL));
    OK(D(ColorFill,src,NULL,0xff00ff00));
    RECT right={94,0,96,96},bottom={0,94,96,96};
    OK(D(ColorFill,src,&right,0xffff0000));
    OK(D(ColorFill,src,&bottom,0xff0000ff));
    OK(D(ColorFill,dst,NULL,0xffffffff));
    unsigned char prev[sizeof canvas];
    memcpy(prev,&canvas,sizeof canvas);
    COLOUR=src;
    canvas.active=canvas.draw_fallback=1;
    canvas.logical=(MenuSize){96,96};
    canvas.last=(MenuSize){224,192};
    canvas.image=(MenuBox){16,0,208,192};
    OK(present_copy(dev,src,NULL,dst,NULL,D3DTEXF_NONE));
    COLOUR=original;
    memcpy(&canvas,prev,sizeof canvas);
    OK(D(GetSamplerState,0,D3DSAMP_ADDRESSU,&mode)); assert(mode==D3DTADDRESS_WRAP);
    OK(D(GetSamplerState,0,D3DSAMP_ADDRESSV,&mode)); assert(mode==D3DTADDRESS_WRAP);
    OK(D(SetSamplerState,0,D3DSAMP_ADDRESSU,u));
    OK(D(SetSamplerState,0,D3DSAMP_ADDRESSV,v));
    D3DLOCKED_RECT lock;
    OK(IDirect3DSurface9_LockRect(dst,&lock,NULL,D3DLOCK_READONLY));
    static const DWORD cases[][3]={
        {15,96,0},{16,96,0x00ff00},{112,0,0x00ff00},{207,96,0xff0000},
        {112,191,0x0000ff},{208,96,0},{112,96,0x00ff00}
    };
    int mismatches=0;
    for (size_t i=0;i<sizeof cases/sizeof cases[0];i++) {
        unsigned x=cases[i][0],y=cases[i][1];
        DWORD rgb=((DWORD *)((BYTE *)lock.pBits+y*lock.Pitch))[x]&0xffffff;
        if (rgb!=cases[i][2]) {
            fprintf(stderr,"edge %u,%u actual %06lx expected %06lx\n",x,y,rgb,cases[i][2]);
            mismatches++;
        }
    }
    OK(IDirect3DSurface9_UnlockRect(dst));
    IDirect3DSurface9_Release(dst);
    IDirect3DSurface9_Release(src);
    if (mismatches) exit(3);
    puts("PASS scaled 565 fallback edges, black bars and sampler restoration");
}
static void gpu_flip(IDirect3DDevice9 *dev,IDirect3DSurface9 *source) {
    IDirect3DSurface9 *before=NULL,*dest=NULL,*after=NULL;
    D3DVIEWPORT9 old,checkvp;
    DWORD mode,verify;
    OK(D(GetRenderTarget,0,&before));
    OK(D(GetViewport,&old));
    OK(D(GetRenderState,D3DRS_CULLMODE,&mode));
    OK(D(CreateRenderTarget,96,96,D3DFMT_X8R8G8B8,D3DMULTISAMPLE_NONE,0,TRUE,&dest,NULL));
    OK(D(ColorFill,dest,NULL,0xff0000ff));
    fail_method="StretchRect";failed=0;
    RECT area={0,0,8,8};
    assert(present_copy(dev,source,&area,dest,NULL,D3DTEXF_NONE)==E_FAIL && failed);
    failed=0;lost=1;
    assert(present_copy(dev,source,NULL,dest,NULL,D3DTEXF_NONE)==E_FAIL && failed);
    failed=lost=0;
    OK(present_copy(dev,source,NULL,dest,NULL,D3DTEXF_NONE));
    assert(failed);
    fail_method=NULL;failed=0;
    OK(D(GetRenderTarget,0,&after));
    OK(D(GetViewport,&checkvp));
    OK(D(GetRenderState,D3DRS_CULLMODE,&verify));
    assert(mode==verify && !memcmp(&old,&checkvp,sizeof old) && before==after);
    IDirect3DSurface9_Release(before);
    IDirect3DSurface9_Release(after);
    D3DLOCKED_RECT lock;
    OK(IDirect3DSurface9_LockRect(dest,&lock,NULL,D3DLOCK_READONLY));
    for(int y=0;y<96;y++) for(int x=0;x<96;x++) {
        if(y==4 && (x==0 || x==1 || x==4)) continue;
        DWORD c=(y==4 && x==63)?0xff0000:0xff00;
        assert((((DWORD*)((BYTE*)lock.pBits+y*lock.Pitch))[x]&0xffffff)==c);
    }
    OK(IDirect3DSurface9_UnlockRect(dest));
    IDirect3DSurface9_Release(dest);
    puts("PASS failed 565 flip, output pixels, partial and lost skip, restored state");
}
static void __thiscall message_panel(void *panel,int layer) {
    assert(layer==4);
    if (panel) execution_bounds(panel);
}
static void __thiscall message_draw(BYTE *message,void *font,int *bottom) {
    assert(font==host && *(int *)(message+0x18)>0);
    *bottom-=*(int *)(message+0x18);
}
static void message_checks(void) {
    const BYTE original[]={0x7e,0x12,0x8b,0x4e,8,0x8d,0x44,0x24,0x1c,0x50,
                           0x8b,0x44,0x24,0x1c,0x8b,0x11,0x50,0xff,0x52,8};
    BYTE *site=host+0x40829b;
    for (unsigned i=0;i<sizeof original;i++) {
        memcpy(site,original,sizeof original);
        site[i]^=1;
        install_battle_messages((uintptr_t)site);
        site[i]^=1;
        assert(!memcmp(site,original,sizeof original));
    }
    install_battle_messages((uintptr_t)site);
    DWORD offset;
    memcpy(&offset,site+13,4);
    assert(site[12]==0xe8 && (uintptr_t)site+17+offset==(uintptr_t)battle_message);

    uintptr_t layers[]={0,(uintptr_t)message_panel};
    GAME(MessageDraw,0x7846dc)=message_draw;
    GAME(MessageDraw,0x784700)=message_draw;
    const DWORD keys[]={0x95e9bc,0x95e9b8,0x95e9b4};
    /* Synthetic bounds. Include a translated message whose final entry
     * would be dropped by the midline cutoff after lifting the stack. */
    const int cases[][7]={{2560,1440,1108,8,87,1126,31},
                          {1920,1080,827,6,65,841,23},
                          {800,600,440,3,34,452,16}};
    int old_width=WIDTH, old_height=HEIGHT;
    for (unsigned i=0;i<sizeof cases/sizeof *cases;i++) {
        const int *c=cases[i];
        WIDTH=c[0]; HEIGHT=c[1];
        int rim=c[3],size=c[4],natural=c[5],line=c[6],midline=HEIGHT/2;
        int button[8]={0x78ba10,0,rim,c[2]+rim,size,size,0,rim};
        int message[16]={0x7846d4};
        message[5]=WIDTH/3;
        for (int pass=0;pass<3;pass++) {
            battle_layers(pass==1?NULL:(BYTE *)button,layers);
            int y=natural;
            for (int j=0;j<3;j++) {
                int height=line*((pass==2 && i==2 && j<2)?(j?4:5):1);
                message[6]=height;
                message[15]=keys[j];
                int expected=(j==0 && pass!=1?c[2]-3:y)-height;
                battle_message((BYTE *)message,&y,host,midline);
                assert(y==expected);
            }
            assert(button[2]==rim && button[3]==c[2]+rim && button[7]==rim);
            message[15]=0x123456;
            y=midline;
            battle_message((BYTE *)message,&y,host,midline);
            assert(y==midline);
            y=natural;
            battle_message((BYTE *)message,&y,host,midline);
            assert(y==natural-line);
        }
        /* Different message type, a nonoverlapping widget and an
         * already clear row all keep the original coordinates. */
        message[15]=keys[0];
        message[0]=0x7846f8;
        int y=natural;
        battle_message((BYTE *)message,&y,host,midline);
        assert(y==natural-line);
        message[0]=0x7846d4;
        button[2]=WIDTH/2;
        battle_layers((BYTE *)button,layers);
        y=natural;
        battle_message((BYTE *)message,&y,host,midline);
        assert(y==natural-line);
        button[2]=rim;
        battle_layers((BYTE *)button,layers);
        y=c[2]-8;
        battle_message((BYTE *)message,&y,host,midline);
        assert(y==c[2]-8-line);
    }
    battle_layers(NULL,layers);
    WIDTH=old_width; HEIGHT=old_height;
    puts("PASS reinforcement wrapping, simulated button transitions and unrelated alerts");
}
static void __thiscall draw_label(BYTE *card) {
    assert(card && LOCKED && PITCH>=192 && BITS);
    WORD *p=(WORD *)(BITS+(*(int *)(card+12))*PITCH);
    assert(HEIGHT==16 && *(int *)(card+12)==10);
    assert(p[3]==0x07e0);
    p[3]=0x1234;
}
static void row_checks(void) {
    message_checks();
    BYTE cards[2*0x58]={0};
    for (int i=0;i<2;i++) {
        BYTE *p=cards+i*0x58;
        *(DWORD *)p=0x78b718;
        *(DWORD *)(p+0x28)=1;
        *(int *)(p+8)=i*150;
        *(int *)(p+12)=1200+i;
        *(int *)(p+16)=140;
        *(int *)(p+20)=135;
    }
    assert(card_rows(cards,2,2560,1440)>0);
    assert(!card_rows(cards,0,2560,1440) && !card_rows(cards,17,2560,1440));
    assert(!card_rows(cards,1,800,600));
    *(int *)(cards+8)=-1;
    assert(!card_rows(cards,2,2560,1440));
    *(int *)(cards+8)=0;
    *(DWORD *)(cards+0x58)=0;
    assert(!card_rows(cards,2,2560,1440));
}
static void texture_pools(IDirect3DDevice9 *dev) {
    D3DPRESENT_PARAMETERS pp={0};
    IDirect3DDevice9 *result=NULL;
    assert(!texture_site_ready && !extended_device);
    assert(!create_extended(0,D3DDEVTYPE_HAL,NULL,0,&pp,&result));
    assert(!result && !extended_device);
    for (unsigned i=0;i<3;i++) {
        extended_device=i ? dev : NULL;
        D3DPOOL pool=i==2 ? D3DPOOL_SYSTEMMEM : D3DPOOL_MANAGED;
        IDirect3DTexture9 *texture=NULL;
        OK(texture_create(dev,64,64,1,0,D3DFMT_A1R5G5B5,pool,&texture,NULL));
        D3DSURFACE_DESC desc;
        OK(IDirect3DTexture9_GetLevelDesc(texture,0,&desc));
        assert(desc.Pool==(i==1 ? D3DPOOL_DEFAULT : pool));
        assert(!!(desc.Usage&D3DUSAGE_DYNAMIC)==(i==1));
        D3DLOCKED_RECT lock;
        OK(IDirect3DTexture9_LockRect(texture,0,&lock,NULL,0));
        assert(lock.pBits && lock.Pitch>=128);
        memset(lock.pBits,0xff,128);
        OK(IDirect3DTexture9_UnlockRect(texture,0));
        IDirect3DTexture9_Release(texture);
    }
    extended_device=NULL;
    puts("PASS original, dynamic and system texture pools and missing hook fallback");
}
static unsigned original_tiles;
static HRESULT WINAPI original_tile(BYTE *dst,DWORD x,DWORD y,BYTE *src,RECT *r,DWORD flags) {
    assert(dst && src && !x && !y && r && flags==0x10);
    original_tiles++;
    return S_FALSE;
}
static void upload_tiles(IDirect3DDevice9 *dev) {
    BYTE src[8],dst[8],a[12]={0},b[12]={0};
    TileBlt *table=&GAME(TileBlt,0xf3cbb0);
    table[7]=original_tile;
    *(TileBlt **)src=*(TileBlt **)dst=table;
    *(BYTE **)(src+4)=a;
    *(BYTE **)(dst+4)=b;
    RECT area={0,0,256,256};
    IDirect3DTexture9 *from=NULL;
    OK(D(CreateTexture,256,256,1,0,D3DFMT_A1R5G5B5,D3DPOOL_SYSTEMMEM,&from,NULL));
    *(IDirect3DTexture9 **)(a+8)=from;
    D3DLOCKED_RECT lock;
    OK(IDirect3DTexture9_LockRect(from,0,&lock,NULL,0));
    for (unsigned y=0;y<256;y++) {
        WORD *row=(WORD *)((BYTE *)lock.pBits+y*lock.Pitch);
        for (unsigned x=0;x<256;x++) row[x]=(WORD)(y*256+x);
    }
    OK(IDirect3DTexture9_UnlockRect(from,0));
    original_tiles=0;
    for (unsigned i=0;i<4;i++) {
        IDirect3DTexture9 *to=NULL;
        OK(D(CreateTexture,256,256,1,D3DUSAGE_DYNAMIC,D3DFMT_A1R5G5B5,D3DPOOL_DEFAULT,&to,NULL));
        *(IDirect3DTexture9 **)(b+8)=to;
        if (!i) {
            assert(load_tile(dst,0,0,src,&area,0x10)==S_FALSE);
            extended_device=dev;
            area.right=255;
            assert(load_tile(dst,0,0,src,&area,0x10)==S_FALSE);
            area.right=256;
            *(IDirect3DTexture9 **)(b+8)=from;
            assert(load_tile(dst,0,0,src,&area,0x10)==S_FALSE);
            *(IDirect3DTexture9 **)(b+8)=to;
            fail_method="UpdateSurface"; failed=0;
            assert(load_tile(dst,0,0,src,&area,0x10)==S_FALSE && failed);
            fail_method=NULL; failed=0;
        }
        assert(load_tile(dst,0,0,src,&area,0x10)==S_OK);
        OK(IDirect3DTexture9_LockRect(to,0,&lock,NULL,0));
        for (unsigned y=0;y<256;y++) {
            const WORD *row=(const WORD *)((const BYTE *)lock.pBits+y*lock.Pitch);
            for (unsigned x=0;x<256;x++) assert(row[x]==(WORD)(y*256+x));
        }
        OK(IDirect3DTexture9_UnlockRect(to,0));
        assert(!IDirect3DTexture9_Release(to));
    }
    assert(original_tiles==4 && !IDirect3DTexture9_Release(from));
    extended_device=NULL;
    table[7]=NULL;
    puts("PASS four full 1555 tile copies, 262144 words, partial, wrong pool, legacy and transfer failure");
}
static void gpu_sprite(IDirect3DDevice9 *dev) {
    IDirect3DSurface9 *stage=NULL,*rt=NULL;
    OK(D(CreateOffscreenPlainSurface,96,96,D3DFMT_R5G6B5,D3DPOOL_SYSTEMMEM,&stage,NULL));
    OK(D(CreateRenderTarget,96,96,D3DFMT_R5G6B5,D3DMULTISAMPLE_NONE,0,TRUE,&rt,NULL));
    OK(D(ColorFill,rt,NULL,0xff00ff00));
    int icon[24]={64,9,5,1,1};
    icon[14]=1;
    GAME(int *,0xb42980)=icon;
    COLOUR=rt;GAME(IDirect3DSurface9 *,0xf44098)=stage;
    WIDTH=HEIGHT=GAME(int,0xf440a4)=GAME(int,0xf440a8)=96;
    draws=0;BITS=NULL;PITCH=0;
    LOCKED=1;
    assert(!clear_scene_colour());
    LOCKED=0;
    WIDTH--;
    assert(!clear_scene_colour());
    WIDTH++;
    fail_method="ColorFill";failed=0;
    assert(!clear_scene_colour() && failed);
    fail_method=NULL;failed=0;
    assert(clear_scene_colour() && !BITS && !PITCH && !LOCKED);
    D3DLOCKED_RECT cleared;
    OK(D(GetRenderTargetData,rt,stage));
    OK(IDirect3DSurface9_LockRect(stage,&cleared,NULL,D3DLOCK_READONLY));
    for(int y=0;y<96;y++) for(int x=0;x<96;x++)
        assert(!((WORD*)((BYTE*)cleared.pBits+cleared.Pitch*y))[x]);
    OK(IDirect3DSurface9_UnlockRect(stage));
    OK(D(ColorFill,rt,NULL,0xff00ff00));
    puts("PASS full recovery clear, untouched lock state, failed fill and size guards");
    GAME(DWORD,0x8d67cc)=0;
    paint_cursor();
    assert(draws==1 && !LOCKED && !BITS && !PITCH && GAME(DWORD,0x8d67cc)==1);
    D3DLOCKED_RECT lock;
    OK(IDirect3DSurface9_LockRect(rt,&lock,NULL,D3DLOCK_READONLY));
    for(int y=0;y<96;y++) for(int x=0;x<96;x++) {
        WORD c=0x07e0;
        if(y==4)c=x==0?0x0123:x==1?0x0345:x==4?0x0ffe:x==63?0xf800:c;
        assert(((WORD*)((BYTE*)lock.pBits+lock.Pitch*y))[x]==c);
    }
    OK(IDirect3DSurface9_UnlockRect(rt));
    gpu_flip(dev,rt);
    gpu_canvas_edges(dev);
    BYTE card[0x58]={0};
    *(int *)(card+12)=90;
    fail_method="StretchRect";failed=0;
    assert(!counters(dev,card,1,80,draw_label) && failed);
    fail_method=NULL;failed=0;
    if (counters(dev,card,1,80,draw_label)) {
        OK(IDirect3DSurface9_LockRect(rt,&lock,NULL,D3DLOCK_READONLY));
        assert(((WORD *)((BYTE *)lock.pBits+90*lock.Pitch))[3]==0x1234);
        assert(((WORD *)((BYTE *)lock.pBits+90*lock.Pitch))[4]==0x07e0);
        assert(((WORD *)((BYTE *)lock.pBits+4*lock.Pitch))[63]==0xf800);
        OK(IDirect3DSurface9_UnlockRect(rt));
        puts("PASS cropped unit bar, unchanged background, clipped rows, failed copy");
    }
    assert(!LOCKED && !BITS && !PITCH && HEIGHT==96 && *(int *)(card+12)==90);
    fail_method="UpdateSurface";failed=0;
    paint_cursor();
    assert(failed && draws==3 && !LOCKED && !BITS && !PITCH && GAME(DWORD,0x8d67cc)==1);
    fail_method=NULL;failed=0;
    tooltip_cost.width=WIDTH;tooltip_cost.height=HEIGHT;
    tooltip_cost.samples=tooltip_cost.wins=0;
    LARGE_INTEGER unused={0};
    for(int i=0;i<8;i++){tooltip_sample(100);tooltip_sample(i<5?30:90);}
    assert(!try_crop(&unused) && !unused.QuadPart);
    tooltip_cost.samples=tooltip_cost.wins=0;
    for(int i=0;i<8;i++){tooltip_sample(100);tooltip_sample(i<6?30:110);}
    assert(try_crop(&unused) && !unused.QuadPart);
    cursor_hook=1;GAME(int,0xb42970)=12;
    draws=0;
    OK(D(ColorFill,rt,NULL,0xff00ff00));
    paint_cursor();
    assert(draws==1 && !cursor_label && !LOCKED && !BITS && !PITCH);
    OK(IDirect3DSurface9_LockRect(rt,&lock,NULL,D3DLOCK_READONLY));
    for(int y=0;y<96;y++) for(int x=0;x<96;x++) {
        WORD c=0x07e0;
        if(y==4)c=x==0?0x0123:x==1?0x0345:x==4?0x0ffe:x==63?0xf800:c;
        if(y==17 && x==12)c=0x7be0;
        assert(((WORD*)((BYTE*)lock.pBits+lock.Pitch*y))[x]==c);
    }
    OK(IDirect3DSurface9_UnlockRect(rt));
    const char *faults[]={"CreateRenderTarget","StretchRect","UpdateSurface"};
    for(unsigned i=0;i<3;i++){
        /* Start with a successful calibration, then lose a capability. */
        tooltip_cost.samples=16;tooltip_cost.wins=8;
        draws=failed=0;fail_method=faults[i];
        DWORD before=GAME(DWORD,0x8d67cc);
        paint_cursor();
        assert(draws==2 && failed && !cursor_label && !BITS && !PITCH && !LOCKED);
        assert(GAME(DWORD,0x8d67cc)==before);
        fail_method=NULL;failed=0;
    }
    /* A transfer failure after calibration cannot leave the engine
     * drawing every subsequent tooltip twice at this resolution. */
    draws=0;paint_cursor();
    assert(draws==1 && !cursor_label && !LOCKED && !BITS && !PITCH);
    tooltip_cost.width++;
    assert(!try_crop(&unused) && tooltip_cost.samples==0 && tooltip_cost.wins==0);
    tooltip_cost.samples=16;tooltip_cost.wins=6;
    hover_box[3]=97;draws=0;paint_cursor();
    assert(draws==2 && !cursor_label && !LOCKED && !BITS && !PITCH);
    tooltip_cost.samples=16;tooltip_cost.wins=6;
    hover_box[3]=30;hover_box[6]=2;draws=0;paint_cursor();
    assert(draws==2 && !cursor_label && !LOCKED && !BITS && !PITCH);
    draws=0;paint_cursor();
    assert(draws==1 && !cursor_label && !LOCKED);
    hover_box[6]=1;GAME(int,0xb42970)=0;cursor_hook=0;
    puts("PASS cursor text, combined background, invalid layout and copy retry");
    GAME(int *,0xb42980)=NULL;
    COLOUR=NULL;GAME(IDirect3DSurface9 *,0xf44098)=NULL;
    IDirect3DSurface9_Release(stage);IDirect3DSurface9_Release(rt);
    puts("PASS actual 565 cursor upload, gaps, last bit, background, retry and release");
}
/* A successful or rejected capture handoff must present exactly once,
 * restore the previous target and rectangles, and leave no references. */
static IDirect3DSurface9 drawing,screen,*bound,*seen_target;
static D3DVIEWPORT9 vp;
static RECT clip;
static int refs,flips;
static ULONG WINAPI drop_buffer(IDirect3DSurface9 *s) {
    assert((s==&drawing || s==&screen) && refs>0);
    return --refs;
}
static HRESULT WINAPI get_buffer(IDirect3DDevice9 *dev,UINT chain,UINT index,
        D3DBACKBUFFER_TYPE type,IDirect3DSurface9 **s) {
    assert(dev==DEVICE && !chain && !index && type==D3DBACKBUFFER_TYPE_MONO);
    *s=&screen; ++refs; return D3D_OK;
}
static HRESULT WINAPI get_target(IDirect3DDevice9 *dev,DWORD i,IDirect3DSurface9 **s) {
    assert(dev==DEVICE && !i);
    *s=bound; ++refs; return D3D_OK;
}
static HRESULT WINAPI bind_target(IDirect3DDevice9 *dev,DWORD i,IDirect3DSurface9 *s) {
    assert(dev==DEVICE && !i);
    bound=s;
    memset(&vp,0,sizeof vp);
    memset(&clip,0,sizeof clip);
    return D3D_OK;
}
static HRESULT WINAPI viewport_read(IDirect3DDevice9 *dev,D3DVIEWPORT9 *v) {
    assert(dev==DEVICE);*v=vp;return D3D_OK;
}
static HRESULT WINAPI viewport_write(IDirect3DDevice9 *dev,const D3DVIEWPORT9 *v) {
    assert(dev==DEVICE);vp=*v;return D3D_OK;
}
static HRESULT WINAPI clip_read(IDirect3DDevice9 *dev,RECT *v) {
    assert(dev==DEVICE);*v=clip;return D3D_OK;
}
static HRESULT WINAPI clip_write(IDirect3DDevice9 *dev,const RECT *v) {
    assert(dev==DEVICE);clip=*v;return D3D_OK;
}
static HRESULT WINAPI flip_once(IDirect3DDevice9 *dev,const RECT *from,const RECT *to,
                                HWND w,const RGNDATA *dirty) {
    assert(dev==DEVICE && !from && !to && !w && !dirty);
    seen_target=bound;++flips;
    return lost?D3DERR_DEVICELOST:D3D_OK;
}
static void capture_checks(void) {
    IDirect3DDevice9Vtbl m={0};
    IDirect3DDevice9 mock={&m};
    IDirect3DSurface9Vtbl buf={0};
    buf.Release=drop_buffer;
    drawing.lpVtbl=screen.lpVtbl=&buf;
    m.GetBackBuffer=get_buffer;m.GetRenderTarget=get_target;m.SetRenderTarget=bind_target;
    m.GetViewport=viewport_read;m.SetViewport=viewport_write;
    m.GetScissorRect=clip_read;m.SetScissorRect=clip_write;
    m.Present=flip_once;DEVICE=&mock;
    const D3DVIEWPORT9 want={5,6,410,320,.2f,.7f};
    const RECT box={2,11,400,455};
    static const char *const fail[]={NULL,"GetRenderTarget","GetBackBuffer","GetViewport",
                                    "GetScissorRect","SetRenderTarget",NULL,NULL};
    for (int i=0;i<8;++i) {
        vp=want;clip=box;bound=i==6?&screen:&drawing;
        IDirect3DSurface9 *previous=bound;
        lost=i==7;flips=failed=0;fail_method=fail[i];
        assert(capture_present(DEVICE)==(lost?D3DERR_DEVICELOST:D3D_OK));
        assert(failed==!!fail[i] && flips==1 && !refs && bound==previous);
        assert(seen_target==(failed?&drawing:&screen));
        assert(!memcmp(&vp,&want,sizeof vp) && !memcmp(&clip,&box,sizeof clip));
    }
    DEVICE=NULL;lost=0;fail_method=NULL;
    puts("PASS Present handoff, state, reference counts, lost device and setup failures");
}

static int resets, releases, block_fail, fog, fog_writes;
static HRESULT WINAPI mock_fog(IDirect3DDevice9 *dev,D3DRENDERSTATETYPE state,DWORD value) {
    assert(dev==DEVICE && dev==extended_device && !lost && !display.defaults);
    assert(state==D3DRS_FOGENABLE && value==FALSE);
    ++fog_writes;
    fog=0;
    return D3D_OK;
}
static IDirect3DStateBlock9 reset_block;
static ULONG WINAPI release_defaults(IDirect3DStateBlock9 *s) {
    assert(s==&reset_block && releases<resets);
    ++releases;
    return 0;
}
static HRESULT WINAPI remembered(IDirect3DDevice9 *dev,D3DSTATEBLOCKTYPE type,
                                  IDirect3DStateBlock9 **block) {
    assert(DEVICE==dev && type==D3DSBT_ALL && !fog);
    if (block_fail) return E_OUTOFMEMORY;
    *block=&reset_block;
    return D3D_OK;
}
static HRESULT WINAPI driver_reset(IDirect3DDevice9 *dev,D3DPRESENT_PARAMETERS *p) {
    assert(dev==DEVICE && !queue.device && !display.defaults && !display.device);
    assert(!ground.seen && !ground.device && !projection_depth);
    ++resets;
    p->BackBufferCount=1; /* drivers can update this in/out argument */
    return lost?D3DERR_DEVICELOST:D3D_OK;
}
static void mock_hit(void) {
    GAME(int,0xb42944)=GAME(int,0x8d686c);
    GAME(int,0xb42948)=GAME(int,0x8d6868);
}
static UINT delivered,button[32];
static WPARAM keys[32];
static LPARAM coords[32];
static int interrupt_release,press_starts_formation;
static BYTE __cdecl mock_button(UINT m,WPARAM w,LPARAM p) {
    assert(delivered<32);
    button[delivered]=m;keys[delivered]=w;coords[delivered]=p;
    if (press_starts_formation && m==WM_LBUTTONDOWN) GAME(int,0xb428f0)=0;
    if (m==WM_LBUTTONUP) {
        if (interrupt_release==1) click_focused=0;
        if (interrupt_release==2) GAME(DWORD,0x95eb2c)=1;
    }
    delivered++;
    return 7;
}

static void click_tests(void) {
    const LPARAM p=MAKELPARAM(1550,480);
    const DWORD owner=42;
    int *x=&GAME(int,0x8d686c),*y=&GAME(int,0x8d6868);
    int *hx=&GAME(int,0xb42944),*hy=&GAME(int,0xb42948);
    GAME(DWORD,0xb42988)=owner;
    GAME(int,0xb428f0)=2;
    *x=1550;*y=480;*hx=1050;*hy=870;
    WIDTH=2560;HEIGHT=1440;
    click_focused=1;
    assert(battle_input(WM_LBUTTONDOWN,MK_LBUTTON,p)==7 && delivered==1);
    resume_click.owner=owner;
    assert(battle_input(WM_MOUSEMOVE,0,p)==7 && delivered==2);
    assert(battle_input(WM_LBUTTONDOWN,MK_LBUTTON|MK_SHIFT,p)==1 && delivered==2);
    assert(battle_input(WM_LBUTTONUP,MK_SHIFT,p)==1 && delivered==2);
    *hx=*x;*hy=*y;
    finish_resume();
    assert(!resume_click.owner && delivered==4);
    assert(button[2]==WM_LBUTTONDOWN && keys[2]==(MK_LBUTTON|MK_SHIFT) && coords[2]==p);
    assert(button[3]==WM_LBUTTONUP && keys[3]==MK_SHIFT && coords[3]==p);
    assert(battle_input(WM_LBUTTONDOWN,0,p)==7 && delivered==5);
    for (int fail=0;fail<4;fail++) {
        memset(&resume_click,0,sizeof resume_click);
        resume_click.owner=owner;
        assert(battle_input(WM_LBUTTONDOWN,1,p)==1);
        if (fail==0) ++*hx;
        if (fail==1) GAME(DWORD,0xb42988)=7;
        if (fail==2) GAME(DWORD,0xf44064)=1;
        if (fail==3) click_focused=0;
        finish_resume();
        assert(!resume_click.owner && delivered==5);
        click_focused=1;*hx=*x;
        GAME(DWORD,0xb42988)=owner;
        GAME(DWORD,0xf44064)=0;
    }
    memset(&resume_click,0,sizeof resume_click);
    resume_click.owner=owner;
    assert(battle_input(WM_LBUTTONDOWN,MK_LBUTTON,p)==1);
    forget_display();
    assert(!resume_click.owner && !resume_click.count);
    delivered=0;
    resume_click.owner=owner;
    assert(battle_input(WM_LBUTTONUP,0,0)==1 && battle_input(WM_RBUTTONUP,0,0)==1);
    assert(!delivered && !resume_click.count);
    resume_click.head=0xffffffffu; /* queue straddles the last slot and counter wrap */
    GAME(int,0xb428f0)=1;
    assert(battle_input(WM_RBUTTONUP,0,0)==7 && delivered==1);
    GAME(int,0xb428f0)=2;
    LPARAM old=MAKELPARAM(1050,870);
    assert(battle_input(WM_LBUTTONDOWN,1,old)==1);
    assert(battle_input(WM_LBUTTONUP,0,old)==1);
    assert(battle_input(WM_LBUTTONDOWN,1,p)==1);
    assert(battle_input(WM_LBUTTONUP,0,p)==1);
    assert(battle_input(WM_LBUTTONDBLCLK,1,p)==1);
    assert(battle_input(WM_LBUTTONUP,0,p)==1);
    begin_hit();
    assert(*hx==1050 && *hy==870);
    finish_resume();
    assert(delivered==3 && coords[1]==old && coords[2]==old && resume_click.count==4);
    assert(*x==1550 && *y==480);
    begin_hit();finish_resume();
    assert(delivered==7 && button[3]==WM_LBUTTONDOWN && button[5]==WM_LBUTTONDBLCLK);
    for (UINT i=3;i<7;i++) assert(coords[i]==p);
    /* Regression: a stationary restored frame finishes before the new press. */
    resume_click.owner=owner;
    *hx=1050;*hy=870;
    finish_resume();
    resume_click.last_owner=owner;
    resume_click.last_frame=GAME(DWORD,0xb42768)++;
    assert(battle_input(WM_LBUTTONDOWN,1,p)==1 && delivered==7);
    *x=1780;*y=500;
    begin_hit();
    assert(*hx==1550 && *hy==480);
    finish_resume();
    assert(*x==1780 && *y==500 && delivered==8 && coords[7]==p);
    assert(battle_input(WM_LBUTTONUP,0,MAKELPARAM(1780,500))==7);
    /* A fresh click, expired frame or different listener is not deferred. */
    assert(battle_input(WM_LBUTTONDOWN,1,p)==7);
    GAME(DWORD,0xb42768)++;
    assert(battle_input(WM_LBUTTONDOWN,1,old)==7);
    resume_click.last_frame=GAME(DWORD,0xb42768);
    resume_click.last_owner=17;
    assert(battle_input(WM_LBUTTONDOWN,1,old)==7 && delivered==12);
    memset(&resume_click,0,sizeof resume_click);
    delivered=0;
    resume_click.owner=owner;
    assert(battle_input(WM_RBUTTONDOWN,MK_RBUTTON,p)==1);
    GAME(DWORD,0x95eb2c)=1;
    finish_resume();
    assert(delivered==0 && !resume_click.count);
    GAME(DWORD,0x95eb2c)=0;
    /* Matching releases of actual held buttons must remain immediate. */
    GAME(int,0xb428f0)=0;
    resume_click.owner=owner;
    assert(battle_input(WM_LBUTTONUP,0,0)==7 && delivered==1);
    GAME(int,0xb428f0)=2;
    for (int i=0;i<5;i++) {
        assert(battle_input(WM_LBUTTONDOWN,1,p)==1);
        assert(battle_input(WM_LBUTTONUP,0,p)==1);
    }
    finish_resume();
    assert(delivered==11 && !resume_click.count);
    for (int i=1;i<11;i+=2) assert(button[i]==WM_LBUTTONDOWN && button[i+1]==WM_LBUTTONUP);
    delivered=0;
    resume_click.owner=owner;
    for (int i=0;i<10;i++) {
        assert(battle_input(WM_LBUTTONDOWN,1,p)==1);
        assert(battle_input(WM_LBUTTONUP,0,p)==1);
    }
    assert(resume_click.count==16);
    finish_resume();
    assert(delivered==16 && button[15]==WM_LBUTTONUP && !resume_click.owner);
    /* Do not deliver into a different button state after a nested event. */
    resume_click.owner=owner;
    assert(battle_input(WM_LBUTTONDOWN,1,p)==1);
    GAME(int,0xb428f0)=1;
    finish_resume();
    assert(delivered==16 && !resume_click.count);
    /* The first release can change focus or open a dialog while the
     * listener and projection pixel stay identical. Do not replay a
     * second click into the new context. */
    GAME(int,0xb428f0)=2;
    for (interrupt_release=1;interrupt_release<=2;interrupt_release++) {
        resume_click.owner=owner;
        delivered=0;
        for (int i=0;i<2;i++) {
            assert(battle_input(WM_LBUTTONDOWN,MK_LBUTTON,p)==1);
            assert(battle_input(WM_LBUTTONUP,0,p)==1);
        }
        begin_hit();finish_resume();
        assert(delivered==2 && button[1]==WM_LBUTTONUP);
        assert(!resume_click.count && !resume_click.owner);
        click_focused=1;
        GAME(DWORD,0x95eb2c)=0;
    }
    interrupt_release=0;
    /* An in-progress formation gets its endpoint from the last motion,
     * not the button release. The previous hover can be a full frame old. */
    const DWORD listener=0x20200,head=0x20300,node=0x20400,drag=0x20500,vt=0x20600;
    GAME(DWORD,listener)=0x78b438;
    GAME(DWORD,listener+8)=head;
    GAME(DWORD,head)=node;
    GAME(DWORD,node+8)=drag;
    GAME(DWORD,drag)=vt;
    GAME(DWORD,vt+16)=0x4cbcc0;
    GAME(DWORD,0xb42988)=listener;
    GAME(int,0xb428f0)=0;
    memset(&resume_click,0,sizeof resume_click);
    resume_click.last_owner=listener;
    resume_click.last_frame=GAME(DWORD,0xb42768);
    delivered=0;
    *x=*hx=392;*y=*hy=370;
    const LPARAM end=MAKELPARAM(522,370);
    assert(battle_input(WM_MOUSEMOVE,MK_LBUTTON,end)==1 && !delivered);
    begin_hit();
    assert(current_hit(end));
    finish_resume();
    assert(delivered==1 && button[0]==WM_MOUSEMOVE && coords[0]==end);
    assert(*x==392 && *y==370 && !resume_click.count);
    GAME(BYTE,0xb428ee)=1;
    assert(battle_input(WM_LBUTTONUP,0,end)==7 && delivered==2);
    /* Do not fill the click queue with a high polling-rate mouse. */
    for (unsigned i=0;i<40;i++)
        assert(battle_input(WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(400+i,370))==1);
    assert(resume_click.count==1 && delivered==2);
    assert(battle_input(WM_LBUTTONUP,0,end)==1 && delivered==2);
    begin_hit();finish_resume();
    assert(delivered==4 && button[2]==WM_MOUSEMOVE && coords[2]==end);
    assert(button[3]==WM_LBUTTONUP && coords[3]==end && !resume_click.count);
    assert(battle_input(WM_MOUSEMOVE,MK_LBUTTON,p)==1);
    GAME(DWORD,vt+16)=0x4c0150;
    begin_hit();finish_resume();
    assert(delivered==4 && !resume_click.count);
    assert(battle_input(WM_MOUSEMOVE,MK_LBUTTON,p)==7 && delivered==5);
    GAME(DWORD,vt+16)=0x4cbcc0;
    *hx=392;
    assert(battle_input(WM_MOUSEMOVE,MK_LBUTTON,p)==1);
    click_focused=0;
    finish_resume();
    assert(delivered==5 && !resume_click.count);
    click_focused=1;
    GAME(int,0xb428f0)=2;
    assert(battle_input(WM_MOUSEMOVE,0,p)==7 && delivered==6);
    GAME(int,0xb428f0)=0;
    assert(battle_input(WM_MOUSEMOVE,MK_RBUTTON,p)==7 && delivered==7);
    assert(battle_input(WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(-1,100))==7 && delivered==8);
    assert(battle_input(WM_MOUSEMOVE,MK_LBUTTON,old)==1 && delivered==8);
    assert(battle_input(WM_LBUTTONUP,MK_SHIFT,old)==1 && delivered==8);
    finish_resume(); /* no valid projection */
    assert(delivered==9 && button[8]==WM_LBUTTONUP && keys[8]==MK_SHIFT);
    assert(!resume_click.count && !resume_click.owner);
    GAME(BYTE,0xb428ee)=0;
    GAME(int,0xb428fc)=*hx=230;GAME(int,0xb42900)=*hy=372;
    const LPARAM start=MAKELPARAM(230,372);
    assert(battle_input(WM_LBUTTONUP,0,start)==7 && delivered==10);
    assert(battle_input(WM_LBUTTONUP,MK_SHIFT,end)==1 && delivered==10);
    assert(resume_click.count==2);
    begin_hit();finish_resume();
    assert(delivered==12 && button[10]==WM_MOUSEMOVE && button[11]==WM_LBUTTONUP);
    assert(keys[10]==(MK_SHIFT|MK_LBUTTON) && keys[11]==MK_SHIFT);
    assert(coords[10]==end && coords[11]==end && !resume_click.count);
    /* Both press and release arrived before projection at either point. */
    GAME(int,0xb428f0)=2;
    assert(battle_input(WM_LBUTTONDOWN,MK_LBUTTON,start)==1);
    assert(battle_input(WM_LBUTTONUP,0,end)==1);
    begin_hit();finish_resume();
    assert(delivered==13 && button[12]==WM_LBUTTONDOWN && current_hit(start));
    GAME(int,0xb428f0)=0;
    begin_hit();finish_resume();
    assert(delivered==15 && button[13]==WM_MOUSEMOVE && button[14]==WM_LBUTTONUP);
    assert(current_hit(end) && !resume_click.count);
    /* A rapid press and release entered before either hit. The press
     * installed a drag listener but the release pixel is unavailable.
     * Complete the last valid preview only for that same listener. */
    press_starts_formation=1;
    for (unsigned i=0;i<5;i++) {
        delivered=0;
        GAME(int,0xb428f0)=2;
        *hx=*x=392;*hy=*y=370;
        LPARAM release=i ? end : MAKELPARAM(-1,370);
        assert(battle_input(WM_LBUTTONDOWN,MK_LBUTTON,start)==1);
        assert(battle_input(WM_LBUTTONUP,MK_SHIFT,release)==1);
        begin_hit();finish_resume();
        assert(delivered==1 && button[0]==WM_LBUTTONDOWN && resume_click.count==1);
        if (!i) begin_hit(); /* Outside the client. No new projection. */
        if (i==2) GAME(DWORD,vt+16)=0x4c0150;
        if (i==3) click_focused=0;
        if (i==4) GAME(DWORD,0x95eb2c)=1;
        finish_resume();
        assert(delivered==(i<2 ? 2u : 1u));
        if (i<2) assert(button[1]==WM_LBUTTONUP && keys[1]==MK_SHIFT && coords[1]==release);
        assert(!resume_click.count && !resume_click.owner);
        GAME(DWORD,vt+16)=0x4cbcc0;
        click_focused=1;
        GAME(DWORD,0x95eb2c)=0;
    }
    press_starts_formation=0;
    puts("PASS deferred release without projection, changed handler, focus and dialog");
    GAME(int,0xb428fc)=GAME(int,0xb42900)=0;
    memset(&resume_click,0,sizeof resume_click);
    puts("PASS formation endpoint, coalescing, immediate release, handler change and focus");
    WIDTH=HEIGHT=0;
    *x=*y=*hx=*hy=0;
    GAME(DWORD,0xb42988)=GAME(int,0xb428f0)=0;
    puts("PASS stale and fresh clicks, rapid orders, drag, bounds, restore, owner change, focus and loss");
}

static int extended_calls,ordinary_calls;
static HRESULT WINAPI unavailable_ex(UINT sdk,IDirect3D9Ex **out) {
    assert(sdk==D3D_SDK_VERSION && out && !*out);
    extended_calls++;
    return D3DERR_NOTAVAILABLE;
}
static HRESULT WINAPI compatibility_create(IDirect3D9 *api,UINT adapter,D3DDEVTYPE type,
        HWND window,DWORD flags,D3DPRESENT_PARAMETERS *pp,IDirect3DDevice9 **out) {
    assert(api && !adapter && !window && !flags && pp && !*out);
    (void)type;
    ordinary_calls++;
    return D3DERR_INVALIDCALL;
}
static void factory_checks(void) {
    /* The CreateDevice function is in this executable, outside D3D9.
     * Only the loader knows the runtime hosting the optional factory. */
    IDirect3D9Vtbl table={0};
    IDirect3D9 api={&table};
    IDirect3DDevice9 *device=NULL;
    D3DPRESENT_PARAMETERS pp={0};
    table.CreateDevice=compatibility_create;
    for (int i=0;i<5;i++) {
        texture_site_ready=i!=0;
        extended_factory=i==1 ? NULL : unavailable_ex;
        pp.Windowed=i==2;
        D3DDEVTYPE type=i==3 ? D3DDEVTYPE_REF : D3DDEVTYPE_HAL;
        assert(create_display(&api,0,type,NULL,0,&pp,&device)==D3DERR_INVALIDCALL);
        assert(extended_calls==(i==4) && ordinary_calls==i+1);
        assert(!device && !extended_device);
    }
    extended_factory=NULL;
    texture_site_ready=0;
    puts("PASS compatibility wrapper, optional factory, unsupported paths and ordinary fallback");
}

static void mode_checks(void) {
    IDirect3DDevice9Vtbl m={0};
    IDirect3DDevice9 mock={&m};
    IDirect3DStateBlock9Vtbl b={0};
    D3DPRESENT_PARAMETERS p={0};
    DEVICE=&mock;
    m.Reset=driver_reset;
    m.SetRenderState=mock_fog;
    m.CreateStateBlock=remembered;
    b.Release=release_defaults;
    reset_block.lpVtbl=&b;
    p.SwapEffect=D3DSWAPEFFECT_DISCARD;
    p.BackBufferWidth=800;p.BackBufferHeight=600;
    p.BackBufferFormat=D3DFMT_X8R8G8B8;
    D3DPRESENT_PARAMETERS request=p;
    ground.seen=1;ground.device=DEVICE;projection_depth=3;
    assert(mode_reset(DEVICE,&p)==D3D_OK);
    assert(!same_mode(DEVICE,&p) && same_mode(DEVICE,&request));
    assert(!same_mode(NULL,&request) && !same_mode(DEVICE,NULL));
    for (size_t i=0;i<sizeof(p);i++) {
        p=request;
        ((BYTE *)&p)[i]^=1;
        assert(!same_mode(DEVICE,&p));
    }
    /* Same request without focus must still take the full reset path. */
    p=request;
    assert(mode_reset(DEVICE,&p)==D3D_OK && resets==2 && releases==1);
    assert(!fog_writes);
    /* A real Ex reset can retain battle fog on return to menus. */
    extended_device=DEVICE;
    fog=1;
    GAME(DWORD,0xf44064)=1;lost=1;p=request;
    assert(mode_reset(DEVICE,&p)==D3DERR_DEVICELOST && releases==2 && !display.defaults);
    assert(fog && !fog_writes);
    GAME(DWORD,0xf44064)=0;lost=0;p=request;block_fail=1;
    assert(mode_reset(DEVICE,&p)==D3D_OK && !same_mode(DEVICE,&request));
    assert(!fog && fog_writes==1);
    fog=1;
    block_fail=0;p=request;
    assert(returning_to_load==LOAD_IDLE);
    returning_to_load=LOAD_RETURN;
    assert(mode_reset(DEVICE,&p)==D3D_OK && same_mode(DEVICE,&request));
    assert(returning_to_load==LOAD_RESET);
    returning_to_load=LOAD_IDLE;
    assert(queue_reset(DEVICE,&p)==D3D_OK && !display.defaults && !display.device);
    assert(resets==6 && releases==3 && !fog && fog_writes==2);
    extended_device=NULL;
    DEVICE=NULL;
    puts("PASS identical mode, focus loss, changed settings, reset failure and teardown");
}

static void gpu(void) {
    HWND win=CreateWindowA("STATIC","D3D9 fixture",WS_POPUP,0,0,96,96,NULL,NULL,NULL,NULL);
    assert(win);
    IDirect3D9 *api=Direct3DCreate9(D3D_SDK_VERSION);
    assert(api);
    D3DADAPTER_IDENTIFIER9 id;
    OK(IDirect3D9_GetAdapterIdentifier(api,0,0,&id));
    printf("adapter %s %s %04lx:%04lx driver %08lx.%08lx\n",id.Description,id.Driver,
           id.VendorId,id.DeviceId,(DWORD)id.DriverVersion.HighPart,id.DriverVersion.LowPart);
    D3DCAPS9 caps;
    OK(IDirect3D9_GetDeviceCaps(api,0,D3DDEVTYPE_HAL,&caps));
    int intz=SUCCEEDED(IDirect3D9_CheckDeviceFormat(api,0,D3DDEVTYPE_HAL,D3DFMT_X8R8G8B8,
                            D3DUSAGE_DEPTHSTENCIL,D3DRTYPE_TEXTURE,INTZ));
    int r32=SUCCEEDED(IDirect3D9_CheckDeviceFormat(api,0,D3DDEVTYPE_HAL,D3DFMT_X8R8G8B8,
                            D3DUSAGE_RENDERTARGET,D3DRTYPE_SURFACE,D3DFMT_R32F));
    int d16=SUCCEEDED(IDirect3D9_CheckDeviceFormat(api,0,D3DDEVTYPE_HAL,D3DFMT_X8R8G8B8,
                            D3DUSAGE_DEPTHSTENCIL,D3DRTYPE_SURFACE,D3DFMT_D16_LOCKABLE));
    printf("PS=%08lx HWVP=%d INTZ=%d R32F=%d D16L=%d\n",caps.PixelShaderVersion,
           !!(caps.DevCaps&D3DDEVCAPS_HWTRANSFORMANDLIGHT),intz,r32,d16);
    IDirect3DDevice9 *dev=NULL;
    D3DPRESENT_PARAMETERS pp={0};
    pp.Windowed=1; pp.SwapEffect=D3DSWAPEFFECT_DISCARD;pp.hDeviceWindow=win;
    pp.BackBufferWidth=pp.BackBufferHeight=96;
    pp.BackBufferFormat=D3DFMT_X8R8G8B8;
    OK(IDirect3D9_CreateDevice(api,0,D3DDEVTYPE_HAL,win,D3DCREATE_SOFTWARE_VERTEXPROCESSING,&pp,&dev));
    DEVICE=dev; geometry_ready=shader_supported=1;
    GAME(int,0xf440c8)=GAME(int,0xf440cc)=96;
    GAME(int,0x8d686c)=GAME(int,0x8d6868)=5;
    texture_pools(dev);
    upload_tiles(dev);
    gpu_sprite(dev);
    Ground ref={dev,GAME(DWORD,0xb42768),5,5,.125f,1,0};
    GAME(DWORD,0xf440c4)=D3DFMT_D16;
    ground=ref;
    assert(sample_depth(5,5)==8192 && projection_depth==8192);
    assert(sample_depth(5,5)==0 && !projection_depth);
    ground=ref; lost=1;assert(!sample_depth(5,5) && !projection_depth);
    lost=0;assert(!sample_depth(5,5));
    ground=ref; assert(!sample_depth(-1,5));
    ground=ref; assert(!sample_depth(5,96));
    TerrainVertex sky[3]={{0,0,.0005f,.000005f},{20,0,.0005f,.000005f},{0,20,.0005f,.000005f}};
    coverage(dev,D3DPT_TRIANGLELIST,1,NULL,sky,sizeof(*sky),0,0);
    assert(ground.sky && !sample_depth(5,5) && !projection_depth);
    puts("PASS no INTZ, no stale orders, invalid cursor and injected device loss");
    GAME(DWORD,0xf440c4)=D3DFMT_D16_LOCKABLE;
    ground=ref; ground.uncertain=1;
    assert(sample_depth(5,5)==8192 && !sample_depth(5,5));
    if(d16) {
        IDirect3DSurface9 *z=NULL;
        OK(D(CreateDepthStencilSurface,96,96,D3DFMT_D16_LOCKABLE,D3DMULTISAMPLE_NONE,0,FALSE,&z,NULL));
        OK(D(SetDepthStencilSurface,z));
        GAME(IDirect3DSurface9 *,0xf440dc)=z;
        OK(D(Clear,0,NULL,D3DCLEAR_ZBUFFER,0,401.f/65535.f,0));
        ground=ref; ground.depth=400.6f/65536.f; ground.uncertain=1;
        assert(sample_depth(5,5)==401 && fabsf(projection_depth-400.6f)<.001f);
        ground=ref; ground.uncertain=1;
        assert(sample_depth(5,5)==401 && projection_depth==401);
        ground=ref; ground.uncertain=1; ground.sky=401;
        assert(!sample_depth(5,5) && !projection_depth);
        for (int edge=0;edge<=1;edge++) {
            OK(D(Clear,0,NULL,D3DCLEAR_ZBUFFER,0,(float)edge,0));
            ground=ref; ground.uncertain=1;
            assert(!sample_depth(5,5) && !projection_depth);
        }
        DWORD unused;
        assert(!read_d16(-1,0,&unused) && !read_d16(5,96,&unused));
        GAME(IDirect3DSurface9 *,0xf440dc)=NULL;
        OK(D(SetDepthStencilSurface,NULL));
        IDirect3DSurface9_Release(z);
        puts("PASS D16 shared edge fraction, occluder, sky and bounds");
    }
    GAME(DWORD,0xb4276c)=8;
    service_queue(dev,D3D_OK);
    assert(!queue.timer && !queue.ready);
    GAME(DWORD,0xb4276c)=2;
    service_queue(dev,D3D_OK);
    int supported=queue.ready;
    if (supported) {
        assert(queue.device==dev && queue.timer);
        service_queue(dev,D3D_OK);
        service_queue(dev,D3DERR_DEVICELOST);
        assert(!queue.timer && !queue.ready && !queue.device);
        fail_method="CreateQuery"; failed=0;
        service_queue(dev,D3D_OK);
        assert(failed && !queue.timer && queue.disabled);
        fail_method=NULL;failed=0;
        puts("PASS event release on loss and allocation failure");
    }
    close_queue();
    for(int iter=0;iter<4;iter++) {
        if (!intz || !r32 || caps.PixelShaderVersion<D3DPS_VERSION(2,0)) {
            pp.BackBufferWidth+=16;
            service_queue(dev,D3D_OK);
            if (iter%2) { OK(queue_reset(dev,&pp)); }
            else { OK(mode_reset(dev,&pp)); }
            assert(!queue.timer && !queue.ready && !queue.device);
            gpu_sprite(dev);
            ground=ref;
            assert(sample_depth(5,5)==8192 && !sample_depth(5,5));
            printf("PASS geometry without optional sampler, Reset %d\n",iter+1);
            continue;
        }
        IDirect3DTexture9 *tex=NULL;
        IDirect3DSurface9 *surface=NULL,*rt=NULL;
        OK(D(CreateTexture,96,96,1,D3DUSAGE_DEPTHSTENCIL,INTZ,D3DPOOL_DEFAULT,&tex,NULL));
        OK(IDirect3DTexture9_GetSurfaceLevel(tex,0,&surface));
        OK(D(SetDepthStencilSurface,surface));
        OK(D(GetRenderTarget,0,&rt));
        GAME(DWORD,0xf440c4)=INTZ;
        GAME(IDirect3DTexture9 *,0xf440d8)=tex;
        OK(D(Clear,0,NULL,D3DCLEAR_ZBUFFER,0,.375f,0));
        D3DVIEWPORT9 vp={1,2,84,89,0,1};
        OK(D(SetViewport,&vp));
        OK(D(SetRenderState,D3DRS_FOGENABLE,TRUE));
        OK(D(SetRenderState,D3DRS_ALPHABLENDENABLE,TRUE));
        OK(D(SetRenderState,D3DRS_CULLMODE,D3DCULL_CW));
        OK(D(SetFVF,D3DFVF_XYZ|D3DFVF_DIFFUSE));
        OK(D(SetSamplerState,0,D3DSAMP_MINFILTER,D3DTEXF_LINEAR));
        /* An inherited point or wireframe mode leaves the one-pixel
         * target unwritten. The sample must cover the pixel regardless
         * of that caller state, and restore the state afterwards. */
        for (DWORD mode=D3DFILL_POINT;mode<=D3DFILL_SOLID;mode++) {
            DWORD restored_mode;
            OK(D(SetRenderState,D3DRS_FILLMODE,mode));
            ground=ref;
            ground.partial=ground.uncertain=1;
            DWORD sampled=sample_depth(5,5);
            printf("INTZ fill %lu sample %lu\n",mode,sampled);
            assert(sampled==24576 && fabsf(projection_depth-24576.f)<.02f);
            OK(D(GetRenderState,D3DRS_FILLMODE,&restored_mode));
            assert(restored_mode==mode);
        }
        const char *fault[]={NULL,"GetViewport","GetRenderTarget","GetDepthStencilSurface",
          "CreateRenderTarget","CreatePixelShader","CreateStateBlock","SetDepthStencilSurface",
          "SetRenderTarget","SetViewport","SetVertexShader","SetFVF","SetPixelShader","SetTexture",
          "SetSamplerState","SetRenderState","DrawPrimitiveUP",NULL};
        for(unsigned i=0;i<sizeof(fault)/sizeof(*fault);i++) {
            fail_method=fault[i];failed=0;
            ground=ref;ground.uncertain=1;
            DWORD z=sample_depth(5,5);
            if(fail_method) {
                assert(failed && z==8192 && projection_depth==8192);
                failed=0;
                assert(!sample_depth(5,5) && !projection_depth);
            } else {
                assert(z==24576 && fabsf(projection_depth-24576)<.02f);
            }
            fail_method=NULL;
            IDirect3DSurface9 *back=NULL;
            D3DVIEWPORT9 now;DWORD v;
            OK(D(GetRenderTarget,0,&back));assert(back==rt);IDirect3DSurface9_Release(back);
            OK(D(GetDepthStencilSurface,&back));assert(back==surface);IDirect3DSurface9_Release(back);
            OK(D(GetViewport,&now));assert(!memcmp(&vp,&now,sizeof(now)));
            OK(D(GetRenderState,D3DRS_FOGENABLE,&v));assert(v==TRUE);
            OK(D(GetRenderState,D3DRS_ALPHABLENDENABLE,&v));assert(v==TRUE);
            OK(D(GetRenderState,D3DRS_CULLMODE,&v));assert(v==D3DCULL_CW);
            OK(D(GetFVF,&v));assert(v==(D3DFVF_XYZ|D3DFVF_DIFFUSE));
            OK(D(GetSamplerState,0,D3DSAMP_MINFILTER,&v));assert(v==D3DTEXF_LINEAR);
        }
        OK(D(SetDepthStencilSurface,NULL));
        GAME(IDirect3DTexture9 *,0xf440d8)=NULL;
        IDirect3DSurface9_Release(surface);IDirect3DSurface9_Release(rt);
        IDirect3DTexture9_Release(tex);
        pp.BackBufferWidth+=16;
        service_queue(dev,D3D_OK);
        if (iter%2) { OK(queue_reset(dev,&pp)); }
        else { OK(mode_reset(dev,&pp)); }
        assert(!queue.timer && !queue.ready && !queue.device);
        printf("PASS INTZ/R32F, 16 failed stages, restoration, recovery, Reset %d\n",iter+1);
    }
    assert(IDirect3DDevice9_Release(dev)==0);
    IDirect3D9_Release(api);
    DestroyWindow(win);
}
static unsigned frees;
static HANDLE next_clip;
static HANDLE __cdecl mock_open(const char *name,DWORD flags) {
    assert(name && flags==0x08000000);
    return next_clip;
}
static void __cdecl mock_free(BYTE *object) { assert(object); ++frees; }
static intptr_t __cdecl mock_find(const char *name,void *data) {
    return (intptr_t)FindFirstFileA(name,(WIN32_FIND_DATAA *)data);
}
static int __cdecl mock_find_close(intptr_t h) {
    assert(FindClose((HANDLE)h));
    return 0;
}
static int live_handle(HANDLE file) {
    DWORD flags;
    return GetHandleInformation(file,&flags)!=0;
}
static int tutorial_x,tutorial_y,tutorial_dir,tutorial_calls;
static void __thiscall mock_tutorial_position(void *object,int x,int y,int direction) {
    assert((uintptr_t)object==0x21000);
    tutorial_x=x; tutorial_y=y; tutorial_dir=direction;
    ++tutorial_calls;
}
static void check_pointer(unsigned step,int px,int py,int dir) {
    GAME(unsigned,0xb9e228)=step;
    tutorial_calls=0;
    tutorial_update((void *)0x21000);
    if (dir==-2) assert(!tutorial_calls);
    else assert(tutorial_calls==1 && tutorial_x==px && tutorial_y==py && tutorial_dir==dir);
}
static void campaign_pointer_tests(void) {
    /* 616130 accepts both boundary pixels. The keyboard diagram must
     * never go dark while that condition is still false. */
    for (int sign=-1;sign<=1;sign+=2) {
        assert(tutorial_axis(sign*75,75)==0);
        assert(tutorial_axis(sign*76,75)==sign*76);
        assert(tutorial_axis(sign*90,90)==0);
        assert(tutorial_axis(sign*91,90)==sign*91);
        assert(tutorial_axis(sign*250,90)==sign*250);
    }
    GAME(BYTE,0x6175a4)=0xe8;
    GAME(DWORD,0x6175a5)=0x54fdb0u-(uintptr_t)&GAME(BYTE,0x6175a9);

    GAME(uintptr_t,0x790678)=0x6170b1;
    install_tutorial_pointer();
    assert(GAME(uintptr_t,0x790678)==0x6170b1);
    assert((uintptr_t)&GAME(BYTE,0x6175a9)+GAME(DWORD,0x6175a5)==(uintptr_t)tutorial_scroll);
    GAME(uintptr_t,0x790678)=0x6170b0;
    install_tutorial_pointer();
    assert(GAME(uintptr_t,0x790678)==(uintptr_t)tutorial_draw);
    GAME(uintptr_t,0x790678)=0;
    GAME(uintptr_t,0xb9e218)=0x21000;
    GAME(uintptr_t,0xb9e260)=0x20000;
    GAME(uintptr_t,0x20004)=0x24000;
    GAME(uintptr_t,0x20008)=0x24000+123*4;
    GAME(uintptr_t,0x24000+75*4)=0x20400;
    GAME(uintptr_t,0x20404)=0x20500;
    GAME(uintptr_t,0x20408)=0x20504;
    GAME(uintptr_t,0x20500)=0x20510;
    GAME(uintptr_t,0x20510)=0x616130;
    GAME(unsigned,0x20514)=5;
    GAME(uintptr_t,0xbe6674)=0x50000;
    assert(tutorial_scroll_target(0x20000,75)==0x56400);
    assert(!tutorial_scroll_target(0x20000,123));
    assert(!tutorial_scroll_target(0,75));
    GAME(uintptr_t,0x20510)=0x615c50;
    assert(!tutorial_scroll_target(0x20000,75));
    GAME(uintptr_t,0x20510)=0x616130;
    GAME(uintptr_t,0x20408)=0x20508;
    assert(!tutorial_scroll_target(0x20000,75));
    GAME(uintptr_t,0xbe6674)=0;
    GAME(uintptr_t,0x21000)=0x790664;
    GAME(TutorialPosition,0x790688)=mock_tutorial_position;
    GAME(uintptr_t,0xbe663c)=0x22000;
    GAME(uintptr_t,0x22000)=0x790094;
    GAME(uintptr_t,0x22068)=0x22100;
    GAME(uintptr_t,0x22100)=0x78fcc8;
    GAME(uintptr_t,0xbe666c)=0x23000;
    GAME(uintptr_t,0x23000)=0x790818;
    GAME(unsigned,0x23064)=3;
    GAME(uintptr_t,0x23068)=0x23100;
    const int modes[][2]={{800,600},{1920,1080},{2560,1440},{1024,768},{800,600}};
    for (unsigned n=0;n<sizeof modes/sizeof modes[0];++n) {
        int dx=(modes[n][0]-800)/2,dy=modes[n][1]-600;
        GAME(int,0x8d01c0)=modes[n][1]/2;
        GAME(TutorialBox,0x22104)=(TutorialBox){357+dx,19+dy,26,30};
        int point=31+dy+(31+dy>modes[n][1]/2 ? 3 : -2);
        check_pointer(33,366+dx,point,-1);
        check_pointer(86,366+dx,point,-1);
        check_pointer(102,366+dx,point,-1);
        GAME(TutorialBox,0x2316c)=(TutorialBox){265+dx,548+dy/2,282,19};
        GAME(TutorialBox,0x231d4)=(TutorialBox){265+dx,571+dy/2,282,19};
        check_pointer(44,540+dx,583+dy/2,2);
        check_pointer(116,540+dx,560+dy/2,2);
    }
    GAME(TutorialBox,0x231d4)=(TutorialBox){265,510,282,27};
    check_pointer(44,540,526,2);
    GAME(TutorialBox,0x22104)=(TutorialBox){840,470,30,36};
    check_pointer(33,855,488,-1);
    GAME(unsigned,0x23064)=2;
    check_pointer(44,0,0,-2);
    check_pointer(31,0,0,-2);
    check_pointer(29,0,0,-2);
    GAME(uintptr_t,0x20008)-=4;
    check_pointer(33,0,0,-2);
    GAME(uintptr_t,0x20008)+=4;
    GAME(uintptr_t,0x22068)=0;
    check_pointer(33,0,0,-2);
    GAME(uintptr_t,0x24000+80*4)=0x20600;
    GAME(uintptr_t,0x20624)=0x20700;
    GAME(uintptr_t,0x20628)=0x20710;
    GAME(uintptr_t,0x2070c)=0x20800;
    GAME(uintptr_t,0x20800)=0x615880;
    GAME(unsigned,0x20804)=1;
    GAME(uintptr_t,0x20808)=0x21000;
    GAME(uintptr_t,0xbe6674)=0x21000;
    GAME(uintptr_t,0x21000)=0x7900fc;
    GAME(int,0x21050)=6;
    assert(tutorial_region(0x20000)==0x21000);
    GAME(uintptr_t,0x20808)++;
    assert(!tutorial_region(0x20000));
    GAME(uintptr_t,0xbe6674)=0;
    /* Both of the original event markers may precede their own panel. */
    check_pointer(46,0,0,-2);
    GAME(uintptr_t,0xbe6654)=0x25000;
    GAME(uintptr_t,0x25000)=0x78fb74;
    GAME(BYTE,0x25020)=1;
    GAME(uintptr_t,0x250d4)=0x25100;
    GAME(uintptr_t,0x250d8)=0x25104;
    GAME(uintptr_t,0x25100)=0x25200;
    GAME(TutorialBox,0x25200)=(TutorialBox){921,672,40,41};
    GAME(BYTE,0x25218)=1;
    GAME(uintptr_t,0x25220)=0x608b00;
    GAME(uintptr_t,0x25224)=0x25000;
    check_pointer(46,941,692,-1);
    check_pointer(69,941,692,-1);
    check_pointer(94,941,692,-1);
    GAME(uintptr_t,0x250d8)=0x25108;
    check_pointer(46,0,0,-2);
    GAME(uintptr_t,0x250d8)=0x25104;
    GAME(uintptr_t,0xbe6654)=0;
    GAME(uintptr_t,0xbe6658)=0x25000;
    check_pointer(68,941,692,-1);
    check_pointer(69,0,0,-2);
    GAME(BYTE,0x25218)=0;
    check_pointer(68,0,0,-2);
    GAME(uintptr_t,0xb9e218)=0;
    GAME(uintptr_t,0xbe6658)=GAME(uintptr_t,0xbe666c)=GAME(uintptr_t,0xbe663c)=0;
    GAME(uintptr_t,0xb9e260)=GAME(unsigned,0xb9e228)=GAME(int,0x8d01c0)=0;
    GAME(TutorialPosition,0x790688)=NULL;
    memset(host+0x20000,0,0x5300);
    puts("PASS campaign tutorial live close, deployment choices and event seals");
}
static void campaign_log_tests(void) {
    HANDLE other=CreateEventA(NULL,FALSE,FALSE,NULL);
    assert(other);
    GAME(HANDLE,0xb9e210)=INVALID_HANDLE_VALUE;
    assert(!close_campaign_log());
    assert(!GAME(HANDLE,0xb9e210));
    for (int i=0;i<8;i++) {
        HANDLE file=CreateFileA("NUL",GENERIC_WRITE,FILE_SHARE_WRITE,NULL,
                                OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
        assert(file!=INVALID_HANDLE_VALUE);
        GAME(HANDLE,0xb9e210)=file;
        assert(close_campaign_log() && !live_handle(file));
        assert(!GAME(HANDLE,0xb9e210));
        HANDLE worker=CreateEventA(NULL,FALSE,FALSE,NULL);
        assert(worker);
        assert(!close_campaign_log() && !close_campaign_log());
        assert(SetEvent(worker) && WaitForSingleObject(worker,0)==WAIT_OBJECT_0);
        assert(CloseHandle(worker) && live_handle(other));
    }
    assert(CloseHandle(other));
    puts("PASS campaign log ownership on failed open, battle return and next campaign");
}
/* Emulate the x87 point calculation, including its single precision
 * stores. Compare visits in order across all 2^24 iterations for the
 * two real off-map requests. No game file or replay is required. */
static WORD route_axis(DWORD start,float increment,unsigned index) {
    volatile float delta=(float)index*increment;
    int value;
    __asm__("fistpl %0" : "=m"(value) : "t"(delta) : "st");
    return (WORD)((start+(DWORD)value)>>7);
}

static unsigned trace_route(int x,int z,int tx,int tz,unsigned side,int skip,unsigned *visits) {
    float dx=(float)(int)((DWORD)tx-(DWORD)x)*0x1p-24f;
    float dz=(float)(int)((DWORD)tz-(DWORD)z)*0x1p-24f;
    RouteSample p={(WORD)(x>>7),(WORD)(z>>7),1};
    unsigned steps=0,n=0;
    while (p.index<16777215u) {
        WORD a=route_axis(x,dx,p.index),b=route_axis(z,dz,p.index);
        ++steps;
        if (a!=p.x || b!=p.z) {
            p.x=a; p.z=b;
            if (a<side && b<side) {
                assert(n<300000);
                if (skip) assert(visits[n]==p.index);
                else visits[n]=p.index;
                ++n;
            }
            if (skip) p.index+=outside_samples(&p,side);
        }
        ++p.index;
    }
    if (skip) assert(steps<300000);
    return n;
}

static void route_tests(void) {
    static unsigned visits[300000];
    static const int requests[][4]={
        {12412,48010,-2147482621,2147482619},
        {12312,48110,-2147482521,2147482519},
        {160,240,2147483000,-2147483000},
        {24000,24000,2147483647,2147483000},
        {41000,-1400,-2147483000,-2147483500}
    };
    for (unsigned i=0;i<sizeof requests/sizeof *requests;i++) {
        const int *r=requests[i];
        unsigned side=i<2 ? 400 : 497;
        unsigned n=trace_route(r[0],r[1],r[2],r[3],side,0,visits);
        assert(n==trace_route(r[0],r[1],r[2],r[3],side,1,visits));
        assert(n>0);
    }
    for (unsigned i=0;i<65536;i++) {
        RouteSample p={(WORD)i,0,100};
        unsigned n=outside_samples(&p,400);
        if (i<400) assert(!n);
        else assert(2*n<=i-400 && 2*n<=65535-i);
    }
    puts("PASS wrapped boundary routes preserve all in-map sample indices");
}


static void sky_clip_tests(void) {
    TerrainVertex v[3]={{-3036900,720,0,.01f,0xffffff,0x52000000,.18f,.5f},
                        {999,720,0,.00000362f,0xffffff,0x52000000,1,.5f},
                        {999,-207,0,.00000362f,0xffffff,0x52000000,1,0}};
    TerrainVertex a[7],b[7],t;
    int n=clip_sky(v,a,2560,1440);
    assert(n>=3 && n<=7);
    t=v[0]; v[0]=v[1]; v[1]=t;
    v[2].y=1653; v[2].v=1;
    int m=clip_sky(v,b,2560,1440);
    assert(m>=3 && m<=7);
    int shared=0;
    for (int i=0;i<n;i++) {
        assert(a[i].x>=-1 && a[i].x<=2560 && a[i].y>=-1 && a[i].y<=720);
        if (a[i].y!=720) continue;
        for (int j=0;j<m;j++) {
            if (a[i].x!=b[j].x || b[j].y!=720) continue;
            assert(!memcmp(&a[i],&b[j],sizeof(*a)));
            assert(a[i].rhw>0 && a[i].v==.5f);
            if (a[i].x==-1) assert(a[i].u>.59f && a[i].u<.63f);
            ++shared;
        }
    }
    assert(shared==2);
    v[0].z=.01f;
    assert(clip_sky(v,a,2560,1440)<0);
    v[0].z=0;v[1].specular=1;
    assert(clip_sky(v,a,2560,1440)<0);
    v[1].specular=v[0].specular;v[2].rhw=0;
    assert(clip_sky(v,a,2560,1440)<0);
    puts("PASS extreme sky vertices preserve paired edges and perspective UVs");
}


static void menu_tests(void) {
    sky_clip_tests();
    route_tests();
    campaign_log_tests();
    campaign_pointer_tests();
    BYTE objects[3][8]={{0}};
    HANDLE files[3];
    for (unsigned i=0;i<3;i++) {
        files[i]=CreateEventA(NULL,FALSE,FALSE,NULL);
        assert(files[i]);
        GAME(unsigned,0xe7d208)=i;
        if (i<2) GAME(BYTE *,0xe7d200+4*i)=objects[i];
        next_clip=files[i];
        *(HANDLE *)(objects[i]+4)=open_clip("mock",0x08000000);
    }
    free_clip(objects[2]);
    assert(live_handle(files[2]));
    free_clip(objects[0]);
    assert(!live_handle(files[0]) && live_handle(files[1]));
    *(HANDLE *)(objects[1]+4)=files[2];
    free_clip(objects[1]);
    assert(live_handle(files[1]) && live_handle(files[2]));
    *(HANDLE *)(objects[1]+4)=files[1];
    free_clip(objects[1]);
    assert(live_handle(files[1]) && !clips[1].object);
    GAME(unsigned,0xe7d208)=1;
    next_clip=INVALID_HANDLE_VALUE;
    *(HANDLE *)(objects[1]+4)=open_clip("missing",0x08000000);
    free_clip(objects[1]);
    next_clip=files[1];
    *(HANDLE *)(objects[1]+4)=open_clip("retry",0x08000000);
    free_clip(objects[1]);
    assert(!live_handle(files[1]) && live_handle(files[2]) && frees==6);
    CloseHandle(files[2]);
    WIN32_FIND_DATAA found;
    char path[MAX_PATH];
    DWORD n=GetModuleFileNameA(NULL,path,sizeof(path));
    assert(n && n<sizeof(path));
    HANDLE active=FindFirstFileA(path,&found);
    assert(active!=INVALID_HANDLE_VALUE);
    DWORD before,after;
    assert(GetProcessHandleCount(GetCurrentProcess(),&before));
    for (unsigned i=0;i<100;i++) {
        assert(check_game_file(path,&found)!=-1 && found.nFileSizeLow);
        assert(check_menu_file(path,&found)!=INVALID_HANDLE_VALUE && found.nFileSizeLow);
        assert(check_game_file("",&found)==-1);
        assert(check_menu_file("",&found)==INVALID_HANDLE_VALUE);
    }
    assert(GetProcessHandleCount(GetCurrentProcess(),&after) && before==after);
    assert(FindClose(active));
    puts("PASS clip lifetime, replaced and invalid files, independent searches and 100 repeated probes");
}
static void depth_formats(void) {
    static const BYTE original[]={0xf7,5,0x10,0x40,0xf4,0,0xc2,3,0,0,0x75,0x33};
    BYTE *test=host+0xf3e850;
    memcpy(test,original,sizeof original);
    for (int i=0;i<3;i++) {
        geometry_ready=i&1;
        allow_geometry_depth(i>>1);
        assert(!memcmp(test,original,sizeof original));
    }
    geometry_ready=1;
    test[11]^=1;
    allow_geometry_depth(1);
    assert(test[6]==0xc2 && test[11]==0x32);
    test[11]^=1;
    allow_geometry_depth(1);
    DWORD mask;
    memcpy(&mask,test+6,sizeof mask);
    assert(mask==0x3c3);
    /* The stock preference order stays in the game. This test only
     * admits additional adapters that advertise standard D16. */
    for (unsigned caps=0;caps<4096;caps++)
        assert(!!(caps&mask)==(!!(caps&0x3c2)||!!(caps&1)));
    geometry_ready=0;
    puts("PASS standard D16 startup, all capability masks and partial hook guard");
}
/* The TGA loader tags nonblack pixels before quantisation. A very dark
 * opaque pixel may encode as 0x8000. It must remain opaque. */
static WORD keyed(WORD pixel,const DWORD *key) {
    return pixel>=key[0] && pixel<=key[1] ? pixel&0x7fff : pixel|0x8000;
}

/* Invoke the installed span's exact PE32 register contract on private buffers. */
typedef struct { BYTE *next,*end,*dest; DWORD done,want; } ReadSpan;
__attribute__((naked)) static void __cdecl try_span(ReadSpan *span __attribute__((unused)),
                                                    void (*copy)(void) __attribute__((unused))) {
    __asm__ volatile (
        "pushl %ebp\n\tpushl %edi\n\tpushl %esi\n\tpushl %ebx\n\t"
        "movl 20(%esp),%ebx\n\t"
        "movl (%ebx),%eax\n\tmovl 4(%ebx),%ecx\n\tmovl 8(%ebx),%ebp\n\t"
        "movl 12(%ebx),%esi\n\tmovl 16(%ebx),%edi\n\t"
        "call *24(%esp)\n\t"
        "movl %eax,(%ebx)\n\tmovl %ecx,4(%ebx)\n\tmovl %ebp,8(%ebx)\n\t"
        "movl %esi,12(%ebx)\n\tmovl %edi,16(%ebx)\n\t"
        "popl %ebx\n\tpopl %esi\n\tpopl %edi\n\tpopl %ebp\n\tret");
}
static void wave_spans(void) {
    const DWORD sizes[]={1,2,3,7,16,31,32,127,4095,8191,8192,8193};
    BYTE src[8208],dest[8216],expect[8216];
    for (unsigned i=0;i<sizeof src;i++) src[i]=(BYTE)(i*37+9);
    for (unsigned i=0;i<sizeof sizes/sizeof *sizes;i++)
        for (unsigned j=0;j<sizeof sizes/sizeof *sizes;j++)
            for (DWORD k=0;k<8;k++) {
                DWORD n=sizes[i]<sizes[j]?sizes[i]:sizes[j];
                ReadSpan x={src+k,src+k+sizes[i],dest+1,k,k+sizes[j]};
                memset(dest,0xcd,sizeof dest);
                memcpy(expect,dest,sizeof dest);
                memcpy(expect+1+k,src+k,n);
                try_span(&x,copy_wave_span);
                assert(x.next==src+k+n && x.done==k+n);
                assert(x.end==src+k+sizes[i] && x.dest==dest+1 && x.want==k+sizes[j]);
                assert(!memcmp(dest,expect,sizeof dest));
            }
    puts("PASS wave reader spans, cursor, partial buffers and guards");
}

static void effect_samples(void) {
    static WORD data[65536],copy[65538];
    for (unsigned i=0;i<65536;i++) data[i]=(WORD)i;
    for (WORD n=1;n<=2;n++) {
        WAVEFORMATEX fmt={WAVE_FORMAT_PCM,n,44100,88200u*n,2*n,16,0};
        WAVEFORMATEX out=fmt;
        memset(copy,0xdb,sizeof copy);
        BYTE *p=(BYTE *)(copy+1);
        const BYTE *input=(BYTE *)data;
        DWORD size=sizeof data;
        assert(copy_effect(p,size,&out,input,size,&fmt));
        assert(!memcmp(input,p,size) && copy[0]==0xdbdb && copy[65537]==0xdbdb);
        memset(copy,0xdb,sizeof copy);
        assert(!copy_effect(p,size,&out,input,size-1,&fmt));
        assert(!copy_effect(p,size-1,&out,input,size-1,&fmt));
        assert(!copy_effect(p,0,&out,input,0,&fmt));
        out.nChannels=3-n;
        assert(!copy_effect(p,size,&out,input,size,&fmt));
        out=fmt;
        out.nSamplesPerSec=22050;
        assert(!copy_effect(p,size,&out,input,size,&fmt));
        out=fmt;
        out.wBitsPerSample=8;
        assert(!copy_effect(p,size,&out,input,size,&fmt));
        out=fmt;
        out.wFormatTag=2; /* ADPCM */
        assert(!copy_effect(p,size,&out,input,size,&fmt));
        out=fmt;
        out.nBlockAlign=0;
        assert(!copy_effect(p,size,&out,input,size,&out));
        for (unsigned i=0;i<65538;i++) assert(copy[i]==0xdbdb);
    }
}

static void sicily_clicks(void) {
    SicilyClick c={0};
    DWORD n=0;
    for (DWORD t=0;t<500;t++)
        for (int i=0;i<3;i++) {
            n=sicily_poll(&c,n,t,500);
            assert(n<15);
        }
    assert(n==14 && sicily_poll(&c,n,500,500)==15);
    /* Slow rendering keeps the original minimum of 15 polls. */
    for (DWORD k=0;k<15;k++) assert(sicily_poll(&c,k,100*k,200)==k+1);
    /* Restart, changed user interval and DWORD rollover. */
    assert(sicily_poll(&c,0,0xfffffff0u,225)==1);
    assert(sicily_poll(&c,14,208,0)==14 && sicily_poll(&c,14,209,0)==15);
    const BYTE code[]={0xa1,0x84,0x59,0xb4,0,0x40,0x83,0xf8,15,0xa3,0x84,0x59,0xb4,0};
    BYTE *site=host+0x4e54b2;
    for (unsigned i=0;i<sizeof code;i++) {
        memcpy(site,code,sizeof code);
        site[i]^=1;
        install_sicily_order((uintptr_t)site);
        site[i]^=1;
        assert(!memcmp(site,code,sizeof code));
    }
    install_sicily_order((uintptr_t)site);
    DWORD offset;
    memcpy(&offset,site+1,sizeof offset);
    assert(site[0]==0xe8 && (uintptr_t)site+5+offset==(uintptr_t)sicily_order);
    assert(site[5]==0x90 && !memcmp(site+6,code+6,sizeof code-6));
    puts("PASS Sicily order recognition at high and low frame rates");
}

static void wipe_end_page(void) {
    static const BYTE multiply[]={0xd8,0x0d,0xf4,0x13,0x79,0};
    static const BYTE range[]={0x83,0xf8,0x1d,0x7d,0x66};
    static const BYTE original[]={
        0x66,0x3b,0x84,0x51,0x20,0x03,0,0,0x74,0x10,0xd9,0x45,0xf0,
        0xdc,0x1d,0x28,0x95,0x78,0,0xdf,0xe0,0xf6,0xc4,0x41,0x75,0x03};
    BYTE *code=host+0x6dc634;
    const float factor=28.f;
    const double timeout=1.5;
    memcpy(host+0x6dc575,multiply,sizeof multiply);
    memcpy(host+0x6dc5a2,range,sizeof range);
    memcpy(code,original,sizeof original);
    memcpy(host+0x7913f4,&factor,sizeof factor);
    memcpy(host+0x789528,&timeout,sizeof timeout);
    const unsigned guards[]={0x6dc575,0x6dc5a4,0x6dc63c,0x6dc645,0x6dc64c,0x7913f4,0x78952f};
    for (unsigned i=0;i<sizeof guards/sizeof *guards;i++) {
        host[guards[i]]^=1;
        install_wipe_end((uintptr_t)host);
        host[guards[i]]^=1;
        assert(!memcmp(code,original,sizeof original));
    }
    install_wipe_end((uintptr_t)host);
    DWORD address;
    memcpy(&address,code+15,4);
    assert(address!=0x789528 && !memcmp(code,original,15) &&
           !memcmp(code+19,original+19,sizeof original-19));
    assert(!memcmp(host+0x789528,&timeout,sizeof timeout));
    double limit=*(const double *)(uintptr_t)address;
    assert(fabs(limit-29.0/28.0)<1e-12);
    unsigned seen=0;
    for (int ms=0;ms<=1020;ms++) {
        float t=(float)ms/667.f;
        int index=(int)(t*28.f);
        if (index<29) {
            assert(t<=limit);
            seen|=1u<<index;
        } else assert(t>limit);
    }
    assert(seen==0x1fffffff);
    assert(690.f/667.f<limit && 691.f/667.f>limit);
    install_wipe_end((uintptr_t)host);
    assert(!memcmp(&address,code+15,4));
    puts("PASS closing menu wipe, all 29 frames and uneven near-black pixels");
}

static void fog_page(void) {
    const BYTE load[]={0x68,0xb0,0xe6,0x95,0,0x8b,0,0x6a,8};
    BYTE *site=host+0x4da571;
    DWORD *palette=(DWORD *)(host+0x95e6b0),address;
    palette[0]=palette[1]=0x7c1f;
    memcpy(site,load,sizeof load);
    site[0]=0x90;
    install_fog_key((uintptr_t)site);
    assert(site[0]==0x90 && !memcmp(site+1,load+1,sizeof load-1));
    memcpy(site,load,sizeof load);
    install_fog_key((uintptr_t)site);
    memcpy(&address,site+1,sizeof address);
    assert(site[0]==0x68 && !memcmp(site+5,load+5,4));
    assert(palette[0]==0x7c1f && palette[1]==0x7c1f);
    const DWORD *key=(const DWORD *)(uintptr_t)address;
    assert(keyed(0,palette)==0x8000 && keyed(0,key)==0);
    assert(keyed(0x8000,key)==0x8000 && keyed(0x7c1f,key)==0xfc1f);
    palette[0]=palette[1]=0;
    for (unsigned p=0;p<=0xffff;p++) assert(keyed(p,key)==keyed(p,palette));
    puts("PASS particle sheet after sky palette change");
}

static void sky_recovery(void) {
    const char *land="Hilly_Flat", *season="Lush";
    const char *sun="Sunny", *cloud="Cloudy", *bright="V_Sunny";
    restoring_battle=1;
    assert(sky_folder(0,land,sun,season)==sun);
    assert(sky_folder(0,land,cloud,season)==cloud);
    restoring_battle=0;
    assert(sky_folder(7,land,sun,season)==sun);
    restoring_battle=1;
    for (int face=0;face<10;face++) assert(sky_folder(7,land,cloud,season)==sun);
    restoring_battle=0;
    assert(sky_folder(7,land,cloud,season)==cloud);
    restoring_battle=1;
    assert(sky_folder(7,land,bright,season)==cloud);
    assert(sky_folder(8,land,bright,season)==bright);
    assert(sky_folder(8,land,sun,"Winter")==sun);
    assert(sky_folder(8,"Plains",cloud,"Winter")==cloud);
    restoring_battle=0;
    assert(sky_folder(0,land,sun,season)==sun);
    puts("PASS same battle sky on two returns, weather advance, owner and terrain changes");
}

static void focus_textures(void) {
    BYTE *reload=host+0x40caa0, *cleanup=host+0x6d7478;
    const BYTE original[]={0xb8,0xf0,0x60,0xb8,0,0xc7,0,0,0,0,0,0x83,0xc0,0x10,
        0x3d,0xf0,0xe0,0xb8,0,0x7c,0xf0,0xa1,0x34,0x8c,0x8b,0};
    const BYTE release[]={0xbe,0xf0,0x60,0xb8,0,0x39,0x1e,0x0f,0x84,0x85,0,0,0,
        0x8b,0x46,8,0x50,0x8b,8,0xff,0x51,8};
    memcpy(reload,original,sizeof original);
    memcpy(cleanup,release,sizeof release);
    cleanup[21]^=1;
    assert(!preserve_focus_textures(reload,cleanup) && !memcmp(reload,original,sizeof original));
    cleanup[21]^=1;
    reload[20]^=1;
    assert(!preserve_focus_textures(reload,cleanup) && reload[0]==0xb8);
    reload[20]^=1;
    assert(preserve_focus_textures(reload,cleanup));
    assert(reload[0]==0xeb && reload+2+(signed char)reload[1]==host+0x40cab5);
    assert(!memcmp(reload+2,original+2,sizeof original-2));
    assert(!preserve_focus_textures(reload,cleanup));
    memset(reload,0,sizeof original);
    memset(cleanup,0,sizeof release);
}

static void save_names(void) {
    WCHAR storage[72],name[71],*out=storage+1;
    for (unsigned n=0;n<=70;++n) {
        for (unsigned i=0;i<72;++i) storage[i]=0x5a5a;
        for (unsigned i=0;i<n;++i) name[i]=(WCHAR)(0x100+i);
        name[n]=0;
        assert(default_save_name(out,name)==out);
        assert(storage[0]==0x5a5a && storage[71]==0x5a5a);
        for (unsigned i=0;i<70;++i) assert(out[i]==(i<n && i<69?name[i]:0));
    }
    default_save_name(out,L"The Mercians 861zabcde");
    default_save_name(out,L"The Mercians 861");
    /* Original editor's first character and subsequent Backspace. */
    out[16]='r';
    assert(!wcscmp(out,L"The Mercians 861r"));
    out[16]=0;
    assert(!wcscmp(out,L"The Mercians 861"));
    puts("PASS default save name clears stale suffix on reopening");
}

static void equipment_targets(void) {
    BattleEdit pair[2];
    equipment_edits(pair);
    for (int i=0;i<2;i++) {
        const BattleEdit *e=pair+i;
        DWORD skip=i ? 0x46493d : 0x4645e2;
        DWORD draw=i ? 0x464885 : 0x46453b;
        DWORD rel;
        assert(e->site==(i ? 0x4646f1u : 0x4643a9u) && e->length==19);
        memcpy(&rel,e->before+15,4);
        assert(e->site+19+rel==skip);
        memcpy(&rel,e->after+1,4);
        assert(e->site+5+rel==(uintptr_t)equipment_visibility);
        assert(e->after[5]==0x78 && 7+e->after[6]==19);
        memcpy(&rel,e->after+9,4);
        assert(e->site+13+rel==skip);
        memcpy(&rel,e->after+14,4);
        assert(e->site+18+rel==draw);
    }
}

static void sprite_row_limits(void) {
    /* Six pixels per source row including a transparent skip, a literal
     * with a zero colour, and a repeated colour. Verify both guard rows
     * and stride padding through every left/right cut. */
    static const WORD palette[]={0,11,22,33};
    static const BYTE spans[]={9,0,0,1,254,1,0,2,2, 10,0,1,3,253,1,2,3,0,1};
    static const WORD expected[][6]={{99,11,1,22,22,22},{33,33,11,22,33,99}};
    WORD pixels[5][10];
    BYTE *bits=BITS;
    int pitch=PITCH;
    PITCH=sizeof pixels[0];
    BITS=(BYTE *)pixels[1];
    for (int y=-2;y<=2;y++)
    for (int x=-6;x<8;x++)
    for (int width=0;width<=6 && x+width<=8;width++) {
        for (int i=0;i<5;i++)
        for (int j=0;j<10;j++) pixels[i][j]=99;
        mtw_sprite_rows(palette,spans,x,y,width,y==2 ? 1 : 2);
        for (int i=0;i<5;i++)
        for (int j=0;j<10;j++) {
            int r=i-1-y,c=j-x;
            int on=i>0 && i<4 && r>=0 && r<2 && c>=0 && c<width;
            assert(pixels[i][j]==(on ? expected[r][c] : 99));
        }
    }
    BITS=bits; PITCH=pitch;
}

static int __cdecl kit_scan_line(void *stream,const char *format,...) {
    const char ***lines=stream;
    assert(!strcmp(format,"%d %d %d %d %d %d\n"));
    if (!**lines) return EOF;
    va_list args;
    va_start(args,format);
    int result=vsscanf(*(*lines)++,format,args);
    va_end(args);
    return result;
}
static void kit_fallen_views(void) {
    const char *views[]={"0 2 3 4 5 6","1 2 3 4 5 6","2 2 3 4 5 6","3 2 3 4 5 6",
                         "SaxonHuscarles","1 2 3 4 5 6","1 2 3 4 5 6","1 2 3 4 5 6","1 2 3",NULL};
    const char **row=views;
    const char *format="%d %d %d %d %d %d\n";
    assert(kit_skip_views(&row,kit_scan_line,format));
    assert(row==views+4 && !strcmp(*row,"SaxonHuscarles"));
    row++;
    assert(!kit_skip_views(&row,kit_scan_line,format)); /* truncated fourth view */
    assert(!kit_skip_views(&row,kit_scan_line,format)); /* EOF */
}

static void kit_arquebus_reload(void) {
    assert(kit_arquebus("Arquebusier","HlPlArHm",1,MTW_KIT_ARQUEBUS));
    assert(kit_arquebus("Arquebusier","HLPLARHM",3,MTW_KIT_TY_ARQUEBUS));
    assert(!kit_arquebus("Arquebusier","HLPLARHM",3,MTW_KIT_ARQUEBUS));
    assert(!kit_arquebus("Arquebusier","HLPLARHM",1,MTW_KIT_TY_ARQUEBUS));
    assert(!kit_arquebus("Arquebusier","HLPLARHM",0,~0u));
    assert(!kit_arquebus("HandGun","HLPLARHM",1,~0u));
    assert(!kit_arquebus("Arquebusier","Custom2",3,~0u));
    for (int mode=0;mode<2;mode++) {
        static const BYTE first[]={16,38,1,43,19,80};
        KitCell page[4*40],before[4*40];
        void *tracks[40]={0};
        float gun[96][9];
        for (int f=0;f<96;f++)
            for (int k=0;k<9;k++) gun[f][k]=(float)(f*10+k);
        memset(page,0xff,sizeof page);
        for (int i=0;i<4;i++) {
            page[15*4+i]=kit_cell(first,mode);
            page[15*4+i].x+=i;
        }
        memcpy(before,page,sizeof page);
        tracks[10]=page+40;
        kit_kneeling_reload(page,tracks);
        assert(!memcmp(page,before,sizeof page));
        tracks[12]=page+48;
        tracks[15]=gun;
        kit_kneeling_reload(page,tracks);
        assert(!memcmp(page,before,sizeof page) && tracks[12]==page+48 && tracks[15]==gun);
        tracks[12]=NULL;
        page[51]=page[60];
        kit_kneeling_reload(page,tracks);
        assert(!tracks[12] && tracks[15]==gun);
        page[51]=before[51];
        page[62]=before[51];
        kit_kneeling_reload(page,tracks);
        assert(!tracks[12] && tracks[15]==gun);
        assert(gun[24][8]==248 && gun[72][8]==728);
        page[62]=before[62];
        kit_kneeling_reload(page,tracks);
        kit_kneeling_reload(page,tracks);
        for (int f=0;f<96;f++) {
            for (int k=0;k<9;k++) {
                int row=(k==8 && (f%48)/12==2) ? f-12 : f;
                assert(gun[f][k]==(float)(row*10+k));
            }
        }
        assert(!memcmp(page+48,before+60,4*sizeof *page));
        assert(!memcmp(page+60,before+48,4*sizeof *page));
        assert(tracks[10]==page+40 && tracks[12]==gun && !tracks[15]);
    }
}

static void kit_pages(void) {
    kit_arquebus_reload();
    kit_fallen_views();
    for (int mode=0;mode<2;mode++) {
        static const BYTE third[]={24,41,105,1,54,46},fourth[]={21,42,193,156,243,206};
        static const BYTE spear[][6]={{14,44,219,1,169,31},{13,43,25,89,55,140},
                                      {15,42,212,131,164,172},{19,41,49,142,1,182}};
        static const BYTE sword[][6]={{17,42,25,39,56,87},{14,42,151,189,105,218},
                                      {13,43,221,106,253,154},{9,43,142,53,167,101}};
        KitCell p[4]={0},copy[4];
        p[2]=p[3]=kit_cell(third,mode);
        assert(p[3].w==44 && p[3].h==50);
        kit_pavise(p,mode);
        assert(kit_is(p+3,fourth,mode) && p[3].w==49 && p[3].h==49);
        assert(kit_is(p+2,third,mode));
        p[3]=p[2];p[3].y++;
        memcpy(copy,p,sizeof p);
        kit_pavise(p,mode);
        assert(!memcmp(copy,p,sizeof p));
        for (int i=0;i<4;i++) p[i]=kit_cell(spear[i],mode);
        p[3].x++;
        memcpy(copy,p,sizeof p);
        kit_crew(p,mode);
        assert(!memcmp(copy,p,sizeof p));
        p[3].x--;
        kit_crew(p,mode);
        for (int i=0;i<4;i++) assert(kit_is(p+i,sword[i],mode));
    }
    const char *units[]={"SlavJavelinmen","SPAnishJavelinmen","Bonnachts","IrishDartmen"};
    for (int i=0;i<4;i++) {
        assert(kit_eq(kit_donor(units[i],"NEWPEASANT",1,0,~0u),"Kern"));
        assert(!kit_donor(units[i],"Peasant",1,0,~0u));
        assert(!kit_donor(units[i],"NEWPEASANT",1,0,0));
        assert(!kit_donor(units[i],"NEWPEASANT",0,0,~0u));
        assert(!!kit_donor(units[i],"NEWPEASANT",1,1,~0u)==(i>=2));
    }
    assert(kit_eq(kit_donor("SpanishJinetes","LARMWCAV",1,1,~0u),"SpanishJinettes"));
    assert(kit_eq(kit_donor("PictishCrossbows","MSHELM",0,1,~0u),"Crossbows"));
    assert(!kit_donor("MountedSergeants","LARMWCAV",0,1,~0u));
    assert(kit_sources()==0);
    unsigned xl=MTW_KIT_PAVISE|MTW_KIT_XL_PAVISE|MTW_KIT_KNEEL;
    unsigned ty=MTW_KIT_PAVISE|MTW_KIT_TY_PAVISE|MTW_KIT_KNEEL;
    assert(kit_pavise_body("MSHELM",MTW_KIT_PAVISE));
    assert(kit_pavise_body("CUSTOM5",xl));
    assert(kit_pavise_body("Custom5",ty));
    assert(!kit_pavise_body("Custom5",MTW_KIT_PAVISE));
    assert(!kit_pavise_body("Custom5",MTW_KIT_TY_PAVISE));
    assert(!kit_pavise_body("Custom1",xl));
    assert(kit_alias_body("PaviseArbalester","CUSTOM5",4,1,xl));
    assert(!kit_alias_body("PaviseArbalester","CUSTOM5",4,1,ty));
    assert(!kit_alias_body("PaviseCrossbows","CUSTOM5",6,1,xl));
    assert(kit_alias_body("PaviseCrossbows","MSHELM",4,1,xl));
    assert(kit_alias_body("HandGun","HLPLARSH",0,0,MTW_KIT_GUN));
    assert(kit_alias_body("HandGun","Custom2",0,0,MTW_KIT_GUN|MTW_KIT_XL_GUN));
    assert(!kit_alias_body("HandGun","Custom2",0,0,MTW_KIT_GUN));
    assert(kit_alias_body("HandGun","CUSTOM2",3,0,MTW_KIT_TY_GUN));
    assert(!kit_alias_body("HandGun","Custom2",3,0,~MTW_KIT_TY_GUN));
    assert(!kit_alias_body("HandGun","HLPLARSH",3,0,~0u));
    assert(!kit_alias_body("MamlukHandgun","CUSTOM2",3,0,~0u));
    assert(!kit_alias_body("HandGun","CUSTOM2",3,1,~0u));
    assert(!kit_alias_body("HandGun","CUSTOM2",0,0,MTW_KIT_TY_GUN));
    assert(!kit_alias_body("HandGun","CUSTOM2",2,0,~0u));
    assert(kit_alias_body("TurcomanHorse","TURKSCAV",0,1,MTW_KIT_RELOAD));
    assert(kit_alias_body("SipahiofthePorte","TURKSCAV",2,1,MTW_KIT_RELOAD));
    assert(kit_alias_body("PictishCavalry","PESTUCAV",3,1,MTW_KIT_CHARGE));
    assert(kit_alias_body("Turcopole","PESTUCAV",0,1,MTW_KIT_CHARGE));
    assert(!kit_alias_body("Turcopole","Custom5",0,1,~0u));
    const char *path="Textures\\Men\\Items\\Shield4\\PICTISHCAVALRY\\Charge.txt";
    assert(kit_eq(kit_equivalent(path,~0u),"Run.Txt"));
    assert(!kit_equivalent(path,MTW_KIT_RELOAD));
    assert(!kit_equivalent("Textures\\Men\\Items\\Shield1\\PictishCavalry\\Charge.txt",~0u));
    assert(kit_eq(kit_equivalent("Textures\\Men\\Items\\Shield1\\TurcomanHorse\\Reload.Txt",~0u),"Stand.Txt"));
    assert(kit_eq(kit_equivalent("Textures\\Men\\Items\\Weapon1\\HandGun\\Charge.Txt",~0u),"Run.Txt"));
    const char *ty_charge="Textures\\Men\\Items\\Weapon4\\HandGun\\Charge.Txt";
    assert(kit_eq(kit_equivalent(ty_charge,MTW_KIT_TY_GUN),"Run.Txt"));
    assert(!kit_equivalent(ty_charge,~MTW_KIT_TY_GUN));
    assert(!kit_equivalent("Textures\\Men\\Items\\Weapon3\\HandGun\\Charge.Txt",~0u));
    assert(!kit_equivalent("Textures\\Men\\Items\\Weapon4\\HandGun\\Fight.Txt",~0u));
    assert(kit_eq(kit_equivalent("Textures\\Men\\Items\\Shield5\\PaviseCrossbows\\KnShoot.Txt",~0u),"SShoot.Txt"));
    puts("PASS equipment aliases, exact gates, both UV formats, death and crew poses");
}

/* A supplied surface is an object pointer, independent of the game's
 * fixed-address globals. Exercise both lock flags used by the original
 * unlock routine, including recovery after the direct lock is refused. */
static IDirect3DSurface9 map_front,map_copy;
static int front_locks,copies,copy_locks;
static HRESULT front_result,transfer_result,copy_result;
static HRESULT WINAPI map_lock(IDirect3DSurface9 *self,D3DLOCKED_RECT *r,
                               const RECT *area,DWORD flags) {
    assert(!area && flags==(D3DLOCK_NOSYSLOCK|D3DLOCK_NO_DIRTY_UPDATE));
    r->pBits=self;
    if (self==&map_front) {
        ++front_locks;
        r->Pitch=4096;
        return front_result;
    }
    assert(self==&map_copy && copy_locks<copies);
    ++copy_locks;
    r->Pitch=3840;
    return copy_result;
}
static HRESULT WINAPI map_transfer(IDirect3DDevice9 *dev,IDirect3DSurface9 *from,
                                   IDirect3DSurface9 *to) {
    assert(dev==DEVICE && from==&map_front && to==&map_copy);
    ++copies;
    return transfer_result;
}
static void campaign_locks(void) {
    IDirect3DDevice9Vtbl methods={0};
    IDirect3DDevice9 mock={&methods};
    IDirect3DSurface9Vtbl buf={0};
    DWORD object[11]={0};
    BYTE *p=(BYTE *)object;
    DWORD *direct=object+7;
    D3DLOCKED_RECT *lock=(D3DLOCKED_RECT *)(p+0x24);
    buf.LockRect=map_lock;
    methods.GetRenderTargetData=map_transfer;
    map_front.lpVtbl=map_copy.lpVtbl=&buf;
    DEVICE=&mock;
    *(IDirect3DSurface9 **)p=COLOUR=&map_front;
    *(IDirect3DSurface9 **)(p+4)=&map_copy;
    WIDTH=GAME(int,0xf440a4)=1920;
    HEIGHT=GAME(int,0xf440a8)=1080;
    assert(lock_campaign_target(p)==D3D_OK && *direct==1);
    assert(lock->pBits==&map_front && lock->Pitch==4096 && !copies);
    front_result=D3DERR_INVALIDCALL;
    assert(lock_campaign_target(p)==D3D_OK && !*direct && canvas.lock_failed);
    assert(lock->pBits==&map_copy && lock->Pitch==3840);
    front_result=D3D_OK;
    assert(lock_campaign_target(p)==D3D_OK && !*direct);
    assert(front_locks==2 && copies==2 && copy_locks==2);
    canvas.lock_failed=0;
    assert(lock_campaign_target(p)==D3D_OK && *direct==1);
    GAME(DWORD,0x89441c)=1;
    assert(lock_campaign_target(p)==D3D_OK && !*direct);
    GAME(DWORD,0x89441c)=0;
    GAME(DWORD,0xf44064)=1;
    assert(lock_campaign_target(p)==D3D_OK && !*direct);
    GAME(DWORD,0xf44064)=0;
    ++HEIGHT;
    assert(lock_campaign_target(p)==D3D_OK && !*direct);
    --HEIGHT;
    COLOUR=&map_copy;
    assert(lock_campaign_target(p)==D3D_OK && !*direct);
    COLOUR=&map_front;
    WIDTH=GAME(int,0xf440a4)=800;
    assert(lock_campaign_target(p)==D3D_OK && !*direct);
    assert(front_locks==3 && copies==7 && copy_locks==7 && !canvas.lock_failed);
    transfer_result=D3DERR_DEVICELOST;
    assert(lock_campaign_target(p)==D3DERR_DEVICELOST && !*direct && copy_locks==7);
    transfer_result=D3D_OK;
    copy_result=E_FAIL;
    assert(lock_campaign_target(p)==E_FAIL && !*direct && copy_locks==8);
    DEVICE=NULL;
    COLOUR=NULL;
    WIDTH=HEIGHT=GAME(int,0xf440a4)=GAME(int,0xf440a8)=0;
    puts("PASS campaign pitches, staged transfers, refusal, retry and failure paths");
}

int main(int argc,char **argv) {
    campaign_locks();
    kit_pages();
    sprite_row_limits();
    equipment_targets();
    save_names();
    loading_picture();
    sky_recovery();
    focus_textures();
    fog_page();
    wipe_end_page();
    effect_samples();
    wave_spans();
    sicily_clicks();
    depth_formats();
    (void)argv;
    setbuf(stdout,NULL);
    SetErrorMode(SEM_NOGPFAULTERRORBOX|SEM_FAILCRITICALERRORS);
    DWORD self=GetCurrentProcessId();
    assert(!should_yield(self) && should_yield(0));
    GAME(DWORD,0xf44064)=1;
    assert(should_yield(self) && should_yield(0));
    GAME(DWORD,0xf44064)=0;
    assert(!should_yield(self));
    puts("PASS foreground loss, background and recovered device pacing");
    menu_tests();click_tests();factory_checks();mode_checks();capture_checks();row_checks();cadence();
    for (int first=0;first<3;first++) pause_collision(first);
    puts("PASS shared debris and particle bucket during pause and resumed emission");
    physics();triangles();sprite();sky_clip();depth_edges();
    if (argc>1) gpu();
    return 0;
}
