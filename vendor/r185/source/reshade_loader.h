#ifndef MTW_RESHADE_LOADER_H
#define MTW_RESHADE_LOADER_H
#include <wincrypt.h>
#ifndef CALG_SHA_256
#define CALG_SHA_256 0x0000800c
#endif
#include "../../../include/reshade_builds.h"

static int mtw_reshade_verified(HANDLE file) {
    HCRYPTPROV provider = 0;
    HCRYPTHASH hash = 0;
    LARGE_INTEGER size;
    BYTE data[8192], digest[32];
    char hex[65];
    static const char digits[] = "0123456789ABCDEF";
    DWORD n, length = sizeof digest;
    int result = 0;
    if (!GetFileSizeEx(file, &size) || size.QuadPart != 4209432 ||
        !CryptAcquireContextW(&provider, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT))
        return 0;
    if (CryptCreateHash(provider, CALG_SHA_256, 0, 0, &hash)) {
        do {
            if (!ReadFile(file, data, sizeof data, &n, NULL) ||
                (n && !CryptHashData(hash, data, n, 0))) goto done;
        } while (n);
        if (CryptGetHashParam(hash, HP_HASHVAL, digest, &length, 0) && length == sizeof digest) {
            for (n = 0; n < length; ++n) {
                hex[n * 2] = digits[digest[n] >> 4];
                hex[n * 2 + 1] = digits[digest[n] & 15];
            }
            hex[64] = 0;
            result = mtw_reshade_build(hex);
        }
done:
        CryptDestroyHash(hash);
    }
    CryptReleaseContext(provider, 0);
    return result;
}

/* Use only an exact sibling of the game, never a search path, config entry
   or backup. The open handle denies replacement during validation and load.
   ReShade under its own name hooks the already loaded Windows factory. */
static void mtw_load_reshade(void) {
    static const wchar_t name[] = L"ReShade32.dll";
    static LONG attempted;
    wchar_t path[MAX_PATH], *base;
    DWORD n;
    HANDLE file;
    BY_HANDLE_FILE_INFORMATION info;
    if (InterlockedCompareExchange(&attempted, 1, 0) || GetModuleHandleW(name)) return;
    n = GetModuleFileNameW(NULL, path, MAX_PATH);
    if (!n || n >= MAX_PATH || !(base = wcsrchr(path, L'\\')) ||
        lstrcmpiW(base + 1, L"Medieval_TW.exe")) return;
    /* The replacement is shorter than Medieval_TW.exe. */
    memcpy(base + 1, name, sizeof name);
    file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                       FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (file == INVALID_HANDLE_VALUE) return;
    if (GetFileInformationByHandle(file, &info) &&
        !(info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)) &&
        mtw_reshade_verified(file))
        LoadLibraryW(path);
    CloseHandle(file);
}
#endif
