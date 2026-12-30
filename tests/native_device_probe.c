/* PE32 system display check. Success requires an ordinary Direct3D 9 HAL.
 * The two newer optional entry points may be absent on legacy systems. */
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <d3d9.h>
#include <d3d11.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

typedef IDirect3D9 *(WINAPI *Factory9)(UINT);
typedef HRESULT (WINAPI *FactoryEx)(UINT, IDirect3D9Ex **);

static HMODULE system_dll(const wchar_t *name) {
    wchar_t path[MAX_PATH];
    UINT n = GetSystemDirectoryW(path, MAX_PATH);
    if (!n || n >= MAX_PATH || wcslen(name) + 2 > MAX_PATH - n) return NULL;
    path[n++] = L'\\';
    memcpy(path + n, name, (wcslen(name) + 1) * sizeof(*name));
    return LoadLibraryW(path);
}

static int check_adapter(IDirect3D9 *api, UINT i) {
    D3DADAPTER_IDENTIFIER9 id = {0};
    D3DDISPLAYMODE mode = {0};
    D3DCAPS9 caps = {0};
    D3DPRESENT_PARAMETERS pp = {0};
    IDirect3DDevice9 *dev = NULL;
    HRESULT hr = IDirect3D9_GetAdapterIdentifier(api, i, 0, &id);
    if (FAILED(hr)) { printf("Adapter %u id %08lx\n", i, hr); return 0; }
    printf("Adapter %u %s %s %04lx:%04lx driver %08lx.%08lx\n",
           i, id.Description, id.Driver, id.VendorId, id.DeviceId,
           (DWORD)id.DriverVersion.HighPart, id.DriverVersion.LowPart);
    hr = IDirect3D9_GetAdapterDisplayMode(api, i, &mode);
    if (FAILED(hr)) { printf("Display mode %08lx\n", hr); return 0; }
    printf("Current %ux%u @ %u format %x, X8 modes %u, 565 modes %u\n",
           mode.Width, mode.Height, mode.RefreshRate, mode.Format,
           IDirect3D9_GetAdapterModeCount(api, i, D3DFMT_X8R8G8B8),
           IDirect3D9_GetAdapterModeCount(api, i, D3DFMT_R5G6B5));
    hr = IDirect3D9_GetDeviceCaps(api, i, D3DDEVTYPE_HAL, &caps);
    printf("HAL %08lx PS %08lx DevCaps %08lx\n", hr, caps.PixelShaderVersion, caps.DevCaps);
    static const struct { const char *name; D3DFORMAT fmt; DWORD usage; D3DRESOURCETYPE type; } checks[] = {
        {"RGB565", D3DFMT_R5G6B5, D3DUSAGE_RENDERTARGET, D3DRTYPE_SURFACE},
        {"X8", D3DFMT_X8R8G8B8, D3DUSAGE_RENDERTARGET, D3DRTYPE_SURFACE},
        {"D16L", D3DFMT_D16_LOCKABLE, D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_SURFACE},
        {"D16", D3DFMT_D16, D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_SURFACE},
        {"INTZ", (D3DFORMAT)MAKEFOURCC('I','N','T','Z'), D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_TEXTURE},
        {"R32F", D3DFMT_R32F, D3DUSAGE_RENDERTARGET, D3DRTYPE_SURFACE}
    };
    for (size_t j = 0; j < sizeof(checks)/sizeof(*checks); ++j) {
        hr = IDirect3D9_CheckDeviceFormat(api, i, D3DDEVTYPE_HAL, mode.Format,
                                         checks[j].usage, checks[j].type, checks[j].fmt);
        printf("%s=%08lx ", checks[j].name, hr);
    }
    puts("");
    HWND w = CreateWindowA("STATIC", "D3D9", WS_POPUP, 10, 10, 100, 100,
                           NULL, NULL, NULL, NULL);
    if (!w) { printf("CreateWindow error %lu\n", GetLastError()); return 0; }
    pp.Windowed = TRUE;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp.hDeviceWindow = w;
    pp.BackBufferFormat = mode.Format;
    hr = IDirect3D9_CreateDevice(api, i, D3DDEVTYPE_HAL, w, D3DCREATE_SOFTWARE_VERTEXPROCESSING,
                                &pp, &dev);
    int valid = SUCCEEDED(hr) && dev;
    printf("CreateDevice %08lx\n", hr);
    if (dev) IDirect3DDevice9_Release(dev);
    DestroyWindow(w);
    return valid;
}

static void optional(HMODULE d3d9) {
    IDirect3D9Ex *ex = NULL;
    FactoryEx factory;
    FARPROC address = GetProcAddress(d3d9, "Direct3DCreate9Ex");
    memcpy(&factory, &address, sizeof(factory));
    if (factory) {
        HRESULT hr = factory(D3D_SDK_VERSION, &ex);
        printf("Optional Direct3DCreate9Ex %08lx\n", hr);
        if (ex) IDirect3D9Ex_Release(ex);
    } else puts("Optional Direct3DCreate9Ex unavailable");
    HMODULE d3d11 = system_dll(L"d3d11.dll");
    address = d3d11 ? GetProcAddress(d3d11, "D3D11CreateDevice") : NULL;
    if (address) {
        D3D_FEATURE_LEVEL feature = 0;
        PFN_D3D11_CREATE_DEVICE create;
        memcpy(&create, &address, sizeof(create));
        HRESULT hr = create(NULL, D3D_DRIVER_TYPE_WARP, NULL, 0, NULL, 0, D3D11_SDK_VERSION,
                            NULL, &feature, NULL);
        printf("Optional D3D11 WARP request %08lx feature %x\n", hr, feature);
    } else puts("Optional D3D11 unavailable");
    if (d3d11) FreeLibrary(d3d11);
}

int main(int argc, char **argv) {
    setbuf(stdout, NULL);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    HMODULE lib = system_dll(L"d3d9.dll");
    Factory9 create;
    FARPROC address = lib ? GetProcAddress(lib, "Direct3DCreate9") : NULL;
    memcpy(&create, &address, sizeof(create));
    if (!create) {
        puts("System Direct3DCreate9 unavailable");
        if (lib) FreeLibrary(lib);
        return 2;
    }
    char path[MAX_PATH] = {0};
    GetModuleFileNameA(lib, path, sizeof(path)-1);
    printf("System D3D9 %s\n", path);
    IDirect3D9 *api = create(D3D_SDK_VERSION);
    int ok = 0;
    if (api) {
        UINT adapters = IDirect3D9_GetAdapterCount(api);
        printf("Direct3DCreate9 adapters %u\n", adapters);
        for (UINT i = 0; i < adapters; ++i) ok |= check_adapter(api, i);
        IDirect3D9_Release(api);
    } else puts("Direct3DCreate9 returned null");
    if (argc == 1 || strcmp(argv[1], "--d3d9-only")) optional(lib);
    FreeLibrary(lib);
    return ok ? 0 : 3;
}
