/* Exercise the production battle timing edits against private memory. */
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#include <math.h>
static BYTE host[0x1000000];
#define GAME(type,addr) (*(type *)(host+(addr)))
static unsigned count,failure;
static int partial;
static int change(uintptr_t site,const BYTE *before,const BYTE *after,size_t len) {
    assert(site+len<=sizeof(host));
    assert(!memcmp(host+site,before,len));
    if (++count==failure && !partial) return 0;
    memcpy(host+site,after,len);
    return count!=failure;
}
static int focused=1;
static HWND dummy_window(void) { return (HWND)(uintptr_t)focused; }
static void dummy_owner(HWND h,DWORD *owner) { *owner=(uintptr_t)h==1u ? GetCurrentProcessId() : 0; }
static BYTE held_keys[256];
static SHORT dummy_key(int key) {
    assert(key>0 && key<256);
    return held_keys[key] ? (SHORT)0x8000 : 1; /* A past press alone is insufficient. */
}
#define GetAsyncKeyState dummy_key
#define GetForegroundWindow dummy_window
#define GetWindowThreadProcessId dummy_owner
static float particle_fraction=1.f;
#include "terrain_timing.h"
static const struct { uintptr_t site; UINT len; BYTE bytes[34]; } stock[]={
    {0x4bec2d,6,{0x89,0x3d,0x70,0x27,0xb4,0x00}},
    {0x4bef80,8,{0x3b,0xf0,0x0f,0x82,0x54,0xff,0xff,0xff}},
    {0x4befc1,4,{0x3b,0xc1,0x77,0x06}},
    {0x4bf0d0,8,{0x3b,0xc1,0x0f,0x82,0x04,0xfe,0xff,0xff}},
    {0x4c9211,11,{0x8a,0x15,0x78,0x27,0xb4,0x00,0x84,0xd2,0x0f,0x94,0xc0}},
    {0x4c9809,11,{0x8a,0x15,0x78,0x27,0xb4,0x00,0x84,0xd2,0x0f,0x94,0xc0}},
    {0x4d582f,4,{0x83,0xf8,0x05,0x57}},
    {0x4d5e12,10,{0xc7,0x85,0x70,0xff,0xff,0xff,0x05,0x00,0x00,0x00}},
    {0x4d59d1,30,{0x85,0xc9,0x74,0x1a,0x83,0xf9,0x01,0x75,0x04,0x0c,0x40,0xeb,0x07,0x83,0xf9,0x02,0x75,0x02,0x0c,0x20,0xc7,0x05,0x70,0x36,0xb4,0x00,0x00,0x00,0x00,0x00}},
    {0x4d5ad6,24,{0xb8,0xab,0xaa,0xaa,0xaa,0xf7,0x65,0xf8,0xd1,0xea,0x8b,0xda,0x83,0xfb,0x01,0x73,0x0a,0xc7,0x45,0xf8,0x01,0x00,0x00,0x00}},
    {0x4d5cd0,34,{0xd9,0x05,0x38,0x36,0xb4,0x00,0x89,0x5d,0xc4,0x89,0x7d,0xc8,0xdf,0x6d,0xc4,0xde,0xc9,0xdc,0x0d,0x28,0x95,0x78,0x00,0xdd,0x5d,0xbc,0x50,0xdd,0x45,0xbc,0xdb,0x1c,0x24,0x58}},
    {0x4d61ab,27,{0x8b,0x55,0x84,0xdd,0x45,0x9c,0xdc,0x4c,0xd5,0xa4,0xdd,0x9d,0x40,0xff,
                  0xff,0xff,0x50,0xdd,0x85,0x40,0xff,0xff,0xff,0xdb,0x1c,0x24,0x58}},
    {0x4d6374,27,{0xc7,0x85,0x7c,0xff,0xff,0xff,0,0,0x40,0x3f,0xc7,0x45,0x80,0,0,0x80,
                  0x3e,0xc7,0x85,0x78,0xff,0xff,0xff,0,0,0x98,0x40}}
};
enum { edits=sizeof(stock)/sizeof(stock[0]) };
static DWORD now;
static DWORD WINAPI read_clock(void) { return now; }
static void reset(void) {
    count=0;
    GAME(BattleMillis,0x784328)=read_clock;
    for (unsigned i=0;i<edits;i++) memcpy(host+stock[i].site,stock[i].bytes,stock[i].len);
}
static int same(unsigned i) {
    return !memcmp(host+stock[i].site,stock[i].bytes,stock[i].len);
}
static uintptr_t relative(uintptr_t call) {
    DWORD offset;
    assert(host[call]==0xe8);
    memcpy(&offset,host+call+1,4);
    return call+5+offset;
}
static int affected(unsigned site,unsigned error) {
    if (error<4) return site<6;
    if (error<6) return site>=4 && site<6;
    return site>=6;
}
static void check_pause(DWORD start,unsigned mode) {
    GAME(BYTE,0xb42778)=0;
    GAME(DWORD,0xf381b8)=start;
    GAME(DWORD,0x95eaf8)=72;
    GAME(DWORD,0xb42770)=start-34u;
    GAME(DWORD,0x95eb28)=mode==1;
    GAME(DWORD,0x95eb2c)=mode==2;
    GAME(BYTE,0xb428d1)=mode==3;
    GAME(BYTE,0xb42778)=toggle_battle_pause();
    assert(GAME(BYTE,0xb42778)==1 && GAME(DWORD,0xb42770)==start-34u);
    GAME(DWORD,0xf381b8)+=1789u;
    if (mode==4) GAME(DWORD,0x95eaf8)++;
    if (mode==5) GAME(DWORD,0xb42770)++;
    if (mode==6) GAME(DWORD,0x95eb28)=1;
    if (mode==7) GAME(BYTE,0xb428d1)=1;
    if (mode==8) {
        start_battle_clock();
        GAME(DWORD,0xb42770)=start-34u;
    }
    GAME(DWORD,0x95eb28)=mode==6;
    GAME(DWORD,0x95eb2c)=0;
    GAME(BYTE,0xb428d1)=mode==7;
    GAME(BYTE,0xb42778)=toggle_battle_pause();
    assert(!GAME(BYTE,0xb42778));
    assert(GAME(DWORD,0xb42770)==start-34u+(mode==0?1789u:mode==5));
}
static void check_map_point(void) {
    static const BYTE timed[]={0xe9,0x2b,0x42,0x92,0,0x90};
    static const BYTE old[]={0x50,0xdd,0x45,0x0c,0xdb,0x1c,0x24,0x58,0x8b,0xf0,
        0x50,0xdd,0x45,0xf8,0xdb,0x1c,0x24,0x58};
    BYTE *site=host+0x627eab;
    reset();
    failure=partial=0;
    memcpy(site,old,sizeof old);
    memset(host+0x627dd0,0,sizeof timed);
    install_map_point();
    assert(!count);
    memcpy(host+0x627dd0,timed,sizeof timed);
    site[17]^=1;
    install_map_point();
    assert(!count);
    site[17]^=1;
    failure=partial=1;
    install_map_point();
    assert(!memcmp(site,old,sizeof old));
    failure=partial=count=0;
    install_map_point();
    assert(count==1 && relative(0x627eb4)==(uintptr_t)map_point);
    const DWORD path[]={0x6269f7,0x626a1a,0x626a36,0x626a59,0x626bc6,0x626bdd,
                        0x626bf4,0x626c0b,0x62e9f5,0x62ea04,0x62ea21,0x62ea34};
    for (unsigned n=0;n<sizeof path/sizeof *path;n++) {
        DWORD addr=path[n];
        int *x=&GAME(int,0x799f3c), *z=&GAME(int,0x8d676c);
        *x=12000; *z=-17000;
        map_key_reset();
        for (int i=1;i<=480;i++) {
            double a=*x+12.5, b=*z-6.25;
            uint64_t point=map_point(&a,&b,addr);
            *x=(int)point; *z=(int)(point>>32);
            assert(fabs(*x-(12000+12.5*i))<1. && fabs(*z-(-17000-6.25*i))<1.);
        }
        assert(*x==18000 && *z==-20000);
        double a=*x+.375,b=*z;
        map_point(&a,&b,addr);
        assert(map_pan.dx!=0);
        map_key_reset();
        assert(!map_pan.dx && !map_pan.dz);
        map_point(&a,&b,addr);
        map_point(&a,&b,0x111111);
        assert(!map_pan.dx && !map_pan.dz);
        map_point(&a,&b,addr);
        *x=15000; a=15001;
        map_point(&a,&b,addr);
        assert(!map_pan.dx);
        a=32699.9; b=-25000.1;
        map_point(&a,&b,addr);
        assert(!map_pan.dx && !map_pan.dz);
    }
    /* The game discards outward motion at the map limit. A rejected
     * horizontal input must not throw away a simultaneous vertical
     * fraction, or vice versa. Exercise both separate and rotated axes. */
    for (int side=0;side<4;side++) {
        int *x=&GAME(int,0x799f3c), *z=&GAME(int,0x8d676c);
        int start_x=*x=side==0?0:side==1?32700:12000;
        int start_z=*z=side==2?-25000:side==3?-1650:-17000;
        double push=side&1?12.5:-12.5;
        map_key_reset();
        for (int j=0;j<480;j++) {
            double a=*x+(side<2?push:0), b=*z+(side>=2?push:0);
            if (j&1) {
                map_point(&a,&b,path[0]);
                a=*x; b=*z;
            }
            if (side<2) b+=12.5; else a+=12.5;
            uint64_t t=map_point(&a,&b,path[2]);
            if (side<2) *z=(int)(t>>32); else *x=(int)t;
        }
        assert(*x==start_x+(side<2?0:6000));
        assert(*z==start_z+(side<2?6000:0));
    }
    puts("PASS map coordinates, 12 callers, scripted moves, four edges, reposition and reset");
}

static void check_held_map_zoom(void) {
    static const BYTE pan[]={0xe9,0x2b,0x42,0x92,0,0x90};
    static const BYTE held[]={0xf6,0xc3,0x40,0x74,0x64,0xc7,0x45,0xf8,0,0,0,0,0xc7,0x45,0xfc,
         0,0,0x49,0x40,0x50,0xdd,0x45,0xf8,0xdb,0x1c,0x24,0x58};
    reset();
    memcpy(host+0x626acb,held,sizeof(held));
    install_held_map_zoom();
    assert(!count);
    static const BYTE stock_pan[]={0x55,0x8b,0xec,0x83,0xec,0x08};
    memcpy(host+0x627dd0,stock_pan,sizeof(stock_pan));
    install_held_map_zoom();
    assert(count==1 && relative(0x626acc)==(uintptr_t)stock_map_zoom);
    GAME(DWORD,0x79051c)=VK_NUMPAD1;
    GAME(DWORD,0x790534)=VK_NUMPAD3;
    held_keys[VK_NUMPAD1]=1;
    now=0;assert(stock_map_zoom(0x40)==50);
    now=1;assert(stock_map_zoom(0x40)==50);
    held_keys[VK_NUMPAD1]=0;
    now=701;assert(stock_map_zoom(0x40)==0);
    held_keys[VK_NUMPAD3]=1;assert(stock_map_zoom(0xc0)==-50);
    focused=0;assert(stock_map_zoom(0x80)==0);
    focused=1;assert(stock_map_zoom(0x80)==-50);
    reset();
    memcpy(host+0x626acb,held,sizeof(held));
    memcpy(host+0x627dd0,pan,sizeof(pan));
    GAME(BattleMillis,0x784328)=NULL;
    install_held_map_zoom();
    assert(!count);
    GAME(BattleMillis,0x784328)=read_clock;
    host[0x626acb]^=1;
    install_held_map_zoom();
    assert(!count);
    host[0x626acb]^=1;
    failure=1;partial=1;
    install_held_map_zoom();
    assert(count==2 && !memcmp(host+0x626acb,held,sizeof(held)));
    install_held_map_zoom();
    assert(count==3 && relative(0x626acc)==(uintptr_t)held_map_zoom);

    GAME(DWORD,0x79051c)=VK_NUMPAD1;
    GAME(DWORD,0x790534)=VK_NUMPAD3;
    held_keys[VK_NUMPAD1]=held_keys[VK_NUMPAD3]=1;
    for (int dir=-1; dir<=1; dir+=2) {
        int flags=dir>0 ? 0x40 : 0x80;
        for (unsigned fps=20; fps<=600; fps++) {
            assert(!held_map_zoom(0x10));
            int level=dir>0 ? -4660 : -1220;
            unsigned start=0xffffff00u;
            for (unsigned i=0;i<=fps;i++) {
                GAME(int,0x8d6768)=level;
                now=start+1000*i/fps;
                int d=held_map_zoom(flags);
                assert(d*dir>=0 && d*dir<=150);
                level+=d;
            }
            assert(level==(dir>0 ? -4660 : -1220)+3050*dir);
            GAME(int,0x8d6768)=level;
            assert(!held_map_zoom(flags));
            now+=1200;
            assert(held_map_zoom(flags)==dir*50);
            now+=4;
            assert(held_map_zoom(flags^0xc0)==-dir*50);
        }
    }
    GAME(int,0x8d6768)=-1007;
    held_map_zoom(0);
    assert(held_map_zoom(0x40)==7);
    GAME(int,0x8d6768)=-5392;
    assert(held_map_zoom(0x80)==-8);
    GAME(int,0x8d6768)=-3200;
    assert(held_map_zoom(0xc0)==50);
    focused=0;now+=2;
    assert(!held_map_zoom(0x40));
    focused=1;now+=3;
    assert(held_map_zoom(0x40)==50);
    focused=2;now+=2;
    assert(!held_map_zoom(0x80));
    focused=1;GAME(DWORD,0xf44064)=1;now+=3;
    assert(!held_map_zoom(0x40));
    GAME(DWORD,0xf44064)=0;now+=3;
    assert(held_map_zoom(0x40)==50);
    now-=1;
    assert(held_map_zoom(0x40)==50);
    now+=100;
    assert(held_map_zoom(0x40)==300);
    now+=101;
    assert(held_map_zoom(0x40)==50);
    /* Released during minimisation. The old bit persists after recovery. */
    focused=0;
    assert(!held_map_zoom(0x40));
    held_keys[VK_NUMPAD1]=0;
    focused=1;now+=1000;
    assert(!held_map_zoom(0x40));
    assert(held_map_zoom(0xc0)==-50);
    held_keys[VK_NUMPAD3]=0;
    assert(!held_map_zoom(0xc0));
    GAME(DWORD,0x79051c)='Y';
    GAME(DWORD,0x790520)='Z';
    held_keys['Z']=1;
    assert(held_map_zoom(0x40)==50);
    held_keys['Z']=0;
    assert(!held_map_zoom(0x40));
    held_keys['Y']=1;
    assert(held_map_zoom(0x40)==50);
    GAME(DWORD,0x790534)=0xffffffff;
    GAME(DWORD,0x790538)='X';
    held_keys['X']=1;
    assert(held_map_zoom(0x80)==-50);
    assert(held_map_zoom(0xc0)==50);
}

static void check_x11_keypad(void) {
    const BYTE alias[]={VK_INSERT,VK_END,VK_DOWN,VK_NEXT,VK_LEFT,VK_CLEAR,VK_RIGHT,VK_HOME,VK_UP,VK_PRIOR};
    reset();
    memset(held_keys,0,sizeof held_keys);
    focused=1;
    GAME(DWORD,0x79051c)=VK_NUMPAD1;
    GAME(DWORD,0x790520)=0;
    GAME(DWORD,0x790534)=VK_NUMPAD3;
    GAME(DWORD,0x790538)=0;
    GAME(DWORD,0x8dcca8)=0x800000c1u;
    held_keys[VK_NUMPAD1]=held_keys[VK_NUMPAD3]=1;
    GAME(DWORD,0xf44064)=1;
    map_key_reset();
    assert(!keypad.check && !keypad.blocked); /* Windows */
    GAME(DWORD,0xf44064)=0;
    keypad.x11=1;
    map_key_reset();
    assert(!keypad.check && !keypad.blocked); /* ordinary mode change */
    GAME(DWORD,0xf44064)=1;
    map_key_reset();
    GAME(DWORD,0xf44064)=0;
    assert(!stock_map_zoom(0xc0));
    assert(GAME(DWORD,0x8dcca8)==0x800000c1u);
    held_keys[VK_END]=1;
    map_key_message(WM_KEYDOWN,VK_END);
    assert(!stock_map_zoom(0x40)); /* an unrelated new End cannot revive NumPad1 */
    map_key_message(WM_KEYDOWN,VK_NUMPAD3);
    assert(stock_map_zoom(0xc0)==-50);
    map_key_message(WM_KEYDOWN,VK_NUMPAD1);
    assert(stock_map_zoom(0xc0)==50);
    assert(!keypad.check && !keypad.blocked);

    for (unsigned k=0;k<10;k++) for (unsigned a=0;a<2;a++) {
        DWORD key=VK_NUMPAD0+k;
        memset(held_keys,0,sizeof held_keys);
        GAME(DWORD,0x79051c)=a ? 'Z' : key;
        GAME(DWORD,0x790520)=a ? key : 'Z';
        GAME(DWORD,0x8dcca8)=0x40;
        GAME(DWORD,0xf44064)=1;
        map_key_reset();
        GAME(DWORD,0xf44064)=0;
        held_keys[key]=1;
        assert(!stock_map_zoom(0x40));
        assert(!held_map_zoom(0x40));
        held_keys['Z']=1;
        assert(stock_map_zoom(0x40)==50);
        held_keys['Z']=0;
        map_key_message(WM_KEYUP,key);
        held_keys[key]=0;
        assert(!stock_map_zoom(0x40));
        map_key_message(WM_KEYDOWN,key);
        held_keys[key]=1;
        assert(stock_map_zoom(0x40)==50);
        GAME(DWORD,0xf44064)=1;
        map_key_reset();
        GAME(DWORD,0xf44064)=0;
        held_keys[alias[k]]=1;
        assert(stock_map_zoom(0x40)==50);
        map_key_message(WM_KEYUP,key);
        assert(!keypad.check && !keypad.blocked);
    }
    keypad.x11=0;
}

/* Read the installed call targets from the copied game instructions.
 * The stock loop rounds each component and adds a random kick every draw. */
static void check_shake(void) {
    typedef void (__fastcall *Kick)(float *);
    typedef int (__fastcall *Round)(const double *,unsigned);
    Kick kick=same(12) ? NULL : (Kick)relative(0x4d637a);
    Round move=same(11) ? NULL : (Round)relative(0x4d61c1);
    unsigned hits=0;
    int sum[5]={0};
    GAME(float,0xb43630)=1.f;
    GAME(DWORD,0xb42768)=0xffffffc0u;
    for (int i=0;i<=240;i++) {
        ++GAME(DWORD,0xb42768);
        particle_fraction=i%4==1 ? 0.f : i%4==2 ? .5f : .25f;
        float gain[3]={4.75f,.75f,.25f};
        if (kick) kick(gain);
        if (gain[0]) {
            assert(gain[0]==4.75f && gain[1]==.75f && gain[2]==.25f);
            hits++;
        } else assert(gain[1]==0.f && gain[2]==0.f);
        for (unsigned axis=0;axis<5;axis++) {
            double step=i ? (axis&1 ? -.125 : .125) : 0.;
            sum[axis]+=move ? move(&step,axis) : 0;
        }
    }
    printf("Camera impulses %u, expected 61, pitch units %d, expected -30\n",hits,sum[3]);
    assert(hits==61);
    for (unsigned i=0;i<5;i++) assert(sum[i]==(i&1 ? -30 : 30));
    for (int i=0;i<2;i++) {
        GAME(DWORD,0xb42768)+=i ? 1 : 4;
        particle_fraction=i ? 1.f : 0.f;
        float gain[3]={0};
        kick(gain);
        assert(gain[0]==4.75f);
    }
    double part=.375,zero=0;
    /* At 1,500 FPS a zero-ms draw often separates real steps. */
    GAME(DWORD,0xb4276c)=1;
    GAME(DWORD,0xb42768)+=3;
    assert(!move(&part,3));
    GAME(DWORD,0xb4276c)=0;
    GAME(DWORD,0xb42768)++;
    assert(!move(&zero,3));
    GAME(DWORD,0xb4276c)=1;
    GAME(DWORD,0xb42768)++;
    assert(move(&part,3)==1);
    GAME(DWORD,0xb42768)++;
    assert(!move(&part,4));
    GAME(DWORD,0xb42768)++;
    assert(!move(&zero,4));
    GAME(DWORD,0xb42768)++;
    assert(!move(&part,4));
    GAME(DWORD,0xb42768)+=3;
    assert(!move(&part,4));
}
static void check_effect_clock(void) {
    const uintptr_t reads[]={0x5b7dac,0x5b8007,0x5b80a9,0x5b86c8,0x5b95e9,0x5b9663};
    const BYTE read[]={0xff,0x15,0x28,0x43,0x78,0};
    const BYTE begin[]={0x3b,0x38,0x0f,0x82,0xd1,0,0,0};
    const BYTE end[]={0x3b,0x78,4,0x72,0x47},emit[]={0x3b,0xc2,0x72,0x0e};
    memcpy(host+0x5b80f2,begin,sizeof begin);
    memcpy(host+0x5b81de,end,sizeof end);
    memcpy(host+0x5b9678,emit,sizeof emit);
    for (unsigned i=0;i<6;i++) memcpy(host+reads[i],read,sizeof read);
    for (failure=1;failure<=9;failure++) for (partial=0;partial<=1;partial++) {
        reset();
        install_effect_clock();
        assert(!effect_clock.active);
        for (unsigned i=0;i<6;i++) assert(!memcmp(host+reads[i],read,sizeof read));
        assert(!memcmp(host+0x5b80f2,begin,sizeof begin));
        assert(!memcmp(host+0x5b81de,end,sizeof end));
        assert(!memcmp(host+0x5b9678,emit,sizeof emit));
    }
    failure=0;
    reset();
    now=0xfffffff0;
    install_effect_clock();
    assert(effect_clock.active && count==9);
    for (unsigned i=0;i<6;i++) {
        DWORD address;
        memcpy(&address,host+reads[i]+1,4);
        assert(host[reads[i]]==0xa1 && host[reads[i]+5]==0x90);
        assert(address==(uintptr_t)&effect_clock.stamp);
    }
    assert(host[0x5b80f5]==0x88 && host[0x5b81e1]==0x78 && host[0x5b967a]==0x78);
    DWORD birth=effect_clock.stamp;
    sample_effect_clock(now+=8,1);
    for (unsigned i=0;i<500;i++) sample_effect_clock(now+=16,1);
    sample_effect_clock(now+=4,0);
    assert(effect_clock.stamp-birth==8 && effect_clock.skipped==501);
    sample_effect_clock(now+=10,0);
    assert(effect_clock.stamp==2 && effect_clock.stamp-birth==18);
    sample_effect_clock(now+=700,0);
    assert(effect_clock.stamp-birth==718);
    puts("PASS particle age, pause, rollover, clock read sites and partial rollback");
}

int main(void) {
    reset();
    install_battle_timing();
    check_shake();
    assert(count==edits);
    for (unsigned i=0;i<edits;i++) assert(!same(i));
    assert(relative(0x4bec2d)==(uintptr_t)start_battle_clock);
    assert(relative(0x4c9211)==(uintptr_t)toggle_battle_pause);
    assert(relative(0x4c9809)==(uintptr_t)toggle_battle_pause);
    assert(relative(0x4d5ad9)==(uintptr_t)slow_camera_delta);
    assert(host[0x4bef83]==0x88 && host[0x4bf0d3]==0x88 && host[0x4befc3]==0x79);
    assert(host[0x4d5831]==0 && host[0x4d5e18]==0);
    assert(host[0x4d59ed]==17 && host[0x4d5aea]==5);
    const DWORD samples[]={0,1,999,2000,0x7fffffff,0x80000000,0xfffffffe,0xffffffff};
    for (unsigned i=0;i<sizeof(samples)/sizeof(*samples);i++) {
        now=samples[i];
        start_battle_clock();
        assert(now-GAME(DWORD,0xb42770)==2000u);
        for (unsigned mode=0;mode<=8;mode++) check_pause(now,mode);
        for (int delta=-1200;delta<=1200;delta++) {
            DWORD deadline=now+(DWORD)delta;
            assert((((now-deadline)>>31)!=0)==(delta>0));
            assert((((deadline-(now-1000u))>>31)==0)==(delta>=-1000));
        }
    }
    DWORD total=0,applied=0;
    for (unsigned i=0;i<10000;i++) {
        DWORD ms=(i*i)%13u;
        total+=ms;
        applied+=slow_camera_delta(ms);
        assert(applied==total/3u);
    }
    for (failure=1;failure<=edits;failure++) for (partial=0;partial<=1;partial++) {
        reset();
        install_battle_timing();
        unsigned site=failure-1;
        for (unsigned i=0;i<edits;i++) assert(same(i)==affected(i,site));
    }
    failure=0;
    for (unsigned i=0;i<edits;i++) {
        reset();
        host[stock[i].site]^=1;
        install_battle_timing();
        host[stock[i].site]^=1;
        for (unsigned j=0;j<edits;j++) assert(same(j)==affected(j,i));
    }
    reset();
    GAME(BattleMillis,0x784328)=NULL;
    install_battle_timing();
    for (unsigned i=0;i<6;i++) assert(same(i));
    check_effect_clock();
    check_held_map_zoom();
    check_x11_keypad();
    check_map_point();
    puts("PASS battle startup, modular deadlines, explicit pause, camera time, map zoom, X11 keypad recovery, guarded writes and rollback");
    return 0;
}
