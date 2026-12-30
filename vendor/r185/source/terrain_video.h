/* Original 32-bit Video Options. Only the two resolution sliders use this
 * translation. No hooks on general input or frame presentation. */
#include "resolution_steps.h"

typedef struct {
    const mtw_resolution_record *modes;
    const uint32_t *vector;
    uint32_t count, length;
    uintptr_t adapter;
    unsigned row;
} VideoList;

typedef struct {
    VideoList source;
    uint32_t stops;
    ResolutionStep map[MTW_RESOLUTION_FILTER_CAPACITY];
} VideoTrack;
static VideoTrack tracks[2];

static VideoList video_list(uintptr_t adapter,unsigned row) {
    VideoList v={
        GAME(const mtw_resolution_record *,adapter+0x34),
        GAME(const uint32_t *,adapter+(row ? 0x44 : 0x54)),
        GAME(uint32_t,adapter+0x28),
        GAME(uint32_t,adapter+(row ? 0x20 : 0x24)),
        adapter,row
    };
    return v;
}

/* The file has no width/height fields. Remember their meaning only for
 * the specific cfg last saved by this installation. The game alone owns
 * cfg reads and writes. Missing preferences or a replaced cfg are normal. */
static const WCHAR video_key[]=L"Software\\LouieWoolger\\Medieval Total War Unofficial Patch\\Video";
typedef struct {
    DWORD tag;
    DWORD ordinal[2],width[2],height[2];
} VideoChoice;
static DWORD fallback[2]={UINT32_MAX,UINT32_MAX};
static VideoChoice choice;

/* Tie a hint to the exact legacy configuration. An external replacement
 * (or an unavailable file) must leave the native ordinals authoritative. */
static DWORD cfg_tag(const BYTE *data) {
    DWORD tag=2166136261u;
    for (unsigned i=0;i<0x8f0;i++) tag=(tag^data[i])*16777619u;
    return tag;
}
static int matches_cfg(DWORD tag) {
    HANDLE f=CreateFileW(L"Medieval.Cfg",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,
                         NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if (f==INVALID_HANDLE_VALUE) return 0;
    BYTE buf[0x8f1];
    DWORD n;
    int ok=ReadFile(f,buf,sizeof buf,&n,NULL) && n==0x8f0 && cfg_tag(buf)==tag;
    CloseHandle(f);
    return ok;
}

static int started;
static VideoTrack *row_track(VideoList v) {
    VideoTrack *t=tracks+v.row;
    if (memcmp(&t->source,&v,sizeof v)) {
        t->source=v;
        t->stops=v.length<=MTW_RESOLUTION_FILTER_CAPACITY ?
            resolution_steps(t->map,v.modes,v.count,v.vector,v.length,v.row ? 3 : 1,&output.modes) : 0;
    }
    return t;
}
static void invalidate_tracks(void) {
    tracks[0].source.adapter=tracks[1].source.adapter=0;
}
static const mtw_resolution_record *row_record(VideoList v,uint32_t index) {
    if (v.vector && v.modes && index<v.length && v.vector[index]<v.count)
        return v.modes+v.vector[index];
    return NULL;
}
static int select_size(VideoList v,DWORD old,DWORD w,DWORD h) {
    VideoTrack *t=row_track(v);
    if (!t->stops) return 0;
    unsigned i=v.row;
    int missing;
    DWORD index=restore_ordinal(v.modes,v.count,v.vector,v.length,old,w,h,&missing,t->map);
    const mtw_resolution_record *r=row_record(v,index);
    if (!r) return 0;
    if (missing && w && h) {
        choice.width[i]=w;
        choice.height[i]=h;
        fallback[i]=index;
    } else fallback[i]=UINT32_MAX;
    GAME(DWORD,0xe77b04+4*i)=GAME(DWORD,0xe7d1f0+4*i)=index;
    GAME(DWORD,0x7a2788-8*i)=r->width;
    GAME(DWORD,0x7a278c-8*i)=r->height;
    return 1;
}

/* Resolve hotplug and mode-list changes outside the window procedure.
 * A changed active choice wins over a temporary fallback. */
static void video_refresh(void) {
    DWORD adapter=GAME(DWORD,0x895f8c);
    if (!started || adapter>63 || !output_dirty || !DEVICE) return;
    output_dirty=0;
    if (!read_output(DEVICE,&output)) return;
    invalidate_tracks();
    for (unsigned i=0;i<2;i++) {
        VideoList v=video_list(0xe7a1e0+96*adapter,i);
        DWORD index=GAME(DWORD,0xe7d1f0+4*i);
        int restore=index==fallback[i] && fallback[i]!=UINT32_MAX;
        DWORD w=restore ? choice.width[i] : GAME(DWORD,0x7a2788-8*i);
        DWORD h=restore ? choice.height[i] : GAME(DWORD,0x7a278c-8*i);
        select_size(v,index,w,h);
    }
}

static int __cdecl restore_video(void) {
    DWORD adapter=GAME(DWORD,0x895f8c);
    if (adapter>63) return 0;
    WCHAR location[MAX_PATH];
    HKEY key;
    DWORD len=GetModuleFileNameW(NULL,location,MAX_PATH);
    int valid=0;
    if (len && len<MAX_PATH &&
        RegOpenKeyExW(HKEY_CURRENT_USER,video_key,0,KEY_QUERY_VALUE,&key)==ERROR_SUCCESS) {
        DWORD type=0,n=sizeof choice;
        valid=RegQueryValueExW(key,location,NULL,&type,(BYTE *)&choice,&n)==ERROR_SUCCESS &&
            type==REG_BINARY && n==sizeof choice && matches_cfg(choice.tag);
        RegCloseKey(key);
    }
    output_dirty=!read_output(DEVICE,&output);
    invalidate_tracks();
    for (unsigned row=0;row<2;row++) {
        VideoList v=video_list(0xe7a1e0+96*adapter,row);
        DWORD old=GAME(DWORD,0xe77b04+4*row);
        const mtw_resolution_record *r=row_record(v,old);
        fallback[row]=UINT32_MAX;
        int known=valid && old==choice.ordinal[row] && choice.width[row] && choice.height[row];
        DWORD w=known ? choice.width[row] : r ? r->width : 0;
        DWORD h=known ? choice.height[row] : r ? r->height : 0;
        if (!select_size(v,old,w,h)) return 0;
    }
    started=1;
    return 1;
}

typedef BYTE (__cdecl *WriteCfg)(HANDLE,const BYTE *,DWORD,DWORD *,void *,int);
static BYTE __cdecl save_video(HANDLE file,const BYTE *data,DWORD length,
        DWORD *written,void *overlapped,int synchronous) {
    BYTE result=((WriteCfg)0x4126e0)(file,data,length,written,overlapped,synchronous);
    WCHAR location[MAX_PATH];
    VideoChoice next;
    DWORD adapter=GAME(DWORD,0x895f8c);
    DWORD len=GetModuleFileNameW(NULL,location,MAX_PATH);
    if (result && written && *written==length && length==0x8f0 && adapter<=63 && len && len<MAX_PATH) {
        next.tag=cfg_tag(data);
        HKEY key;
        memcpy(next.ordinal,data+180,sizeof next.ordinal);
        for (unsigned row=0;row<2;row++) {
            VideoList v=video_list(0xe7a1e0+96*adapter,row);
            DWORD index=next.ordinal[row];
            if (!v.vector || !v.modes || index>=v.length || v.vector[index]>=v.count) goto done;
            /* A temporary fallback need not erase the preferred size. */
            if (index!=fallback[row]) fallback[row]=UINT32_MAX;
            next.width[row]=index==fallback[row] ? choice.width[row] : v.modes[v.vector[index]].width;
            next.height[row]=index==fallback[row] ? choice.height[row] : v.modes[v.vector[index]].height;
        }
        if (!RegCreateKeyExW(HKEY_CURRENT_USER,video_key,0,NULL,0,KEY_SET_VALUE,NULL,&key,NULL)) {
            RegSetValueExW(key,location,0,REG_BINARY,(const BYTE *)&next,sizeof next);
            RegCloseKey(key);
        }
    }
done:
    return result;
}
/* New settings and rejected configurations bypass the saved ordinals.
 * They join at 6DE56A, before the first 800x600 request. Check that the
 * adapter can supply both rows there, without replacing the game's
 * defaults or applying hints belonging to a different configuration.
 * A negative offset selects the original unavailable-display path. */
static int __cdecl startup_adapter(void) {
    DWORD adapter=GAME(DWORD,0x895f8c);
    if (adapter>63) return -1;
    if (!started && read_output(DEVICE,&output)) {
        invalidate_tracks();
        for (unsigned i=0;i<2;i++)
            if (!row_track(video_list(0xe7a1e0+96*adapter,i))->stops) return -1;
    }
    return (int)adapter*96;
}

/* CALL, TEST EAX, conditional error jump, success jump. */
static void video_gate(BYTE *code,uintptr_t site,uintptr_t check,BYTE condition,uintptr_t resume) {
    const BYTE gate[]={0xe8,0,0,0,0,0x85,0xc0,0x0f,condition,0,0,0,0,0xe9,0,0,0,0};
    DWORD target=check-site-5,fail=0x6de749-site-13,ok=resume-site-sizeof gate;
    memcpy(code,gate,sizeof gate);
    memcpy(code+1,&target,4);
    memcpy(code+9,&fail,4);
    memcpy(code+14,&ok,4);
}

static void install_video_memory(void) {
    /* Two consecutive gates occupy the old unchecked lookup block.
     * Saved ordinals enter the first. All startup paths enter the second
     * via the game's common adapter-offset calculation at 6DE56A. */
    const BYTE original[]={
        0x8b,0x15,4,0x7b,0xe7,0,0x8d,4,0x40,0xc1,0xe0,5,0x89,0x15,0xf0,0xd1,0xe7,0,
        0x8b,0x88,4,0xa2,0xe7,0,0x3b,0xca,0x7f,0x11,0x4a,0x3b,0xca,0x89,0x15,0xf0,0xd1,0xe7
    };
    const BYTE offset[]={0x8d,4,0x40,0xc1,0xe0,5};
    const BYTE resume[]={0xa1,0x8c,0x5f,0x89,0};
    const BYTE error[]={0x8b,0x0d,0x40,0x6b,0x8d,0};
    BYTE load[sizeof original],common[]={0xe9,0,0,0,0,0x90};
    video_gate(load,0x6de4be,(uintptr_t)restore_video,0x84,0x6de565); /* JZ */
    video_gate(load+18,0x6de4d0,(uintptr_t)startup_adapter,0x88,0x6de570); /* JS */
    DWORD delta=0x6de4d0u-0x6de56fu;
    memcpy(common+1,&delta,4);
    if (memcmp((void *)0x6de565,resume,sizeof resume) || memcmp((void *)0x6de749,error,sizeof error) ||
        !change(0x6de4be,original,load,sizeof load)) return;
    if (change(0x6de56a,offset,common,sizeof common)) {
        if (redirect(0x6e99d3,0x4126e0,(uintptr_t)save_video)) return;
        change(0x6de56a,common,offset,sizeof offset);
    }
    change(0x6de4be,load,original,sizeof load);
}

/* Enumeration may refill the very same allocations. Invalidate both
 * maps even when pointer identity and list length have not changed. */
typedef int (__cdecl *EnumerateVideo)(uintptr_t,uintptr_t,uintptr_t,uintptr_t);
static int __cdecl enumerate_video(uintptr_t adapter,uintptr_t a,uintptr_t b,uintptr_t c) {
    output_dirty=1;
    invalidate_tracks();
    return ((EnumerateVideo)0x6dce50)(adapter,a,b,c);
}

/* At startup the game's closest-size search replaces an ordinal by the
 * last match, including when the previously selected record was identical.
 * Keep that preference, but never transfer it to a different record. */
typedef void (__cdecl *ChooseVideo)(uintptr_t,int,int,int);
static void __cdecl choose_video(uintptr_t adapter,int w,int h,int strategy) {
    ((ChooseVideo)0x6de850)(adapter,w,h,strategy);
    unsigned row=!(strategy&255);
    VideoList v=video_list(adapter,row);
    uint32_t *active=(uint32_t *)(0xe7d1f0+4*row);
    uint32_t saved=GAME(uint32_t,0xe77b04+4*row);
    if (saved<v.length && *active<v.length && saved!=*active && v.vector && v.modes &&
        v.vector[saved]<v.count && v.vector[*active]<v.count &&
        !memcmp(v.modes+v.vector[saved],v.modes+v.vector[*active],sizeof *v.modes))
        *active=saved;
    /* First launch has no cfg. It skips the restore site entirely and
     * selects battle, then strategy by dimension after the opening. */
    if (!started && row==0) {
        started=1;
        output_dirty=1;
        video_refresh();
    }
}

typedef void (__cdecl *MoveThumb)(BYTE *,int,int,int,int,int,int);
static uint32_t WINAPI video_step(BYTE *control,unsigned row) {
    if (output_dirty) video_refresh();
    uintptr_t adapter=0xe7a1e0+96*GAME(uint32_t,0x895f8c);
    VideoList v=video_list(adapter,row);
    uint32_t current=GAME(uint32_t,0xe7d1f0+4*row);
    VideoTrack *track=row_track(v);
    uint32_t n=track->stops;
    if (!n) {
        /* No usable size on this output. Leave the remembered ordinal and
         * dimensions alone. NO_STEP never reaches the game's mode array. */
        *(int *)(control+0x50)=398;
        return NO_STEP;
    }
    if (current>=v.length || track->map[current].stop==NO_STEP)
        current=track->map[0].preferred;
    uint32_t pos=track->map[current].stop;
    track->map[pos].preferred=current;
    int *x=(int *)(control+0x50);
    *x=398+thumb_pixel(pos,n);
    if (n==1) return current;
    ((MoveThumb)0x6e6850)(control,398,row ? 390 : 300,SLIDER_TRAVEL,20,n,1);
    uint32_t next=thumb_stop(pos,n,*x-398,control[0x2a]);
    *x=398+thumb_pixel(next,n);
    if (pos!=next) fallback[row]=UINT32_MAX;
    return track->map[next].preferred;
}

/* Enter with the control in ESI. Keep the original hover, row focus,
 * change sound, index update, dimensions and label lookup. EDI carries
 * the translated ordinal across the game's thiscall hit test. */
static int install_video_row(uintptr_t at,uintptr_t rounding,uintptr_t resume,unsigned row) {
    BYTE before[]={0xa1,0x8c,0x5f,0x89,0,0xb9,0x8e,1,0,0,0xba,0x2c,1,0,0,0xbf,0x52,0,0,0};
    BYTE after[]={0x6a,0,0x56,0xe8,0,0,0,0,0x89,0xc7,0xbb,1,0,0,0,0xe9,0,0,0,0};
    /* Reuse the displaced rounding code. On NO_STEP jump directly to
     * the native label control lookup. Battle also passes its control
     * name on the stack. EDI survives both lookups. */
    const BYTE round[]={
        0xd9,0x45,8,0xd8,0x1d,0x8c,0x45,0x78,0,0x33,0xff,0xdf,0xe0,0xf6,0xc4,
        0x40,0x75,0x19,0xdb,0x46,0x50,0xd8,0x25,0x6c,0x15,0x79,0,0xd8,0x75,8,
        0xd9,0x5d,8,0x50,0xd9,0x45,8,0xdb,0x1c,0x24,0x58,0x8b,0xf8
    };
    const BYTE lookup[]={0x8b,0x8c,0x8a,8,0x13,0,0};
    const BYTE label[]={0x8b,0x48,0x10};
    BYTE code[sizeof round]={
        0x83,0xff,0xff,0x75,38,                 /* cmp edi,-1 / jne selection */
        0x68,0xa4,0xe7,0x81,0,                  /* battle control only */
        0xa1,0xd0,0xf5,0xe6,0,0xe9,0,0,0,0,    /* load frontend / jmp label */
        0x83,0xff,0xff,0x74,8,                  /* string lookup, or unavailable */
        0,0,0,0,0,0,0,0xc3,0xb9,0,0,0,0,0xc3
    };
    BYTE fetch[]={0xe8,0,0,0,0,0x90,0x90};
    uintptr_t control=row ? 0x70ce79 : 0x70ccac;
    uintptr_t text=row ? 0x70ced0 : 0x70cd19;
    DWORD jump=control-rounding-20,read=rounding+20-text-5;
    DWORD unavailable=(uintptr_t)L"Unavailable";
    if (!row) memset(code+5,0x90,5);
    memcpy(code+16,&jump,4);
    memcpy(code+25,lookup,sizeof lookup);
    memcpy(code+34,&unavailable,4);
    memcpy(fetch+1,&read,4);
    BYTE selection[]={0x8b,0x0d,0xf0,0xd1,0xe7,0,0x3b,0xcf};
    DWORD call=(uintptr_t)video_step-at-8,tail=resume-at-sizeof after;
    before[11]+=90*row;
    after[1]=(BYTE)row;
    selection[2]+=4*row;
    memcpy(after+4,&call,4);
    memcpy(after+16,&tail,4);
    if (memcmp((void *)rounding,round,sizeof round) ||
        memcmp((void *)control,label,sizeof label) ||
        memcmp((void *)(rounding+sizeof round),selection,sizeof selection) ||
        !change(at,before,after,sizeof after)) return 0;
    if (change(rounding,round,code,sizeof round)) {
        if (change(text,lookup,fetch,sizeof lookup)) return 1;
        change(rounding,code,round,sizeof round);
    }
    change(at,after,before,sizeof after);
    return 0;
}
static void install_video_steps(void) {
    if (!redirect(0x6ddd2f,0x6dce50,(uintptr_t)enumerate_video)) return;
    install_video_memory();
    if (install_video_row(0x70cb7b,0x70cc27,0x70cc09,0))
        redirect(0x6d59ba,0x6de850,(uintptr_t)choose_video);
    if (install_video_row(0x70cd4b,0x70cdf6,0x70cdd9,1))
        redirect(0x6d5995,0x6de850,(uintptr_t)choose_video);
}
