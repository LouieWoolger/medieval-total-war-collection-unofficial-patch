/* The campaign tutorial builds its entire script at 0x60d920. Absolute
 * markers keep those points even when a panel later moves. Resolve only
 * the affected actions here, after layout. Leave the game in charge of
 * direction, sprite placement, progression and click handling. */
typedef struct { int x,y,width,height; } TutorialBox;

static int tutorial_box(uintptr_t at,TutorialBox *box) {
    if (!at) return 0;
    *box=GAME(TutorialBox,at);
    return box->width>0 && box->height>0;
}

/* Event panels have a different layout from parchment buttons. Follow
 * only a single active acceptance seal, never a yes/no pair. 0x56dd40
 * hit-tests this same vector of screen rectangles. */
static int tutorial_seal(uintptr_t panel,TutorialBox *box) {
    if (!panel || GAME(uintptr_t,panel)!=0x78fb74 || !GAME(BYTE,panel+0x20)) return 0;
    uintptr_t first=GAME(uintptr_t,panel+0xd4);
    if (!first || GAME(uintptr_t,panel+0xd8)-first!=4) return 0;
    uintptr_t button=GAME(uintptr_t,first);
    return button && GAME(BYTE,button+0x18) && GAME(uintptr_t,button+0x20)==0x608b00 &&
        GAME(uintptr_t,button+0x24)==panel && tutorial_box(button,box);
}

/* The province-selection lesson points at Northumbria's centre, where
 * the army intercepts clicks. The fort site is still empty at this step.
 * Project it using the same province and camera as the castle markers
 * (615AD8). The retry action supplies the actual region for this map. */
static uintptr_t tutorial_region(uintptr_t script) {
    uintptr_t row=GAME(uintptr_t,GAME(uintptr_t,script+4)+80*4);
    if (!row) return 0;
    uintptr_t actions=GAME(uintptr_t,row+36);
    if (!actions || GAME(uintptr_t,row+40)-actions!=4*4) return 0;
    uintptr_t action=GAME(uintptr_t,actions+12);
    if (!action || GAME(uintptr_t,action)!=0x615880 || GAME(int,action+4)!=1) return 0;
    uintptr_t region=GAME(uintptr_t,action+8),base=GAME(uintptr_t,0xbe6674);
    if (!base || region<base || (region-base)%0x1400 ||
        GAME(uintptr_t,region)!=0x7900fc || GAME(int,region+0x50)!=6) return 0;
    return region;
}

typedef void (__thiscall *TutorialPosition)(void *,int,int,int);
typedef void (__thiscall *TutorialPaint)(void *);
typedef void (__cdecl *TutorialProject)(int,int,int *,int *);

static void tutorial_target(void *marker,uintptr_t script,unsigned step) {
    TutorialBox box;
    int x,y,dir=-1;
    switch (step) {
    case 33: /* initial queue and Please_Click_X */
    case 86: /* Please_Click_X_B */
    case 102: { /* Northumbria: Please_Click_X */
        /* 0x59cd19 repositions the child after script construction. */
        uintptr_t panel=GAME(uintptr_t,0xbe663c);
        if (!panel || GAME(uintptr_t,panel)!=0x790094) return;
        uintptr_t button=GAME(uintptr_t,panel+0x68);
        if (!button || GAME(uintptr_t,button)!=0x78fcc8 ||
            !tutorial_box(button+4,&box)) return;
        /* close_cross.bif has padding. Its red centre is at (9,12).
         * Compensate for the leading pixel of ArrUL or ArrDL. */
        if (box.width!=26 || box.height!=30) break;
        x=box.x+9;
        y=box.y+12;
        y+=y>GAME(int,0x8d01c0) ? 3 : -2;
        goto place;
    }
    case 44:  /* Abandon the Province */
    case 116: { /* Automatically Resolve the Attack */
        /* Use the actual hit rows built with the active font at 62FE04.
         * Place the visible tip inside the trailing edge of that row. */
        uintptr_t panel=GAME(uintptr_t,0xbe666c);
        unsigned row=step==44 ? 2 : 1;
        if (!panel || GAME(uintptr_t,panel)!=0x790818 ||
            GAME(unsigned,panel+0x64)<=row) return;
        uintptr_t rows=GAME(uintptr_t,panel+0x68);
        if (!rows || !tutorial_box(rows+row*0x68+4,&box)) return;
        x=box.x+box.width-(box.width>14 ? 7 : (box.width+1)/2);
        y=box.y+box.height/2+3;
        dir=2;
        goto place;
    }
    case 46: /* Lost_Northu */
    case 69: /* Regained_Northu */
    case 94: /* Fort_Completed_Northu */
        if (!tutorial_seal(GAME(uintptr_t,0xbe6654),&box)) return;
        break;
    case 68: /* Explain_Retreat_Northu */
        if (!tutorial_seal(GAME(uintptr_t,0xbe6658),&box)) return;
        break;
    case 80: {
        uintptr_t region=tutorial_region(script);
        if (!region) return;
        ((TutorialProject)0x54fee0)(GAME(int,region+0x2d4),GAME(int,region+0x2d8),&x,&y);
        if ((unsigned)x>=GAME(unsigned,0x8d01b4) ||
            (unsigned)y>=GAME(unsigned,0x799f78)) return;
        goto place;
    }
    default: return;
    }
    x=box.x+box.width/2;
    y=box.y+box.height/2;
place:
    GAME(TutorialPosition,0x790688)(marker,x,y,dir);
}

static void tutorial_update(void *marker) {
    /* The original script sometimes registers the next instruction
     * before closing the previous event. Only the visible seal at draw
     * time belongs to this page. 617460 updates position and direction
     * without restarting the animation or interfering with the click. */
    uintptr_t script=GAME(uintptr_t,0xb9e260);
    if (script && (uintptr_t)marker==GAME(uintptr_t,0xb9e218) &&
        GAME(uintptr_t,script+8)-GAME(uintptr_t,script+4)==123*4)
        tutorial_target(marker,script,GAME(unsigned,0xb9e228));
}

static void __fastcall tutorial_draw(void *marker,void *unused) {
    (void)unused;
    tutorial_update(marker);
    ((TutorialPaint)0x6170b0)(marker);
}

/* The five map scrolling lessons advance in 616130 when the projected
 * province centre enters a 150 x 180 pixel box (inclusive edges).
 * The keyboard graphic instead used a nearby point and a fixed map
 * distance. All four keys could go dark before the lesson advanced. */
static uintptr_t tutorial_scroll_target(uintptr_t script,unsigned step) {
    if (!script || step>=123) return 0;
    uintptr_t rows=GAME(uintptr_t,script+4);
    if (!rows || GAME(uintptr_t,script+8)-rows!=123*4) return 0;
    uintptr_t row=GAME(uintptr_t,rows+4*step);
    if (!row) return 0;
    uintptr_t conditions=GAME(uintptr_t,row+4);
    if (!conditions || GAME(uintptr_t,row+8)-conditions!=4) return 0;
    uintptr_t gate=GAME(uintptr_t,conditions),base=GAME(uintptr_t,0xbe6674);
    if (!gate || !base || GAME(uintptr_t,gate)!=0x616130) return 0;
    /* The active condition uses this same region array and index. */
    return base+GAME(unsigned,gate+4)*0x1400;
}

static int tutorial_axis(int distance,int tolerance) {
    return distance < -tolerance || distance > tolerance ? distance : 0;
}

static void __cdecl tutorial_scroll(int cx,int cy,int *out_x,int *out_y) {
    uintptr_t marker=GAME(uintptr_t,0xb9e218);
    if (marker && GAME(uintptr_t,marker)==0x79068c && GAME(int,marker+4)==2) {
        uintptr_t region=tutorial_scroll_target(GAME(uintptr_t,0xb9e260),GAME(unsigned,0xb9e228));
        if (region) {
            int x,y;
            ((TutorialProject)0x54fee0)(GAME(int,region+0x22c),GAME(int,region+0x230),&x,&y);
            /* 6175BE subtracts the stored target. Pass the signed error
             * for each axis still outside the box. Both limits exceed
             * the painter's own 50-unit threshold. No input is changed. */
            *out_x=GAME(int,marker+0x24)+tutorial_axis(GAME(int,0x8d01b4)/2-x,75);
            *out_y=GAME(int,marker+0x28)+tutorial_axis(GAME(int,0x8d01b8)/2-y,90);
            return;
        }
    }
    ((TutorialProject)0x54fdb0)(cx,cy,out_x,out_y);
}


static void install_tutorial_pointer(void) {
    /* Only the campaign keyboard diagram and the campaign arrow. */
    redirect((uintptr_t)&GAME(BYTE,0x6175a4),0x54fdb0,(uintptr_t)tutorial_scroll);
    uintptr_t before=0x6170b0,after=(uintptr_t)tutorial_draw;
    change((uintptr_t)&GAME(uintptr_t,0x790678),(const BYTE *)&before,
           (const BYTE *)&after,sizeof after);
}
