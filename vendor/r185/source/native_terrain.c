/* PE32 Medieval Collection, verified images only. The game owns its surfaces.
 * Release optional GPU event markers before either Reset. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
/* Request SDK declarations for CCD structures. The APIs themselves
 * are loaded dynamically, retaining the XP import set. */
#if _WIN32_WINNT < 0x0601
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#undef WINVER
#define WINVER 0x0601
#endif
#include <windows.h>
#include <d3d9.h>
#include <mmsystem.h>
#include <stdint.h>
#include "terrain_sample.h"

extern int mtw_verified_terrain_host(void);
#define GAME(type, addr) (*(type *)(uintptr_t)(addr))
#define DEVICE GAME(IDirect3DDevice9 *, 0xf44090)
#define D(method,...) IDirect3DDevice9_##method(dev,__VA_ARGS__)
#define TRY(expr) do { if (FAILED(expr)) goto restore; } while (0)
#define INTZ MAKEFOURCC('I','N','T','Z')

typedef struct { float x,y,z,w,u,v; } Vertex;
#include "terrain_geometry.h"
static int shader_supported;

/* The game calls this outside a scene, after rendering the world and
 * before drawing the UI. Read the current texel through its sampler, not
 * a CPU interpretation of vendor-specific depth storage. */
/* Preserve the original integer for the other consumers. The projection
 * used by the game stores 100 / view_distance, with 65536 codes per unit.
 * Carry the fraction across the one synchronous read and unprojection. */
static float projection_depth;

/* The original lock at F3D5EE uses the current surface at F440DC.
 * A reset can leave no surface. Read only a successful, in-bounds lock.
 * When the rasterizer confirms a shared edge, retain the fraction from
 * this frame. A different visible occluder takes precedence. */
static int read_d16(int x,int y,DWORD *sample) {
    IDirect3DSurface9 *surface=GAME(IDirect3DSurface9 *,0xf440dc);
    D3DLOCKED_RECT lock;
    D3DSURFACE_DESC desc;
    if (!surface || FAILED(IDirect3DSurface9_GetDesc(surface,&desc)) ||
        desc.Format!=D3DFMT_D16_LOCKABLE || (UINT)x>=desc.Width || (UINT)y>=desc.Height ||
        FAILED(IDirect3DSurface9_LockRect(surface,&lock,NULL,
               D3DLOCK_READONLY|D3DLOCK_NOSYSLOCK|D3DLOCK_NO_DIRTY_UPDATE))) return 0;
    int valid=lock.pBits && lock.Pitch>0 && (UINT)x<(UINT)lock.Pitch/2;
    if (valid) *sample=((WORD *)((BYTE *)lock.pBits+y*lock.Pitch))[x];
    return SUCCEEDED(IDirect3DSurface9_UnlockRect(surface)) && valid;
}
static DWORD WINAPI sample_depth(int x, int y) {
    IDirect3DDevice9 *dev = DEVICE;
    IDirect3DTexture9 *tex = GAME(IDirect3DTexture9 *,0xf440d8);
    IDirect3DSurface9 *rt = NULL, *depth = NULL, *one = NULL;
    IDirect3DStateBlock9 *saved = NULL;
    IDirect3DPixelShader9 *ps = NULL;
    int width = GAME(int,0xf440c8), height = GAME(int,0xf440cc);
    D3DLOCKED_RECT lock;
    D3DVIEWPORT9 vp = {0,0,1,1,0,1}, oldvp;
    DWORD result = 0;
    float u,v;
    int restored=1,read_ok=0;
    float actual=0,hit=current_ground(dev,x,y);
    projection_depth=0;
    if (!dev || x<0 || y<0 || x>=width || y>=height ||
        FAILED(IDirect3DDevice9_TestCooperativeLevel(dev))) return 0;
    if (!hit && (ground.sky || ground.zero_sky) && !ground.uncertain) return 0;
    if (hit && !ground.uncertain) {
        projection_depth=hit*65536.f;
        return (DWORD)(hit*65535.f+0.5f);
    }
    if (GAME(DWORD,0xf440c4) != INTZ || !tex || !shader_supported) {
        if (GAME(DWORD,0xf440c4)==D3DFMT_D16_LOCKABLE) {
            DWORD legacy=0;
            int sampled=read_d16(x,y,&legacy);
            if (FAILED(IDirect3DDevice9_TestCooperativeLevel(dev))) return 0;
            if (sampled) {
                /* A cleared pixel or the other reserved endpoint is a
                 * definite miss. Only an unavailable read may fall back. */
                if (!legacy || legacy==65535u) return 0;
                int agrees=hit && (DWORD)(hit*65535.f+0.5f)==legacy;
                if (!agrees && legacy==ground.sky) return 0;
                projection_depth=agrees ? hit*65536.f : (float)legacy;
                return legacy;
            }
        }
        if (!hit) return 0;
        projection_depth=hit*65536.f;
        return (DWORD)(hit*65535.f+0.5f);
    }
    u = ((float)x + 0.5f) / width;
    v = ((float)y + 0.5f) / height;
    Vertex tri[] = {{-1,-1,0,1,u,v},{3,-1,0,1,u,v},{-1,3,0,1,u,v}};
    TRY(D(GetViewport,&oldvp));
    TRY(D(GetRenderTarget,0,&rt));
    TRY(D(GetDepthStencilSurface,&depth));
    TRY(D(CreateRenderTarget,1,1,D3DFMT_R32F,D3DMULTISAMPLE_NONE,0,TRUE,&one,NULL));
    TRY(D(CreatePixelShader,(const DWORD *)terrain_sample,&ps));
    TRY(D(CreateStateBlock,D3DSBT_ALL,&saved));
    TRY(D(SetDepthStencilSurface,NULL));
    TRY(D(SetRenderTarget,0,one));
    TRY(D(SetViewport,&vp));
    TRY(D(SetVertexShader,NULL));
    TRY(D(SetFVF,D3DFVF_XYZRHW|D3DFVF_TEX1));
    TRY(D(SetPixelShader,ps));
    TRY(D(SetTexture,0,(IDirect3DBaseTexture9 *)tex));
    TRY(D(SetSamplerState,0,D3DSAMP_MINFILTER,D3DTEXF_POINT));
    TRY(D(SetSamplerState,0,D3DSAMP_MAGFILTER,D3DTEXF_POINT));
    TRY(D(SetSamplerState,0,D3DSAMP_MIPFILTER,D3DTEXF_NONE));
    TRY(D(SetRenderState,D3DRS_ZENABLE,FALSE));
    TRY(D(SetRenderState,D3DRS_ALPHABLENDENABLE,FALSE));
    TRY(D(SetRenderState,D3DRS_ALPHATESTENABLE,FALSE));
    TRY(D(SetRenderState,D3DRS_SCISSORTESTENABLE,FALSE));
    TRY(D(SetRenderState,D3DRS_STENCILENABLE,FALSE));
    TRY(D(SetRenderState,D3DRS_FOGENABLE,FALSE));
    TRY(D(SetRenderState,D3DRS_COLORWRITEENABLE,15));
    TRY(D(SetRenderState,D3DRS_CULLMODE,D3DCULL_NONE));
    /* The texel must be written even if the caller drew wireframes or
     * points. The state block restores the previous fill mode. */
    TRY(D(SetRenderState,D3DRS_FILLMODE,D3DFILL_SOLID));
    TRY(IDirect3DDevice9_BeginScene(dev));
    HRESULT draw = D(DrawPrimitiveUP,D3DPT_TRIANGLELIST,1,tri,sizeof(Vertex));
    HRESULT end = IDirect3DDevice9_EndScene(dev);
    TRY(draw);
    TRY(end);
    TRY(IDirect3DSurface9_LockRect(one,&lock,NULL,D3DLOCK_READONLY|D3DLOCK_NOSYSLOCK));
    if (lock.pBits && lock.Pitch>=4) {
        actual=*(float *)lock.pBits;
        read_ok=(actual>=0 && actual<=1);
    }
    if (FAILED(IDirect3DSurface9_UnlockRect(one))) read_ok=0;
restore:
    if (saved) {
        /* Attempt all restores even after a failed call. */
        if (FAILED(D(SetTexture,0,NULL))) restored=0;
        if (FAILED(D(SetRenderTarget,0,rt))) restored=0;
        if (FAILED(D(SetDepthStencilSurface,depth))) restored=0;
        if (FAILED(IDirect3DStateBlock9_Apply(saved))) restored=0;
        if (FAILED(D(SetViewport,&oldvp))) restored=0;
        IDirect3DStateBlock9_Release(saved);
    }
    if (ps) IDirect3DPixelShader9_Release(ps);
    if (one) IDirect3DSurface9_Release(one);
    if (depth) IDirect3DSurface9_Release(depth);
    if (rt) IDirect3DSurface9_Release(rt);
    if (!restored || FAILED(IDirect3DDevice9_TestCooperativeLevel(dev))) return 0;
    if (!read_ok) actual=hit;
    if (actual>0 && actual<1) {
        result=(DWORD)(actual*65535.f+0.5f);
        if (read_ok && ground.sky && result==ground.sky &&
            (!hit || (DWORD)(hit*65535.f+0.5f)!=result)) return 0;
        projection_depth=actual*65536.f;
    }
    return result;
}

/* 411E52 acquires and immediately releases the colour target with no
 * intervening memory access. Preserve the original EndScene boundary. */
static void finish_world(void) {
    if (!GAME(BYTE,0x986a90) && GAME(BYTE,0x986a91)) {
        IDirect3DDevice9 *dev = DEVICE;
        if (dev && SUCCEEDED(IDirect3DDevice9_EndScene(dev))) {
            GAME(BYTE,0x986a91) = 0;
            return;
        }
        ((void (*)(void))0x467a90)();
    }
}

/* A minimap update writes an opaque 565 rectangle. Use the game's
 * system-memory colour staging surface and upload precisely that rectangle.
 * Other widgets and saved-background rendering retain their normal locks. */
#define COLOUR GAME(IDirect3DSurface9 *,0xf44094)
#define BITS GAME(BYTE *,0x8d0248)
#define PITCH GAME(int,0x8d0244)
#define LOCKED GAME(BYTE,0x986a90)
#define WIDTH GAME(int,0x8d01b4)
#define HEIGHT GAME(int,0x8d01b8)
typedef void (__thiscall *Paint)(BYTE *);
typedef void (*Render)(void);
static int plain_frame(void) {
    return DEVICE && COLOUR && !LOCKED && !GAME(int,0xf440b4) &&
        !GAME(int,0x8d671c) && !GAME(int,0x8dce48) && !GAME(int,0x8d01b0) &&
        WIDTH == GAME(int,0xf440a4) && HEIGHT == GAME(int,0xf440a8);
}

/* Only an opaque image copy is eligible. Capture the actual clipped
 * destination supplied by the button renderer, including alternate art. */
typedef void (*CopyRows)(const void *,int,void *,int,int,int);
static BYTE *button_base;
static RECT button_rect;
static unsigned button_copies;
static void copy_rows(const void *src,int source_pitch,void *dst,int pitch,int w,int h) {
    if (button_base && pitch==PITCH && pitch>0 &&
        (uintptr_t)dst >= (uintptr_t)button_base) {
        uintptr_t offset=(uintptr_t)dst-(uintptr_t)button_base;
        int x=(offset%pitch)/2,y=offset/pitch;
        if (x>=0 && y>=0 && w>0 && h>0 && x+w<=WIDTH && y+h<=HEIGHT) {
            button_rect=(RECT){x,y,x+w,y+h};
            ++button_copies;
        }
    }
    ((CopyRows)0x73bdb1)(src,source_pitch,dst,pitch,w,h);
}

static int resume_loading(void);

/* Loading the five sky faces samples the weather at battle time + 3000.
 * Repeating that forecast inside 40CB62 can select a different set even
 * while paused. Remember only the game's static folder names. A normal
 * load (including the weather change at 45596C) always selects afresh. */
static int restoring_battle;
static const char *sky_folder(DWORD owner,const char *land,const char *weather,
                              const char *season) {
    static DWORD previous;
    static const char *terrain,*climate,*folder;
    if (restoring_battle && owner && previous==owner &&
        terrain==land && climate==season) return folder;
    previous=owner;
    terrain=land;
    climate=season;
    folder=weather;
    return weather;
}

typedef int (__cdecl *SkyFormat)(char *,const char *,...);
static int __cdecl sky_name(char *out,const char *format,const char *land,
                            const char *weather,const char *season,const char *face) {
    weather=sky_folder(GAME(DWORD,0x960df4),land,weather,season);
    return ((SkyFormat)0x76d2a3)(out,format,land,weather,season,face);
}

/* On focus return, 40CB67 resets the fog to the startup sky. In a
 * paused battle the weather update at 456B7F cannot run until play
 * resumes. Restore the last colour packed by the game's own setter. */
static int resume_battle(void) {
    DWORD fog=GAME(DWORD,0x992de8);
    int saved=restoring_battle;
    restoring_battle=1;
    int result=resume_loading();
    restoring_battle=saved;
    if (fog!=GAME(DWORD,0x992de8) && GAME(void *,0x8dccf8) &&
        !GAME(DWORD,0x8b8c34))
        ((void (__cdecl *)(int,int,int))0x469790)(
            (fog>>16)&255,(fog>>8)&255,fog&255);
    return result;
}

/* The HUD paints the execution button before the battle message list
 * (4C8D48, 4C8D6F). Keep just its visible bounds for this pass, including
 * the bevel added by 4C3760. The same widget can use either upload path. */
static struct { RECT button; int raised; } reinforcements;
static void execution_bounds(const BYTE *widget) {
    int x=*(const int *)(widget+8), y=*(const int *)(widget+12);
    int w=*(const int *)(widget+16), h=*(const int *)(widget+20);
    int rim=*(const int *)(widget+0x1c);
    if (rim>=0 && x>=rim && x<=WIDTH && y>=rim && y<=HEIGHT &&
        w>0 && w<=WIDTH-x-rim && h>0 && h<=HEIGHT-y-rim)
        reinforcements.button=(RECT){x-rim,y-rim,x+w+rim,y+h+rim};
}

/* 43B0C5 queues three localized entries, bottom first. Each 408120
 * call subtracts the measured, wrapped height from the shared bottom
 * and draws at x=1. Reserve space once, then let that same code stack
 * the remaining rows. A raised group may finish across the midline. */
typedef void (__thiscall *MessageDraw)(BYTE *,void *,int *);
static void __fastcall battle_message(BYTE *message,int *bottom,void *font,int midline) {
    uintptr_t methods=*(uintptr_t *)message;
    RECT box=reinforcements.button;
    int visible=*bottom>midline;
    if (box.right>1 && methods==0x7846d4) {
        DWORD key=*(DWORD *)(message+0x3c);
        int width=*(int *)(message+0x14), height=*(int *)(message+0x18);
        if (key==0x95e9bc || key==0x95e9b8 || key==0x95e9b4) {
            int edge=box.top-3;
            if (visible && width>0 && width>=box.left && height>0 &&
                height<edge && *bottom>edge) {
                *bottom=edge;
                reinforcements.raised=1;
            }
            visible|=reinforcements.raised;
        }
    }
    if (visible) GAME(MessageDraw,methods+8)(message,font,bottom);
}

/* Sicily can advance to the next instruction while the player is
 * deciding whether to quit. The game inserts it ahead of the modal.
 * It paints back to front and takes clicks from the front. Restore the
 * ordinary order of this pair before painting, leaving both panels and
 * the owning list nodes alive. Never change lesson or pause state. */
typedef struct PanelNode {
    struct PanelNode *next,*prev;
    void *panel;
} PanelNode;
typedef void (__thiscall *LayerPass)(void *,int);
static void __fastcall battle_layers(BYTE *stack,uintptr_t *methods) {
    memset(&reinforcements,0,sizeof reinforcements);
    if (GAME(BYTE,0xb428d1) && (uintptr_t)methods==0x78b438) {
        PanelNode *head=*(PanelNode **)(stack+8);
        PanelNode *first=head->next;
        if (first!=head && first->next!=head && first->panel &&
            first->next->panel && *(uintptr_t *)first->next->panel==0x78af5c) {
            void *prompt=first->panel;
            uintptr_t update=(*(uintptr_t **)prompt)[6];
            if (update==0x4f8780 || update==0x4f8f70) {
                first->panel=first->next->panel;
                first->next->panel=prompt;
            }
        }
    }
    ((LayerPass)methods[1])(stack,4);
}

/* The execution button is followed immediately by a centered label.
 * Its icon upload alone is insufficient. Reuse the very same staging
 * pixels for the game's formatted text, preserving its font and position.
 * No surface reference or lock crosses a game call boundary. */
static int label_hook, label_staged;
typedef void (__thiscall *FontDraw)(void *,const char *,int,int,int,int,int);
static void __fastcall draw_total(void *font,void *unused,const char *text,
                                 int x,int y,int a,int b,int c) {
    (void)unused;
    FontDraw draw=(FontDraw)0x4156e0;
    IDirect3DDevice9 *dev=DEVICE;
    IDirect3DSurface9 *stage=GAME(IDirect3DSurface9 *,0xf44098);
    int staged=label_staged;
    label_staged=0;
    if (staged && stage && plain_frame() && !GAME(BYTE,0x986a91) &&
        !GAME(BYTE,0x8dcf3c) && x>=button_rect.left && x<button_rect.right &&
        y>=button_rect.top && y<button_rect.bottom) {
        D3DLOCKED_RECT lock;
        if (SUCCEEDED(IDirect3DSurface9_LockRect(stage,&lock,NULL,D3DLOCK_NOSYSLOCK))) {
            BYTE *bits=BITS;
            int pitch=PITCH;
            BITS=lock.pBits; PITCH=lock.Pitch; LOCKED=1;
            draw(font,text,x,y,a,b,c);
            LOCKED=0; PITCH=pitch; BITS=bits;
            POINT where={button_rect.left,button_rect.top};
            if (SUCCEEDED(IDirect3DSurface9_UnlockRect(stage)) &&
                SUCCEEDED(D(UpdateSurface,stage,&button_rect,COLOUR,&where))) return;
        }
    }
    if (!LOCKED) ((Render)0x467a90)();
    draw(font,text,x,y,a,b,c);
}

static void __fastcall paint_widget(BYTE *widget,uintptr_t caller) {
    IDirect3DDevice9 *dev=DEVICE;
    IDirect3DSurface9 *stage=GAME(IDirect3DSurface9 *,0xf44098);
    Paint paint=(*(Paint **)widget)[5];
    int execution=caller==0x4b80a1;
    int labelled=execution && label_hook;
    if (execution && *(uintptr_t *)widget==0x78ba10 &&
        (uintptr_t)paint==0x4d8ec0) execution_bounds(widget);
    label_staged=0;
    if ((caller==0x4ceae9 || labelled) && (uintptr_t)paint==0x4d8ec0 &&
        stage && plain_frame() &&
        *(uintptr_t *)widget==0x78ba10 && !button_base) {
        D3DLOCKED_RECT lock;
        finish_world();
        if (!LOCKED && SUCCEEDED(IDirect3DSurface9_LockRect(stage,&lock,NULL,D3DLOCK_NOSYSLOCK))) {
            BYTE *bits=BITS;
            int pitch=PITCH;
            BITS=button_base=lock.pBits; PITCH=lock.Pitch; LOCKED=1;
            button_copies=0;
            paint(widget);
            button_base=NULL;
            LOCKED=0; PITCH=pitch; BITS=bits;
            POINT where={button_rect.left,button_rect.top};
            if (SUCCEEDED(IDirect3DSurface9_UnlockRect(stage)) && button_copies==1 &&
                SUCCEEDED(D(UpdateSurface,stage,&button_rect,COLOUR,&where))) {
                label_staged=labelled;
                return;
            }
        }
    }
    if ((uintptr_t)paint==0x4d16c0 && stage && plain_frame() &&
        !widget[0x50] && !*(int *)(widget+0x54) && *(void **)(widget+0xb4)) {
        int x=*(int *)(widget+8), y=*(int *)(widget+12)+*(int *)(widget+0x3c);
        int w=*(int *)(widget+0xa8), h=*(int *)(widget+0xac);
        RECT area={x,y,x+w,y+h};
        POINT point={x,y};
        D3DLOCKED_RECT lock;
        if (x>=0 && y>=0 && w>0 && h>0 && x+w<=WIDTH && y+h<=HEIGHT) {
            finish_world();
            if (!LOCKED && SUCCEEDED(IDirect3DSurface9_LockRect(stage,&lock,NULL,D3DLOCK_NOSYSLOCK))) {
                BYTE *bits=BITS;
                int pitch=PITCH;
                BITS=lock.pBits; PITCH=lock.Pitch; LOCKED=1;
                paint(widget);
                LOCKED=0; PITCH=pitch; BITS=bits;
                IDirect3DSurface9_UnlockRect(stage);
                if (SUCCEEDED(D(UpdateSurface,stage,&area,COLOUR,&point))) return;
            }
        }
    }
    ((Render)0x467a90)();
    paint(widget);
}

/* The plain 405CE0 sprite loop (406083) copies nonzero RGB565 words
 * verbatim. Let the engine paint its own sprite on a cleared system-memory
 * rectangle. Only upload the opaque spans so the GPU background stays put.
 * Blended sprites, the debug cross and alternate cursors still need the
 * original drawing path. There is no retained surface across frames. */
static HRESULT upload_spans(IDirect3DDevice9 *dev,IDirect3DSurface9 *stage,
                            RECT rect,const uint64_t *mask) {
    for (int y=rect.top;y<rect.bottom;++y) {
        uint64_t bits=mask[y-rect.top];
        int x=rect.left;
        while (bits) {
            while (!(bits&1)) { bits>>=1; ++x; }
            int left=x;
            do { bits>>=1; ++x; } while (bits&1);
            RECT run={left,y,x,y+1};
            POINT point={left,y};
            HRESULT hr=D(UpdateSurface,stage,&run,COLOUR,&point);
            if (FAILED(hr)) return hr;
        }
    }
    return D3D_OK;
}
static int sprite_bounds(RECT *r,int x,int y,const int *icon,int width,int height) {
    if (!icon || !icon[4] || icon[14]!=1 || ((const BYTE*)icon)[0x54] ||
        icon[0]<=0 || icon[0]>64 || icon[1]<=0 || icon[1]>64 ||
        (unsigned)icon[2]>64 || (unsigned)icon[3]>64 ||
        x<0 || y<0 || x>=width || y>=height) return 0;
    int left=x-icon[2],top=y-icon[3];
    int right=left+icon[0],bottom=top+icon[1];
    *r=(RECT){left<0?0:left,top<0?0:top,right>width?width:right,bottom>height?height:bottom};
    return r->left<r->right && r->top<r->bottom;
}
/* 4C9498 copies the last hover record, even when a later mouse message
 * already names a different pixel. The first restored frame can finish
 * before that message arrives. Keep matching, ordinary clicks immediate.
 * A stale press uses the next normal battle hit test, one point per frame. */
typedef BYTE (__cdecl *BattleInput)(UINT,WPARAM,LPARAM);
typedef struct {
    UINT message;
    WPARAM flags;
    LPARAM point;
} ResumeEvent;
static struct {
    DWORD owner,last_owner,last_frame,formation;
    UINT head,count;
    int sampled,x,y;
    ResumeEvent events[16];
} resume_click;
static int active_window(HWND hwnd);

static int same_battle(void) {
    return resume_click.owner && GAME(DWORD,0xb42988)==resume_click.owner &&
           !GAME(DWORD,0xf44064) && !GAME(int,0x8dcca0) && !GAME(int,0x8dcca4) &&
           GAME(int,0x8b8c34)!=1 && GAME(int,0x8b8c34)!=3 &&
           !GAME(DWORD,0x95eb28) && !GAME(DWORD,0x95eb2c) &&
           active_window(GAME(HWND,0xf44060));
}

static ResumeEvent *queued_event(UINT index) {
    const UINT capacity=sizeof(resume_click.events)/sizeof(ResumeEvent);
    return &resume_click.events[(resume_click.head+index)%capacity];
}

static int current_hit(LPARAM p) {
    return GAME(int,0xb42944)==(short)LOWORD(p) && GAME(int,0xb42948)==(short)HIWORD(p);
}

/* 4C9B10 dispatches to the first input listener in a battle. Only
 * 4CBCC0 draws an army formation using the current terrain hit. Selection
 * boxes, camera movement, the unit bar and other listeners keep raw input. */
static DWORD formation_listener(void) {
    DWORD owner=GAME(DWORD,0xb42988);
    if (!owner || owner!=resume_click.last_owner || GAME(int,0xb428f0)!=0 ||
        GAME(DWORD,owner)!=0x78b438) return 0;
    DWORD head=GAME(DWORD,owner+8);
    if (!head) return 0;
    DWORD first=GAME(DWORD,head);
    if (!first || first==head) return 0;
    DWORD object=GAME(DWORD,first+8);
    if (!object) return 0;
    DWORD table=GAME(DWORD,object);
    return table && GAME(DWORD,table+16)==0x4cbcc0 ? object : 0;
}

/* A complete flick can arrive as a press and release without a
 * separate motion. Keep the game's own drag threshold at 4C95B0. */
static int missing_motion(LPARAM point) {
    return !GAME(BYTE,0xb428ee) &&
           (GAME(int,0xb428fc)!=LOWORD(point) || GAME(int,0xb42900)!=HIWORD(point));
}

static BYTE __cdecl battle_input(UINT message,WPARAM flags,LPARAM point) {
    /* The release at 4CBCAA commits the last preview. If a move arrives
     * before its hit was projected, let the same preview run on the next
     * normal hit instead. Keep only the newest point while dragging. */
    int move=message==WM_MOUSEMOVE && (flags&MK_LBUTTON);
    int end=message==WM_LBUTTONUP && point;
    if ((move || end) && GAME(int,0xb428f0)==0 &&
        LOWORD(point)<WIDTH && HIWORD(point)<HEIGHT &&
        (!resume_click.count || (resume_click.count==1 && queued_event(0)->message==WM_MOUSEMOVE)) &&
        (resume_click.count || !current_hit(point) || (end && missing_motion(point))) &&
        GAME(DWORD,0xb42768)-resume_click.last_frame<=1) {
        resume_click.owner=resume_click.last_owner;
        if (same_battle()) {
            DWORD drag=formation_listener();
            if (drag) {
                resume_click.formation=drag;
                *queued_event(0)=(ResumeEvent){WM_MOUSEMOVE,flags|MK_LBUTTON,point};
                resume_click.count=1;
                if (end) {
                    *queued_event(1)=(ResumeEvent){WM_LBUTTONUP,flags,point};
                    resume_click.count=2;
                }
                return 1;
            }
        }
        resume_click.owner=resume_click.count=0;
    }
    if (message>=WM_LBUTTONDOWN && message<=WM_RBUTTONDBLCLK) {
        int up=message==WM_LBUTTONUP || message==WM_RBUTTONUP;
        int idle=GAME(int,0xb428f0)==2;
        /* Only arm this path in a battle that actually rendered a cursor.
         * Do not retain a press across a change of handler, scene or focus. */
        if (!resume_click.owner && idle && !up && !current_hit(point) &&
            GAME(DWORD,0xb42768)-resume_click.last_frame<=1 &&
            LOWORD(point)<WIDTH && HIWORD(point)<HEIGHT)
            resume_click.owner=resume_click.last_owner;
        if (resume_click.owner && !same_battle()) {
            resume_click.owner=0;
            resume_click.count=0;
        }
        if (resume_click.owner && (idle || resume_click.count)) {
            if (up && !resume_click.count) {
                /* 40CBAB posts idle releases which can open a unit panel. */
                if (!point && !flags) return 1;
            } else {
                /* Reserve the last slot for a release when input outruns
                 * rendering. Never overwrite an earlier gesture. */
                const UINT capacity=sizeof(resume_click.events)/sizeof(ResumeEvent);
                if (resume_click.count<capacity-(up ? 0u : 1u))
                    *queued_event(resume_click.count++)=(ResumeEvent){message,flags,point};
                return 1;
            }
        }
    }
    return ((BattleInput)0x4bf920)(message,flags,point);
}

/* A fast drag can move the real pointer between receipt and projection.
 * Let the game build its complete hit (including units and UI) at the
 * queued point. No cursor warp, extra readback or second render pass. */
static void begin_hit(void) {
    if (resume_click.count && same_battle()) {
        LPARAM p=queued_event(0)->point;
        if (LOWORD(p)<WIDTH && HIWORD(p)<HEIGHT &&
            (GAME(int,0x8d686c)!=LOWORD(p) || GAME(int,0x8d6868)!=HIWORD(p))) {
            resume_click.sampled=1;
            resume_click.x=GAME(int,0x8d686c);
            resume_click.y=GAME(int,0x8d6868);
            GAME(int,0x8d686c)=LOWORD(p);
            GAME(int,0x8d6868)=HIWORD(p);
        }
    }
    ((Render)0x4c86e0)();
}

static void finish_resume(void) {
    BattleInput deliver=(BattleInput)0x4bf920;
    UINT count=resume_click.count;
    LPARAM point=queued_event(0)->point;
    DWORD owner=resume_click.owner;
    UINT first=queued_event(0)->message;
    int release=first==WM_LBUTTONUP || first==WM_RBUTTONUP;
    if (count && same_battle() && current_hit(point) &&
        (release || first==WM_MOUSEMOVE || GAME(int,0xb428f0)==2)) {
        UINT n=0;
        while (n<count && queued_event(n)->point==point &&
               GAME(DWORD,0xb42988)==owner && !GAME(DWORD,0xf44064)) {
            ResumeEvent e=*queued_event(n++);
            /* A stale press and its release can both predate the first
             * projection. The press installed the listener on a prior frame. */
            if (n==1 && e.message==WM_LBUTTONUP && e.point &&
                missing_motion(e.point) && formation_listener())
                deliver(WM_MOUSEMOVE,e.flags|MK_LBUTTON,e.point);
            if (e.message!=WM_MOUSEMOVE || formation_listener()==resume_click.formation)
                deliver(e.message,e.flags,e.point);
            /* A release can open a dialog or transfer focus without
             * replacing the battle listener. Recheck before replaying
             * another gesture at this same pixel. */
            if (n<count && (e.message==WM_LBUTTONUP || e.message==WM_RBUTTONUP) &&
                !same_battle()) count=n;
        }
        if (n<count && same_battle()) {
            /* A flick can be queued before the press has installed the
             * formation listener. Remember who owns its later release. */
            if (queued_event(n)->message==WM_LBUTTONUP)
                resume_click.formation=formation_listener();
            resume_click.head+=n;
            resume_click.count=count-n;
        } else resume_click.count=0;
    } else {
        /* The press has already reached the game. If projection failed,
         * leave its last good preview in place and let the same listener
         * finish the gesture. Never leave the left button held. */
        UINT next=first==WM_MOUSEMOVE ? 1u : 0u;
        if (count>next && queued_event(next)->message==WM_LBUTTONUP &&
            resume_click.formation && same_battle() &&
            formation_listener()==resume_click.formation) {
            ResumeEvent up=*queued_event(next);
            deliver(up.message,up.flags,up.point);
        }
        resume_click.count=0;
    }
    if (resume_click.sampled) {
        if (GAME(int,0x8d686c)==LOWORD(point) && GAME(int,0x8d6868)==HIWORD(point)) {
            GAME(int,0x8d686c)=resume_click.x;
            GAME(int,0x8d6868)=resume_click.y;
        }
        resume_click.sampled=0;
    }
    if (!resume_click.count) resume_click.owner=0;
}

/* A tooltip's antialiased font needs its true 565 background. The game
 * has already measured and placed it by this call. Keep the full-sized
 * system-memory pitch and original coordinates, but fetch only the area
 * underneath the cursor and its text. */
typedef void (__thiscall *CursorText)(int *,DWORD,int);
/* Only armed during the synchronous cursor draw. A missing or unexpected
 * text pass discards the staged result and retries the original draw. */
enum { CURSOR_IDLE, CURSOR_EXPECT_TEXT, CURSOR_COMPLETE, CURSOR_RETRY };
static int cursor_hook,cursor_label;
static RECT cursor_area;

static int cursor_background(IDirect3DDevice9 *dev,const int *box) {
    int x=box[1],y=box[2],w=box[3],h=box[4];
    /* Only the game's left-aligned tooltip, in the normal bitmap font.
     * Leave extra space around the measured lines for glyph bearings. */
    if (box[0]!=0x7846e4 || box[6]!=1 || w<=0 || h<=0 || w>WIDTH || h>HEIGHT ||
        x<0 || y<0 || x>WIDTH-w || y>HEIGHT-h) return 0;
    RECT icon=cursor_area,part=icon;
    if (x-16<part.left) part.left=x<16?0:x-16;
    if (y-16<part.top) part.top=y<16?0:y-16;
    if (x+w+16>part.right) part.right=x+w+16>WIDTH?WIDTH:x+w+16;
    if (y+h+16>part.bottom) part.bottom=y+h+16>HEIGHT?HEIGHT:y+h+16;
    int width=part.right-part.left, height=part.bottom-part.top;
    if (width>768 || height>512) return 0;
    IDirect3DSurface9 *local=NULL;
    D3DLOCKED_RECT copy;
    int ok=0;
    if (FAILED(D(CreateRenderTarget,width,height,D3DFMT_R5G6B5,D3DMULTISAMPLE_NONE,
                 0,TRUE,&local,NULL))) return 0;
    if (SUCCEEDED(D(StretchRect,COLOUR,&part,local,NULL,D3DTEXF_NONE)) &&
        SUCCEEDED(IDirect3DSurface9_LockRect(local,&copy,NULL,D3DLOCK_READONLY|D3DLOCK_NOSYSLOCK))) {
        if (copy.pBits && copy.Pitch>=width*2) {
            for (int row=part.top;row<part.bottom;row++) {
                const WORD *from=(const WORD *)((BYTE *)copy.pBits+(row-part.top)*copy.Pitch);
                WORD *to=(WORD *)(BITS+row*PITCH)+part.left;
                if (row<icon.top || row>=icon.bottom) memcpy(to,from,2*width);
                else {
                    int left=icon.left-part.left,right=icon.right-part.left;
                    memcpy(to,from,2*left);
                    for (int i=left;i<right;i++) if (!to[i]) to[i]=from[i];
                    memcpy(to+right,from+right,2*(width-right));
                }
            }
            cursor_area=part;
            ok=1;
        }
        if (FAILED(IDirect3DSurface9_UnlockRect(local))) ok=0;
    }
    IDirect3DSurface9_Release(local);
    return ok;
}
static void __fastcall cursor_text(int *box,void *unused,DWORD colour,int shadow) {
    (void)unused;
    if (cursor_label) {
        if (cursor_label!=CURSOR_EXPECT_TEXT || shadow!=-1 || !cursor_background(DEVICE,box)) {
            cursor_label=CURSOR_RETRY;
            return;
        }
        cursor_label=CURSOR_COMPLETE;
    }
    ((CursorText)0x4d7840)(box,colour,shadow);
}

/* A small readback saves bandwidth, but on some drivers a separate
 * render target costs more than the original lock. Time alternate real
 * tooltip draws at this resolution. Never wait, draw twice for timing or
 * change the frame schedule. Require a clear win in six of eight pairs. */
enum { TOOLTIP_SAMPLES=16 };
static struct {
    int width,height,samples,wins;
    LONGLONG original;
} tooltip_cost;

static void tooltip_sample(LONGLONG ticks) {
    if (!(tooltip_cost.samples&1)) tooltip_cost.original=ticks;
    else if (ticks>0 && ticks<tooltip_cost.original-tooltip_cost.original/5)
        ++tooltip_cost.wins;
    ++tooltip_cost.samples;
}

static int try_crop(LARGE_INTEGER *start) {
    if (tooltip_cost.width!=WIDTH || tooltip_cost.height!=HEIGHT) {
        tooltip_cost.width=WIDTH;
        tooltip_cost.height=HEIGHT;
        tooltip_cost.samples=tooltip_cost.wins=0;
    }
    if (tooltip_cost.samples>=TOOLTIP_SAMPLES) return tooltip_cost.wins>=6;
    if (!QueryPerformanceCounter(start)) return 0;
    return tooltip_cost.samples&1;
}

static void finish_tooltip(LARGE_INTEGER start) {
    LARGE_INTEGER end;
    if (start.QuadPart && QueryPerformanceCounter(&end))
        tooltip_sample(end.QuadPart-start.QuadPart);
}

static void paint_cursor(void) {
    if (resume_click.owner || resume_click.sampled) finish_resume();
    resume_click.last_owner=GAME(DWORD,0xb42988);
    resume_click.last_frame=GAME(DWORD,0xb42768);
    IDirect3DDevice9 *dev=DEVICE;
    IDirect3DSurface9 *stage=GAME(IDirect3DSurface9 *,0xf44098);
    Render draw=(Render)0x4c8d90;
    int *icon=GAME(int *,0xb42980);
    int x=GAME(int,0x8d686c), y=GAME(int,0x8d6868);
    RECT r;
    int label=GAME(int,0xb42970)!=0;
    LARGE_INTEGER start={0};
    if (stage && plain_frame() && sprite_bounds(&r,x,y,icon,WIDTH,HEIGHT) &&
        (!label || (cursor_hook && !GAME(BYTE,0x8dcf3c))) &&
        !GAME(int,0x8dcca0) && !GAME(int,0x8dcca4) &&
        GAME(int,0x8b8c34)!=1 && !GAME(BYTE,0xb428cc)) {
        D3DLOCKED_RECT lock;
        if (label && !try_crop(&start)) {
            draw();
            finish_tooltip(start);
            return;
        }
        finish_world();
        if (!LOCKED && SUCCEEDED(IDirect3DSurface9_LockRect(stage,&lock,NULL,D3DLOCK_NOSYSLOCK))) {
            if (lock.pBits && lock.Pitch>=WIDTH*2) {
                uint64_t mask[64];
                BYTE *bits=BITS;
                int pitch=PITCH;
                DWORD index=GAME(DWORD,0x8d67cc);
                BITS=lock.pBits; PITCH=lock.Pitch; LOCKED=1;
                for (int row=r.top;row<r.bottom;row++)
                    memset(BITS+row*PITCH+2*r.left,0,2*(r.right-r.left));
                if (label) {
                    cursor_area=r;
                    cursor_label=CURSOR_EXPECT_TEXT;
                }
                draw();
                if (label) {
                    int ok=cursor_label==CURSOR_COMPLETE;
                    cursor_label=CURSOR_IDLE;
                    LOCKED=0; PITCH=pitch; BITS=bits;
                    POINT where={cursor_area.left,cursor_area.top};
                    if (SUCCEEDED(IDirect3DSurface9_UnlockRect(stage)) && ok &&
                        SUCCEEDED(D(UpdateSurface,stage,&cursor_area,COLOUR,&where))) {
                        finish_tooltip(start);
                        return;
                    }
                    GAME(DWORD,0x8d67cc)=index;
                    goto retry_cursor;
                }
                for (int row=r.top;row<r.bottom;row++) {
                    const WORD *p=(const WORD *)(BITS+row*PITCH);
                    uint64_t spans=0;
                    for (int col=r.left;col<r.right;col++)
                        if (p[col]) spans|=UINT64_C(1)<<(col-r.left);
                    mask[row-r.top]=spans;
                }
                LOCKED=0; PITCH=pitch; BITS=bits;
                if (SUCCEEDED(IDirect3DSurface9_UnlockRect(stage)) &&
                    SUCCEEDED(upload_spans(dev,stage,r,mask))) return;
                /* The retry overwrites the same cursor bookkeeping slot. */
                GAME(DWORD,0x8d67cc)=index;
            } else IDirect3DSurface9_UnlockRect(stage);
        }
    }
retry_cursor:
    /* A later device failure or unsupported layout can invalidate an
     * earlier win. Retry this draw once and keep using the original
     * path until the game changes resolution, even after sampling. */
    if (label) {
        tooltip_cost.samples=TOOLTIP_SAMPLES;
        tooltip_cost.wins=0;
    }
    draw();
}

#include "terrain_particles.h"
static float particle_fraction=1.f,impact_fraction=1.f;
/* Particle budget is shared by all emitters. The renderer releases
 * expired slots in batches once per render pass. Keep their opacity
 * zero past expiry until the next estimated original pass. */
static int recycle_due=1;
static void recycle_clock(float fraction,DWORD frame,int paused) {
    static DWORD last;
    static float phase;
    if (paused || frame-last!=1 || fraction>=1.f) {
        phase=0.f;
        recycle_due=1;
    } else {
        phase+=fraction;
        recycle_due=(phase>=1.f);
        if (recycle_due) phase-=1.f;
    }
    last=frame;
}
/* An entry can be evicted by any other user of the motion table.
 * Age every slot in active frames, even when debris draws during pause. */
static DWORD particle_frame_offset;
static DWORD motion_frame(void) {
    return GAME(DWORD,0xb42768)-particle_frame_offset;
}

/* Impact debris moves, decrements its vertical speed and may create a
 * one-shot producer on each visit. Keep drawing all debris. Between
 * visits use only its two local pause branches. The game's pause flag
 * stays untouched. Every fragment gets its first unpaused step. */
typedef BYTE (__thiscall *FragmentDraw)(BYTE *,void *);
static BYTE fragment_hold;
static BYTE __fastcall draw_fragment(BYTE *p,void *unused,void *vertices) {
    (void)unused;
    BYTE smoke=p[0x54];
    fragment_hold=GAME(BYTE,0xb42778);
    if (submitted_fragments<(discrete_profile ? 4608u : 2048u)) submitted_fragments++;
    /* The game aligns objects to four bytes. Distinguish plain debris,
     * smoke sources and particles even on immediate slot reuse. The
     * horizontal launch speed stays constant throughout a flight. */
    int fresh;
    Motion *m=motion_for((uintptr_t)p|(smoke ? 1u : 3u),*(DWORD *)(p+0x30),
                         motion_frame(),&fresh);
    if (m && !fragment_hold) {
        /* An immediate first update starts this fragment's own period.
         * A global clock could issue its second update one frame later. */
        if (!m->fragment.started) m->fragment.started=1;
        else {
            m->fragment.phase+=particle_fraction;
            if (m->fragment.phase>=1.f) m->fragment.phase-=1.f;
            else fragment_hold=1;
        }
    }
    if (fragment_hold) p[0x54]=0;
    BYTE alive=((FragmentDraw)0x405600)(p,vertices);
    p[0x54]=smoke;
    return alive;
}
typedef int (__thiscall *ParticleStep)(BYTE *);
static int __fastcall advance_particle(BYTE *p) {
    ParticleStep step=(ParticleStep)0x5b8000;
    DWORD kind=*(DWORD *)(p+0x4c);
    /* Leave unused definitions and unknown types to the game. */
    if (kind==5 || kind==7 || kind>12) return step(p);
    float *position=(float *)(p+0x74),*size=(float *)(p+0x44);
    float before[]={position[0],position[1],position[2],size[0],size[1]};
    int result=step(p);
    if (result<0 && kind<2 && !recycle_due) {
        *(float *)(p+0x18)=0.f;
        return 1;
    }
    if (result<0 || *(DWORD *)(p+0x4c)!=kind) return result;
    float fraction=kind<2 ? movement_fraction : particle_fraction;
    if (kind==8) {
        if (before[3]==2.f && before[4]==2.f) return result;
        fraction=impact_fraction;
    } else if (kind==2 || kind==4) {
        /* Handguns and cannon use the same damped launch model. */
        if (kind==4 && (integrated_profile || discrete_profile)) fraction=cannon_fraction;
        int fresh;
        Motion *m=motion_for((uintptr_t)p|2u,*(DWORD *)(p+32),motion_frame(),&fresh);
        if (!m || fresh) return result;
        /* 0x5b82b0 already multiplied launch speed by 10/11 and
         * added wind and lift separately. Keep the damping once per
         * original visit, interpolating across the visit boundary. */
        float *launch=(float *)(p+0x5c),*velocity=(float *)(p+0x68);
        float phase=m->plume.phase+fraction;
        const float decay=0.9090908765792847f;
        for (unsigned i=0;i<3;i++) {
            float delta=velocity[i]*fraction;
            if (phase<1.f) launch[i]/=decay;
            else if (phase>1.f) {
                float next=launch[i]*decay;
                if (next>-1.f && next<1.f) next=0.f;
                delta+=(next-launch[i])*(phase-1.f);
            }
            /* Carry subpixel errors on the two large map coordinates. */
            position[i]=i==1 ? before[i]+delta :
                displaced(before[i],delta,i ? &m->plume.z : &m->plume.x);
        }
        m->plume.phase=phase<1.f ? phase : phase-1.f;
    } else {
        int fresh;
        Motion *m=motion_for((uintptr_t)p,*(DWORD *)(p+32),motion_frame(),&fresh);
        if (fresh || fraction==1.f) return result;
        float *velocity=(float *)(p+0x68);
        for (unsigned i=0;i<3;i++) {
            float delta=velocity[i]*fraction;
            position[i]=m ? displaced(before[i],delta,m->residual+i) : before[i]+delta;
        }
    }
    if (fraction<1.f) {
        size[0]=before[3]+*(float *)(p+0x84)*fraction;
        size[1]=before[4]+*(float *)(p+0x88)*fraction;
    }
    return result;
}

static int change(uintptr_t address,const BYTE *before,const BYTE *after,size_t len) {
    DWORD old,ignored;
    BYTE *at=(BYTE *)address;
    if (memcmp(at,before,len) || !VirtualProtect(at,len,PAGE_EXECUTE_READWRITE,&old)) return 0;
    memcpy(at,after,len);
    if (FlushInstructionCache(GetCurrentProcess(),at,len) && !memcmp(at,after,len) &&
        VirtualProtect(at,len,old,&ignored)) return 1;
    /* A paired hook must not survive alone if the last step failed.
     * At this point the original writable mapping is still in effect. */
    memcpy(at,before,len);
    FlushInstructionCache(GetCurrentProcess(),at,len);
    VirtualProtect(at,len,old,&ignored);
    return 0;
}

/* The stock BIF loop checks remaining width between runs. A literal
 * or repeated colour crossing that boundary still writes the whole
 * run. Keep the original decoder for all full-width, on-screen rows. */
__attribute__((used,noinline,force_align_arg_pointer))
static void __cdecl mtw_sprite_rows(const WORD *palette,const BYTE *row,
                                     int x,int y,int width,int height) {
    if (width<=0 || height<=0 || x<=-width || y<=-height || !BITS || PITCH<=0) return;
    int left=x<0 ? -x : 0;
    for (int i=0;i<height;i++) {
        WORD size;
        memcpy(&size,row,sizeof size);
        if (size<2) return;
        const BYTE *code=row+2;
        row+=size;
        if (y+i<0) continue;
        WORD *dest=(WORD *)(BITS+(y+i)*PITCH)+(x+left);
        for (int col=0;col<width && row-code>=2;) {
            int n=(signed char)*code++;
            if (!n) { col+=*code++; continue; } /* transparent */
            int count=n>0 ? n+1 : -n;
            int bytes=n>0 ? 1 : count;
            if (row-code<bytes) break;
            int end=col+count<width ? col+count : width;
            for (int j=col<left ? left : col;j<end;j++) {
                WORD pixel=palette[code[n>0 ? 0 : j-col]];
                dest[j-left]=pixel ? pixel : 1;
            }
            code+=bytes;
            col=end;
        }
    }
}

/* After the game's pushad, frame selection and right/bottom limits.
 * ESI=x, [ESP+48]=y, EDX=frame, EBP=width, ECX=height, EBX=BIF. */
__attribute__((naked)) static void check_sprite_rows(void) {
    __asm__ volatile (
        "movl 48(%esp),%eax\n\t"
        "orl %esi,%eax\n\t"
        "js 1f\n\t"
        "cmpl 0x200(%ebx),%ebp\n\t"
        "jne 1f\n\t"
        "leal 0x214(%ebx),%esi\n\t"
        "movl $0xf43431,%eax\n\t"
        "jmp *%eax\n\t"
        "1: leal 0x214(%ebx),%eax\n\t"
        "addl (%eax,%edx,4),%eax\n\t"
        "pushl %ecx\n\t"
        "pushl %ebp\n\t"
        "pushl 56(%esp)\n\t"
        "pushl %esi\n\t"
        "pushl %eax\n\t"
        "pushl %ebx\n\t"
        "call _mtw_sprite_rows\n\t"
        "addl $24,%esp\n\t"
        "movl $0xf434b1,%eax\n\t"
        "jmp *%eax");
}

static void install_sprite_rows(void) {
    static const BYTE before[]={0x8d,0xb3,0x14,0x02,0,0};
    BYTE after[]={0xe9,0,0,0,0,0x90};
    DWORD offset=(uintptr_t)check_sprite_rows-0xf43430;
    memcpy(after+1,&offset,sizeof offset);
    change(0xf4342b,before,after,sizeof before);
}


static void install_battle_messages(uintptr_t site) {
    /* First message pass only. ESI is the list node, EAX the cutoff.
     * ECX = message, EDX = &bottom. Push cutoff and font, pop both
     * in the callee, then continue at the original list increment. */
    const BYTE before[]={0x7e,0x12,0x8b,0x4e,8,0x8d,0x44,0x24,0x1c,0x50,
                         0x8b,0x44,0x24,0x1c,0x8b,0x11,0x50,0xff,0x52,8};
    BYTE after[]={0x8b,0x4e,8,0x8d,0x54,0x24,0x1c,0x50,0xff,0x74,0x24,0x1c,
                  0xe8,0,0,0,0,0x90,0x90,0x90};
    DWORD rel=(uintptr_t)battle_message-(site+17);
    memcpy(after+13,&rel,sizeof rel);
    change(site,before,after,sizeof before);
}

/* D3D9Ex does not accept D3DPOOL_MANAGED. The game locks the original
 * 1555 textures to populate them, so preserve lockability on that device.
 * The same rule covers the optional 565 conversion fallback. */
static IDirect3DDevice9 *extended_device;
static HRESULT WINAPI texture_create(IDirect3DDevice9 *dev,UINT w,UINT h,UINT levels,
        DWORD usage,D3DFORMAT format,D3DPOOL pool,IDirect3DTexture9 **tex,HANDLE *shared) {
    if (dev==extended_device && pool==D3DPOOL_MANAGED) {
        pool=D3DPOOL_DEFAULT;
        usage|=D3DUSAGE_DYNAMIC;
    }
    return D(CreateTexture,w,h,levels,usage,format,pool,tex,shared);
}

/* The terrain loader fills 1,024 tiles through the Collection's BltFast.
 * On Ex its destination is in video memory. Avoid locking it for a CPU
 * copy. UpdateSurface always copies the entire level, even when the game
 * reuses a single unchanged source for successive new tiles. */
typedef HRESULT (WINAPI *TileBlt)(BYTE *,DWORD,DWORD,BYTE *,RECT *,DWORD);

static IDirect3DSurface9 *tile_level(BYTE *object,D3DPOOL pool) {
    BYTE *storage=*(BYTE **)(object+4);
    IDirect3DTexture9 *tex=storage ? *(IDirect3DTexture9 **)(storage+8) : NULL;
    D3DSURFACE_DESC desc;
    IDirect3DSurface9 *level=NULL;
    if (!tex || IDirect3DTexture9_GetLevelCount(tex)!=1 ||
        FAILED(IDirect3DTexture9_GetLevelDesc(tex,0,&desc)) ||
        desc.Pool!=pool || desc.Format!=D3DFMT_A1R5G5B5 ||
        desc.Width!=256 || desc.Height!=256 ||
        desc.Usage!=(pool==D3DPOOL_DEFAULT ? D3DUSAGE_DYNAMIC : 0) ||
        FAILED(IDirect3DTexture9_GetSurfaceLevel(tex,0,&level))) return NULL;
    return level;
}

static HRESULT WINAPI load_tile(BYTE *dst,DWORD x,DWORD y,BYTE *src,RECT *area,DWORD flags) {
    TileBlt *table=*(TileBlt **)dst;
    IDirect3DDevice9 *dev=extended_device;
    if (dev && dev==DEVICE && table==&GAME(TileBlt,0xf3cbb0) &&
        src && *(TileBlt **)src==table && !x && !y && flags==0x10 && area &&
        !area->left && !area->top && area->right==256 && area->bottom==256) {
        IDirect3DSurface9 *from=tile_level(src,D3DPOOL_SYSTEMMEM);
        if (from) {
            IDirect3DSurface9 *to=tile_level(dst,D3DPOOL_DEFAULT);
            HRESULT hr=to ? D(UpdateSurface,from,NULL,to,NULL) : E_FAIL;
            if (to) IDirect3DSurface9_Release(to);
            IDirect3DSurface9_Release(from);
            if (SUCCEEDED(hr)) return D3D_OK;
        }
    }
    return table[7](dst,x,y,src,area,flags);
}

/* Even where a direct format conversion fails, the device may
 * support copying to a render-target texture in the original format.
 * Avoid CPU readback and upload when it does. */
static IDirect3DTexture9 *copy_565(IDirect3DDevice9 *dev,IDirect3DSurface9 *src,
                                   const D3DSURFACE_DESC *a) {
    IDirect3DTexture9 *tex=NULL;
    IDirect3DSurface9 *surface=NULL;
    if (FAILED(D(CreateTexture,a->Width,a->Height,1,D3DUSAGE_RENDERTARGET,
                 a->Format,D3DPOOL_DEFAULT,&tex,NULL))) return NULL;
    if (SUCCEEDED(IDirect3DTexture9_GetSurfaceLevel(tex,0,&surface))) {
        HRESULT hr=D(StretchRect,src,NULL,surface,NULL,D3DTEXF_NONE);
        IDirect3DSurface9_Release(surface);
        if (SUCCEEDED(hr)) return tex;
    }
    IDirect3DTexture9_Release(tex);
    return NULL;
}
#include "terrain_output.h"
#include "terrain_canvas.h"

/* Retry only an unsupported whole-frame conversion. A failed copy can
 * otherwise become DDERR_SURFACELOST even on a healthy device. */
static HRESULT WINAPI present_copy(IDirect3DDevice9 *dev,IDirect3DSurface9 *src,
        const RECT *from,IDirect3DSurface9 *dst,const RECT *to,D3DTEXTUREFILTERTYPE filter) {
    int menu=canvas.active && src==COLOUR && !from && !to && dev==DEVICE;
    HRESULT first;
    if (menu) {
        first=canvas.draw_fallback ? D3DERR_NOTAVAILABLE : canvas_blit(dev,src,dst);
        if (SUCCEEDED(first)) return first;
        /* Finish this frame through the existing textured copy. Use
         * the native menu on the next request for this failed output. */
        canvas.draw_fallback=canvas.blocked=1;
    } else first=D(StretchRect,src,from,dst,to,filter);
    if ((first!=E_FAIL && first!=D3DERR_INVALIDCALL && first!=D3DERR_NOTAVAILABLE) ||
        from || to || filter!=D3DTEXF_NONE || !src || !dst || dev!=DEVICE ||
        src!=COLOUR || IDirect3DDevice9_TestCooperativeLevel(dev)!=D3D_OK) return first;
    D3DSURFACE_DESC a,b;
    if (FAILED(IDirect3DSurface9_GetDesc(src,&a)) || FAILED(IDirect3DSurface9_GetDesc(dst,&b)) ||
        a.Format!=D3DFMT_R5G6B5 || (b.Format!=D3DFMT_X8R8G8B8 && b.Format!=D3DFMT_A8R8G8B8) ||
        (menu ? (a.Width!=(UINT)canvas.logical.width || a.Height!=(UINT)canvas.logical.height || b.Width!=(UINT)canvas.last.width ||
                 b.Height!=(UINT)canvas.last.height) : (a.Width!=b.Width || a.Height!=b.Height)) ||
        !a.Width || !a.Height ||
        a.MultiSampleType || b.MultiSampleType || a.Pool!=D3DPOOL_DEFAULT || b.Pool!=D3DPOOL_DEFAULT)
        return first;
    IDirect3DTexture9 *tex=NULL;
    IDirect3DSurface9 *rt=NULL,*ds=NULL;
    IDirect3DStateBlock9 *saved=NULL;
    D3DVIEWPORT9 vp;
    D3DLOCKED_RECT in,out;
    int ok=0;
    MenuBox box=menu ? canvas.image : (MenuBox){0,0,a.Width,a.Height};
    float x=box.left-.5f,y=box.top-.5f,w=box.right-.5f,h=box.bottom-.5f;
    Vertex v[]={{x,y,0,1,0,0},{w,y,0,1,1,0},{x,h,0,1,0,1},{w,h,0,1,1,1}};
    tex=copy_565(dev,src,&a);
    if (!tex) {
        TRY(texture_create(dev,a.Width,a.Height,1,0,a.Format,D3DPOOL_MANAGED,&tex,NULL));
        TRY(IDirect3DSurface9_LockRect(src,&in,NULL,D3DLOCK_READONLY|D3DLOCK_NOSYSLOCK));
        if (SUCCEEDED(IDirect3DTexture9_LockRect(tex,0,&out,NULL,0))) {
            if (in.pBits && out.pBits && in.Pitch>0 && out.Pitch>0 &&
                a.Width<=(UINT)in.Pitch/2 && a.Width<=(UINT)out.Pitch/2) {
                for (UINT y=0;y<a.Height;y++)
                    memcpy((BYTE *)out.pBits+y*out.Pitch,(BYTE *)in.pBits+y*in.Pitch,a.Width*2);
                ok=1;
            }
            if (FAILED(IDirect3DTexture9_UnlockRect(tex,0))) ok=0;
        }
        TRY(IDirect3DSurface9_UnlockRect(src));
        if (!ok) goto restore;
    }
    TRY(D(GetRenderTarget,0,&rt));
    HRESULT depth=D(GetDepthStencilSurface,&ds);
    if (FAILED(depth) && depth!=D3DERR_NOTFOUND) goto restore;
    TRY(D(GetViewport,&vp));
    TRY(D(CreateStateBlock,D3DSBT_ALL,&saved));
    TRY(D(SetDepthStencilSurface,NULL));
    TRY(D(SetRenderTarget,0,dst));
    if (menu) {
        D3DRECT bars[2];
        DWORD n=0;
        if (box.left) bars[n++]=(D3DRECT){0,0,box.left,b.Height};
        if (box.top) bars[n++]=(D3DRECT){0,0,b.Width,box.top};
        if ((UINT)box.right<b.Width) bars[n++]=(D3DRECT){box.right,0,b.Width,b.Height};
        if ((UINT)box.bottom<b.Height) bars[n++]=(D3DRECT){0,box.bottom,b.Width,b.Height};
        if (n) TRY(D(Clear,n,bars,D3DCLEAR_TARGET,0xff000000,1.f,0));
    }
    TRY(D(SetVertexShader,NULL));
    TRY(D(SetPixelShader,NULL));
    TRY(D(SetFVF,D3DFVF_XYZRHW|D3DFVF_TEX1));
    TRY(D(SetTexture,0,(IDirect3DBaseTexture9 *)tex));
    TRY(D(SetTextureStageState,0,D3DTSS_COLOROP,D3DTOP_SELECTARG1));
    TRY(D(SetTextureStageState,0,D3DTSS_COLORARG1,D3DTA_TEXTURE));
    TRY(D(SetTextureStageState,0,D3DTSS_ALPHAOP,D3DTOP_DISABLE));
    TRY(D(SetTextureStageState,0,D3DTSS_TEXCOORDINDEX,0));
    TRY(D(SetTextureStageState,0,D3DTSS_TEXTURETRANSFORMFLAGS,D3DTTFF_DISABLE));
    TRY(D(SetTextureStageState,1,D3DTSS_COLOROP,D3DTOP_DISABLE));
    /* Linear sampling at a scaled edge must never wrap to the opposite
     * side of the screen. The saved state restores both game settings. */
    if (menu) {
        TRY(D(SetSamplerState,0,D3DSAMP_ADDRESSU,D3DTADDRESS_CLAMP));
        TRY(D(SetSamplerState,0,D3DSAMP_ADDRESSV,D3DTADDRESS_CLAMP));
    }
    TRY(D(SetSamplerState,0,D3DSAMP_MINFILTER,menu ? D3DTEXF_LINEAR : D3DTEXF_POINT));
    TRY(D(SetSamplerState,0,D3DSAMP_MAGFILTER,menu ? D3DTEXF_LINEAR : D3DTEXF_POINT));
    TRY(D(SetSamplerState,0,D3DSAMP_MIPFILTER,D3DTEXF_NONE));
    TRY(D(SetSamplerState,0,D3DSAMP_SRGBTEXTURE,FALSE));
    TRY(D(SetRenderState,D3DRS_SRGBWRITEENABLE,FALSE));
    TRY(D(SetRenderState,D3DRS_ZENABLE,FALSE));
    TRY(D(SetRenderState,D3DRS_ALPHABLENDENABLE,FALSE));
    TRY(D(SetRenderState,D3DRS_ALPHATESTENABLE,FALSE));
    TRY(D(SetRenderState,D3DRS_SCISSORTESTENABLE,FALSE));
    TRY(D(SetRenderState,D3DRS_STENCILENABLE,FALSE));
    TRY(D(SetRenderState,D3DRS_FOGENABLE,FALSE));
    TRY(D(SetRenderState,D3DRS_COLORWRITEENABLE,15));
    TRY(D(SetRenderState,D3DRS_CULLMODE,D3DCULL_NONE));
    TRY(D(SetRenderState,D3DRS_FILLMODE,D3DFILL_SOLID));
    TRY(IDirect3DDevice9_BeginScene(dev));
    HRESULT draw=D(DrawPrimitiveUP,D3DPT_TRIANGLESTRIP,2,v,sizeof(Vertex));
    HRESULT end=IDirect3DDevice9_EndScene(dev);
    if (SUCCEEDED(draw) && SUCCEEDED(end)) first=D3D_OK;
restore:
    if (saved) {
        if (FAILED(D(SetRenderTarget,0,rt))) first=E_FAIL;
        if (FAILED(D(SetDepthStencilSurface,ds))) first=E_FAIL;
        if (FAILED(IDirect3DStateBlock9_Apply(saved))) first=E_FAIL;
        if (FAILED(D(SetViewport,&vp))) first=E_FAIL;
        IDirect3DStateBlock9_Release(saved);
    }
    if (ds) IDirect3DSurface9_Release(ds);
    if (rt) IDirect3DSurface9_Release(rt);
    if (tex) IDirect3DTexture9_Release(tex);
    return first;
}

static void map_key_reset(void);
#include "terrain_queue.h"

#include "terrain_bar.h"
#include "terrain_timing.h"

/* F42277 is the sole caller of the primary target's outer write lock.
 * F3EFFA already creates it lockable. The game supports both a direct
 * lock and a staging copy, selected again on unlock at F3E8B2. Keep
 * the original recursion, read-only, battle and device recovery paths. */
static HRESULT __fastcall lock_campaign_target(BYTE *surface) {
    IDirect3DSurface9 *target=*(IDirect3DSurface9 **)surface;
    IDirect3DSurface9 *stage=*(IDirect3DSurface9 **)(surface+4);
    D3DLOCKED_RECT *lock=(D3DLOCKED_RECT *)(surface+0x24);
    DWORD *direct=(DWORD *)(surface+0x1c);
    const DWORD flags=D3DLOCK_NOSYSLOCK|D3DLOCK_NO_DIRTY_UPDATE;
    if (!canvas.lock_failed && !GAME(DWORD,0x89441c) && !GAME(DWORD,0xf44064) &&
        WIDTH>800 && WIDTH==GAME(int,0xf440a4) && HEIGHT==GAME(int,0xf440a8) &&
        target==COLOUR) {
        if (IDirect3DSurface9_LockRect(target,lock,NULL,flags)==D3D_OK) {
            *direct=1;
            return D3D_OK;
        }
        /* One refusal is enough. Retry only on a new surface. */
        canvas.lock_failed=1;
    }
    *direct=0;
    HRESULT hr=IDirect3DDevice9_GetRenderTargetData(DEVICE,target,stage);
    if (hr!=D3D_OK) return hr;
    return IDirect3DSurface9_LockRect(stage,lock,NULL,flags);
}
static void install_campaign_lock(void) {
    /* Replace only the start of the staged branch. Pass ESI as ECX,
     * then resume the original failure (F3F148) or success (F3F18C). */
    const BYTE before[]={0x8b,0x56,4,0xa1,0x90,0x40,0xf4,0,0x8b,8,0x52,0x8b,0x16};
    BYTE after[]={0x89,0xf1,0xe8,0,0,0,0,0x85,0xc0,0x75,0xe9,0xeb,0x2b};
    DWORD rel=(DWORD)(uintptr_t)lock_campaign_target-0xf3f15b;
    memcpy(after+3,&rel,sizeof rel);
    change(0xf3f154,before,after,sizeof before);
}

static int install_present_copy(void) {
    int complete=1;
    const uintptr_t sites[]={0xf4190c,0xf41b6a,0xf41f0f};
    const BYTE regs[]={0x92,0x89,0x81};
    DWORD target=(DWORD)(uintptr_t)present_copy;
    for (UINT i=0;i<3;i++) {
        BYTE before[]={0x8b,regs[i],0x88,0,0,0};
        BYTE after[]={(BYTE)(0xba-i),0,0,0,0,0x90};
        memcpy(after+1,&target,4);
        complete&=change(sites[i],before,after,sizeof(before));
    }
    return complete;
}

/* Both directions of the campaign banner animation load "now" as
 * unsigned 64-bit, then subtract a signed 32-bit start tick. Once bit 31
 * is set the resulting span can be larger than the surface. Subtract in
 * DWORDs first, preserving the original interval clamp and x87 conversion.
 * The difference is bounded by the game at 62E0D9, also across wrap. */
static void campaign_ticks(void) {
    static const BYTE original[] = {
        0x89,0x45,0xdc,0x89,0x5d,0xe0,0xdf,0x6d,0xdc,
        0x89,0x4d,0xdc,0x89,0x5d,0xe0,0xda,0x65,0xdc
    };
    static const BYTE elapsed[] = {
        0x2b,0xc1,                         /* sub eax,ecx */
        0x89,0x45,0xdc,0x89,0x5d,0xe0,     /* zero-extended elapsed */
        0xdf,0x6d,0xdc,                    /* fild qword [ebp-24h] */
        0x90,0x90,0x90,0x90,0x90,0x90,0x90
    };
    if (memcmp((void *)0x62e0fd,original,sizeof(original)) ||
        memcmp((void *)0x62e129,original,sizeof(original))) return;
    if (change(0x62e0fd,original,elapsed,sizeof(original)) &&
        !change(0x62e129,original,elapsed,sizeof(original)))
        change(0x62e0fd,elapsed,original,sizeof(original));
}

/* A focus reset used to clear all 2048 surface pointers before 6D7478
 * could release each material, texture and surface. Keep ownership with
 * the normal mode teardown. Skip only that first clear, leaving the
 * counter reset, device recovery and reconstruction in the game. */
static int preserve_focus_textures(BYTE *reload,const BYTE *cleanup) {
    static const BYTE clear[]={
        0xb8,0xf0,0x60,0xb8,0,0xc7,0,0,0,0,0,0x83,0xc0,0x10,
        0x3d,0xf0,0xe0,0xb8,0,0x7c,0xf0
    };
    static const BYTE release[]={
        0xbe,0xf0,0x60,0xb8,0,0x39,0x1e,0x0f,0x84,0x85,0,0,0,
        0x8b,0x46,8,0x50,0x8b,8,0xff,0x51,8
    };
    static const BYTE skip[]={0xeb,sizeof(clear)-2};
    if (memcmp(cleanup,release,sizeof release) ||
        memcmp(reload,clear,sizeof clear)) return 0;
    return change((uintptr_t)reload,clear,skip,sizeof skip);
}

static int redirect(uintptr_t at,uintptr_t old,uintptr_t target) {
    BYTE before[5]={0xe8},after[5]={0xe8};
    DWORD a=old-at-5,b=target-at-5;
    memcpy(before+1,&a,4);
    memcpy(after+1,&b,4);
    return change(at,before,after,5);
}

/* F3F120 gives the first writer two references. One belongs to the
 * caller and the other keeps the physical lock for subsequent writers.
 * F3F090 releases the colour surface BEFORE trying to unlock it. End the
 * batch while the old target is still alive, before even releasing the
 * depth buffer. Never take a reference away from a drawing caller. */
static int changing_target;

static int begin_target_change(void) {
    DWORD depth=GAME(DWORD,0xf440b4);
    int direct=GAME(DWORD,0xf440b0)!=0;
    if (changing_target || depth>1) return 0;
    if (depth && (!DEVICE || !COLOUR || (!direct && !GAME(DWORD,0xf44098)))) return 0;
    changing_target=1;
    /* The normal unlock also uploads staged writes. For a lost device
     * leave staging to the original discard path, which unlocks the
     * staging surface itself without attempting an upload. */
    if (depth && (direct || !GAME(DWORD,0xf44064)))
        ((void (__cdecl *)(void))0xf3e8a0)();
    return 1;
}

static int __stdcall change_target(unsigned width,unsigned height) {
    if (!begin_target_change()) return 0;
    int result=((int (__stdcall *)(unsigned,unsigned))0xf3ecc0)(width,height);
    changing_target=0;
    return result;
}

static void __cdecl close_target(void) {
    if (!begin_target_change()) return;
    ((void (__cdecl *)(void))0xf3ee90)();
    changing_target=0;
}

static int install_target_completion(void) {
    const BYTE finish[]={0x83,0x3d,0xb4,0x40,0xf4,0,0,0x74,0x64,
                         0x83,0x2d,0xb4,0x40,0xf4,0,1,0x75,0x5b};
    const BYTE cleanup[]={0xbe,0x94,0x40,0xf4,0,0xe8,0x8d,3,0,0};
    const uintptr_t close=(uintptr_t)close_target;
    if (memcmp((void *)0xf3e8a0,finish,sizeof finish) ||
        memcmp((void *)0xf3ecf9,cleanup,sizeof cleanup)) return 0;
    if (!redirect(0xf3e95f,0xf3ecc0,(uintptr_t)change_target)) return 0;
    if (redirect(0xf3e1e2,0xf3ee90,close)) {
        if (redirect(0xf3e231,0xf3ee90,close)) return 1;
        redirect(0xf3e1e2,close,0xf3ee90);
    }
    redirect(0xf3e95f,(uintptr_t)change_target,0xf3ecc0);
    return 0;
}

/* The two front-end animation slots own file handles. The original
 * releases the allocations without releasing those handles. Record only
 * opens made by this loader, then require both identities at disposal.
 * The game continues to own the objects, their contents and all reads. */
typedef HANDLE (__cdecl *ClipOpen)(const char *,DWORD);
typedef void (__cdecl *ClipFree)(BYTE *);
static struct { BYTE *object; HANDLE file; } clips[2];

static HANDLE __cdecl open_clip(const char *name,DWORD flags) {
    unsigned slot=GAME(unsigned,0xe7d208);
    HANDLE file=((ClipOpen)0x408f00)(name,flags);
    if (slot<2) {
        clips[slot].object=GAME(BYTE *,0xe7d200+4*slot);
        clips[slot].file=file;
    }
    return file;
}

static void __cdecl free_clip(BYTE *object) {
    for (unsigned i=0;object && i<2;i++) {
        if (clips[i].object!=object) continue;
        HANDLE file=clips[i].file;
        clips[i].object=NULL;
        clips[i].file=NULL;
        if (file && file!=INVALID_HANDLE_VALUE && file==*(HANDLE *)(object+4))
            CloseHandle(file);
        break;
    }
    ((ClipFree)0x6e82e0)(object);
}

/* Only at checks that discard the result after comparing it to -1.
 * Keep the original file data, wildcard rules and failure behaviour.
 * Searches that enumerate, save or close their result remain untouched. */
typedef intptr_t (__cdecl *GameFind)(const char *,void *);
typedef int (__cdecl *GameFindClose)(intptr_t);
static intptr_t __cdecl check_game_file(const char *name,void *data) {
    intptr_t found=((GameFind)0x76d7d7)(name,data);
    if (found!=-1) ((GameFindClose)0x76d96c)(found);
    return found;
}

static HANDLE WINAPI check_menu_file(const char *name,WIN32_FIND_DATAA *data) {
    HANDLE found=FindFirstFileA(name,data);
    if (found!=INVALID_HANDLE_VALUE) FindClose(found);
    return found;
}

/* Returning from a manual battle can tear down the campaign a second
 * time without reopening jm_log.txt. Windows may already have reused
 * its handle for an unrelated file or a display worker's event. */
static BOOL __cdecl close_campaign_log(void) {
    HANDLE file=GAME(HANDLE,0xb9e210);
    GAME(HANDLE,0xb9e210)=NULL;
    if (!file || file==INVALID_HANDLE_VALUE) return FALSE;
    return CloseHandle(file);
}

static void install_menu_cleanup(void) {
    static const BYTE open_log[]={0xff,0x15,0x90,0x41,0x78,0,0xa3,0x10,0xe2,0xb9,0,0xc3};
    static const BYTE close_log[]={0xa1,0x10,0xe2,0xb9,0,0x50,0xff,0x15,0xa4,0x41,0x78,0,0xc3};
    if (!memcmp((void *)0x60cb87,open_log,sizeof open_log) &&
        !memcmp((void *)0x60cba0,close_log,sizeof close_log))
        redirect(0x4246a7,0x60cba0,(uintptr_t)close_campaign_log);

    /* Activate tracking last. A lone release hook just forwards. */
    if (redirect(0x6e3108,0x6e82e0,(uintptr_t)free_clip) &&
        redirect(0x6e3120,0x6e82e0,(uintptr_t)free_clip))
        redirect(0x6e0aae,0x408f00,(uintptr_t)open_clip);

    redirect(0x6d4aca,0x76d7d7,(uintptr_t)check_game_file);
    redirect(0x71b86f,0x76d7d7,(uintptr_t)check_game_file);
    redirect(0x71b188,0x76d7d7,(uintptr_t)check_game_file);
    static const uintptr_t sites[]={0x713c69,0x7145b2,0x714d4b};
    const BYTE before[]={0xff,0x15,0xb8,0x41,0x78,0x00,0x83,0xf8,0xff};
    for (unsigned i=0;i<sizeof(sites)/sizeof(*sites);i++) {
        BYTE after[]={0xe8,0,0,0,0,0x90,0x83,0xf8,0xff};
        DWORD rel=(uintptr_t)check_menu_file-sites[i]-5;
        memcpy(after+1,&rel,4);
        change(sites[i],before,after,sizeof(before));
    }
}

/* On a fullscreen switch, Windows can still report this process as
 * foreground while the lost device has stopped submitting frames.
 * The game sets this DWORD on DEVICELOST / DEVICENOTRESET and clears
 * it in its own reset path. Leave device recovery to the game. */
static int should_yield(DWORD owner) {
    return owner!=GetCurrentProcessId() || GAME(DWORD,0xf44064)!=0;
}
static void frame_service(void) {
    if (effect_clock.active) {
        sample_effect_clock(GAME(BattleMillis,0x784328)(),GAME(BYTE,0xb42778));
        particle_frame_offset=effect_clock.skipped;
    }
    particle_fraction=visit_fraction(GAME(DWORD,0xb4276c),WIDTH,HEIGHT,submitted_vertices,
                                     GAME(DWORD,0xb96ca8));
    impact_fraction=impact_step(particle_fraction,WIDTH,HEIGHT,submitted_vertices,GAME(DWORD,0xb96ca8));
    recycle_clock(particle_fraction,GAME(DWORD,0xb42768),GAME(BYTE,0xb42778));
    submitted_vertices=0;
    submitted_calls=0;
    submitted_plain=0;
    submitted_area=0;
    sample_footprint=integrated_profile && measured_viewport(WIDTH,HEIGHT) &&
        GAME(DWORD,0xb96ca8)>7000 && GAME(DWORD,0xb96ca8)<=8000;
    submitted_fragments=0;
    ground.seen=0;
    DWORD owner=0;
    HWND h=GetForegroundWindow();
    if (h) GetWindowThreadProcessId(h,&owner);
    if (should_yield(owner)) Sleep(8);
    ((Render)0x41f1f0)();
}

static void allow_geometry_depth(int projected) {
    if (projected && geometry_ready) {
        /* Startup requires a readable depth format even though the
         * device code already creates a plain D16 surface as a last
         * resort. Once both draws and projection are hooked, accept
         * bit 0 from the game's R5G6B5/D16 surface probe too. Keep
         * the original preference order and reject missing depth. */
        const BYTE readable[]={0xf7,5,0x10,0x40,0xf4,0,0xc2,3,0,0,0x75,0x33};
        BYTE geometry[sizeof readable];
        memcpy(geometry,readable,sizeof readable);
        geometry[6]|=1;
        change(0xf3e850,readable,geometry,sizeof readable);
    }
}

/* Intercept only the game's two UP draw sites. Leave all other users of
 * the D3D9 device alone. The non-indexed site also pushes the device. */
static void install_geometry(void) {
    const BYTE a[]={0x8b,0x87,0x50,1,0,0,0xff,0xd0};
    const BYTE b[]={0x8b,0x8f,0x4c,1,0,0,0x50,0xff,0xd1};
    BYTE ac[]={0xe8,0,0,0,0,0x90,0x90,0x90};
    BYTE bc[]={0x50,0xe8,0,0,0,0,0x90,0x90,0x90};
    int measure=integrated_profile || discrete_profile;
    DWORD ar=(uintptr_t)(measure ? measured_indexed : ground_indexed)-0xf3fdc4;
    DWORD br=(uintptr_t)(measure ? measured_plain : ground_plain)-0xf3fe66;
    memcpy(ac+1,&ar,4);
    memcpy(bc+2,&br,4);
    if (memcmp((void *)0xf3fe60,b,sizeof(b))) return;
    if (!change(0xf3fdbf,a,ac,sizeof(a))) return;
    if (change(0xf3fe60,b,bc,sizeof(b))) geometry_ready=1;
    else change(0xf3fdbf,ac,a,sizeof(a));
}
typedef BYTE (__thiscall *CanEmit)(void *,DWORD);
static BYTE __fastcall admit_trail(void *pool,void *unused,DWORD kind) {
    (void)unused;
    /* Every draw of a flaming arrow or rock requests a new 16-particle
     * burst. Share the estimated original visit with particle recycling.
     * The game retains its pause, detail and capacity checks. */
    if (!recycle_due) return 0;
    return ((CanEmit)0x5b9830)(pool,kind);
}

/* Four x87 registers hold the actor's projection, ESI points to the
 * four XYZRHW vertices and EBP counts queued item vertices. Keep the
 * original test in letterboxed scenes. In a full viewport, reject only
 * if all four vertices are on one side. With finite projected positions
 * the signed float bits compare directly to a positive width or height.
 * Preserve all registers except EAX, overwritten at both continuations. */
__attribute__((naked)) static void equipment_visibility(void) {
    __asm__ volatile (
        "cmpl $1772,%ebp\n\t" /* 443 quads fit in 0x96273c..0x963c08 */
        "jae 3f\n\t"
        "cmpl $0,0x8d01b0\n\t"
        "jne 4f\n\t"
        "movl (%esi),%eax\n\t"
        "andl 32(%esi),%eax\n\t"
        "andl 64(%esi),%eax\n\t"
        "andl 96(%esi),%eax\n\t"
        "js 3f\n\t"
        "movl 4(%esi),%eax\n\t"
        "andl 36(%esi),%eax\n\t"
        "andl 68(%esi),%eax\n\t"
        "andl 100(%esi),%eax\n\t"
        "js 3f\n\t"
        "pushl %eax\n\t"
        "fildl 0x8d01b4\n\t"
        "fstps (%esp)\n\t"
        "popl %eax\n\t"
        "cmpl %eax,(%esi)\n\t"
        "jl 1f\n\t"
        "cmpl %eax,32(%esi)\n\t"
        "jl 1f\n\t"
        "cmpl %eax,64(%esi)\n\t"
        "jl 1f\n\t"
        "cmpl %eax,96(%esi)\n\t"
        "jge 3f\n\t"
        "1: pushl %eax\n\t"
        "fildl 0x8d01b8\n\t"
        "fstps (%esp)\n\t"
        "popl %eax\n\t"
        "cmpl %eax,4(%esi)\n\t"
        "jl 2f\n\t"
        "cmpl %eax,36(%esi)\n\t"
        "jl 2f\n\t"
        "cmpl %eax,68(%esi)\n\t"
        "jl 2f\n\t"
        "cmpl %eax,100(%esi)\n\t"
        "jge 3f\n\t"
        "2: xorl %eax,%eax\n\t"  /* zero = emit the original quad */
        "ret\n\t"
        "3: xorl %eax,%eax\n\t"
        "incl %eax\n\t"          /* positive = discard */
        "ret\n\t"
        "4: flds (%esi)\n\t"    /* original first left-edge comparison */
        "fcomps 0x78458c\n\t"
        "fnstsw %ax\n\t"
        "testb $1,%ah\n\t"
        "jne 3b\n\t"
        "orl $-1,%eax\n\t"      /* negative = resume remaining tests */
        "ret");
}

static void equipment_edits(BattleEdit pair[2]) {
    static const struct { DWORD test,draw,skip; } sites[]={
        {0x4643a9,0x46453b,0x4645e2}, /* weapons */
        {0x4646f1,0x464885,0x46493d}  /* shields */
    };
    for (UINT i=0;i<2;i++) {
        DWORD at=sites[i].test;
        pair[i]=(BattleEdit){at,19,
            {0xd9,0x06,0xd8,0x1d,0x8c,0x45,0x78,0,0xdf,0xe0,0xf6,0xc4,1,0x0f,0x85},
            {0xe8,0,0,0,0,0x78,12,0x0f,0x85,0,0,0,0,0xe9,0,0,0,0,0x90}};
        DWORD call=(uintptr_t)equipment_visibility-(at+5);
        DWORD rejected=sites[i].skip-(at+19),skip=sites[i].skip-(at+13),draw=sites[i].draw-(at+18);
        memcpy(pair[i].before+15,&rejected,4);
        memcpy(pair[i].after+1,&call,4);
        memcpy(pair[i].after+9,&skip,4);
        memcpy(pair[i].after+14,&draw,4);
    }
}

static void install_equipment_edges(void) {
    BattleEdit pair[2];
    equipment_edits(pair);
    apply_battle_edits(pair,2);
}

static void install_trails(void) {
    BattleEdit calls[]={
        {0x475f7e,5,{0xe8,0xad,0x38,0x14,0},{0xe8}},
        {0x4767a1,5,{0xe8,0x8a,0x30,0x14,0},{0xe8}}
    };
    for (unsigned i=0;i<2;i++) {
        DWORD rel=(uintptr_t)admit_trail-calls[i].site-5;
        memcpy(calls[i].after+1,&rel,4);
    }
    apply_battle_edits(calls,2);
}

static void install_fragments(void) {
    const BYTE before[]={0xa0,0x78,0x27,0xb4,0};
    BYTE after[]={0xa0,0,0,0,0};
    DWORD addr=(DWORD)(uintptr_t)&fragment_hold;
    memcpy(after+1,&addr,4);
    if (memcmp((void *)0x40595f,before,5)) return;
    if (!change(0x405614,before,after,5)) return;
    if (change(0x40595f,before,after,5)) {
        if (redirect(0x4052de,0x405600,(uintptr_t)draw_fragment)) return;
        change(0x40595f,after,before,5);
    }
    change(0x405614,after,before,5);
}
/* The save editor appends by replacing the first NUL. Its existing-save
 * selector clears 35 DWORDs at 71395a. Do the same for the default name,
 * or typing after cancelling a longer name reveals its old suffix. */
static WCHAR *__cdecl default_save_name(WCHAR *out,const WCHAR *name) {
    const size_t capacity=70;
    size_t i=0;
    while (i+1<capacity && name[i]) {
        out[i]=name[i];
        ++i;
    }
    memset(out+i,0,(capacity-i)*sizeof(*out));
    return out;
}

static BYTE __cdecl map_key_event(UINT msg,WPARAM key,LPARAM param) {
    map_key_message(msg,key);
    return ((BattleInput)0x604de0)(msg,key,param);
}

/* WineD3D on the tested SVGA3D device corrupts indexed UP draws.
 * Reuse the VirtualBox fallback only on the confirmed paths. A Windows
 * VMware driver can report the same PCI ID as Wine's SVGA3D renderer. */
static int needs_expanded_draws(DWORD vendor, DWORD device, int wine) {
    return (vendor==0x80ee && device==0xbeef) ||
           (wine && vendor==0x15ad && device==0x0405);
}
/* Fog.tga uses raw zero for transparent black. Its loader already
 * marks every nonblack source pixel opaque before RGB555 rounding.
 * FogPage passes the last indexed image's colour key to SetColorKey.
 * After a weather change that can be the sky's magenta. Give just
 * this upload its own range and leave the shared palette key alone. */
static void install_fog_key(uintptr_t site) {
    static const DWORD black[2]={0,0};
    const BYTE before[]={0x68,0xb0,0xe6,0x95,0}; /* push 0x95e6b0 */
    BYTE after[sizeof before]={0x68};
    DWORD address=(DWORD)(uintptr_t)black;
    memcpy(after+1,&address,sizeof address);
    change(site,before,after,sizeof before);
}

/* The closing menu wipe indexes 29 rows of animation data with
 * trunc(progress * 28). After row 28 the game draws only the background.
 * It also compares two distant RGB565 pixels. Even after the art is gone
 * one driver returned 0820 and 0821 until the 150% timeout. Keep early
 * equality and every drawable frame. Limit only this fallback, using
 * the same normalised time and the first index outside the table. */
static void install_wipe_end(uintptr_t image) {
    static const BYTE scale[]={0xd8,0x0d,0xf4,0x13,0x79,0x00};
    static const BYTE count[]={0x83,0xf8,0x1d,0x7d,0x66};
    static const BYTE test[]={
        0x66,0x3b,0x84,0x51,0x20,0x03,0,0,0x74,0x10,0xd9,0x45,0xf0,
        0xdc,0x1d,0x28,0x95,0x78,0,0xdf,0xe0,0xf6,0xc4,0x41,0x75,0x03};
    static const double end=29.0/28.0;
    static const double original=1.5;
    static const float factor=28.f;
    DWORD address=(DWORD)(uintptr_t)&end;
    if (memcmp((const void *)(image+0x6dc575),scale,sizeof scale) ||
        memcmp((const void *)(image+0x6dc5a2),count,sizeof count) ||
        memcmp((const void *)(image+0x6dc634),test,sizeof test) ||
        memcmp((const void *)(image+0x7913f4),&factor,sizeof factor) ||
        memcmp((const void *)(image+0x789528),&original,sizeof original)) return;
    change(image+0x6dc643,test+15,(const BYTE *)&address,sizeof address);
}

/* The Sicily lesson polls twice per picture. Its 15 polls can expire
 * between the first release and WM_LBUTTONDBLCLK. Keep the game's
 * minimum checks and let Windows finish recognising the gesture.
 * The lesson clears its shared counter on entry. A confirmed double
 * click follows the original success path immediately. */
typedef struct { DWORD start, interval; } SicilyClick;

static DWORD sicily_poll(SicilyClick *click,DWORD count,DWORD now,DWORD interval) {
    if (!count) {
        click->start=now;
        click->interval=interval;
    }
    if (count==14 && now-click->start<click->interval) return count;
    return count+1;
}

static DWORD __cdecl sicily_order(void) {
    static SicilyClick click;
    DWORD count=GAME(DWORD,0xb45984);
    return sicily_poll(&click,count,GetTickCount(),count ? 0 : GetDoubleClickTime());
}

static void install_sicily_order(uintptr_t site) {
    /* mov eax,[counter] / inc eax / cmp eax,15 / mov [counter],eax.
     * Only replace the first two instructions. The flags, store and
     * branches stay in the game. ECX and EDX are dead at these sites. */
    const BYTE before[]={0xa1,0x84,0x59,0xb4,0,0x40,0x83,0xf8,15,0xa3,0x84,0x59,0xb4,0};
    BYTE after[]={0xe8,0,0,0,0,0x90};
    DWORD offset=(uintptr_t)sicily_order-(site+5);
    if (memcmp((void *)site,before,sizeof before)) return;
    memcpy(after+1,&offset,sizeof offset);
    change(site,before,after,sizeof after);
}

/* For PCM16 with the same number of frames the effect loader calls
 * 6782f0 once per sample frame. Mono averages each sample with itself,
 * stereo stores the first and last channel. Both preserve every bit.
 * Leave resampling, mixing and incomplete frames to the original code. */
static int copy_effect(BYTE *out,DWORD capacity,const WAVEFORMATEX *mix,
                       const BYTE *src,DWORD bytes,const WAVEFORMATEX *fmt) {
    WORD channels=fmt->nChannels;
    if (!bytes || bytes!=capacity || (channels!=1 && channels!=2) ||
        fmt->wFormatTag!=WAVE_FORMAT_PCM || mix->wFormatTag!=WAVE_FORMAT_PCM ||
        mix->nChannels!=channels || fmt->wBitsPerSample!=16 || mix->wBitsPerSample!=16 ||
        fmt->nBlockAlign!=channels*2 || fmt->nBlockAlign!=mix->nBlockAlign ||
        !fmt->nSamplesPerSec || fmt->nSamplesPerSec!=mix->nSamplesPerSec ||
        bytes%fmt->nBlockAlign) return 0;
    memcpy(out,src,bytes);
    return 1;
}

typedef void (__thiscall *EffectConvert)(BYTE *,BYTE *,DWORD,WAVEFORMATEX *);
static void __fastcall convert_effect(BYTE *effect,void *unused,BYTE *src,DWORD bytes,WAVEFORMATEX *fmt) {
    (void)unused;
    if (!copy_effect(*(BYTE **)(effect+4),*(DWORD *)effect,(WAVEFORMATEX *)(effect+8),src,bytes,fmt))
        ((EffectConvert)0x6781c0)(effect,src,bytes,fmt);
}

/* In the verified WaveReadFile byte loop, EAX is pchNext, ECX is
 * pchEndRead, EBP points to the destination, ESI counts bytes copied
 * and EDI is the clamped request. Copy only what is already available.
 * Keep the game's cursor update, refill, short read and error paths. */
__attribute__((naked)) static void copy_wave_span(void) {
    __asm__ volatile (
        "pushl %edi\n\t"
        "pushl %ecx\n\t"
        "subl %eax,%ecx\n\t"
        "subl %esi,%edi\n\t"
        "cmpl %edi,%ecx\n\t"
        "jbe 1f\n\t"
        "movl %edi,%ecx\n\t"
        "1: leal (%ebp,%esi),%edi\n\t"
        "leal (%esi,%ecx),%edx\n\t"
        "movl %eax,%esi\n\t"
        "rep movsb\n\t"
        "movl %esi,%eax\n\t"
        "movl %edx,%esi\n\t"
        "popl %ecx\n\t"
        "popl %edi\n\t"
        "ret");
}
static void install_wave_span(void) {
    static const BYTE before[]={0x8a,0x10,0x40,0x88,0x14,0x2e,0x46,0x3b,0xf7};
    BYTE after[]={0xe8,0,0,0,0,0x90,0x90,0x3b,0xf7};
    DWORD offset=(uintptr_t)copy_wave_span-0x678746;
    memcpy(after+1,&offset,sizeof offset);
    change(0x678741,before,after,sizeof before);
}

/* At a map edge the formation planner can test a corner near INT_MIN
 * and INT_MAX. Its distance conversion then produces 0x80000000.
 * The engine divides 128 by that unsigned value and walks 2^24 steps.
 * Keep its endpoints, x87 sampling, wraparound, collision responses
 * and every possible visit to the map, even after a coordinate wraps.
 *
 * At the inner call at 543452 the two WORDs at EBP+8 are the cell,
 * and EBP+12 is the loop counter (54346B). Only this call has that
 * layout. The initial and final tests deliberately use other sites. */
typedef struct { WORD x,z; DWORD index; } RouteSample;

static unsigned edge_distance(unsigned cell,unsigned side) {
    if (cell<side) return 0;
    unsigned back=cell-side+1,forward=65536-cell;
    return back<forward ? back : forward;
}

static unsigned outside_samples(const RouteSample *p,unsigned side) {
    if (!side || side>65535) return 0;
    unsigned x=edge_distance(p->x,side),z=edge_distance(p->z,side);
    /* Each component advances by at most 128 world units. Before the
     * last sample even single-precision products have spacing <=128.
     * Allow two 128-unit cells per step, including rounding. Stay
     * strictly short of both the edge and a possible 16-bit wrap. */
    unsigned distance=x>z ? x : z;
    return distance ? (distance-1)/2 : 0;
}

typedef BYTE (__thiscall *CellTest)(void *,RouteSample *,void *,uintptr_t,void *,void *);
static BYTE __fastcall route_cell(void *route,void *unused,RouteSample *p,void *hit,
                                   uintptr_t ignore,void *point,void *kind) {
    (void)unused;
    /* 4834B0 returns type 6 for every outside cell. With the boundary
     * itself ignored, 542D40 clears the same outputs on every visit.
     * Test this cell normally and advance only past redundant probes. */
    if (ignore==0xb85878 && GAME(DWORD,0xb85824)==0x33800000 &&
        GAME(float,0xb85820)>=-128.f && GAME(float,0xb85820)<=128.f &&
        GAME(float,0xb8581c)>=-128.f && GAME(float,0xb8581c)<=128.f)
        p->index+=outside_samples(p,GAME(unsigned,0x7b3c58));
    return ((CellTest)0x542cf0)(route,p,hit,ignore,point,kind);
}


static void install_effect_copy(void) {
    const BYTE before[]={0xe8,0xb5,0,0,0};
    BYTE after[]={0xe8,0,0,0,0};
    DWORD offset=(uintptr_t)convert_effect-0x67810b;
    memcpy(after+1,&offset,sizeof offset);
    change(0x678106,before,after,sizeof before);
}

#include "terrain_video.h"
#include "terrain_kit.h"
#include "terrain_tutorial.h"

void mtw_native_terrain_install(IDirect3D9 *api,HMODULE system_d3d9) {
    static LONG installed;
    D3DCAPS9 caps;
    if (InterlockedCompareExchange(&installed,1,0) || !mtw_verified_terrain_host()) return;
    install_kit();
    install_effect_copy();
    install_equipment_edges();
    redirect(0x543452,0x542cf0,(uintptr_t)route_cell);
    install_wave_span();
    install_sprite_rows();
    install_fog_key(0x4da571);
    install_wipe_end(0);
    install_sicily_order(0x4e4cc7); /* march */
    install_sicily_order(0x4e54b2); /* run */
    install_sicily_order(0x4e56cd); /* run follow-up */
    install_sicily_order(0x4e7ea4); /* charge */
    campaign_ticks();
    install_tutorial_pointer();
    install_battle_timing();
    install_held_map_zoom();
    install_map_point();
    install_video_steps();
    static const BYTE name_args[]={0x51,0x68,0x40,0x13,0xc8,0};
    if (!memcmp((const void *)0x7098d5,name_args,sizeof name_args))
        redirect(0x7098db,0x7704eb,(uintptr_t)default_save_name);
    if (GetModuleHandleW(L"winex11.drv") &&
        GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"wine_get_version"))
        keypad.x11=redirect(0x41f932,0x604de0,(uintptr_t)map_key_event);
    int copies=install_present_copy();
    D3DADAPTER_IDENTIFIER9 adapter;
    int identified=SUCCEEDED(IDirect3D9_GetAdapterIdentifier(api,0,0,&adapter));
    integrated_profile=identified && adapter.VendorId==0x1002 && adapter.DeviceId==0x13c0;
    int wine=identified && adapter.VendorId==0x15ad &&
        GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"wine_get_version")!=NULL;
    expand_indexed=identified && needs_expanded_draws(adapter.VendorId,adapter.DeviceId,wine);
    discrete_profile=identified && adapter.VendorId==0x10de && adapter.DeviceId==0x2c05;
    /* The original dispatch has the stack in ECX and its table in EDX. */
    const BYTE layers[]={0x6a,4,0xff,0x52,4};
    BYTE call_layers[5]={0xe8};
    DWORD layer_rel=(uintptr_t)battle_layers-0x4c8d4d;
    memcpy(call_layers+1,&layer_rel,4);
    int layers_ready=change(0x4c8d48,layers,call_layers,sizeof layers);
    label_hook=redirect(0x4b8126,0x4156e0,(uintptr_t)draw_total);
    if (discrete_profile) {
        install_counters();
        if (system_d3d9)
            extended_factory=(CreateExtended)(uintptr_t)GetProcAddress(
                    system_d3d9,"Direct3DCreate9Ex");
    }
    install_output_events();
    install_queue();
    if (copies) install_canvas();
    if (install_target_completion()) install_campaign_lock();
    install_mode_wait();
    redirect(0x432ce1,0x402160,(uintptr_t)prepare_scene);
    preserve_focus_textures((BYTE *)0x40caa0,(const BYTE *)0x6d7478);
    redirect(0x432cb7,0x40caa0,(uintptr_t)resume_loading);
    /* Check the folder table, six arguments and original formatter. */
    static const BYTE sky_args[]={
        0x8b,4,0x85,0,0x23,0x7b,0,0x8b,0x14,0x8d,0x10,0x23,0x7b,0,
        0x52,0x56,0x50,0x57,0x68,0x84,0x23,0x7b,0,0x68,0x20,0xef,0x95,0
    };
    if (redirect(0x432f4d,0x40caa0,(uintptr_t)resume_battle) &&
        !memcmp((const void *)0x44c9ee,sky_args,sizeof sky_args))
        redirect(0x44ca0a,0x76d2a3,(uintptr_t)sky_name);
    redirect(0x6d6f6b,0x402160,(uintptr_t)prepare_mode);
    redirect(0x6d6f83,0x402160,(uintptr_t)prepare_mode);
    install_opening();
    install_menu_cleanup();
    int clock_ready=redirect(0x432e1b,0x41f1f0,(uintptr_t)frame_service);
    memset(&caps,0,sizeof(caps));
    shader_supported=SUCCEEDED(IDirect3D9_GetDeviceCaps(api,0,D3DDEVTYPE_HAL,&caps)) &&
                     caps.PixelShaderVersion>=D3DPS_VERSION(2,0);
    const BYTE jump[]={0xe9,0x04,0x15,0xb3,0x00};
    if (!memcmp((void *)0x411e62,jump,sizeof(jump)) &&
        redirect(0xf43377,0xf3e2c0,(uintptr_t)sample_depth)) {
        /* sub edx,eax / fld dword ptr [projection_depth]. The original
         * zero and 0xffff guards still precede this instruction. */
        const BYTE before[]={0x89,0x4c,0x24,0,0x2b,0xd0,0xdb,0x44,0x24,0};
        BYTE after[]={0x2b,0xd0,0xd9,0x05,0,0,0,0,0x90,0x90};
        DWORD address=(DWORD)(uintptr_t)&projection_depth;
        memcpy(after+4,&address,4);
        int projected=change(0x4bfbff,before,after,sizeof(before));
        install_geometry();
        allow_geometry_depth(projected);
    }
    if (caps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT) {
        const BYTE before[]={0x68,0x22,1,0,0},mixed[]={0x68,0x82,1,0,0};
        if (change(0xf3edb5,before,mixed,5)) clip_extreme_triangles=integrated_profile;
    }
    const BYTE clock_store[] = {0xa3,0x6c,0x27,0xb4,0x00};
    if (clock_ready && !memcmp((void *)0x432e10,clock_store,sizeof(clock_store)) &&
        redirect(0x5b96af,0x5b8000,(uintptr_t)advance_particle)) {
        install_effect_clock();
        install_fragments();
        install_trails();
    }
    redirect(0x411e52,0x467a90,(uintptr_t)finish_world);
    if (redirect(0x46e108,0x4c8d90,(uintptr_t)paint_cursor) &&
        redirect(0x46da6b,0x4c86e0,(uintptr_t)begin_hit)) {
        redirect(0x41f916,0x4bf920,(uintptr_t)battle_input);
        cursor_hook=redirect(0x4125c2,0x4d7840,(uintptr_t)cursor_text);
    }
    const BYTE old[]={0xe8,0x39,0x37,0xfa,0xff,0x8b,6,0x8b,0xce,0xff,0x50,0x14};
    /* 4C4270 saved ESI. Pass its caller from [esp+4] in EDX. */
    BYTE code[]={0x8b,0xce,0x8b,0x54,0x24,4,0xe8,0,0,0,0,0x90};
    DWORD rel=(uintptr_t)paint_widget-0x4c435d;
    memcpy(code+7,&rel,4);
    if (redirect(0x402d12,0x73bdb1,(uintptr_t)copy_rows) &&
        change(0x4c4352,old,code,sizeof(code)) && layers_ready)
        install_battle_messages(0x40829b);
}
