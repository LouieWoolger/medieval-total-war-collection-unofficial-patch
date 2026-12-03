/* Previous R295 Terrain payloads retained for exact upgrade and recovery. */
#ifndef MTW_RUNTIME_PROXY_R295_TERRAIN_HASHES_H
#define MTW_RUNTIME_PROXY_R295_TERRAIN_HASHES_H
#include <stddef.h>
#include <string.h>
typedef struct MtwR295TerrainProxyVariant {
    unsigned char fast, icon, zoom, credits;
    const char *sha256;
    size_t file_length;
} MtwR295TerrainProxyVariant;
static const MtwR295TerrainProxyVariant mtw_r295_terrain_proxy_variants[] = {
    {0u, 1u, 0u, 0u, "5EDEBE12FDF9373D78F7D295B3F7BB9F4A3D3B26FF42EBB5543563450B47E2E5", 257024u},
    {1u, 1u, 0u, 0u, "E408CD9741FCF6BA92D4C772684984CF7FBD6B42B39EEB8CF2FABDF31C62496C", 275968u},
    {0u, 0u, 0u, 0u, "CBF47D85E2BF93F6B163CA10BDAD5274B7D8D2A247353F8485FA19E3E87BFE43", 255488u},
    {1u, 0u, 0u, 0u, "E901A8EE808A6EF12DED8E6D4DD581F03B8E1B6B2D3B876DC8239233C66A9DB5", 274432u},
    {0u, 1u, 1u, 0u, "AC84935ACFFEA8457AD56A7B418F771688883A47A859782053488F15867F35C5", 275968u},
    {1u, 1u, 1u, 0u, "91E37E996A6B4B35550A8165F8744C52FE161076EEDD37E3DD6347E72DBC0028", 275968u},
    {0u, 0u, 1u, 0u, "16B7A213237F8B1583CC25A58CE383380A7D7427AD22481DACF57119017E0010", 274432u},
    {1u, 0u, 1u, 0u, "3A363862B4E5AC3FC8E13A86B15BE36283E7FAD38DF649C4D158000E3E1B4417", 274432u},
    {0u, 1u, 0u, 1u, "F7D16094DEC70C56783882A8E3BB43F9932DDE6498BE024455E19C3CD1104E4F", 259072u},
    {1u, 1u, 0u, 1u, "5C53EEBCE7CA61EBC5930D2E79424979E8EACA2A66BB5B24D50AD3D5A8CF7159", 277504u},
    {0u, 0u, 0u, 1u, "27E1AEF568E5897E38A08A9BE13611C932C46848CFD4C4162D00045F49FC9F6C", 257536u},
    {1u, 0u, 0u, 1u, "C5E5639B263942F638FC01BD7DD3DCCE3CFC3DE2B01A08E5923BD660106B134E", 275968u},
    {0u, 1u, 1u, 1u, "0903D115554A362EA901A1EEF7F1F39D9A4734C1ED6A7E8D1DB00617FC3CDB88", 277504u},
    {1u, 1u, 1u, 1u, "D828DF520B9412980D06CA7A7A1357F8D465ACD64D260C5BCA85BAF4C8F9A844", 277504u},
    {0u, 0u, 1u, 1u, "9974F5CF2395B6077109C03A06C694EC2EE5DCA61711147FA806106C5FD08EF9", 275968u},
    {1u, 0u, 1u, 1u, "C69D1A3014C3518EBB3E1F1AC82DDEC89B09A22CF82A5141C2193EF40262FF1E", 275968u},
};
static inline const MtwR295TerrainProxyVariant *mtw_r295_terrain_proxy_for_options(
    unsigned int terrain, unsigned int fast, unsigned int icon, unsigned int zoom, unsigned int credits) {
    size_t i;
    if (!terrain) return NULL;
    for (i = 0u; i < sizeof(mtw_r295_terrain_proxy_variants) / sizeof(mtw_r295_terrain_proxy_variants[0]); ++i) {
        const MtwR295TerrainProxyVariant *v = &mtw_r295_terrain_proxy_variants[i];
        if (v->fast == fast && v->icon == icon && v->zoom == zoom && v->credits == credits) return v;
    }
    return NULL;
}
static inline int mtw_r295_terrain_proxy_known_hash(const char *hash) {
    size_t i;
    if (!hash) return 0;
    for (i = 0u; i < sizeof(mtw_r295_terrain_proxy_variants) / sizeof(mtw_r295_terrain_proxy_variants[0]); ++i)
        if (!strcmp(hash, mtw_r295_terrain_proxy_variants[i].sha256)) return 1;
    return 0;
}
#endif
