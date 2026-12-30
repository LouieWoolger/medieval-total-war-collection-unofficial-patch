/* The game draws into its selected 565 surface. Reuse the current
 * fullscreen output when one filtered presentation copy suffices.
 * The original 800x600 menu route remains the fallback. */
#include "menu_geometry.h"
typedef BOOL (WINAPI *OriginalMove)(HWND,int,int,int,int,int);
typedef BOOL (WINAPI *OriginalClip)(const RECT *);
static int ready_for_mode(IDirect3DDevice9 *dev,HWND window);
static int proc_ready,canvas_ready,display_hooks,restore_pointer_ready;

typedef struct {
    IDirect3DDevice9 *device;
    HMONITOR monitor;
    DWORD signature,limit_w,limit_h;
    UINT adapter;
    D3DFORMAT format;
} OutputKey;

static OutputKey output_key(void) {
    return (OutputKey){DEVICE,output.monitor,output.signature,output.modes.width,output.modes.height,
                       output.adapter,output.format};
}
static int on_output(OutputKey key) {
    return key.device==DEVICE && key.monitor==output.monitor &&
        key.limit_w==output.modes.width && key.limit_h==output.modes.height &&
        key.adapter==output.adapter && key.format==output.format && key.signature==output.signature;
}
static struct {
    OutputKey current,checked;
    MenuSize last,plan,logical,pending;
    MenuBox image;
    UINT refresh;
    int active,blocked,draw_fallback,recovering,presented,lock_failed;
} canvas;

/* Saved before the first fullscreen switch. Never take a temporary
 * game mode or a different monitor to be the player's desktop. */
static struct {
    OutputKey key;
    MenuSize size;
    UINT hz;
} desktop;

static void canvas_forget(void) {
    canvas.active=canvas.draw_fallback=canvas.recovering=canvas.presented=0;
    canvas.refresh=0;
    canvas.logical=canvas.pending=canvas.last=canvas.plan=(MenuSize){0};
    canvas.current=(OutputKey){0};
}
static void canvas_record(const D3DPRESENT_PARAMETERS *pp,MenuSize logical) {
    canvas.last=(MenuSize){pp->BackBufferWidth,pp->BackBufferHeight};
    canvas.current=output_key();
    canvas.logical=logical;
    canvas.lock_failed=0;
    canvas.pending=(MenuSize){0};
    canvas.active=!same_size(logical,canvas.last) && fit_scene(logical,canvas.last,&canvas.image);
    canvas.draw_fallback=canvas.presented=canvas.recovering=0;
    canvas.plan=(MenuSize){0};
}

static LRESULT CALLBACK canvas_proc(HWND hwnd,UINT msg,WPARAM flags,LPARAM pos) {
    if (msg==WM_DISPLAYCHANGE || msg==WM_DEVICECHANGE || msg==WM_SETTINGCHANGE)
        output_dirty=1;
    if (msg==WM_DEVICECHANGE || (msg==WM_ACTIVATEAPP && flags)) {
        canvas.checked=(OutputKey){0};
        output_dirty=1;
    }
    /* Wheel messages carry screen coordinates. Leave those alone. */
    if (canvas.active && msg>=WM_MOUSEMOVE && msg<=WM_MBUTTONDBLCLK) {
        MenuBox r=canvas.image;
        pos=MAKELPARAM(menu_axis((short)LOWORD(pos),r.left,r.right,canvas.logical.width),
                       menu_axis((short)HIWORD(pos),r.top,r.bottom,canvas.logical.height));
    }
    return ((WNDPROC)0x41f3e0)(hwnd,msg,flags,pos);
}

/* Exercise the actual format conversion and filtered copy once per
 * device/output. Release both scratch surfaces before any reset. */
static int can_project(IDirect3DDevice9 *dev) {
    if (on_output(canvas.checked)) return !canvas.blocked;
    IDirect3DSurface9 *src=NULL,*dst=NULL;
    RECT rect={2,0,18,12};
    HRESULT hr=D(CreateRenderTarget,8,6,D3DFMT_R5G6B5,D3DMULTISAMPLE_NONE,0,FALSE,&src,NULL);
    if (SUCCEEDED(hr)) hr=D(CreateRenderTarget,20,12,output.format,D3DMULTISAMPLE_NONE,0,FALSE,&dst,NULL);
    if (SUCCEEDED(hr)) hr=D(ColorFill,src,NULL,0xff000000);
    if (SUCCEEDED(hr)) hr=D(ColorFill,dst,NULL,0xff000000);
    if (SUCCEEDED(hr)) hr=D(StretchRect,src,NULL,dst,&rect,D3DTEXF_LINEAR);
    if (dst) IDirect3DSurface9_Release(dst);
    if (src) IDirect3DSurface9_Release(src);
    canvas.checked=output_key();
    canvas.blocked=FAILED(hr);
    return !canvas.blocked;
}

/* Classic D3D9 cannot be probed between DEVICENOTRESET and Reset.
 * Check the output through Windows alone. A changed path, rotation,
 * preferred size or missing identity invalidates the old proof. */
static int can_restore_output(HWND h) {
    if (!canvas.presented || !canvas.refresh || !on_output(canvas.current) ||
        !output.monitor || MonitorFromWindow(h,MONITOR_DEFAULTTONULL)!=output.monitor) return 0;
    VideoOutput live={0};
    live.info.cbSize=sizeof live.info;
    if (!GetMonitorInfoW(output.monitor,(MONITORINFO *)&live.info) ||
        lstrcmpiW(live.info.szDevice,output.info.szDevice)) return 0;
    if (!screen_paths(&live)) legacy_output(&live);
    if (!live.paths || live.paths!=output.paths || live.signature!=output.signature ||
        live.modes.width!=output.modes.width || live.modes.height!=output.modes.height) return 0;
    output.info=live.info;
    output_dirty=1;
    return 1;
}

static MenuSize scene_output(HWND h,MenuSize logical,int restoring) {
    MenuSize none={0};
    IDirect3DDevice9 *dev=DEVICE;
    if (!canvas_ready || !dev || !active_window(h)) return none;
    /* During 6EAE83 the game clears its inactive flag only AFTER the
     * forced Reset. A foreground, ready device may keep a proven canvas
     * on that same output. Still perform the game's recovery Reset. */
    if (restoring && (!canvas.active || canvas.blocked || !same_size(canvas.logical,logical))) return none;
    if (game_rescales(GAME(DWORD,0xe7d164),GAME(DWORD,0x895f8c),
                      GAME(float,0x799f34),GAME(float,0x799f38))) return none;
    if (!ready_for_mode(dev,h)) {
        if (restoring && dev!=extended_device &&
            IDirect3DDevice9_TestCooperativeLevel(dev)==D3DERR_DEVICENOTRESET &&
            can_restore_output(h)) {
            canvas.recovering=1;
            return canvas.last;
        }
        return none;
    }
    if (output_dirty) video_refresh();
    if (!output.monitor || (restoring && !on_output(canvas.current))) return none;
    MenuBox rect;
    D3DDISPLAYMODE mode;
    if (FAILED(D(GetDisplayMode,0,&mode)) || !mode.RefreshRate) return none;
    const ModeSize *source=supported_mode(&output.modes,logical.width,logical.height);
    const ModeSize *home=supported_mode(&output.modes,desktop.size.width,desktop.size.height);
    int movie=logical.width==640 && logical.height==480;
    int menu=logical.width==800 && logical.height==600 && !GAME(DWORD,0x89441c);
    /* An above-desktop selection must stay at its full size. Keep the
     * existing menu reuse path there until another scene needs a switch. */
    int retain=menu && on_output(canvas.current) &&
        (canvas.last.width>desktop.size.width || canvas.last.height>desktop.size.height);
    if (home && !retain && (source || movie || menu) && on_output(desktop.key) &&
        MonitorFromWindow(h,MONITOR_DEFAULTTONULL)==output.monitor &&
        desktop.hz>=mode.RefreshRate && (!home->hz || home->hz>=desktop.hz) &&
        !same_size(logical,desktop.size) && fit_scene(logical,desktop.size,&rect) && can_project(dev))
        return desktop.size;
    if (!menu) return none;
    MenuSize map={GAME(int,0x7a2788),GAME(int,0x7a278c)};
    MenuSize battle={GAME(int,0x7a2780),GAME(int,0x7a2784)};
    MenuSize target=on_output(canvas.current) ? retain_menu(canvas.last,map,battle) : map;
    if (!menu_fit(target,&rect) || (target.width==800 && target.height==600)) return none;
    const ModeSize *available=supported_mode(&output.modes,target.width,target.height);
    if (!available || (available->hz && available->hz<mode.RefreshRate) || !can_project(dev)) return none;
    return target;
}

static BOOL WINAPI move_output(HWND h,int x,int y,int width,int height,BOOL redraw) {
    canvas.plan=(MenuSize){0};
    canvas.recovering=0;
    canvas.pending=(MenuSize){width,height};
    if ((!x && !y) || (x==output.info.rcMonitor.left && y==output.info.rcMonitor.top))
        canvas.plan=scene_output(h,canvas.pending,GAME(DWORD,0xf44064)!=0);
    if (canvas.plan.width) {
        RECT r=output.info.rcMonitor;
        if (GAME(OriginalMove,0x7842e4)(h,r.left,r.top,canvas.plan.width,canvas.plan.height,redraw))
            return TRUE;
        canvas.plan=(MenuSize){0};
    }
    return GAME(OriginalMove,0x7842e4)(h,x,y,width,height,redraw);
}

static BOOL WINAPI clip_output(const RECT *r) {
    if (r && ((!r->left && !r->top) ||
              (r->left==output.info.rcMonitor.left && r->top==output.info.rcMonitor.top))) {
        MenuBox box;
        MenuSize client={r->right-r->left,r->bottom-r->top};
        int pending=same_size(client,canvas.pending) && fit_scene(client,canvas.plan,&box);
        if (pending || (canvas.active && same_size(client,canvas.logical))) {
            if (!pending) box=canvas.image;
            POINT origin={0};
            if (ClientToScreen(GAME(HWND,0xf44060),&origin)) {
                MenuBox s=screen_box(box,origin.x,origin.y);
                RECT area={s.left,s.top,s.right,s.bottom};
                return GAME(OriginalClip,0xf3c080)(&area);
            }
        }
    }
    return GAME(OriginalClip,0xf3c080)(r);
}
static void native_size(HWND h,MenuSize size) {
    RECT r=output.info.rcMonitor;
    canvas_forget();
    GAME(OriginalMove,0x7842e4)(h,r.left,r.top,size.width,size.height,FALSE);
    RECT normal={r.left,r.top,r.left+size.width,r.top+size.height};
    if (active_window(h)) GAME(OriginalClip,0xf3c080)(&normal);
}

/* DISCARD makes uncovered pixels undefined after every flip. */
static HRESULT canvas_blit(IDirect3DDevice9 *dev,IDirect3DSurface9 *src,IDirect3DSurface9 *dst) {
    MenuBox b=canvas.image;
    RECT rect={b.left,b.top,b.right,b.bottom};
    int w=canvas.last.width,h=canvas.last.height;
    HRESULT hr=D3D_OK;
    if (b.left || b.top || b.right!=w || b.bottom!=h) {
        /* Classic D3D9 benefits from a single full discard clear. Keep
         * the smaller writes for Ex, where a full fill cost more. */
        if (dev!=extended_device) hr=D(ColorFill,dst,NULL,0xff000000);
        else {
            RECT before={0,0,w,b.top},after={0,b.bottom,w,h};
            if (b.left || b.right<w) {
                before=(RECT){0,0,b.left,h};
                after=(RECT){b.right,0,w,h};
            }
            if (before.right>0 && before.bottom>0) hr=D(ColorFill,dst,&before,0xff000000);
            if (SUCCEEDED(hr) && after.left<w && after.top<h) hr=D(ColorFill,dst,&after,0xff000000);
        }
    }
    if (SUCCEEDED(hr)) hr=D(StretchRect,src,NULL,dst,&rect,D3DTEXF_LINEAR);
    return hr;
}

static int canvas_call(uintptr_t address,uintptr_t original,uintptr_t hook) {
    BYTE before[]={0xff,0x15,0,0,0,0};
    BYTE code[]={0xe8,0,0,0,0,0x90};
    DWORD rel=hook-address-5;
    memcpy(before+2,&original,4);
    memcpy(code+1,&rel,4);
    return change(address,before,code,sizeof code);
}

static int redirect(uintptr_t at,uintptr_t old,uintptr_t target);

static void install_output_events(void) {
    const BYTE proc[]={0xba,0xe0,0xf3,0x41,0};
    BYTE replacement[5]={0xba};
    DWORD target=(uintptr_t)canvas_proc;
    memcpy(replacement+1,&target,4);
    proc_ready=change(0xf3db73,proc,replacement,5);
}

/* The game reads the pointer directly during a drag and recentres it
 * through a second thunk. Those calls must use the same mapping as
 * WM_MOUSEMOVE, including the offset of the active monitor. */
static BOOL WINAPI read_pointer(POINT *p) {
    if (!GetCursorPos(p)) return FALSE;
    if (canvas.active) {
        MenuBox b=canvas.image;
        POINT local=*p;
        if (ScreenToClient(GAME(HWND,0xf44060),&local)) {
            p->x=menu_axis(local.x,b.left,b.right,canvas.logical.width);
            p->y=menu_axis(local.y,b.top,b.bottom,canvas.logical.height);
        }
    }
    return TRUE;
}
static BOOL WINAPI place_pointer(int x,int y) {
    if (canvas.active) {
        MenuBox b=canvas.image;
        POINT local={screen_axis(x,b.left,b.right,canvas.logical.width),
                     screen_axis(y,b.top,b.bottom,canvas.logical.height)};
        if (ClientToScreen(GAME(HWND,0xf44060),&local)) return SetCursorPos(local.x,local.y);
    }
    return SetCursorPos(x,y);
}

/* Restoring the display moves the pointer to the origin then to the
 * centre before Windows can deliver a pending button press. Leave
 * the pointer alone only when returning to the same live battlefield
 * with a valid point inside its image. Never replay lost input. */
static BOOL WINAPI centre_on_entry(int x,int y) {
    HWND window=GAME(HWND,0xf44060);
    DWORD owner=GAME(DWORD,0xb42988);
    if (restore_pointer_ready && GAME(DWORD,0xf44064) && owner && owner==resume_click.last_owner &&
        active_window(window) && canvas.logical.width==WIDTH && canvas.logical.height==HEIGHT &&
        !GAME(DWORD,0x95eb28) && !GAME(DWORD,0x95eb2c)) {
        POINT p;
        RECT client;
        MenuBox image=canvas.active ? canvas.image : (MenuBox){0,0,WIDTH,HEIGHT};
        if (GetClientRect(window,&client) && client.right==canvas.last.width &&
            client.bottom==canvas.last.height && GetCursorPos(&p) && ScreenToClient(window,&p) &&
            inside_image(image,p.x,p.y))
            return TRUE;
    }
    return place_pointer(x,y);
}

static void install_canvas(void) {
    const BYTE before[]={0x8b,0x15,0xd4,0x42,0x78,0,0xff,0xe2};
    BYTE jump[]={0xe9,0,0,0,0,0x90,0x90,0x90};
    DWORD rel=(DWORD)(uintptr_t)place_pointer-0xf3d9f5;
    memcpy(jump+1,&rel,4);
    canvas_ready=proc_ready && display_hooks &&
        canvas_call(0x4c02dc,0x7842d8,(uintptr_t)read_pointer) &&
        change(0xf3d9f0,before,jump,sizeof jump) &&
        canvas_call(0xf3e99b,0xf3c080,(uintptr_t)clip_output) &&
        canvas_call(0xf40daa,0xf3c080,(uintptr_t)clip_output) &&
        canvas_call(0x6d6317,0x7842e4,(uintptr_t)move_output);
    restore_pointer_ready=canvas_ready &&
        redirect(0x6dcbc3,0xf3d9f0,(uintptr_t)centre_on_entry) &&
        redirect(0x6dccbd,0xf3d9f0,(uintptr_t)centre_on_entry);
}
