#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <wrl/client.h>

#include <array>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <exception>
#include <stdexcept>

using Microsoft::WRL::ComPtr;
using Begin = HRESULT (__cdecl *)(ID3D11Device *, ID3D11DeviceContext *, ID3D11RenderTargetView *);
using End = HRESULT (__cdecl *)(ID3D11DeviceContext *);
using Scratch = ID3D11RenderTargetView *(__cdecl *)();
using Bound = int (__cdecl *)(ID3D11DeviceContext *);
using CreateRtv = HRESULT (STDMETHODCALLTYPE *)(ID3D11Device *, ID3D11Resource *,
    const D3D11_RENDER_TARGET_VIEW_DESC *, ID3D11RenderTargetView **);
using CreateSrv = HRESULT (STDMETHODCALLTYPE *)(ID3D11Device *, ID3D11Resource *,
    const D3D11_SHADER_RESOURCE_VIEW_DESC *, ID3D11ShaderResourceView **);

static_assert(sizeof(void *) == 4, "Run in a PE32 process");

namespace {
constexpr UINT width_a = 80, height_a = 64, width_b = 112, height_b = 96;
constexpr UINT create_rtv_slot = 9, create_srv_slot = 7;
constexpr std::array<float, 4> original_color{0.14f, 0.32f, 0.78f, 1.0f};
constexpr std::array<float, 4> marker_color{0.84f, 0.58f, 0.21f, 1.0f};
struct Mode {
    UINT width = 0, height = 0;
    ComPtr<ID3D11Texture2D> color;
    ComPtr<ID3D11RenderTargetView> rtv;
    ComPtr<ID3D11DepthStencilView> dsv;
};
struct Api { Begin begin; End end; Scratch scratch; Bound bound; };
struct Fault {
    ID3D11Device *device = nullptr;
    UINT width = 0, height = 0, failures = 0;
    bool armed = false;
    CreateRtv create_rtv = nullptr;
    CreateSrv create_srv = nullptr;
} fault;

bool is_requested_texture(ID3D11Device *device, ID3D11Resource *object) {
    if (!fault.armed || device != fault.device || !object) return false;
    ComPtr<ID3D11Texture2D> texture;
    if (FAILED(object->QueryInterface(IID_PPV_ARGS(texture.GetAddressOf())))) return false;
    D3D11_TEXTURE2D_DESC desc{};
    texture->GetDesc(&desc);
    if (desc.Format != DXGI_FORMAT_B5G6R5_UNORM ||
        desc.Width != fault.width || desc.Height != fault.height) return false;
    fault.armed = false;
    ++fault.failures;
    return true;
}

HRESULT STDMETHODCALLTYPE fail_rtv(ID3D11Device *device, ID3D11Resource *resource,
        const D3D11_RENDER_TARGET_VIEW_DESC *desc, ID3D11RenderTargetView **output) {
    if (is_requested_texture(device, resource)) {
        std::printf("forced_failure=rtv scratch_texture=%p\n", static_cast<void *>(resource));
        *output = nullptr;
        return E_OUTOFMEMORY;
    }
    return fault.create_rtv(device, resource, desc, output);
}

HRESULT STDMETHODCALLTYPE fail_srv(ID3D11Device *device, ID3D11Resource *resource,
        const D3D11_SHADER_RESOURCE_VIEW_DESC *desc, ID3D11ShaderResourceView **output) {
    if (is_requested_texture(device, resource)) {
        std::printf("forced_failure=srv scratch_texture=%p\n", static_cast<void *>(resource));
        *output = nullptr;
        return E_OUTOFMEMORY;
    }
    return fault.create_srv(device, resource, desc, output);
}

void require(bool condition, const char *message) {
    if (!condition) throw std::runtime_error(message);
}
void check(HRESULT hr, const char *name) {
    if (FAILED(hr)) {
        std::fprintf(stderr, "%s failed: %08lx\n", name, static_cast<unsigned long>(hr));
        throw std::runtime_error(name);
    }
}

// One vtable slot in this private harness process. No game or other process is
// affected. Track the original address and restore it before any COM teardown.
class TargetedFault {
    void **slot_;
    void *original_;
    void change(void *value) {
        DWORD protection = 0, ignored = 0;
        require(VirtualProtect(slot_, sizeof(*slot_), PAGE_READWRITE, &protection) != 0,
                "make D3D11 device slot writable");
        *slot_ = value;
        require(VirtualProtect(slot_, sizeof(*slot_), protection, &ignored) != 0,
                "restore D3D11 slot protection");
    }
public:
    TargetedFault(ID3D11Device *device, bool srv, const Mode &target)
            : slot_(*reinterpret_cast<void ***>(device) + (srv ? create_srv_slot : create_rtv_slot)),
              original_(*slot_) {
        fault = {device, target.width, target.height, 0, true, nullptr, nullptr};
        if (srv) {
            fault.create_srv = reinterpret_cast<CreateSrv>(original_);
            change(reinterpret_cast<void *>(fail_srv));
        } else {
            fault.create_rtv = reinterpret_cast<CreateRtv>(original_);
            change(reinterpret_cast<void *>(fail_rtv));
        }
    }
    ~TargetedFault() {
        try { change(original_); }
        catch (...) { std::terminate(); }
        fault.armed = false;
    }
    TargetedFault(const TargetedFault &) = delete;
    TargetedFault &operator=(const TargetedFault &) = delete;
};

Mode make_mode(ID3D11Device *dev, UINT width, UINT height) {
    Mode mode;
    mode.width = width;
    mode.height = height;
    D3D11_TEXTURE2D_DESC tex{};
    tex.Width = width;
    tex.Height = height;
    tex.MipLevels = 1;
    tex.ArraySize = 1;
    tex.Format = DXGI_FORMAT_R8G8B8A8_TYPELESS;
    tex.SampleDesc.Count = 1;
    tex.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    check(dev->CreateTexture2D(&tex, nullptr, mode.color.GetAddressOf()), "create typeless target");
    D3D11_RENDER_TARGET_VIEW_DESC color_view{};
    color_view.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    color_view.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
    check(dev->CreateRenderTargetView(mode.color.Get(), &color_view, mode.rtv.GetAddressOf()),
          "create original RTV");
    tex.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    tex.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    ComPtr<ID3D11Texture2D> depth;
    check(dev->CreateTexture2D(&tex, nullptr, depth.GetAddressOf()), "create original depth");
    check(dev->CreateDepthStencilView(depth.Get(), nullptr, mode.dsv.GetAddressOf()), "create original DSV");
    return mode;
}

D3D11_VIEWPORT sentinel_view(const Mode &mode) {
    return {2.0f, 3.0f, static_cast<FLOAT>(mode.width - 4), static_cast<FLOAT>(mode.height - 6),
            0.125f, 0.875f};
}

void bind_original(ID3D11DeviceContext *ctx, const Mode &mode) {
    ID3D11RenderTargetView *target = mode.rtv.Get();
    ctx->OMSetRenderTargets(1, &target, mode.dsv.Get());
    ctx->ClearRenderTargetView(target, original_color.data());
    ctx->ClearDepthStencilView(mode.dsv.Get(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 0.5f, 77);
    const D3D11_VIEWPORT view = sentinel_view(mode);
    ctx->RSSetViewports(1, &view);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
}

bool state_is_original(ID3D11DeviceContext *ctx, const Mode &mode) {
    ComPtr<ID3D11RenderTargetView> rtv;
    ComPtr<ID3D11DepthStencilView> dsv;
    ctx->OMGetRenderTargets(1, rtv.GetAddressOf(), dsv.GetAddressOf());
    D3D11_VIEWPORT actual{};
    UINT count = 1;
    ctx->RSGetViewports(&count, &actual);
    D3D11_PRIMITIVE_TOPOLOGY topology{};
    ctx->IAGetPrimitiveTopology(&topology);
    const auto expected = sentinel_view(mode);
    return rtv.Get() == mode.rtv.Get() && dsv.Get() == mode.dsv.Get() &&
           count == 1 && actual.TopLeftX == expected.TopLeftX && actual.TopLeftY == expected.TopLeftY &&
           actual.Width == expected.Width && actual.Height == expected.Height &&
           actual.MinDepth == expected.MinDepth && actual.MaxDepth == expected.MaxDepth &&
           topology == D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP;
}

D3D11_TEXTURE2D_DESC description(ID3D11RenderTargetView *rtv) {
    D3D11_TEXTURE2D_DESC result{};
    if (rtv != nullptr) {
        ComPtr<ID3D11Resource> resource;
        ComPtr<ID3D11Texture2D> texture;
        rtv->GetResource(resource.GetAddressOf());
        check(resource.As(&texture), "query scratch texture");
        texture->GetDesc(&result);
    }
    return result;
}

using Pixel = std::array<unsigned, 4>;
HRESULT read_pixel(ID3D11Device *dev, ID3D11DeviceContext *ctx, const Mode &mode,
                   Pixel &rgba) {
    D3D11_TEXTURE2D_DESC tex{};
    mode.color->GetDesc(&tex);
    tex.Usage = D3D11_USAGE_STAGING;
    tex.BindFlags = 0;
    tex.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> staging;
    HRESULT result = dev->CreateTexture2D(&tex, nullptr, staging.GetAddressOf());
    if (FAILED(result)) return result;
    ctx->CopyResource(staging.Get(), mode.color.Get());
    D3D11_MAPPED_SUBRESOURCE map{};
    result = ctx->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &map);
    if (FAILED(result)) return result;
    const auto *source = static_cast<const unsigned char *>(map.pData) +
                         (mode.height / 2) * map.RowPitch + 4 * (mode.width / 2);
    rgba = {source[0], source[1], source[2], source[3]};
    ctx->Unmap(staging.Get(), 0);
    return S_OK;
}

bool color_is(const Pixel &rgba, const std::array<float, 4> &expected) {
    for (size_t channel = 0; channel != 4; ++channel) {
        const auto error = std::fabs(static_cast<float>(rgba[channel]) - expected[channel] * 255.0f);
        if (error > 5.0f) return false;
    }
    return true;
}

bool cycle(const Api &api, ID3D11Device *dev, ID3D11DeviceContext *ctx, const Mode &mode,
           const char *label) {
    bind_original(ctx, mode);
    const HRESULT device_before = dev->GetDeviceRemovedReason();
    const HRESULT opened = api.begin(dev, ctx, mode.rtv.Get());
    const HRESULT device_after_begin = dev->GetDeviceRemovedReason();
    const auto scratch = api.scratch();
    const auto desc = description(scratch);
    const int bound = api.bound(ctx);
    const HRESULT duplicate = api.begin(dev, ctx, mode.rtv.Get());
    if (SUCCEEDED(opened) && scratch) ctx->ClearRenderTargetView(scratch, marker_color.data());
    const HRESULT ended = api.end(ctx);
    const HRESULT device_after_end = dev->GetDeviceRemovedReason();
    const HRESULT double_end = api.end(ctx);
    Pixel rgba{};
    const HRESULT readback = read_pixel(dev, ctx, mode, rgba);
    const bool restored = state_is_original(ctx, mode);
    const bool marker_copied = SUCCEEDED(readback) && color_is(rgba, marker_color);
    const bool passed = SUCCEEDED(opened) && duplicate == E_INVALIDARG &&
                        SUCCEEDED(ended) && double_end == E_INVALIDARG && bound != 0 &&
                        desc.Format == DXGI_FORMAT_B5G6R5_UNORM &&
                        desc.Width == mode.width && desc.Height == mode.height &&
                        SUCCEEDED(device_before) && SUCCEEDED(device_after_begin) &&
                        SUCCEEDED(device_after_end) && restored && marker_copied;
    std::printf("cycle=%s begin=%08lx scratch=%ux%u format=%u bound=%d nested_begin=%08lx "
                "end=%08lx double_end=%08lx device_before=%08lx device_after_begin=%08lx "
                "device_after_end=%08lx readback=%08lx restored=%d rgba=%u,%u,%u,%u "
                "copied_marker=%d result=%s\n",
                label, static_cast<unsigned long>(opened), desc.Width, desc.Height,
                static_cast<unsigned>(desc.Format), bound, static_cast<unsigned long>(duplicate),
                static_cast<unsigned long>(ended), static_cast<unsigned long>(double_end),
                static_cast<unsigned long>(device_before), static_cast<unsigned long>(device_after_begin),
                static_cast<unsigned long>(device_after_end), static_cast<unsigned long>(readback),
                restored, rgba[0], rgba[1], rgba[2], rgba[3], marker_copied, passed ? "pass" : "fail");
    return passed;
}

bool run_replacement(const Api &api, ID3D11Device *prior, UINT width, UINT height,
                     const char *label, bool repeat) {
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    D3D_FEATURE_LEVEL level{};
    check(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0,
              D3D11_SDK_VERSION, device.GetAddressOf(), &level, context.GetAddressOf()),
          "create replacement WARP device");
    require(device.Get() != prior, "replacement device has a distinct identity");
    const Mode mode = make_mode(device.Get(), width, height);
    const bool result = cycle(api, device.Get(), context.Get(), mode, label);
    if (repeat)
        require(cycle(api, device.Get(), context.Get(), mode, "repeat-replacement-device") == result,
                "same replacement device gives a consistent repeat");
    context->ClearState();
    context->Flush();
    return result;
}

bool warp_unavailable(HRESULT result) {
    return result == DXGI_ERROR_UNSUPPORTED || result == E_NOTIMPL;
}

void induce_failure(const Api &api, ID3D11Device *dev, ID3D11DeviceContext *ctx,
                    const Mode &target, bool fail_shader_view) {
    bind_original(ctx, target);
    HRESULT opened = E_FAIL;
    {
        TargetedFault replacement(dev, fail_shader_view, target);
        opened = api.begin(dev, ctx, target.rtv.Get());
        require(fault.failures == 1, "one matching scratch view creation was actually failed");
    }
    const HRESULT ended = api.end(ctx);
    const bool restored = state_is_original(ctx, target);
    Pixel rgba{};
    check(read_pixel(dev, ctx, target, rgba), "readback after failed scope");
    const bool unchanged = color_is(rgba, original_color);
    std::printf("cycle=forced-B begin=%08lx end=%08lx restored=%d pixels_unchanged=%d\n",
                static_cast<unsigned long>(opened), static_cast<unsigned long>(ended), restored, unchanged);
    require(opened == E_OUTOFMEMORY, "production propagates scratch allocation failure");
    require(ended == E_INVALIDARG && restored && unchanged,
            "failed begin leaves no open bridge scope and preserves original target");
}

template <typename Function>
Function proc(HMODULE dll, const char *name) {
    const auto raw = GetProcAddress(dll, name);
    require(raw != nullptr, name);
    return reinterpret_cast<Function>(raw);
}
}

int wmain(int argc, wchar_t **argv) {
    try {
        if (argc != 3) {
            std::fprintf(stderr, "usage: scratch_cache_warp.exe FULL_DLL_PATH CASE\n");
            return 2;
        }
        const auto is = [&](const wchar_t *name) { return std::wcscmp(argv[2], name) == 0; };
        const bool control = is(L"control");
        const bool cold_device = is(L"cold-device-rtv") || is(L"cold-device-srv");
        const bool cold = cold_device || is(L"cold-rtv") || is(L"cold-srv");
        const bool direct_retry = is(L"retry-b-rtv") || is(L"retry-b-srv");
        const bool return_a = is(L"return-a-rtv") || is(L"return-a-srv");
        require(control || cold || direct_retry || return_a, "choose a supported test case");
        const bool srv = is(L"cold-srv") || is(L"cold-device-srv") ||
                         is(L"retry-b-srv") || is(L"return-a-srv");
        const auto module = LoadLibraryW(argv[1]);
        if (!module) std::fprintf(stderr, "LoadLibraryW error=%lu\n", GetLastError());
        require(module != nullptr, "load exact production proxy");
        const Api api{proc<Begin>(module, "MtwBeginDust"), proc<End>(module, "MtwEndDust"),
                      proc<Scratch>(module, "MtwScratchRtv"), proc<Bound>(module, "MtwIsScratchBound")};
        ComPtr<ID3D11Device> device;
        ComPtr<ID3D11DeviceContext> context;
        D3D_FEATURE_LEVEL level{};
        const HRESULT created = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0,
                  D3D11_SDK_VERSION, device.GetAddressOf(), &level, context.GetAddressOf());
        if (warp_unavailable(created)) {
            std::puts("WARP unavailable: D3D11 device creation is unsupported");
            return 77;
        }
        check(created, "create offscreen WARP device");
        UINT support = 0;
        const HRESULT supported = device->CheckFormatSupport(DXGI_FORMAT_B5G6R5_UNORM, &support);
        const UINT flags = D3D11_FORMAT_SUPPORT_RENDER_TARGET |
                           D3D11_FORMAT_SUPPORT_BLENDABLE | D3D11_FORMAT_SUPPORT_SHADER_SAMPLE;
        if (warp_unavailable(supported) || (SUCCEEDED(supported) && (support & flags) != flags)) {
            std::puts("WARP unavailable: RGB565 lacks the required render, blend or sample capability");
            return 77;
        }
        check(supported, "check WARP RGB565");
        std::printf("device=WARP feature_level=%04x RGB565_support=%08x\n",
                    static_cast<unsigned>(level), support);
        const Mode a = make_mode(device.Get(), width_a, height_a);
        const Mode b = make_mode(device.Get(), width_b, height_b);
        if (!cold)
            require(cycle(api, device.Get(), context.Get(), a, "fresh-A"), "baseline A works");

        bool spurious_success = false;
        if (control) {
            require(cycle(api, device.Get(), context.Get(), a, "repeat-A"), "cache reuse at A works");
            require(cycle(api, device.Get(), context.Get(), b, "change-B"), "ordinary resize B works");
            require(cycle(api, device.Get(), context.Get(), a, "return-A"), "ordinary resize back to A works");
            require(run_replacement(api, device.Get(), width_a, height_a, "new-device-A", false),
                    "replacement device with unchanged dimensions works");
        } else {
            induce_failure(api, device.Get(), context.Get(), b, srv);
            if (cold_device) {
                spurious_success = !run_replacement(api, device.Get(), width_b, height_b,
                                                    "same-size-new-device", true);
            }
            if (return_a) {
                spurious_success = !cycle(api, device.Get(), context.Get(), a, "return-to-A-before-B-retry");
                const bool repeated = !cycle(api, device.Get(), context.Get(), a, "repeat-A-after-failure");
                require(repeated == spurious_success, "same-size repeat gives consistent result");
            }
            require(cycle(api, device.Get(), context.Get(), b, "retry-B"), "same failed size B recovers");
            require(cycle(api, device.Get(), context.Get(), a, "resize-A-after-B-recovery"),
                    "A works after a successful resize");
        }
        context->ClearState();
        context->Flush();
        // The exact DLL has process-lifetime static COM caches. Its exported
        // End releases only per-draw scope. Leave module teardown to process exit.
        std::printf("completed=1 cache_defect=%d\n", spurious_success);
        return spurious_success ? 3 : 0;
    } catch (const std::exception &error) {
        std::fprintf(stderr, "harness error: %s\n", error.what());
        return 1;
    }
}
