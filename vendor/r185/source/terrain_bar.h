/* The unit-counter pass at 4B8000 normally maps the entire 565 target.
 * The 4CCB10 card draws two numeric labels. Preserve the real underlying
 * pixels, including other cards, and keep the game's CPU font renderer.
 * Move the label origins to the matching rows in the smaller surface.
 * No allocation or pointer ever extends above the locked rectangle. */
static int card_rows(BYTE *cards,unsigned count,int width,int height) {
    if (!cards || !count || count>16 || width<800 || height<600) return 0;
    int top=height;
    for (unsigned i=0;i<count;i++) {
        BYTE *p=cards+0x58*i;
        int x=*(int *)(p+8),y=*(int *)(p+12);
        int w=*(int *)(p+16),h=*(int *)(p+20);
        if (*(uintptr_t *)p!=0x78b718 || !*(void **)(p+0x28) ||
            w<=0 || h<=0 || x<0 || x>width-w || y<height/2 || y>height-h)
            return 0;
        /* Retain a full extra card height for overhangs and rounding. */
        if (y-h<top) top=y-h;
    }
    return top>height/2?top:0;
}

static int counters(IDirect3DDevice9 *dev,
                    BYTE *cards,unsigned count,int top,Paint draw) {
    IDirect3DSurface9 *bar=NULL;
    D3DLOCKED_RECT lock;
    RECT part={0,top,WIDTH,HEIGHT};
    int ok=0;
    if (FAILED(D(CreateRenderTarget,WIDTH,HEIGHT-top,D3DFMT_R5G6B5,D3DMULTISAMPLE_NONE,
                 0,TRUE,&bar,NULL))) return 0;
    if (FAILED(D(StretchRect,COLOUR,&part,bar,NULL,D3DTEXF_NONE)) ||
        FAILED(IDirect3DSurface9_LockRect(bar,&lock,NULL,D3DLOCK_NOSYSLOCK))) goto done;
    if (lock.pBits && lock.Pitch>=WIDTH*2) {
        BYTE *bits=BITS;
        int pitch=PITCH, height=HEIGHT;
        BITS=lock.pBits; PITCH=lock.Pitch; HEIGHT=height-top; LOCKED=1;
        for (unsigned i=0;i<count;i++) {
            BYTE *card=cards+0x58*i;
            /* Only Y is rebased. The original paint clears the card's
             * dirty bit, and reads the unit and its current values live. */
            int y=*(int *)(card+12);
            *(int *)(card+12)=y-top;
            draw(card);
            *(int *)(card+12)=y;
        }
        LOCKED=0; HEIGHT=height; PITCH=pitch; BITS=bits;
        ok=1;
    }
    if (FAILED(IDirect3DSurface9_UnlockRect(bar))) ok=0;
    if (ok && FAILED(D(StretchRect,bar,NULL,COLOUR,&part,D3DTEXF_NONE))) ok=0;
done:
    IDirect3DSurface9_Release(bar);
    return ok;
}

static int __fastcall paint_counters(BYTE *panel,void *unused,int mode,void *rgb) {
    (void)unused;
    ((void (*)(int,void *))0x4152d0)(mode,rgb);
    BYTE *model=*(BYTE **)(panel+0x374),*extras=*(BYTE **)(panel+0x908);
    if (model && extras && !extras[0x24] && (label_hook || !*(void **)(panel+0x910)) &&
        plain_frame() && !GAME(BYTE,0x8dcf3c) && GAME(uintptr_t,0x78b72c)==0x4ccb10) {
        unsigned count=*(unsigned *)(model+0x88);
        int top=card_rows(panel+0x388,count,WIDTH,HEIGHT);
        if (top) {
            finish_world();
            if (!LOCKED && !GAME(BYTE,0x986a91) &&
                counters(DEVICE,panel+0x388,count,top,(Paint)0x4ccb10)) return 1;
        }
    }
    ((Render)0x467a90)();
    return 0;
}

static void install_counters(void) {
    const BYTE original[]={0xe8,0xd3,0xd2,0xf5,0xff,0x83,0xc4,8,0xe8,0x8b,0xfa,0xfa,0xff};
    /* Pass EDI as the panel. On success skip only the verified label
     * loop and empty extras list. The game's colour restore runs either way. */
    BYTE code[]={0x8b,0xcf,0xe8,0,0,0,0,0x85,0xc0,0x75,0x50,0x90,0x90};
    DWORD rel=(uintptr_t)paint_counters-0x4b7fff;
    memcpy(code+3,&rel,4);
    change(0x4b7ff8,original,code,sizeof code);
}
