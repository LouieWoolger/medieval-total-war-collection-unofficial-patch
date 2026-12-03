/* Previous R294 Terrain payloads retained for exact upgrade and recovery. */
#ifndef MTW_RUNTIME_PROXY_R294_TERRAIN_HASHES_H
#define MTW_RUNTIME_PROXY_R294_TERRAIN_HASHES_H
#include <stddef.h>
#include <string.h>
typedef struct MtwR294TerrainProxyVariant {
    unsigned char fast, icon, zoom, credits;
    const char *sha256;
    size_t file_length;
} MtwR294TerrainProxyVariant;
static const MtwR294TerrainProxyVariant mtw_r294_terrain_proxy_variants[] = {
    {0u, 1u, 0u, 0u, "07EEA34FEC1B5262AED095163C8687592308DE3A88F0567092158984DEC88E6A", 256512u},
    {1u, 1u, 0u, 0u, "F53E16EAC0F7F2DF9061381C29F476F2B5B6FD4ECDCB890710095C2A2E6DAB94", 275456u},
    {0u, 0u, 0u, 0u, "74C81BE95A93C9498EF1DBAEEFD6AC2CDE734B3521BC8BDC90BF3B0DA2925662", 255488u},
    {1u, 0u, 0u, 0u, "9C0AF257A0FBF294AC38571F154A188FC6046DC7450CE406ADDA2613BC150A39", 274432u},
    {0u, 1u, 1u, 0u, "7A87DFE526A21007AF144678E0DF2809766D9D28BFA6895C563134623209DA56", 275456u},
    {1u, 1u, 1u, 0u, "0FB8504B37CFDE0A5070E28A4B3060A89D60222BA47B4CEFC7B547AFD640613A", 275456u},
    {0u, 0u, 1u, 0u, "EDD22946B77B9076B1E07BBFDA68855A5801F679BFB898CD4C4C11B8E277F646", 274432u},
    {1u, 0u, 1u, 0u, "2910253CBA244ACD81BE432CC5ECEE783B39FFC0737E72118E60E93F3731E2A2", 274432u},
    {0u, 1u, 0u, 1u, "63AFCC8EA796D81CDE3B7FC07FECC25683DF7948DBD447F5C163B12C331C5F22", 259072u},
    {1u, 1u, 0u, 1u, "0ECA96CCA2521311D51ACFE9D309275348F5FBEF56CA6FA6A6AFEFF04193426C", 277504u},
    {0u, 0u, 0u, 1u, "9A1558187A4F63F5CE79B055BD17954F468734C995FE5E6F3436A8F17625C728", 257536u},
    {1u, 0u, 0u, 1u, "CBFD68E84EAD3F0654BFF4F2B40F3544671B653AF87A1C62E98BE330A35B0D8C", 275968u},
    {0u, 1u, 1u, 1u, "6B22A285838B0DE94F287D41519C71BD0F179C99A0BD9CBE5F6F1F4A0DA111E6", 277504u},
    {1u, 1u, 1u, 1u, "BBC85A127DC8E1FEFB48AB9A1D7F76F4A7738796AB6D844900178C5E4AF3600D", 277504u},
    {0u, 0u, 1u, 1u, "49B9F0E64DAD0CB060CDA4C2CD455A52514FE9951420C29E7BEAD8F31097B9A4", 275968u},
    {1u, 0u, 1u, 1u, "A4809116C29991C569369C903572E002135E2070E9698877B36751B616D3535A", 275968u},
};
static inline const MtwR294TerrainProxyVariant *mtw_r294_terrain_proxy_for_options(
    unsigned int terrain, unsigned int fast, unsigned int icon, unsigned int zoom, unsigned int credits) {
    size_t i;
    if (!terrain) return NULL;
    for (i = 0u; i < sizeof(mtw_r294_terrain_proxy_variants) / sizeof(mtw_r294_terrain_proxy_variants[0]); ++i) {
        const MtwR294TerrainProxyVariant *v = &mtw_r294_terrain_proxy_variants[i];
        if (v->fast == fast && v->icon == icon && v->zoom == zoom && v->credits == credits) return v;
    }
    return NULL;
}
static inline int mtw_r294_terrain_proxy_known_hash(const char *hash) {
    size_t i;
    if (!hash) return 0;
    for (i = 0u; i < sizeof(mtw_r294_terrain_proxy_variants) / sizeof(mtw_r294_terrain_proxy_variants[0]); ++i)
        if (!strcmp(hash, mtw_r294_terrain_proxy_variants[i].sha256)) return 1;
    return 0;
}
#endif
