/* The Collection requests the battle mode for both its loading screen
 * and its scene. The game has already detached and released its own
 * surfaces at the Reset site. Keep an exact copy of the driver defaults
 * before any game resource is bound. Never retain it across a real Reset. */
static struct {
    IDirect3DDevice9 *device;
    D3DPRESENT_PARAMETERS request;
    IDirect3DStateBlock9 *defaults;
    int reused;
} display;

static void forget_display(void) {
    canvas_forget();
    memset(&resume_click,0,sizeof resume_click);
    if (display.defaults) IDirect3DStateBlock9_Release(display.defaults);
    memset(&display,0,sizeof display);
    memset(&ground,0,sizeof ground);
    projection_depth=0;
}

static int active_window(HWND hwnd) {
    return hwnd && hwnd==GetForegroundWindow() && !IsIconic(hwnd);
}

static int same_mode(IDirect3DDevice9 *dev,const D3DPRESENT_PARAMETERS *pp) {
    return dev && dev==display.device && display.defaults && pp &&
           !pp->Windowed && pp->BackBufferWidth && pp->BackBufferHeight &&
           !pp->EnableAutoDepthStencil && pp->SwapEffect==D3DSWAPEFFECT_DISCARD &&
           !memcmp(&display.request,pp,sizeof *pp);
}

/* TestCooperativeLevel always succeeds on Ex. Validate focus recovery
 * only at mode changes, never by polling a device in the frame loop. */
static int ready_for_mode(IDirect3DDevice9 *dev,HWND window) {
    if (dev==extended_device)
        return IDirect3DDevice9Ex_CheckDeviceState((IDirect3DDevice9Ex *)dev,window)==D3D_OK;
    return IDirect3DDevice9_TestCooperativeLevel(dev)==D3D_OK;
}

static int reuse_display(IDirect3DDevice9 *dev,const D3DPRESENT_PARAMETERS *pp) {
    IDirect3DSurface9 *back=NULL;
    D3DDISPLAYMODE mode;
    RECT client;
    if (!same_mode(dev,pp) || dev!=DEVICE || GAME(DWORD,0xf44064) ||
        !active_window(pp->hDeviceWindow) || !GetClientRect(pp->hDeviceWindow,&client) ||
        client.right!=(LONG)pp->BackBufferWidth || client.bottom!=(LONG)pp->BackBufferHeight ||
        !ready_for_mode(dev,pp->hDeviceWindow) ||
        FAILED(D(GetDisplayMode,0,&mode)) || mode.Width!=pp->BackBufferWidth ||
        mode.Height!=pp->BackBufferHeight || mode.Format!=pp->BackBufferFormat ||
        (pp->FullScreen_RefreshRateInHz && mode.RefreshRate!=pp->FullScreen_RefreshRateInHz) ||
        FAILED(D(GetBackBuffer,0,0,D3DBACKBUFFER_TYPE_MONO,&back)) || !back)
        return 0;
    int ok=SUCCEEDED(D(SetDepthStencilSurface,NULL)) &&
           SUCCEEDED(D(SetRenderTarget,0,back)) &&
           SUCCEEDED(IDirect3DStateBlock9_Apply(display.defaults));
    IDirect3DSurface9_Release(back);
    return ok && ready_for_mode(dev,pp->hDeviceWindow);
}

static void save_defaults(IDirect3DDevice9 *dev,D3DPRESENT_PARAMETERS requested) {
    IDirect3DStateBlock9 *state=NULL;
    if (dev && !requested.Windowed && !requested.EnableAutoDepthStencil &&
        SUCCEEDED(D(CreateStateBlock,D3DSBT_ALL,&state)) && state) {
        display.defaults=state;
        display.request=requested;
        display.device=dev;
    }
}

/* On the tested GeForce, ordinary fullscreen focus loss repeatedly
 * rebuilds the driver device. Ex keeps it valid between applications.
 * The loader retains the system runtime. Its optional export cannot
 * be inferred from CreateDevice, which may belong to a compatibility
 * layer instead. XP and other adapters keep the original path. */
static int texture_site_ready;
typedef HRESULT (WINAPI *CreateExtended)(UINT,IDirect3D9Ex **);
static CreateExtended extended_factory;
static int create_extended(UINT adapter,D3DDEVTYPE type,HWND window,
        DWORD flags,D3DPRESENT_PARAMETERS *pp,IDirect3DDevice9 **result) {
    IDirect3D9Ex *runtime=NULL;
    /* The texture profile was identified on adapter zero only. The
     * classic device uses the same display optimisation on any ordinal. */
    if (adapter || !texture_site_ready || pp->Windowed || type!=D3DDEVTYPE_HAL || !extended_factory ||
        FAILED(extended_factory(D3D_SDK_VERSION,&runtime)) || !runtime) return 0;
    D3DPRESENT_PARAMETERS copy=*pp;
    D3DDISPLAYMODEEX mode={sizeof(mode),pp->BackBufferWidth,pp->BackBufferHeight,
            pp->FullScreen_RefreshRateInHz,pp->BackBufferFormat,D3DSCANLINEORDERING_UNKNOWN};
    IDirect3DDevice9Ex *device=NULL;
    HRESULT hr=IDirect3D9Ex_CheckDeviceFormat(runtime,adapter,type,mode.Format,
            D3DUSAGE_DYNAMIC,D3DRTYPE_TEXTURE,D3DFMT_A1R5G5B5);
    if (SUCCEEDED(hr)) hr=IDirect3D9Ex_CheckDeviceFormat(runtime,adapter,type,mode.Format,
            D3DUSAGE_DYNAMIC,D3DRTYPE_TEXTURE,D3DFMT_R5G6B5);
    if (SUCCEEDED(hr)) hr=IDirect3D9Ex_CreateDeviceEx(runtime,adapter,type,window,
            flags,&copy,&mode,&device);
    IDirect3D9Ex_Release(runtime);
    if (FAILED(hr) || !device) return 0;
    *pp=copy;
    *result=extended_device=(IDirect3DDevice9 *)device;
    return 1;
}

/* Preserve the game's device type, flags and window. The displaced
 * instruction stores the last zero in the presentation structure. */
static HRESULT WINAPI create_display(IDirect3D9 *api,UINT adapter,D3DDEVTYPE type,
                                    HWND window,DWORD flags,D3DPRESENT_PARAMETERS *pp,
                                    IDirect3DDevice9 **result) {
    close_queue();
    forget_display();
    pp->PresentationInterval=D3DPRESENT_INTERVAL_DEFAULT;
    D3DPRESENT_PARAMETERS original=*pp;
    MenuSize logical={pp->BackBufferWidth,pp->BackBufferHeight};
    D3DDISPLAYMODE current={0};
    MenuBox box;
    extended_device=NULL;
    output_dirty=1;
    canvas.checked=(OutputKey){0};
    desktop.key=(OutputKey){0};
    desktop.size=(MenuSize){0};
    desktop.hz=0;
    /* Use the actual adapter's desktop mode. Check the device, monitor,
     * client and conversion after creation before trusting that choice. */
    int attempt=canvas_ready && !pp->Windowed && !pp->FullScreen_RefreshRateInHz &&
        active_window(window) && type==D3DDEVTYPE_HAL &&
        ((logical.width==640 && logical.height==480) || (logical.width==800 && logical.height==600)) &&
        SUCCEEDED(IDirect3D9_GetAdapterDisplayMode(api,adapter,&current)) &&
        current.RefreshRate && current.Format==pp->BackBufferFormat &&
        current.Width<=32767 && current.Height<=32767 &&
        fit_scene(logical,(MenuSize){current.Width,current.Height},&box) &&
        MonitorFromWindow(window,MONITOR_DEFAULTTONULL)==IDirect3D9_GetAdapterMonitor(api,adapter);
    if (attempt) {
        pp->BackBufferWidth=current.Width;
        pp->BackBufferHeight=current.Height;
    }
    D3DPRESENT_PARAMETERS requested=*pp;
    HRESULT hr=create_extended(adapter,type,window,flags,pp,result) ? D3D_OK :
            IDirect3D9_CreateDevice(api,adapter,type,window,flags,pp,result);
    if (attempt && FAILED(hr) && !*result && hr!=D3DERR_DEVICELOST) {
        *pp=requested=original;
        attempt=0;
        hr=create_extended(adapter,type,window,flags,pp,result) ? D3D_OK :
            IDirect3D9_CreateDevice(api,adapter,type,window,flags,pp,result);
    }
    if (attempt && hr==D3D_OK) {
        IDirect3DDevice9 *dev=*result;
        D3DDISPLAYMODE now;
        RECT client;
        if (dev==DEVICE && read_output(dev,&output) && output.monitor &&
            MonitorFromWindow(window,MONITOR_DEFAULTTONULL)==output.monitor &&
            supported_mode(&output.modes,current.Width,current.Height) &&
            GetClientRect(window,&client) && client.right==(LONG)current.Width &&
            client.bottom==(LONG)current.Height && SUCCEEDED(D(GetDisplayMode,0,&now)) &&
            now.Width==current.Width && now.Height==current.Height && now.Format==current.Format &&
            now.RefreshRate>=current.RefreshRate && can_project(dev)) {
            canvas_record(&requested,logical);
            canvas.refresh=desktop.hz=now.RefreshRate;
            desktop.size=canvas.last;
            desktop.key=output_key();
        } else if (current.Width!=(UINT)logical.width || current.Height!=(UINT)logical.height) {
            native_size(window,logical);
            requested=*pp=original;
            hr=D(Reset,pp);
            if (FAILED(hr)) {
                IDirect3DDevice9_Release(dev);
                *result=extended_device=NULL;
            }
        }
    }
    if (hr==D3D_OK) save_defaults(*result,requested);
    return hr;
}

static void install_display_creation(void) {
    const BYTE before[]={0x89,0x7c,0x24,0x68,0xff,0xd0};
    BYTE call[]={0xe8,0,0,0,0,0x90};
    DWORD rel=(DWORD)(uintptr_t)create_display-0xf3ee03;
    memcpy(call+1,&rel,4);
    if (!change(0xf3edfe,before,call,sizeof call)) return;
    display_hooks=1;
    /* This profile changes texture management for Ex. The menu copy
     * needs none of those changes on an ordinary D3D9 device. */
    if (!discrete_profile ||
        GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"wine_get_version")) return;
    /* Require the entire original CreateTexture instruction sequence. */
    static const BYTE original[]={0x8b,0x51,0x5c,0x53,0x50,0xff,0xd2};
    BYTE via[]={0x53,0x50,0xe8,0,0,0,0};
    rel=(DWORD)(uintptr_t)texture_create-0xf40a32;
    memcpy(via+3,&rel,4);
    texture_site_ready=change(0xf40a2b,original,via,sizeof via);
    /* Only the full terrain fill at 410BDD. Keep the six BltFast
     * arguments and let the game handle other layouts or failed uploads. */
    if (texture_site_ready && GAME(uintptr_t,0xf3cbcc)==0xf41b10) {
        static const BYTE copy[]={0x8b,0x10,0x56,0x6a,0,0x6a,0,0x50,0xff,0x52,0x1c};
        BYTE upload[]={0x56,0x6a,0,0x6a,0,0x50,0xe8,0,0,0,0};
        rel=(DWORD)(uintptr_t)load_tile-0x410be0;
        memcpy(upload+7,&rel,4);
        change(0x410bd5,copy,upload,sizeof upload);
    }
}

/* Both battle focus pumps rebuild the scene. Some drivers reset inside
 * the outgoing flip, before the next mode request. A successful reuse
 * immediately afterwards does not mean the old front image survived. */
enum { LOAD_IDLE, LOAD_RETURN, LOAD_RESET };
static int returning_to_load;

/* Only normal mode requests reach this wrapper. The teardown site
 * always invokes queue_reset, including restoration of the desktop. */
static HRESULT WINAPI mode_reset(IDirect3DDevice9 *dev,D3DPRESENT_PARAMETERS *pp) {
    close_queue();
    memset(&ground,0,sizeof ground);
    projection_depth=0;
    MenuSize logical={pp->BackBufferWidth,pp->BackBufferHeight};
    D3DPRESENT_PARAMETERS wide,*game=pp;
    D3DDISPLAYMODE before={0},after;
    int projected=0;
    RECT client;
    /* A lost flip can reach Reset before MoveWindow. In that case
     * keep a proven, unchanged fullscreen client through the recovery.
     * Never override a failed move or a rejected display plan. */
    if (!canvas.pending.width && canvas.active && canvas.presented &&
        dev==DEVICE && !pp->Windowed && !pp->FullScreen_RefreshRateInHz &&
        same_size(canvas.logical,logical) && on_output(canvas.current) &&
        GetClientRect(pp->hDeviceWindow,&client) &&
        client.right==canvas.last.width && client.bottom==canvas.last.height) {
        MenuSize size=scene_output(pp->hDeviceWindow,logical,1);
        if (same_size(size,canvas.last)) {
            canvas.plan=size;
            canvas.pending=logical;
        }
    }
    if (canvas.plan.width) {
        if (canvas.recovering) before.RefreshRate=canvas.refresh;
        if (same_size(logical,canvas.pending) && !pp->Windowed &&
            !pp->FullScreen_RefreshRateInHz && active_window(pp->hDeviceWindow) &&
            !canvas.blocked && (canvas.recovering ?
                on_output(canvas.current) && IDirect3DDevice9_TestCooperativeLevel(dev)==D3DERR_DEVICENOTRESET :
                on_output(canvas.checked) && ready_for_mode(dev,pp->hDeviceWindow) &&
                SUCCEEDED(D(GetDisplayMode,0,&before))) && before.RefreshRate) {
            wide=*pp;
            wide.BackBufferWidth=canvas.plan.width;
            wide.BackBufferHeight=canvas.plan.height;
            pp=&wide;
            projected=1;
        } else native_size(pp->hDeviceWindow,logical);
    }
    if (!canvas.recovering && (!canvas.current.device || on_output(canvas.current)) && reuse_display(dev,pp)) {
        canvas_record(pp,logical);
        canvas.refresh=projected ? before.RefreshRate : 0;
        display.reused=1;
        return D3D_OK;
    }
    forget_display();
    D3DPRESENT_PARAMETERS requested=*pp;
    HRESULT result=D(Reset,pp);
    /* Windows may clamp MoveWindow to the OLD fullscreen desktop until
     * Reset succeeds. Validate the final client, as we do on reuse. */
    if (projected && (result!=D3D_OK || !GetClientRect(requested.hDeviceWindow,&client) ||
        client.right!=(LONG)requested.BackBufferWidth || client.bottom!=(LONG)requested.BackBufferHeight ||
        FAILED(D(GetDisplayMode,0,&after)) ||
        after.Width!=requested.BackBufferWidth || after.Height!=requested.BackBufferHeight ||
        after.Format!=requested.BackBufferFormat || after.RefreshRate<before.RefreshRate)) {
        native_size(game->hDeviceWindow,logical);
        canvas.blocked=1;
        projected=0;
        if (result==D3DERR_DEVICELOST || result==D3DERR_DEVICENOTRESET) return result;
        requested=*game;
        result=D(Reset,game);
    }
    if (result==D3D_OK) {
        if (!projected && (requested.BackBufferWidth!=800 || requested.BackBufferHeight!=600))
            canvas.checked=(OutputKey){0};
        canvas_record(&requested,logical);
        if (projected) canvas.refresh=after.RefreshRate;

        if (returning_to_load) returning_to_load=LOAD_RESET;
        /* Ex can retain battle fog across Reset. The 2D wipes assume the
         * classic device default, including on later same-mode reuse. */
        if (dev==extended_device) D(SetRenderState,D3DRS_FOGENABLE,FALSE);
        save_defaults(dev,requested);
        map_key_reset();
        resume_click.owner=GAME(DWORD,0xb42988);
    }
    return result;
}

/* A full black clear needs no pixels from the just-presented scene.
 * Downloading that target into the staging surface and immediately locking
 * it can block the game on a pending driver transfer during focus recovery.
 * Leave custom sizes, locked surfaces and failed operations to the game. */
static int clear_scene_colour(void) {
    IDirect3DDevice9 *dev=DEVICE;
    D3DSURFACE_DESC desc;
    if (!plain_frame() || WIDTH<=0 || HEIGHT<=0 ||
        FAILED(IDirect3DSurface9_GetDesc(COLOUR,&desc)) ||
        desc.Width!=(UINT)WIDTH || desc.Height!=(UINT)HEIGHT ||
        desc.Format!=D3DFMT_R5G6B5 || desc.Pool!=D3DPOOL_DEFAULT ||
        !(desc.Usage&D3DUSAGE_RENDERTARGET)) return 0;
    return SUCCEEDED(D(ColorFill,COLOUR,NULL,0));
}

/* 402160 clears the new drawing surface and then immediately blits the
 * empty surface to the display. Keep the same clear, but retain the last
 * real progress frame until the first scene flip replaces it. No cached
 * image, timer or change to the movie and menu fades. */
static void prepare_scene(void) {
    if (!DEVICE || !COLOUR || GAME(DWORD,0xf44064) ||
        !active_window(GAME(HWND,0xf44060))) {
        ((Render)0x402160)();
        return;
    }
    if (clear_scene_colour()) return;
    ((Render)0x411fa0)();
    ((void (*)(void *,int,int,int,int))0x73bd29)(BITS,PITCH,WIDTH,HEIGHT,0);
    ((Render)0x4121b0)();
}

static int resume_loading(void) {
    int saved=returning_to_load;
    returning_to_load=LOAD_RETURN;
    int result=((int (__cdecl *)(void))0x40caa0)();
    returning_to_load=saved;
    return result;
}

static int can_redraw_load(void) {
    return DEVICE && COLOUR && GAME(void *,0x8dcce4) &&
           !GAME(DWORD,0xf44064) && !GAME(DWORD,0x8dcd08) &&
           !GAME(void *,0x95eb28) && active_window(GAME(HWND,0xf44060)) &&
           ready_for_mode(DEVICE,GAME(HWND,0xf44060));
}

typedef struct {
    BYTE *pixels;
    DWORD reserved[3];
    WORD width,height;
    DWORD tail;
} LoadPicture;
_Static_assert(sizeof(LoadPicture)==24,"game image size");
typedef void *(__thiscall *LoadImageFile)(LoadPicture *,const char *,int);
typedef void (__thiscall *ReleaseImageFile)(LoadPicture *);

/* 71CA29 scales (482,702,336,46) from the 1280x1024 original. Compose
 * the completed bar in the original BGR pixels before the game's scaler.
 * Leave customised dimensions alone. Never advance the progress counter. */
static void completed_strip(LoadPicture *picture) {
    if (picture->width!=1280 || picture->height!=1024 ||
        GAME(DWORD,0xeeb3cc)!=100 || GAME(void *,0xeeb3e0)) return;
    LoadPicture strip={0};
    ((LoadImageFile)0x425710)(&strip,(const char *)0x8b9bec,0);
    if (strip.pixels && strip.width==336 && strip.height==46)
        for (int y=0;y<46;y++)
            memcpy(picture->pixels+3*((702+y)*1280+482),strip.pixels+3*y*336,3*336);
    ((ReleaseImageFile)0x425dc0)(&strip);
}

/* Use the game's image loader, path, scaler and destructor from 71C98F.
 * Nothing is retained across a mode switch or even a second presentation. */
static int redraw_load(void) {
    if (!returning_to_load || !can_redraw_load()) return 0;
    LoadPicture image={0};
    ((LoadImageFile)0x425710)(&image,(const char *)0x8b9bcc,0);
    int valid=image.pixels && image.width && image.height;
    if (valid) {
        completed_strip(&image);
        valid=can_redraw_load();
        if (valid) ((void (*)(LoadPicture *))0x40c110)(&image);
    }
    ((ReleaseImageFile)0x425dc0)(&image);
    return valid;
}

static void prepare_mode(void) {
    int reused=display.reused;
    display.reused=0;
    if (reused) {
        if (returning_to_load==LOAD_RESET) redraw_load();
        prepare_scene();
    } else if (redraw_load()) prepare_scene();
    else ((Render)0x402160)();
}

/* The game always sleeps 100 ms after SetDisplayMode, even if the
 * synchronous operation has succeeded and the device is usable. Keep
 * the original wait on failure or loss of focus. */
static void WINAPI mode_ready(HRESULT result,DWORD wait) {
    IDirect3DDevice9 *dev=DEVICE;
    if (result!=D3D_OK || !dev || GAME(DWORD,0xf44064) ||
        !active_window(GAME(HWND,0xf44060)) ||
        !ready_for_mode(dev,GAME(HWND,0xf44060)))
        Sleep(wait);
}

static void install_mode_wait(void) {
    const BYTE before[]={0x6a,0x64,0x8b,0xd8,0x89,0x3d,0,0x41,0xf4,0,
                         0x89,0x35,4,0x41,0xf4,0,0xff,0x15,4,0xc0,0xf3,0};
    BYTE call[]={0x53,0xe8,0,0,0,0};
    DWORD rel=(DWORD)(uintptr_t)mode_ready-0xf40de8;
    memcpy(call+2,&rel,4);
    if (!memcmp((void *)0xf40dd2,before,sizeof before))
        change(0xf40de2,before+16,call,sizeof call);
}

/* The capability probe at 6DE0CC uses 800x600, followed by 6DE30C
 * selecting 640x480 for the opening movies before the first Present.
 * Use the same two game flags. Leave menu-only launches and foreign
 * DirectDraw implementations alone. */
typedef HRESULT (WINAPI *SetMode)(void *,DWORD,DWORD,DWORD,DWORD,DWORD);
static HRESULT WINAPI opening_mode(void *object) {
    SetMode set=(*(SetMode **)object)[21];
    if ((uintptr_t)set==0xf40dc0 && !DEVICE &&
        !GAME(BYTE,0xe7d197) && !GAME(BYTE,0xe3c064)) {
        HRESULT result=set(object,640,480,16,0,0);
        if (SUCCEEDED(result) || DEVICE) return result;
    }
    return set(object,800,600,16,0,0);
}

static void install_opening(void) {
    const BYTE before[]={0x53,0x53,0x6a,0x10,0x68,0x58,2,0,0,0x68,0x20,3,0,0,0x50,0xff,0x51,0x54};
    BYTE after[sizeof before];
    DWORD rel=(DWORD)(uintptr_t)opening_mode-0x6de0d2;
    memset(after,0x90,sizeof after);
    after[0]=0x50;
    after[1]=0xe8;
    memcpy(after+2,&rel,4);
    change(0x6de0cc,before,after,sizeof before);
}
