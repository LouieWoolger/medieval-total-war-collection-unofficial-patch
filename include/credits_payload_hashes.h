/* Generated from the exact source-built Credits payload manifest. */
#ifndef MTW_CREDITS_PAYLOAD_HASHES_H
#define MTW_CREDITS_PAYLOAD_HASHES_H
#include <stddef.h>
#include <string.h>
typedef struct MtwCreditsProxyVariant {
    unsigned char terrain, fast, icon, zoom;
    const char *sha256;
    size_t file_length;
} MtwCreditsProxyVariant;
static const MtwCreditsProxyVariant mtw_credits_proxy_variants[] = {
    {1u, 0u, 1u, 0u, "A342B48416045EF5F33CE3D8E97A16AE6FCFF85CD2C7F03894A064C9B23CE5F9", 260608u},
    {1u, 1u, 1u, 0u, "5FB977F60480D90CDE9CCDCBC495019FC5E3124A5E78BB55F79AB778177B9729", 279552u},
    {0u, 1u, 0u, 0u, "E6F98F1B90A67F0D8F32BA2EE7F7D639E12ACA1A351A5FE18C86A9B1F49EF4B3", 175104u},
    {1u, 0u, 0u, 0u, "094E0EE6091C6C6839A52123B622F0CF16B7E48D64435C7CE807882D79BAF7EA", 259584u},
    {1u, 1u, 0u, 0u, "33DD154E291C7A5B4BD76F738E20DFEACFC2C1224D20C73B7EA27A4DABF03950", 277504u},
    {0u, 0u, 1u, 0u, "CAAA6C0E929EDBFE26F96E0F22AB475086B203F07CBF0E89C5B67C1E0E9D9C89", 117248u},
    {0u, 1u, 1u, 0u, "07E7A41782C83C2F8CA6C86A62C9D4E346D7D4B86E3D21796147EEB735930349", 177152u},
    {1u, 0u, 1u, 1u, "FC903F2EC120A580A02537FACA2BFF9F554021490594FECA4E3E1F29BE2A6833", 279552u},
    {1u, 1u, 1u, 1u, "03307A062CAB2821B2A4A4C606B4E945E5086D2BF9F368D98538B4704F8F60E8", 279552u},
    {1u, 0u, 0u, 1u, "8A22D7F50791791AA5C3A32FCCA19DC54AEC37B15BF9FF8B28D7E1C8A3A70EE3", 277504u},
    {1u, 1u, 0u, 1u, "D9D0EC274EB31A33C35B2BBAEA3C046E1E7C81FFD2EE6C3FF7C1C0F760AAFCED", 277504u},
    {0u, 0u, 0u, 1u, "87F4E6BC5DDAE12BECDA18C6596B1572F0FFF9921B65BB6B97DA5D09CBF5ABF8", 175104u},
    {0u, 1u, 0u, 1u, "CCB322FF214E2ED8E25BAE5B168456A762E304B255F0D60AD78E10DA1E9660C5", 175104u},
    {0u, 0u, 1u, 1u, "F6E09AE5DAFAAAC0599591D370EA1FED60ED0260B61964DB0C97BC4E4E497DDB", 177152u},
    {0u, 1u, 1u, 1u, "A73231E727FE38F69BCF1C084814E3879F65001F964BB22F12B8679E73909AC5", 177152u},
    {0u, 0u, 0u, 0u, "B9553A1580F85C269C77DB33D32A1250EA20844D7447871E561108B62FEBCA74", 115712u},
};
static inline const MtwCreditsProxyVariant *mtw_credits_proxy_for_options(
    unsigned int terrain, unsigned int fast, unsigned int icon, unsigned int zoom) {
    size_t i;
    for (i = 0u; i < sizeof(mtw_credits_proxy_variants) / sizeof(mtw_credits_proxy_variants[0]); ++i) {
        const MtwCreditsProxyVariant *v = &mtw_credits_proxy_variants[i];
        if (v->terrain == terrain && v->fast == fast && v->icon == icon && v->zoom == zoom)
            return v;
    }
    return NULL;
}
static inline int mtw_credits_proxy_known_hash(const char *sha256) {
    size_t i;
    if (!sha256) return 0;
    for (i = 0u; i < sizeof(mtw_credits_proxy_variants) / sizeof(mtw_credits_proxy_variants[0]); ++i)
        if (!strcmp(sha256, mtw_credits_proxy_variants[i].sha256)) return 1;
    return 0;
}
#endif
