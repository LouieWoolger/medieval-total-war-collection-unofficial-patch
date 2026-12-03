/* Released R293 Terrain payloads retained for exact upgrade and recovery. */
#ifndef MTW_RUNTIME_PROXY_R293_TERRAIN_HASHES_H
#define MTW_RUNTIME_PROXY_R293_TERRAIN_HASHES_H
#include <stddef.h>
#include <string.h>
typedef struct MtwR293TerrainProxyVariant {
    unsigned char fast, icon, zoom, credits;
    const char *sha256;
    size_t file_length;
} MtwR293TerrainProxyVariant;
static const MtwR293TerrainProxyVariant mtw_r293_terrain_proxy_variants[] = {
    {0u, 1u, 0u, 0u, "BD1680A9A5EE6FFCCF3B205B3FFC6F21A98BE515BF1369C5BC276842760DDECE", 256512u},
    {1u, 1u, 0u, 0u, "6A876B6817E951DAAE7BDFC3932EEC785AB62BBFEABFC1B9B62CA73DA65EABE9", 275456u},
    {0u, 0u, 0u, 0u, "53C4AC86B892E8B197E474A209493F3F99922D594BF8A68E2F0B502F144BB9E2", 255488u},
    {1u, 0u, 0u, 0u, "71E9D542A587D921BD3AE220FDF1506810850D23D1CC355EC8B1944A90517E5C", 274432u},
    {0u, 1u, 1u, 0u, "ACDB0474A976520E6980B59F446DB93EAFBC6984B786A4490049A743D972FF3E", 275456u},
    {1u, 1u, 1u, 0u, "BB7FD4AE95C2E653DDF84E9B37CEA4CB8708F2B31AA73AD4A296B475E07451C2", 275456u},
    {0u, 0u, 1u, 0u, "3B3BC54284D0119ED59E8502D79A87FC153EDDEAE0501AB0A875CC28928591D4", 273920u},
    {1u, 0u, 1u, 0u, "F1C878DDCC5B1ACF6E6D67644A6063DB57EFC311AA60664C80B2F5203E4A838C", 273920u},
    {0u, 1u, 0u, 1u, "6BBC90F043761CE3F9FC0489376DFC13EBAE11C528680334309E0E9A585E1CF1", 259072u},
    {1u, 1u, 0u, 1u, "D5728A19EB0479A3872422F71C548789E42627D60E7AA59CEA0B0CA3CE1CD1AA", 277504u},
    {0u, 0u, 0u, 1u, "81B22A3726585B76DAB97BF6AC1D8297EFEDCA1DAA1B5F9667FD758D19C7C050", 257024u},
    {1u, 0u, 0u, 1u, "615EFAC0DD331B400552203067E22D04DC27B356348B80EDBCB8175D4C54F5BE", 275968u},
    {0u, 1u, 1u, 1u, "1C4C5126C02B25D7285FF4417202F1E114ECB4C38500E025895A239AA2E39498", 277504u},
    {1u, 1u, 1u, 1u, "4AADBB0676B3FC4D9E3CFC10831D154CB3950D819B27AD95689164101160BEBC", 277504u},
    {0u, 0u, 1u, 1u, "A7BA82923B1983A485EE743F7F15C897E86D6F6A0D49AD26FEC9736026CF1C2E", 275968u},
    {1u, 0u, 1u, 1u, "1C6E4BA7BEDEEBE153F0FFE87BC8C69D4E3D00E25086FE9EF72698BD38B455D7", 275968u},
};
static inline const MtwR293TerrainProxyVariant *mtw_r293_terrain_proxy_for_options(
    unsigned int terrain, unsigned int fast, unsigned int icon, unsigned int zoom, unsigned int credits) {
    size_t i;
    if (!terrain) return NULL;
    for (i = 0u; i < sizeof(mtw_r293_terrain_proxy_variants) / sizeof(mtw_r293_terrain_proxy_variants[0]); ++i) {
        const MtwR293TerrainProxyVariant *v = &mtw_r293_terrain_proxy_variants[i];
        if (v->fast == fast && v->icon == icon && v->zoom == zoom && v->credits == credits) return v;
    }
    return NULL;
}
static inline int mtw_r293_terrain_proxy_known_hash(const char *hash) {
    size_t i;
    if (!hash) return 0;
    for (i = 0u; i < sizeof(mtw_r293_terrain_proxy_variants) / sizeof(mtw_r293_terrain_proxy_variants[0]); ++i)
        if (!strcmp(hash, mtw_r293_terrain_proxy_variants[i].sha256)) return 1;
    return 0;
}
#endif
