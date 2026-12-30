/* Fullscreen choices belong to the output driven by this device.
 * Never use GetSystemMetrics, the game viewport or a desktop rectangle
 * as the native resolution. All CCD calls are optional on pre-WDDM. */
#include "resolution_steps.h"
typedef struct {
    ModeList modes;
    UINT adapter;
    D3DFORMAT format;
    HMONITOR monitor;
    MONITORINFOEXW info;
    UINT paths;
    DWORD signature;
} VideoOutput;
static VideoOutput output;
static int output_dirty=1;
static void video_refresh(void);

typedef LONG (WINAPI *ScreenPaths)(UINT32,UINT32 *,DISPLAYCONFIG_PATH_INFO *,
    UINT32 *,DISPLAYCONFIG_MODE_INFO *,DISPLAYCONFIG_TOPOLOGY_ID *);
typedef LONG (WINAPI *ScreenInfo)(DISPLAYCONFIG_DEVICE_INFO_HEADER *);
typedef LONG (WINAPI *ScreenCounts)(UINT32,UINT32 *,UINT32 *);

static DWORD path_hash(DWORD old,const void *bytes,size_t size) {
    const BYTE *p=bytes;
    while (size--) old=(old^*p++)*16777619u;
    return old;
}

/* The first preferred detailed timing is useful on systems without CCD.
 * Only trust a valid EDID from the matching monitor's device instance.
 * An unspecified timing, extension-only preference or bad sum gives no cap. */
static int monitor_edid(ModeList *list,const WCHAR *id,int rotated) {
    WCHAR key[384]=L"SYSTEM\\CurrentControlSet\\Enum\\";
    const WCHAR *start=id,*end;
    if (!wcsncmp(id,L"\\\\?\\",4)) start+=4;
    if (_wcsnicmp(start,L"DISPLAY#",8)) return 0;
    end=wcschr(start,L'{');
    if (!end || end-start<10 || end-start>280 || end[-1]!='#') return 0;
    size_t i=wcslen(key);
    for (;start<end;start++) key[i++]=*start=='#' ? L'\\' : *start;
    key[i]=0;
    wcscat(key,L"Device Parameters");
    HKEY h;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,key,0,KEY_QUERY_VALUE,&h)) return 0;
    BYTE b[4096];
    DWORD type,n=sizeof b;
    LONG r=RegQueryValueExW(h,L"EDID",NULL,&type,b,&n);
    RegCloseKey(h);
    const BYTE tag[]={0,255,255,255,255,255,255,0};
    if (r || type!=REG_BINARY || n<128 || memcmp(b,tag,sizeof tag) ||
        b[18]!=1 || !(b[24]&2) || !(b[54]|b[55]) || (b[71]&128)) return 0;
    BYTE sum=0;
    for (unsigned j=0;j<128;j++) sum+=b[j];
    if (sum) return 0;
    unsigned w=b[56]+((b[58]&0xf0)<<4),y=b[59]+((b[61]&0xf0)<<4);
    if (!w || !y) return 0;
    panel_limit(list,w,y,rotated);
    return 1;
}

static int screen_paths(VideoOutput *out) {
    HMODULE u=GetModuleHandleW(L"user32.dll");
    ScreenPaths query=(ScreenPaths)(uintptr_t)GetProcAddress(u,"QueryDisplayConfig");
    ScreenInfo detail=(ScreenInfo)(uintptr_t)GetProcAddress(u,"DisplayConfigGetDeviceInfo");
    ScreenCounts count=(ScreenCounts)(uintptr_t)GetProcAddress(u,"GetDisplayConfigBufferSizes");
    if (!query || !detail || !count) return 0;
    for (int retry=0;retry<3;retry++) {
        UINT32 n=0,m=0;
        if (count(QDC_ONLY_ACTIVE_PATHS,&n,&m) || !n || !m || n>4096 || m>16384) break;
        size_t a=sizeof(DISPLAYCONFIG_PATH_INFO)*n;
        DISPLAYCONFIG_PATH_INFO *paths=HeapAlloc(GetProcessHeap(),0,a+sizeof(DISPLAYCONFIG_MODE_INFO)*m);
        if (!paths) break;
        DISPLAYCONFIG_MODE_INFO *modes=(void *)((BYTE *)paths+a);
        LONG err=query(QDC_ONLY_ACTIVE_PATHS,&n,paths,&m,modes,NULL);
        for (unsigned k=0;!err && k<n;k++) {
            DISPLAYCONFIG_PATH_SOURCE_INFO s=paths[k].sourceInfo;
            DISPLAYCONFIG_PATH_TARGET_INFO t=paths[k].targetInfo;
            DISPLAYCONFIG_SOURCE_DEVICE_NAME src={0};
            src.header=(DISPLAYCONFIG_DEVICE_INFO_HEADER){DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME,sizeof src,s.adapterId,s.id};
            if (detail(&src.header) || lstrcmpiW(src.viewGdiDeviceName,out->info.szDevice)) continue;
            out->paths++;
            out->signature=path_hash(out->signature,&t.adapterId,sizeof t.adapterId);
            out->signature=path_hash(out->signature,&t.id,sizeof t.id);
            out->signature=path_hash(out->signature,&t.rotation,sizeof t.rotation);
            int rotated=t.rotation==DISPLAYCONFIG_ROTATION_ROTATE90 || t.rotation==DISPLAYCONFIG_ROTATION_ROTATE270;
            DISPLAYCONFIG_TARGET_PREFERRED_MODE pref={0};
            pref.header=(DISPLAYCONFIG_DEVICE_INFO_HEADER){DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_PREFERRED_MODE,
                sizeof pref,t.adapterId,t.id};
            if (!detail(&pref.header) && pref.width && pref.height) {
                panel_limit(&out->modes,pref.width,pref.height,rotated);
                DISPLAYCONFIG_2DREGION a=pref.targetMode.targetVideoSignalInfo.activeSize;
                panel_limit(&out->modes,a.cx,a.cy,rotated);
            } else {
                DISPLAYCONFIG_TARGET_DEVICE_NAME dst={0};
                dst.header=(DISPLAYCONFIG_DEVICE_INFO_HEADER){DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME,
                    sizeof dst,t.adapterId,t.id};
                if (!detail(&dst.header)) monitor_edid(&out->modes,dst.monitorDevicePath,rotated);
            }
        }
        HeapFree(GetProcessHeap(),0,paths);
        if (err!=ERROR_INSUFFICIENT_BUFFER) break;
    }
    return out->paths!=0;
}

static void legacy_output(VideoOutput *out) {
    DEVMODEW dm={0};
    dm.dmSize=sizeof dm;
    int rotate=EnumDisplaySettingsW(out->info.szDevice,ENUM_CURRENT_SETTINGS,&dm) &&
        (dm.dmDisplayOrientation==DMDO_90 || dm.dmDisplayOrientation==DMDO_270);
    DISPLAY_DEVICEW monitor={0};
    monitor.cb=sizeof monitor;
    for (DWORD j=0;EnumDisplayDevicesW(out->info.szDevice,j,&monitor,1);j++) {
        if (!(monitor.StateFlags & DISPLAY_DEVICE_ACTIVE)) continue;
        out->paths++;
        out->signature=path_hash(out->signature,monitor.DeviceID,wcslen(monitor.DeviceID)*sizeof(WCHAR));
        monitor_edid(&out->modes,monitor.DeviceID,rotate);
    }
}

static int read_output(IDirect3DDevice9 *dev,VideoOutput *out) {
    D3DDEVICE_CREATION_PARAMETERS cp;
    D3DDISPLAYMODE mode;
    IDirect3D9 *api=NULL;
    if (!dev || FAILED(D(GetCreationParameters,&cp)) || FAILED(D(GetDisplayMode,0,&mode)) ||
        FAILED(D(GetDirect3D,&api)) || !api) return 0;
    memset(out,0,sizeof *out);
    out->adapter=cp.AdapterOrdinal;
    out->format=mode.Format;
    out->monitor=IDirect3D9_GetAdapterMonitor(api,out->adapter);
    out->info.cbSize=sizeof out->info;
    if (out->monitor && GetMonitorInfoW(out->monitor,(MONITORINFO *)&out->info)) {
        if (!screen_paths(out)) legacy_output(out);
    } else {
        /* Some hybrid and remote drivers have no HMONITOR for the
         * render adapter. Follow the actual device window in that case. */
        out->monitor=MonitorFromWindow(cp.hFocusWindow,MONITOR_DEFAULTTONULL);
        if (!out->monitor || !GetMonitorInfoW(out->monitor,(MONITORINFO *)&out->info))
            out->monitor=NULL;
        else if (!screen_paths(out)) legacy_output(out);
    }
    UINT count=IDirect3D9_GetAdapterModeCount(api,out->adapter,mode.Format);
    for (UINT i=0;i<count;i++) {
        D3DDISPLAYMODE candidate;
        if (SUCCEEDED(IDirect3D9_EnumAdapterModes(api,out->adapter,mode.Format,i,&candidate)))
            add_mode(&out->modes,candidate.Width,candidate.Height,candidate.RefreshRate);
    }
    if (!out->modes.count && out->monitor) {
        DEVMODEW dm={0};
        dm.dmSize=sizeof dm;
        for (DWORD j=0;EnumDisplaySettingsW(out->info.szDevice,j,&dm);j++)
            if (dm.dmBitsPerPel==32)
                add_mode(&out->modes,dm.dmPelsWidth,dm.dmPelsHeight,dm.dmDisplayFrequency);
    }
    IDirect3D9_Release(api);
    return 1;
}
