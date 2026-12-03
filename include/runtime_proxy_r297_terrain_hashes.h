/* Previous R297 Terrain payloads retained for exact upgrade and recovery. */
#ifndef MTW_RUNTIME_PROXY_R297_TERRAIN_HASHES_H
#define MTW_RUNTIME_PROXY_R297_TERRAIN_HASHES_H
#include <stddef.h>
#include <string.h>
typedef struct MtwR297TerrainProxyVariant {
    unsigned char fast, icon, zoom, credits;
    const char *sha256;
    size_t file_length;
} MtwR297TerrainProxyVariant;
static const MtwR297TerrainProxyVariant mtw_r297_terrain_proxy_variants[] = {
    {0u, 1u, 0u, 0u, "D5AFB0BD95702632E96ECA8A9EA3B21EB9DE5C4172B1818CAE976CA68CC941EB", 257536u},
    {1u, 1u, 0u, 0u, "03798C82AE394768096809ABEFC52F01C2CC950D79A9C64788748B788BEC2ED5", 275968u},
    {0u, 0u, 0u, 0u, "1189DE28ADFC9C9CB2F6D98641D05C2BBC08B196AC6C4A2D073399C8B9B79A33", 256000u},
    {1u, 0u, 0u, 0u, "1DA5669E5F8576BF69E88BD0C831758B08E91C7A69D72344AFECF151096D23C4", 274944u},
    {0u, 1u, 1u, 0u, "0010DAF5D8E6421C72EB9B7DBA59497D3A9B0538CA6059EE5923EA990785DD28", 275968u},
    {1u, 1u, 1u, 0u, "F40EEAAC813123D585A0CD73AC750C700D2CA81B016DFF460108CCB6F6994F75", 275968u},
    {0u, 0u, 1u, 0u, "C6B1360FB858B06B74849B721F561149495E2A317879C90CC57B1E01EDEF9BB2", 274944u},
    {1u, 0u, 1u, 0u, "031B4474FF251659D3F5E90156850B37846B31377C1166D1A00ABDC9A861BC39", 274944u},
    {0u, 1u, 0u, 1u, "9519016550088A6BCFF3EBAEE1AB5FA58E80A795BE30F8EF06FA5BF2409C792A", 259584u},
    {1u, 1u, 0u, 1u, "20D6D744F692273688B343B872BF88191AF3F922736D792C5608749657257A81", 278016u},
    {0u, 0u, 0u, 1u, "57E0A1EC49724680BEBE358CD55464337675668C238610D6B78C4757D1032C82", 258048u},
    {1u, 0u, 0u, 1u, "B9F00ECC96C61F5C11AC61957505735BB0132AF4F9F24D314FE6395748955628", 276480u},
    {0u, 1u, 1u, 1u, "6E1EC6D9B95CC81EC0538C04A14035BA8D00285B8AF31D98F284DA4F49D6D14A", 278016u},
    {1u, 1u, 1u, 1u, "809124BEB4E854D7838B003561E804F3FBB0CFE64C7078FECA848DAD56811E5F", 278016u},
    {0u, 0u, 1u, 1u, "521CFC0C01C361ADBCA19112DF9E774985651C8FE11C3FE5669287F14A904227", 276480u},
    {1u, 0u, 1u, 1u, "EDF37F88BC12174722E52368A5326BE97055678B5918CDFB52B8BB900CFDDC82", 276480u},
};
static inline const MtwR297TerrainProxyVariant *mtw_r297_terrain_proxy_for_options(
    unsigned int terrain, unsigned int fast, unsigned int icon, unsigned int zoom, unsigned int credits) {
    size_t i;
    if (!terrain) return NULL;
    for (i = 0u; i < sizeof(mtw_r297_terrain_proxy_variants) / sizeof(mtw_r297_terrain_proxy_variants[0]); ++i) {
        const MtwR297TerrainProxyVariant *v = &mtw_r297_terrain_proxy_variants[i];
        if (v->fast == fast && v->icon == icon && v->zoom == zoom && v->credits == credits) return v;
    }
    return NULL;
}
static inline int mtw_r297_terrain_proxy_known_hash(const char *hash) {
    size_t i;
    if (!hash) return 0;
    for (i = 0u; i < sizeof(mtw_r297_terrain_proxy_variants) / sizeof(mtw_r297_terrain_proxy_variants[0]); ++i)
        if (!strcmp(hash, mtw_r297_terrain_proxy_variants[i].sha256)) return 1;
    return 0;
}
#endif
