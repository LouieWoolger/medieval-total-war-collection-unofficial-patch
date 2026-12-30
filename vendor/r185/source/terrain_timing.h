/* Included after change() in native_terrain.c. Verified PE32 hosts only. */
typedef DWORD (WINAPI *BattleMillis)(void);
typedef struct {
    uintptr_t site;
    UINT length;
    BYTE before[34],after[34];
} BattleEdit;

/* Apply each dependent set together. If a write failed after copying,
 * restore that location as well as all previous writes in this set. */
static int apply_battle_edits(const BattleEdit *edits,UINT count) {
    for (UINT i=0;i<count;i++) {
        const BattleEdit *e=edits+i;
        if (memcmp(&GAME(BYTE,e->site),e->before,e->length)) return 0;
    }
    for (UINT i=0;i<count;i++) {
        const BattleEdit *e=edits+i;
        if (!change(e->site,e->before,e->after,e->length)) {
            do {
                if (!memcmp(&GAME(BYTE,e->site),e->after,e->length))
                    change(e->site,e->after,e->before,e->length);
                if (e==edits) break;
                --e;
            } while (1);
            return 0;
        }
    }
    return 1;
}

/* The pool skips the entire update during pause (5B99F0), but birth,
 * colour keys, expiry and producer deadlines each read the wall clock.
 * Give all six reads the same instant for this frame. Keep the sample
 * stationary while updates are suspended. Ordinary elapsed time, including
 * a long running frame, is never clamped. Only the particle code sees it. */
static struct {
    DWORD stamp,last,skipped;
    int paused,active;
} effect_clock;

static void sample_effect_clock(DWORD now,int paused) {
    if (!effect_clock.paused) effect_clock.stamp+=now-effect_clock.last;
    effect_clock.last=now;
    effect_clock.paused=paused;
    if (paused) ++effect_clock.skipped;
}

static void install_effect_clock(void) {
    /* MOV EAX,[stamp] / NOP. The import and other consumers stay intact.
     * For short deadlines branch on the sign of now - deadline. A
     * producer or colour transition can span either DWORD boundary. */
    static const uintptr_t reads[]={0x5b7dac,0x5b8007,0x5b80a9,0x5b86c8,0x5b95e9,0x5b9663};
    BattleEdit edits[9]={
        {0x5b80f2,8,{0x3b,0x38,0x0f,0x82,0xd1,0,0,0},
                    {0x3b,0x38,0x0f,0x88,0xd1,0,0,0}},
        {0x5b81de,5,{0x3b,0x78,4,0x72,0x47},{0x3b,0x78,4,0x78,0x47}},
        {0x5b9678,4,{0x3b,0xc2,0x72,0x0e},{0x3b,0xc2,0x78,0x0e}}
    };
    if (!GAME(BattleMillis,0x784328)) return;
    DWORD address=(DWORD)(uintptr_t)&effect_clock.stamp;
    for (unsigned i=0;i<sizeof(reads)/sizeof(*reads);i++) {
        BattleEdit *e=&edits[3+i];
        *e=(BattleEdit){reads[i],6,{0xff,0x15,0x28,0x43,0x78,0},{0xa1,0,0,0,0,0x90}};
        memcpy(e->after+1,&address,4);
    }
    effect_clock.stamp=effect_clock.last=GAME(BattleMillis,0x784328)();
    effect_clock.active=apply_battle_edits(edits,sizeof(edits)/sizeof(*edits));
}

/* The direct and delegated Pause commands toggle the same flag. Move the
 * last deadline by the time actually paused, retaining partial ticks.
 * Skip menus, network play, nonstandard schedulers and any intervening
 * step. The original instructions store AL and call the sound handlers. */
static int pause_pending;
static BYTE __cdecl toggle_battle_pause(void) {
    static DWORD since,deadline,tick;
    BYTE entering=GAME(BYTE,0xb42778)==0;
    if (GAME(DWORD,0x95eb28) || GAME(DWORD,0x95eb2c) || GAME(BYTE,0xb428d1)) {
        pause_pending=0;
    } else if (entering) {
        since=GAME(DWORD,0xf381b8);
        deadline=GAME(DWORD,0xb42770);
        tick=GAME(DWORD,0x95eaf8);
        pause_pending=1;
    } else {
        if (pause_pending && GAME(DWORD,0xb42770)==deadline && GAME(DWORD,0x95eaf8)==tick)
            GAME(DWORD,0xb42770)+=GAME(DWORD,0xf381b8)-since;
        pause_pending=0;
    }
    return entering;
}

/* The original zero marker makes the first simulation update immediately
 * due and invokes the normal one-second catch-up clamp. Preserve both
 * even on hosts past 2^31 milliseconds, using the game's timeGetTime IAT. */
static void __cdecl start_battle_clock(void) {
    pause_pending=0;
    GAME(DWORD,0xb42770)=GAME(BattleMillis,0x784328)()-2000u;
}

/* A slow camera uses a third of the elapsed time. Independent rounding
 * with a one-ms minimum accelerated it on very short frames. */
static DWORD __cdecl slow_camera_delta(DWORD elapsed) {
    static DWORD remainder;
    elapsed+=remainder;
    remainder=elapsed%3u;
    return elapsed/3u;
}

/* The camera computes an exponential approach in seconds but rounds the
 * result once per draw. Retain sub-unit motion on each independent axis.
 * Clear it when the target is reached or the camera stops updating. */
static int __fastcall camera_component(const double *step,unsigned axis) {
    static double residual[5];
    static DWORD previous[5];
    DWORD frame=GAME(DWORD,0xb42768);
    double delta=*step;
    if (frame-previous[axis]!=1) residual[axis]=0;
    previous[axis]=frame;
    /* A second draw in the same millisecond has no interpolation
     * interval. Keep the partial step until the clock advances. */
    if (delta==0 && !GAME(DWORD,0xb4276c)) return 0;
    if (delta!=0) delta+=residual[axis];
    int whole;
    /* Match the game's FISTP, including its current x87 rounding mode. */
    __asm__("fistpl %0" : "=m"(whole) : "t"(delta) : "st");
    residual[axis]=delta-whole;
    return whole;
}

/* The sound system supplies shake strength and decays it on simulation
 * ticks. The camera adds five independent impulses every draw. Admit one
 * set per estimated original visit, preserving all ten random draws. */
static void __fastcall shake_gains(float *gains) {
    static DWORD last;
    static float phase;
    DWORD frame=GAME(DWORD,0xb42768);
    int fresh=frame-last!=1 || particle_fraction>=1.f;
    last=frame;
    phase=fresh ? 1.f : phase+particle_fraction;
    int apply=phase>=1.f;
    if (apply) phase-=1.f;
    gains[0]=apply ? 4.75f : 0.f;
    gains[1]=apply ? .75f : 0.f;
    gains[2]=apply ? .25f : 0.f;
}

static void install_battle_timing(void) {
    /* Test the sign of each modular DWORD difference, including the
     * second deadline test during catch-up. JS/JNS ignore signed overflow
     * at bit 31. Equality at the clamp leaves the same timestamp. */
    BattleEdit clock[]={
        {0x4bec2d,6,{0x89,0x3d,0x70,0x27,0xb4,0},{0xe8,0,0,0,0,0x90}},
        {0x4bef80,8,{0x3b,0xf0,0x0f,0x82,0x54,0xff,0xff,0xff},
                    {0x3b,0xf0,0x0f,0x88,0x54,0xff,0xff,0xff}},
        {0x4befc1,4,{0x3b,0xc1,0x77,6},{0x3b,0xc1,0x79,6}},
        {0x4bf0d0,8,{0x3b,0xc1,0x0f,0x82,4,0xfe,0xff,0xff},
                    {0x3b,0xc1,0x0f,0x88,4,0xfe,0xff,0xff}}
    };
    DWORD rel=(DWORD)(uintptr_t)start_battle_clock-0x4bec32u;
    memcpy(clock[0].after+1,&rel,4);
    if (GAME(BattleMillis,0x784328) && apply_battle_edits(clock,sizeof(clock)/sizeof(*clock))) {
        BattleEdit toggle[]={
            {0x4c9211,11,{0x8a,0x15,0x78,0x27,0xb4,0,0x84,0xd2,0x0f,0x94,0xc0},
                         {0xe8,0,0,0,0,0x90,0x90,0x90,0x90,0x90,0x90}},
            {0x4c9809,11,{0x8a,0x15,0x78,0x27,0xb4,0,0x84,0xd2,0x0f,0x94,0xc0},
                         {0xe8,0,0,0,0,0x90,0x90,0x90,0x90,0x90,0x90}}
        };
        for (UINT i=0;i<sizeof(toggle)/sizeof(*toggle);i++) {
            rel=(DWORD)(uintptr_t)toggle_battle_pause-(DWORD)(toggle[i].site+5u);
            memcpy(toggle[i].after+1,&rel,4);
        }
        apply_battle_edits(toggle,sizeof(toggle)/sizeof(*toggle));
    }

    BattleEdit camera[]={
        /* Keep both 100 ms limits. Use real frame milliseconds, including
         * zero, for held controls and the following camera interpolation. */
        {0x4d582f,4,{0x83,0xf8,5,0x57},{0x83,0xf8,0,0x57}},
        {0x4d5e12,10,{0xc7,0x85,0x70,0xff,0xff,0xff,5,0,0,0},
                     {0xc7,0x85,0x70,0xff,0xff,0xff,0,0,0,0}},
        /* The wheel sets a one-frame zoom bit. Save its per-notch step
         * in the unused local at ebp-3. Use 17 ms, the nearest whole-ms
         * step to the original at 60 Hz, for this discrete input only.
         * Preserve the two direction bits and consume the event once. */
        {0x4d59d1,30,
         {0x85,0xc9,0x74,0x1a,0x83,0xf9,1,0x75,4,0x0c,0x40,0xeb,7,0x83,0xf9,2,
          0x75,2,0x0c,0x20,0xc7,5,0x70,0x36,0xb4,0,0,0,0,0},
         {0x88,0x4d,0xfd,0xe3,0x19,0x49,0x75,4,0x0c,0x40,0xeb,5,0x49,0x75,2,
          0x0c,0x20,0x33,0xc9,0x89,0x0d,0x70,0x36,0xb4,0,0xc6,0x45,0xfd,17,0x90}},
        /* Slow movement only. Preserve the ordinary load at 4D5AEE.
         * A slow wheel notch still gets floor(17 / 3) ms. */
        {0x4d5ad6,24,
         {0xb8,0xab,0xaa,0xaa,0xaa,0xf7,0x65,0xf8,0xd1,0xea,0x8b,0xda,
          0x83,0xfb,1,0x73,0x0a,0xc7,0x45,0xf8,1,0,0,0},
         {0xff,0x75,0xf8,0xe8,0,0,0,0,0x59,0x8b,0xd8,0x80,0x7d,0xfd,0,
          0x74,0x0a,0xc6,0x45,0xfd,5,0xeb,4,0x90}},
        /* A wheel pulse overrides the zoom delta only. Keep held panning,
         * rotation, the game's speed preference, multiplier and rounding.
         * The delta is in [0,100], so FILD dword is sufficient. */
        {0x4d5cd0,34,
         {0xd9,5,0x38,0x36,0xb4,0,0x89,0x5d,0xc4,0x89,0x7d,0xc8,0xdf,0x6d,0xc4,
          0xde,0xc9,0xdc,0x0d,0x28,0x95,0x78,0,0xdd,0x5d,0xbc,0x50,0xdd,0x45,
          0xbc,0xdb,0x1c,0x24,0x58},
         {0x80,0x7d,0xfd,0,0x74,4,0x0f,0xb6,0x5d,0xfd,0x53,0xdb,4,0x24,
          0xd8,0x0d,0x38,0x36,0xb4,0,0xdc,0x0d,0x28,0x95,0x78,0,0xdb,0x1c,
          0x24,0x58,0x90,0x90,0x90,0x90}},
        /* Keep EDX = component index (0..4), multiply and store. Replace
         * only the integer conversion with ECX = &step, CALL, result EAX. */
        {0x4d61ab,27,
         {0x8b,0x55,0x84,0xdd,0x45,0x9c,0xdc,0x4c,0xd5,0xa4,0xdd,0x9d,0x40,0xff,
          0xff,0xff,0x50,0xdd,0x85,0x40,0xff,0xff,0xff,0xdb,0x1c,0x24,0x58},
         {0x8b,0x55,0x84,0xdd,0x45,0x9c,0xdc,0x4c,0xd5,0xa4,0xdd,0x9d,0x40,0xff,
          0xff,0xff,0x8d,0x8d,0x40,0xff,0xff,0xff,0xe8,0,0,0,0}},
        /* Three adjacent gain constants at EBP-88h, -84h, -80h. The
         * original pause and fixed-camera branches bypass this block. */
        {0x4d6374,27,
         {0xc7,0x85,0x7c,0xff,0xff,0xff,0,0,0x40,0x3f,0xc7,0x45,0x80,0,0,0x80,
          0x3e,0xc7,0x85,0x78,0xff,0xff,0xff,0,0,0x98,0x40},
         {0x8d,0x8d,0x78,0xff,0xff,0xff,0xe8,0,0,0,0,0xeb,0x0e,
          0x90,0x90,0x90,0x90,0x90,0x90,0x90,0x90,0x90,0x90,0x90,0x90,0x90,0x90}}
    };
    rel=(DWORD)(uintptr_t)slow_camera_delta-0x4d5adeu;
    memcpy(camera[3].after+4,&rel,4);
    rel=(DWORD)(uintptr_t)camera_component-0x4d61c6u;
    memcpy(camera[5].after+23,&rel,4);
    rel=(DWORD)(uintptr_t)shake_gains-0x4d637fu;
    memcpy(camera[6].after+7,&rel,4);
    apply_battle_edits(camera,sizeof(camera)/sizeof(*camera));
}

/* Wine's X11 driver translates a NumLock key press to a digit but
 * reconciles the unshifted navigation key on focus. A digit released
 * in another X11 client can therefore still look down in Win32.
 * Check only already active zoom bindings at lost-device recovery.
 * A later End or Page Down press must not revive a rejected digit. */
static struct {
    int x11;
    DWORD check,blocked;
} keypad;

static DWORD keypad_bit(DWORD key) {
    return key>=VK_NUMPAD0 && key<=VK_NUMPAD9 ? 1u<<(key-VK_NUMPAD0) : 0;
}

/* The timed scroll entry computes a double distance, but 627EAB rounds
 * both projected coordinates on every call. Carry the lost part of each
 * world axis across both input paths. Keep the original FISTP mode, map
 * limits and response to the first press. Never feed a scripted pan. */
static struct {
    int x,z;
    double dx,dz;
} map_pan;

static int pan_coordinate(double point,double *carry,int moving) {
    int value;
    if (moving) point+=*carry;
    __asm__("fistpl %0" : "=m"(value) : "t"(point) : "st");
    if (moving) *carry=point-value;
    return value;
}

static uint64_t __fastcall map_point(const double *x,const double *z,DWORD caller) {
    int old_x=GAME(int,0x799f3c), old_z=GAME(int,0x8d676c);
    int timed=1;
    switch (caller) {
        case 0x6269f7: case 0x626a1a: case 0x626a36: case 0x626a59:
        case 0x626bc6: case 0x626bdd: case 0x626bf4: case 0x626c0b:
        case 0x62e9f5: case 0x62ea04: case 0x62ea21: case 0x62ea34:
            break;
        default: timed=0;
    }
    if (!timed || old_x!=map_pan.x || old_z!=map_pan.z)
        map_pan.dx=map_pan.dz=0;
    /* Leave the last unit against each edge to the original bounds
     * test. An axis sliding along a boundary still keeps its fraction. */
    int along_x=timed && *x>=1 && *x<=32699;
    int along_z=timed && *z>=-24999 && *z<=-1651;
    if (!along_x) map_pan.dx=0;
    if (!along_z) map_pan.dz=0;
    int a=pan_coordinate(*x,&map_pan.dx,along_x && *x!=old_x);
    int b=pan_coordinate(*z,&map_pan.dz,along_z && *z!=old_z);
    /* Predict the coordinates the stock bounds check will keep. An
     * outward step blocked on one axis is not a camera reposition and
     * must not discard the other axis's fraction on the next input. */
    map_pan.x=(*x<=0 || *x>=32700)?old_x:a;
    map_pan.z=(*z<=-25000 || *z>=-1650)?old_z:b;
    return (DWORD)a | ((uint64_t)(DWORD)b<<32);
}

static void install_map_point(void) {
    static const BYTE timed[]={0xe9,0x2b,0x42,0x92,0,0x90};
    if (memcmp(&GAME(BYTE,0x627dd0),timed,sizeof timed)) return;
    /* ECX and EDX address the two doubles. Push the original caller.
     * Restore ESI and EAX for the game's independent axis checks. */
    BattleEdit point={
        0x627eab,18,
        {0x50,0xdd,0x45,0x0c,0xdb,0x1c,0x24,0x58,0x8b,0xf0,
         0x50,0xdd,0x45,0xf8,0xdb,0x1c,0x24,0x58},
        {0x8d,0x4d,0x0c,0x8d,0x55,0xf8,0xff,0x75,0x04,0xe8,
         0,0,0,0,0x89,0xc6,0x89,0xd0}
    };
    DWORD relative=(DWORD)(uintptr_t)map_point-0x627eb9;
    memcpy(point.after+10,&relative,sizeof relative);
    apply_battle_edits(&point,1);
}

static void map_key_reset(void) {
    map_pan.dx=map_pan.dz=0;
    if (keypad.x11 && GAME(DWORD,0xf44064)) {
        DWORD flags=GAME(DWORD,0x8dcca8);
        keypad.check=0;
        if (flags&0x40u)
            keypad.check|=keypad_bit(GAME(DWORD,0x79051c))|keypad_bit(GAME(DWORD,0x790520));
        if (flags&0x80u)
            keypad.check|=keypad_bit(GAME(DWORD,0x790534))|keypad_bit(GAME(DWORD,0x790538));
    }
}

static void map_key_message(UINT message,WPARAM key) {
    if (message==WM_KEYDOWN || message==WM_KEYUP) {
        DWORD bit=keypad_bit((DWORD)key);
        keypad.check&=~bit;
        keypad.blocked&=~bit;
    }
}

static int map_key_down(DWORD key) {
    static const BYTE navigation[10]={
        VK_INSERT,VK_END,VK_DOWN,VK_NEXT,VK_LEFT,VK_CLEAR,VK_RIGHT,VK_HOME,VK_UP,VK_PRIOR
    };
    if (!key || key>=256 || !(GetAsyncKeyState((int)key)&0x8000)) return 0;
    if (keypad.check || keypad.blocked) {
        DWORD bit=keypad_bit(key);
        if (keypad.check&bit) {
            keypad.check&=~bit;
            if (!(GetAsyncKeyState(navigation[key-VK_NUMPAD0])&0x8000))
                keypad.blocked|=bit;
        }
        if (keypad.blocked&bit) return 0;
    }
    return 1;
}

/* The campaign's key-up check skips single bindings when the release
 * arrived in another window. Consult its own primary and alternate keys
 * only for a held zoom request. Leave the shared input flags alone. */
static int map_zoom_key(DWORD at) {
    DWORD main_key=GAME(DWORD,at),alt_key=GAME(DWORD,at+4);
    return map_key_down(main_key) || map_key_down(alt_key);
}

static int map_zoom_direction(DWORD flags) {
    int direction=((flags&0x40u) && map_zoom_key(0x79051c)) ? 1 :
                  ((flags&0x80u) && map_zoom_key(0x790534)) ? -1 : 0;
    DWORD owner=0;
    if (direction) {
        HWND window=GetForegroundWindow();
        if (window) GetWindowThreadProcessId(window,&owner);
    }
    if (!direction || owner!=GetCurrentProcessId() || GAME(DWORD,0xf44064)) return 0;
    return direction;
}

/* Without Campaign Map Scroll Fix keep the original 50-unit increment
 * and its original limit checks. A stale flag alone must never move it. */
static int __cdecl stock_map_zoom(DWORD flags) {
    return 50*map_zoom_direction(flags);
}

static int __cdecl held_map_zoom(DWORD flags) {
    static DWORD previous;
    static int held;
    int direction=map_zoom_direction(flags);
    if (!direction) {
        held=0;
        return 0;
    }
    DWORD now=GAME(BattleMillis,0x784328)();
    DWORD elapsed=now-previous;
    /* Preserve the original first step. Each following millisecond is
     * worth 3 units at the existing pan reference of 60 Hz. */
    int step=(direction==held && elapsed<=100u) ? 3*(int)elapsed : 50;
    previous=now;
    held=direction;
    int level=GAME(int,0x8d6768);
    if (direction>0) {
        if (level>=-1000) return 0;
        if (level>-1000-step) return -1000-level;
        return step;
    }
    if (level<=-5400) return 0;
    if (level<-5400+step) return -5400-level;
    return -step;
}

static void install_held_map_zoom(void) {
    /* Accept only the two verified scroll entry points.
     * Leave wheel input and Persistent Campaign Zoom unchanged.
     * PUSH EBX / CALL / POP ECX / TEST EAX / JZ 626BA9 / JS 626B4F.
     * Continue into the original checks and two-coordinate update. */
    static const BYTE scroll[]={0xe9,0x2b,0x42,0x92,0,0x90};
    BattleEdit edit={
        0x626acb,27,
        {0xf6,0xc3,0x40,0x74,0x64,0xc7,0x45,0xf8,0,0,0,0,0xc7,0x45,0xfc,
         0,0,0x49,0x40,0x50,0xdd,0x45,0xf8,0xdb,0x1c,0x24,0x58},
        {0x53,0xe8,0,0,0,0,0x59,0x85,0xc0,0x0f,0x84,0xcf,0,0,0,0x78,0x73,
         0xeb,8,0x90,0x90,0x90,0x90,0x90,0x90,0x90,0x90}
    };
    static const BYTE stock[]={0x55,0x8b,0xec,0x83,0xec,0x08};
    const BYTE *entry=&GAME(BYTE,0x627dd0);
    int timed=!memcmp(entry,scroll,sizeof(scroll));
    if (timed ? !GAME(BattleMillis,0x784328) : memcmp(entry,stock,sizeof(stock))) return;
    DWORD rel=(DWORD)(uintptr_t)(timed ? held_map_zoom : stock_map_zoom)-0x626ad1u;
    memcpy(edit.after+2,&rel,4);
    apply_battle_edits(&edit,1);
}
