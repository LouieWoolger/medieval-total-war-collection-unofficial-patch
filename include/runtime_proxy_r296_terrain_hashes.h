/* Previous R296 Terrain payloads retained for exact upgrade and recovery. */
#ifndef MTW_RUNTIME_PROXY_R296_TERRAIN_HASHES_H
#define MTW_RUNTIME_PROXY_R296_TERRAIN_HASHES_H
#include <stddef.h>
#include <string.h>
typedef struct MtwR296TerrainProxyVariant {
    unsigned char fast, icon, zoom, credits;
    const char *sha256;
    size_t file_length;
} MtwR296TerrainProxyVariant;
static const MtwR296TerrainProxyVariant mtw_r296_terrain_proxy_variants[] = {
    {0u, 1u, 0u, 0u, "C912FD2C48DAC083BD1E1585D17A4E0861C11D6EBF06B89B871703494667B912", 257536u},
    {1u, 1u, 0u, 0u, "8F0F39F1D131883D6BCC19713537D0BA9DF6C47CC88B935B822BC828109C0896", 275968u},
    {0u, 0u, 0u, 0u, "7B900AC3B5AA3960A51F6A4CA5DB785B37F536605A9381B985433D69A9E26DF8", 255488u},
    {1u, 0u, 0u, 0u, "15F28693A99E7B953FEFD8311CA2CC3E16E5A6A167B4468E1B3F448AF36AB680", 274432u},
    {0u, 1u, 1u, 0u, "26BFDCB60029C0355DCA451EAC555BB633EC37968C1F5720B3ECF128F6BCC56D", 275968u},
    {1u, 1u, 1u, 0u, "231BB7D05B3F83449B722AA5682445AA2CEE956D5171C0E525EDE4C8130DB3E4", 275968u},
    {0u, 0u, 1u, 0u, "8793345C9DD3DD3F638FDD084EF51EF1D28C285697D77B8A79D6A5241A3D5029", 274432u},
    {1u, 0u, 1u, 0u, "26E966CE9696CF10C2850482B7F4D12D92D0FE3E9BE0EB673FA107D188899EA5", 274432u},
    {0u, 1u, 0u, 1u, "11693AD40D917AD68585DA449033D940D2DA904DCF42D2B9848A68E38B6D8292", 259072u},
    {1u, 1u, 0u, 1u, "F93ED30E321BBBA9624A35A8C286AF76D6894604B3EF4C2B33FDB831533BB142", 277504u},
    {0u, 0u, 0u, 1u, "F069461FEA4A91005F60ADD410C4156C92E8961ECAC69F9D34B3BA2DAA733BAA", 258048u},
    {1u, 0u, 0u, 1u, "AF1257A56FA9CBC4CC8E5331EB89A7A7C7E05362466334FEF12E3C31AFBA3EDC", 276480u},
    {0u, 1u, 1u, 1u, "EB6F3046510205A2839378D9F53F6F4226DBB9ACE82FC252BC7868EE310A45AC", 277504u},
    {1u, 1u, 1u, 1u, "0674475DE29A9EADA609735917B689BBDD5A329B6846CF5E94AAC8CDEC5E5699", 277504u},
    {0u, 0u, 1u, 1u, "DB5716C4AD2ECE3BFE862FD6B79F43E2059CE0297EF56F27C43A535ABBBC457A", 276480u},
    {1u, 0u, 1u, 1u, "7D65D5EE4E2775871A16CD8C5028E06954C743847F15FD223E2591A5059094E6", 276480u},
};
static inline const MtwR296TerrainProxyVariant *mtw_r296_terrain_proxy_for_options(
    unsigned int terrain, unsigned int fast, unsigned int icon, unsigned int zoom, unsigned int credits) {
    size_t i;
    if (!terrain) return NULL;
    for (i = 0u; i < sizeof(mtw_r296_terrain_proxy_variants) / sizeof(mtw_r296_terrain_proxy_variants[0]); ++i) {
        const MtwR296TerrainProxyVariant *v = &mtw_r296_terrain_proxy_variants[i];
        if (v->fast == fast && v->icon == icon && v->zoom == zoom && v->credits == credits) return v;
    }
    return NULL;
}
static inline int mtw_r296_terrain_proxy_known_hash(const char *hash) {
    size_t i;
    if (!hash) return 0;
    for (i = 0u; i < sizeof(mtw_r296_terrain_proxy_variants) / sizeof(mtw_r296_terrain_proxy_variants[0]); ++i)
        if (!strcmp(hash, mtw_r296_terrain_proxy_variants[i].sha256)) return 1;
    return 0;
}
#endif
