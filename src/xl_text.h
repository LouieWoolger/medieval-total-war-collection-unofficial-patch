#ifndef MTW_XL_TEXT_H
#define MTW_XL_TEXT_H
#include "patch_files.h"

/* XL 3.0 Final, English. Only signatures are shipped. The same bounded
   edits are applied to the player's own data. No executable exceptions. */
typedef struct { size_t length; const char *sha256; } MtwTextId;
static const MtwTextId mtw_xl_campaign[] = {
    {332669u, "BE8A77C89BF8DC863C1E3804305BCAD7D480E9DF1EF36F81BFE291662A72ED3E"},
    {332908u, "73B7AE123F97AFEEED2CE152D7C711CFB621D0F0D184046AE59E5E20B208A5FE"},
    {332893u, "2BAC9ABAB8F3BF15811DA242CD17227F6D81F483DD998D34F1313870B0668D8B"},
    {333132u, "54E3EAE8A31F8F3EA6F2A0BD1037A3B8BD03CA8194FC12FB8FAE3A9B233E64A7"},
};
static const MtwTextId mtw_xl_campaign_c95[] = {
    {332669u, "BE8A77C89BF8DC863C1E3804305BCAD7D480E9DF1EF36F81BFE291662A72ED3E"},
    {332897u, "5FCB82E3E3F5180B29761A5F22F48CDB1BF28C2D9E18242C36169745D2E0DDDC"},
    {332892u, "2786B6EE57667B84A072040DB04AFC98B1E5380287AB2383BF5641E4B0568899"},
    {333120u, "0FCC08047278CF1CC7AD92FB22AFC3E01A6F3041D74BE34F73C21B666912AE3B"},
};
static const MtwTextId mtw_xl_heroes[] = {
    {64544u, "82E699193879C95E0CFE61590BB2E8DC1E608ABF259352BFD3A02EEABEB0AEB0"},
    {64543u, "6FA0B1E539F4B6732E8519CBA6825294C551D98B69B6E2337BA036BF543CB339"},
};
static const MtwTextId mtw_xl_names[] = {
    {195289u, "9A014673830246D11DC9A9AB69A57B0A9BE2B366BFC9F71AF9CEDFE68186B590"},
    {195290u, "D8335872E7E1F11C5D2334DC04A0F1DDE94C43256FD545AC932A91ADBB2CED55"},
};
static const MtwTextId mtw_xl_titles[] = {
    {43609u, "B3F5D3B9F7B895F40D72EE66B7EAFA767C7961F1EB44CB30773ACD5F1DC4F9B9"},
    {43609u, "26E80505D5FBFB8F27DE113D731764B4B8B4E32BBB7D6506B9F19A92B6CE54DA"},
};
static const MtwTextId *const mtw_xl_character[] = {mtw_xl_heroes, mtw_xl_names, mtw_xl_titles};
static inline int mtw_text_id(const MtwTextId *id, const char *hash, uint64_t length) {
    return length == id->length && !strcmp(hash, id->sha256);
}
static inline int mtw_text_record(const MtwTextId *id, const PatchFileRecord *record) {
    return record->exists && mtw_text_id(id, record->sha256, record->length);
}
static inline void mtw_select_text(PatchFileRecord *record, const MtwTextId *id) {
    record->length = id->length;
    memcpy(record->sha256, id->sha256, 65);
}
static inline int mtw_xl_pair(const PatchFileRecord *base, const PatchFileRecord *result, int kind) {
    const MtwTextId *ids = mtw_xl_character[kind];
    return (mtw_text_record(ids, base) || mtw_text_record(ids + 1, base)) &&
           mtw_text_record(ids + 1, result);
}
#endif
