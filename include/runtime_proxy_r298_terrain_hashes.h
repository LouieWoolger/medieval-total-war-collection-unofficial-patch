/* Previous R298 Terrain payloads retained for exact upgrade and recovery. */
#ifndef MTW_RUNTIME_PROXY_R298_TERRAIN_HASHES_H
#define MTW_RUNTIME_PROXY_R298_TERRAIN_HASHES_H
#include <stddef.h>
#include <string.h>
typedef struct MtwR298TerrainProxyVariant {
    unsigned char fast, icon, zoom, credits;
    const char *sha256;
    size_t file_length;
} MtwR298TerrainProxyVariant;
static const MtwR298TerrainProxyVariant mtw_r298_terrain_proxy_variants[] = {
    {0u, 1u, 0u, 0u, "46A579781D513541F406114D8DE9771B04963931237598900F8885D1A5883F8F", 258048u},
    {1u, 1u, 0u, 0u, "ED3951110074D7EA6A01BFE0EAD1BAB996404AC8C09BC893579A2E62FCCA14CA", 276480u},
    {0u, 0u, 0u, 0u, "1A9D34952B1A388E36DECB6F7CCD9B63A9D420A2F4D62D6DCAB57A7D44005864", 256000u},
    {1u, 0u, 0u, 0u, "1F9BF21AAAED0BCD0045EC0EAEAC9F138DFDB465F0F75EDA61BD628B501AB49F", 274944u},
    {0u, 1u, 1u, 0u, "F7E81CD1BC0F206E9793F7BDBD0606F64676147FE96EC1E17BB48745863F702B", 276480u},
    {1u, 1u, 1u, 0u, "C50F8D21660DE962226FC2374362C5891DF4A45E8EB8A5E674F9D23FDCEAFA7F", 276480u},
    {0u, 0u, 1u, 0u, "5035AF507807B382D87A4A8F598FC499706DEB3BB884DB1707D4F3AD90AE0D8E", 274944u},
    {1u, 0u, 1u, 0u, "8E24B22B5D5AD76675E9F2584CE6EBA80EBD205A664DED21726626B605BCB7DE", 274944u},
    {0u, 1u, 0u, 1u, "75F5A0720A33E3B9DDC1E59A08EBB91F7C56D2354945FE1D61491B42B113AD11", 259584u},
    {1u, 1u, 0u, 1u, "08C985D608B3D6E25AB8B4B8321CC04E09B72C11F3E385DAB5E27BD4612746E0", 278528u},
    {0u, 0u, 0u, 1u, "876D55412B5BCFF0771655E096E12CDC443F7732E7781692073CC79FB7445EA9", 258048u},
    {1u, 0u, 0u, 1u, "96D8176444175A3EA80F74BA2571BC7E93987C5D83C29454E8E1BDBA8F1E10B0", 276480u},
    {0u, 1u, 1u, 1u, "F3A29A352337CABB56756783E8BB7077CB02326BE05C31B62C0312BC3F5FFB2F", 278528u},
    {1u, 1u, 1u, 1u, "13EBCFB66D989A5C778E586BAA00C424F2244426ECCB602AFE6ED0F935D5D082", 278528u},
    {0u, 0u, 1u, 1u, "4A88E7F7FDB4B945F00ACC344B2BDED216B0704653D4E0819515B4ECBFC7505D", 276480u},
    {1u, 0u, 1u, 1u, "D1B3B2C275AD6E9E9B77149B9226A42C0C2F2F24AAF81068E408503ADCFF2267", 276480u},
};
static inline const MtwR298TerrainProxyVariant *mtw_r298_terrain_proxy_for_options(
    unsigned int terrain, unsigned int fast, unsigned int icon, unsigned int zoom, unsigned int credits) {
    size_t i;
    if (!terrain) return NULL;
    for (i = 0u; i < sizeof(mtw_r298_terrain_proxy_variants) / sizeof(mtw_r298_terrain_proxy_variants[0]); ++i) {
        const MtwR298TerrainProxyVariant *v = &mtw_r298_terrain_proxy_variants[i];
        if (v->fast == fast && v->icon == icon && v->zoom == zoom && v->credits == credits) return v;
    }
    return NULL;
}
static inline int mtw_r298_terrain_proxy_known_hash(const char *hash) {
    size_t i;
    if (!hash) return 0;
    for (i = 0u; i < sizeof(mtw_r298_terrain_proxy_variants) / sizeof(mtw_r298_terrain_proxy_variants[0]); ++i)
        if (!strcmp(hash, mtw_r298_terrain_proxy_variants[i].sha256)) return 1;
    return 0;
}
#endif
