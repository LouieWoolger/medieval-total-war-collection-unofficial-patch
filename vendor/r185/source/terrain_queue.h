/* Bounded backpressure for the measured hybrid Radeon. A ready event,
 * an ordinary frame, loss or a missing timer never causes a wait. All
 * D3D calls, including release before either Reset, stay on the game
 * thread. The two markers belong to exactly one device generation. */
typedef HANDLE (WINAPI *OpenFrameTimer)(LPSECURITY_ATTRIBUTES,LPCWSTR,DWORD,DWORD);
static struct {
    IDirect3DDevice9 *device;
    IDirect3DQuery9 *event[2];
    HANDLE timer;
    unsigned next;
    int ready,disabled;
} queue;

static void close_queue(void) {
    for (unsigned i=0;i<2;i++)
        if (queue.event[i]) IDirect3DQuery9_Release(queue.event[i]);
    if (queue.timer) CloseHandle(queue.timer);
    memset(&queue,0,sizeof queue);
}

static int queue_init(IDirect3DDevice9 *dev) {
    /* CREATE_WAITABLE_TIMER_HIGH_RESOLUTION. Do not request a system
     * timer period or substitute a coarse Sleep on older Windows. */
    FARPROC create=GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"CreateWaitableTimerExW");
    OpenFrameTimer open_timer;
    memcpy(&open_timer,&create,sizeof open_timer);
    if (!open_timer || !(queue.timer=open_timer(NULL,NULL,2,SYNCHRONIZE|TIMER_MODIFY_STATE)))
        return 0;
    queue.device=dev;
    for (unsigned i=0;i<2;i++)
        if (FAILED(D(CreateQuery,D3DQUERYTYPE_EVENT,&queue.event[i]))) return 0;
    return 1;
}

static void service_queue(IDirect3DDevice9 *dev,HRESULT presented) {
    if (presented!=D3D_OK || dev!=DEVICE || GAME(DWORD,0xf44064) ||
        (queue.device && queue.device!=dev)) {
        close_queue();
        return;
    }
    if (queue.disabled) return;
    /* The queue grew only with rapid submissions. Skip the timer and
     * both event operations when rendering already takes longer. */
    if (GAME(DWORD,0xb4276c)>4) {
        queue.ready=0;
        return;
    }
    if (!queue.device && !queue_init(dev)) goto disable;
    unsigned next=queue.next;
    if (FAILED(IDirect3DQuery9_Issue(queue.event[next],D3DISSUE_END))) goto disable;
    queue.next=next^1u;
    if (!queue.ready) {queue.ready=1;return;}
    BOOL done=FALSE;
    HRESULT hr=IDirect3DQuery9_GetData(queue.event[queue.next],&done,sizeof done,D3DGETDATA_FLUSH);
    if (FAILED(hr)) goto disable;
    if (hr==S_FALSE) {
        LARGE_INTEGER due;
        due.QuadPart=-5000; /* 0.5 ms, once, only if the preceding GPU event is still pending */
        if (!SetWaitableTimer(queue.timer,&due,0,NULL,NULL,FALSE) ||
            WaitForSingleObject(queue.timer,2)==WAIT_FAILED) goto disable;
    }
    return;
disable:
    close_queue();
    queue.disabled=1;
}

/* OBS Game Capture normally inspects target zero during Present. The game
 * has already converted its 565 drawing surface to the 32-bit swap chain.
 * Expose that completed buffer just for the call. Never copy it again or
 * keep a reference across a mode change. SetRenderTarget resets both the
 * viewport and the scissor rectangle, including when restoring the target. */
static HRESULT capture_present(IDirect3DDevice9 *dev) {
    IDirect3DSurface9 *drawing=NULL,*back=NULL;
    D3DVIEWPORT9 viewport;
    RECT scissor;
    int switched=SUCCEEDED(D(GetRenderTarget,0,&drawing)) && drawing &&
        SUCCEEDED(D(GetBackBuffer,0,0,D3DBACKBUFFER_TYPE_MONO,&back)) &&
        back && back!=drawing && SUCCEEDED(D(GetViewport,&viewport)) &&
        SUCCEEDED(D(GetScissorRect,&scissor)) &&
        SUCCEEDED(D(SetRenderTarget,0,back));
    HRESULT hr=D(Present,NULL,NULL,NULL,NULL);
    if (switched && SUCCEEDED(D(SetRenderTarget,0,drawing))) {
        D(SetViewport,&viewport);
        D(SetScissorRect,&scissor);
    }
    if (back) IDirect3DSurface9_Release(back);
    if (drawing) IDirect3DSurface9_Release(drawing);
    return hr;
}

static HRESULT WINAPI queue_present(IDirect3DDevice9 *dev) {
    /* The capture module can load after launch. No driver state queries
     * in ordinary play. Only the hybrid profile needs queue servicing. */
    static unsigned probe;
    static int capturing;
    if (!(probe++ & 31)) capturing=GetModuleHandleW(L"graphics-hook32.dll")!=NULL;
    HRESULT hr=capturing ? capture_present(dev) : D(Present,NULL,NULL,NULL,NULL);
    if (canvas.active) {
        if (hr==D3D_OK) canvas.presented=1;
        else if (FAILED(hr) && hr!=D3DERR_DEVICELOST) canvas.blocked=1;
    }
    if (output_dirty && hr==D3D_OK) video_refresh();
    if (integrated_profile) service_queue(dev,hr);
    return hr;
}

#include "terrain_display.h"

static HRESULT WINAPI queue_reset(IDirect3DDevice9 *dev,D3DPRESENT_PARAMETERS *params) {
    close_queue();
    forget_display();
    return D(Reset,params);
}

static void install_queue(void) {
    /* Game Reset, teardown Reset before final device Release, Present.
     * Require both Reset sites and the matching Present site. */
    static const BYTE a[]={0x8b,0x41,0x40,0xff,0xd0};
    static const BYTE b[]={0x8b,0x52,0x40,0x51,0x50,0xff,0xd2};
    static const BYTE c[]={0x8b,0x51,0x44,0x6a,0,0x6a,0,0x6a,0,0x6a,0,0x50,0xff,0xd2};
    BYTE reset[]={0xe8,0,0,0,0};
    BYTE finish[]={0x51,0x50,0xe8,0,0,0,0};
    BYTE submit[]={0x50,0xe8,0,0,0,0,0x90,0x90,0x90,0x90,0x90,0x90,0x90,0x90};
    DWORD target=(DWORD)(uintptr_t)queue_reset;
    DWORD rel=(DWORD)(uintptr_t)mode_reset-0xf3ed5d;
    memcpy(reset+1,&rel,4);
    rel=target-0xf3ef15;
    memcpy(finish+3,&rel,4);
    rel=(DWORD)(uintptr_t)queue_present-0xf3ef66;
    memcpy(submit+2,&rel,4);
    if (memcmp((void *)0xf3ed58,a,sizeof a) || memcmp((void *)0xf3ef0e,b,sizeof b) ||
        memcmp((void *)0xf3ef60,c,sizeof c)) return;
    if (!change(0xf3ed58,a,reset,sizeof a)) return;
    if (change(0xf3ef0e,b,finish,sizeof b)) {
        if (change(0xf3ef60,c,submit,sizeof c)) {
            install_display_creation();
            return;
        }
        change(0xf3ef0e,finish,b,sizeof b);
    }
    change(0xf3ed58,reset,a,sizeof a);
}
