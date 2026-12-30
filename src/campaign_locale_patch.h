#ifndef MTW_CAMPAIGN_LOCALE_PATCH_H
#define MTW_CAMPAIGN_LOCALE_PATCH_H

/* The campaign option panel resolves labels and tooltips by keys in this
   exact English game asset. Ship only a bounded transform, never the asset. */
#include "xl_text.h"

#define MTW_CAMPAIGN_LOCALE_STOCK_SIZE 279934u
#define MTW_CAMPAIGN_LOCALE_PREVIOUS_FAST_SIZE 280133u
#define MTW_CAMPAIGN_LOCALE_C95_FAST_SIZE 280162u
#define MTW_CAMPAIGN_LOCALE_FAST_SIZE 280173u
#define MTW_CAMPAIGN_LOCALE_PREVIOUS_ZOOM_SIZE 280149u
#define MTW_CAMPAIGN_LOCALE_PREVIOUS_FAST_ZOOM_SIZE 280377u
#define MTW_CAMPAIGN_LOCALE_R289_ZOOM_SIZE 280165u
#define MTW_CAMPAIGN_LOCALE_R289_FAST_ZOOM_SIZE 280393u
#define MTW_CAMPAIGN_LOCALE_C95_ZOOM_SIZE 280157u
#define MTW_CAMPAIGN_LOCALE_ZOOM_SIZE 280158u
#define MTW_CAMPAIGN_LOCALE_C95_FAST_ZOOM_SIZE 280385u
#define MTW_CAMPAIGN_LOCALE_FAST_ZOOM_SIZE 280397u
#define MTW_CAMPAIGN_LOCALE_STOCK_SHA256 "A4ED1815E5BBE23DC0B4279AFB9398E1FABC6A9A1F2A014DB96F5F25E2B5B3DC"
#define MTW_CAMPAIGN_LOCALE_PREVIOUS_FAST_SHA256 "6415A171371504CECCDDFD66F7CD78F31DBA3497DFED8607CA7AD146B93C6B56"
#define MTW_CAMPAIGN_LOCALE_C95_FAST_SHA256 "2BC2C971F1AC2C564490A526C6E8B1AE255E2CECBC43B45EC0B6B45A8FDF0F5B"
#define MTW_CAMPAIGN_LOCALE_FAST_SHA256 "75441A70B4693E6EDB14A8BF019389CE2DA3FA1C17F546C59450EDF34D215D65"
#define MTW_CAMPAIGN_LOCALE_PREVIOUS_ZOOM_SHA256 "C65900DF6EEAE03CA8E515D79037AB789D8C262C95FE07AF69A66B6A0F00CEAB"
#define MTW_CAMPAIGN_LOCALE_PREVIOUS_FAST_ZOOM_SHA256 "944AC79B88C97A59FEA1CF4F27B20E4011BC53A6F1A41DEB9411C44ED3CAF502"
#define MTW_CAMPAIGN_LOCALE_R289_ZOOM_SHA256 "6DC40BA54E4CED551FEFE6F76146813A7CAA351938860F952D48B8F6D0EB663A"
#define MTW_CAMPAIGN_LOCALE_R289_FAST_ZOOM_SHA256 "88ED2FCAAB75884954FD3730B9D3EA274956334AB26A5C1C10C643C830633BA7"
#define MTW_CAMPAIGN_LOCALE_C95_ZOOM_SHA256 "F2724F3F76CABB6289C327229988CEADF04D1D820BFBC0E8D7BDE52207FBC3D3"
#define MTW_CAMPAIGN_LOCALE_ZOOM_SHA256 "62DC90E3AE9CF0E5EF2B794F38D734FF8BCF0471FE546750E3ADB3041C51C9EC"
#define MTW_CAMPAIGN_LOCALE_C95_FAST_ZOOM_SHA256 "F8A6A90167B5E2DD90B1482E9FB5BFBC5B1A64FA2DB4949A84C859BE46B2E78D"
#define MTW_CAMPAIGN_LOCALE_FAST_ZOOM_SHA256 "6BC289337E37EC5FA194D11A3C0C0415341395A8737D1BA6B27643651834E8A1"

static const unsigned char mtw_locale_label_anchor[] =
    "[\"show_moves\"]\r\n{\"Show computer moves.\"}\r\n\r\n";
static const unsigned char mtw_locale_tip_anchor[] =
    "@[\"show_moves_tt\"]\r\n"
    "@{\"If this option is selected, once your turn is completed\"}\r\n"
    "@{\"the game will take a tour of the overall map\"}\r\n"
    "@{\"showing the moves other factions have made this turn.\"}\r\n"
    "@{\"\"}\r\n\r\n";
static const unsigned char mtw_locale_label_add[] =
    "[\"fast_moves\"]\r\n{\"Slow computer moves.\"}\r\n\r\n";
static const unsigned char mtw_locale_tip_add[] =
    "@[\"fast_moves_tt\"]\r\n"
    "@{\"When selected, AI moves are slowed down during their turn\"}\r\n"
    "@{\"so you can see what each faction is doing.\"}\r\n"
    "@{\"Turn it off to play them at their usual speed.\"}\r\n"
    "@{\"\"}\r\n\r\n";
static const unsigned char mtw_locale_zoom_label_add[] =
    "[\"keep_zoom\"]\r\n{\"Keep campaign zoom.\"}\r\n\r\n";
static const unsigned char mtw_locale_zoom_tip_add[] =
    "@[\"keep_zoom_tt\"]\r\n"
    "@{\"When selected, the map goes back to your zoom level\"}\r\n"
    "@{\"after the AI turn instead of resetting.\"}\r\n"
    "@{\"Turn it off to let the zoom reset as usual.\"}\r\n"
    "@{\"\"}\r\n\r\n";

/* Exact historical insertions used only to migrate known installations. */
static const unsigned char mtw_locale_c95_label_add[] =
    "[\"fast_moves\"]\r\n{\"Fast computer moves.\"}\r\n\r\n";
static const unsigned char mtw_locale_c95_tip_add[] =
    "@[\"fast_moves_tt\"]\r\n"
    "@{\"When selected, AI turns play at their usual speed on the campaign map.\"}\r\n"
    "@{\"Turn it off to slow them down so you can follow where the AI has moved.\"}\r\n"
    "@{\"\"}\r\n\r\n";
static const unsigned char mtw_locale_c95_zoom_label_add[] =
    "[\"keep_zoom\"]\r\n{\"Persistent Campaign Zoom\"}\r\n\r\n";
static const unsigned char mtw_locale_c95_zoom_tip_add[] =
    "@[\"keep_zoom_tt\"]\r\n"
    "@{\"When selected, the map returns to your zoom level after each End Year.\"}\r\n"
    "@{\"Turn it off to let the map zoom reset after the computer's turn.\"}\r\n"
    "@{\"\"}\r\n\r\n";
static const unsigned char mtw_locale_r289_zoom_tip_add[] =
    "@[\"keep_zoom_tt\"]\r\n"
    "@{\"When selected, the map returns to your current zoom level after each End Year.\"}\r\n"
    "@{\"Turn it off to let the map zoom reset after the computer's turn.\"}\r\n"
    "@{\"\"}\r\n\r\n";
static const unsigned char mtw_locale_previous_zoom_label_add[] =
    "[\"keep_zoom\"]\r\n{\"Keep campaign zoom.\"}\r\n\r\n";
static const unsigned char mtw_locale_previous_zoom_tip_add[] =
    "@[\"keep_zoom_tt\"]\r\n"
    "@{\"When selected, the campaign map returns to your chosen zoom after each turn.\"}\r\n"
    "@{\"Turn it off to use the usual zoom after computer moves.\"}\r\n"
    "@{\"\"}\r\n\r\n";
static const unsigned char mtw_locale_previous_tip_add[] =
    "@[\"fast_moves_tt\"]\r\n"
    "@{\"When selected, visible computer moves use their usual speed.\"}\r\n"
    "@{\"Turn it off to watch those moves at a readable pace.\"}\r\n"
    "@{\"\"}\r\n\r\n";

static inline size_t mtw_locale_find_once(const unsigned char *data, size_t length,
                                          const unsigned char *needle, size_t needle_length) {
    size_t i, found = SIZE_MAX;
    for (i = 0; i + needle_length <= length; ++i)
        if (!memcmp(data + i, needle, needle_length)) {
            if (found != SIZE_MAX) return SIZE_MAX;
            found = i;
        }
    return found;
}

/* A source must match one complete, known file. Never guess a version
   by searching player or mod text for individual labels. */
typedef struct {
    const unsigned char *label, *tip;
} MtwLocaleEntry;
static const MtwLocaleEntry mtw_moves = {mtw_locale_label_add, mtw_locale_tip_add};
static const MtwLocaleEntry mtw_zoom = {mtw_locale_zoom_label_add, mtw_locale_zoom_tip_add};
static const MtwLocaleEntry mtw_old_moves = {mtw_locale_c95_label_add, mtw_locale_c95_tip_add};
static const MtwLocaleEntry mtw_old_zoom = {mtw_locale_c95_zoom_label_add, mtw_locale_c95_zoom_tip_add};
static const MtwLocaleEntry mtw_first_moves = {mtw_locale_c95_label_add, mtw_locale_previous_tip_add};
static const MtwLocaleEntry mtw_first_zoom = {mtw_locale_previous_zoom_label_add, mtw_locale_previous_zoom_tip_add};
static const MtwLocaleEntry mtw_r289_zoom = {mtw_locale_c95_zoom_label_add, mtw_locale_r289_zoom_tip_add};

typedef struct {
    const MtwTextId *id;
    const MtwLocaleEntry *moves, *zoom;
    int xl;
} MtwCampaignText;

#define MTW_TEXT_ID(kind) {MTW_CAMPAIGN_LOCALE_##kind##_SIZE, MTW_CAMPAIGN_LOCALE_##kind##_SHA256}
static const MtwTextId mtw_base_campaign[] = {
    MTW_TEXT_ID(STOCK), MTW_TEXT_ID(FAST), MTW_TEXT_ID(ZOOM), MTW_TEXT_ID(FAST_ZOOM),
    MTW_TEXT_ID(C95_FAST), MTW_TEXT_ID(C95_ZOOM), MTW_TEXT_ID(C95_FAST_ZOOM),
    MTW_TEXT_ID(PREVIOUS_FAST), MTW_TEXT_ID(PREVIOUS_ZOOM), MTW_TEXT_ID(PREVIOUS_FAST_ZOOM),
    MTW_TEXT_ID(R289_ZOOM), MTW_TEXT_ID(R289_FAST_ZOOM)
};
#undef MTW_TEXT_ID

static inline const MtwCampaignText *mtw_campaign_text(const char *hash, uint64_t length) {
    static const MtwCampaignText formats[] = {
        {mtw_base_campaign, NULL, NULL, 0},
        {mtw_base_campaign + 1, &mtw_moves, NULL, 0},
        {mtw_base_campaign + 2, NULL, &mtw_zoom, 0},
        {mtw_base_campaign + 3, &mtw_moves, &mtw_zoom, 0},
        {mtw_base_campaign + 4, &mtw_old_moves, NULL, 0},
        {mtw_base_campaign + 5, NULL, &mtw_old_zoom, 0},
        {mtw_base_campaign + 6, &mtw_old_moves, &mtw_old_zoom, 0},
        {mtw_base_campaign + 7, &mtw_first_moves, NULL, 0},
        {mtw_base_campaign + 8, NULL, &mtw_first_zoom, 0},
        {mtw_base_campaign + 9, &mtw_old_moves, &mtw_first_zoom, 0},
        {mtw_base_campaign + 10, NULL, &mtw_r289_zoom, 0},
        {mtw_base_campaign + 11, &mtw_old_moves, &mtw_r289_zoom, 0},
        {mtw_xl_campaign, NULL, NULL, 1},
        {mtw_xl_campaign + 1, &mtw_moves, NULL, 1},
        {mtw_xl_campaign + 2, NULL, &mtw_zoom, 1},
        {mtw_xl_campaign + 3, &mtw_moves, &mtw_zoom, 1},
        {mtw_xl_campaign_c95 + 1, &mtw_old_moves, NULL, 1},
        {mtw_xl_campaign_c95 + 2, NULL, &mtw_old_zoom, 1},
        {mtw_xl_campaign_c95 + 3, &mtw_old_moves, &mtw_old_zoom, 1}
    };
    size_t i;
    for (i = 0; i < sizeof(formats) / sizeof(*formats); ++i)
        if (mtw_text_id(formats[i].id, hash, length)) return &formats[i];
    return NULL;
}

static inline int mtw_campaign_text_pair(const PatchFileRecord *base, const PatchFileRecord *installed,
                                          int moves, int zoom) {
    const MtwCampaignText *text;
    if (!base->exists || !installed->exists) return 0;
    if (!moves && !zoom) return patch_record_equal(base, installed);
    text = mtw_campaign_text(installed->sha256, installed->length);
    return text && !!text->moves == moves && !!text->zoom == zoom &&
           mtw_text_record(text->xl ? mtw_xl_campaign : mtw_base_campaign, base);
}

static inline int mtw_campaign_locale_transform_options(PatchContext *context,
                                                         const unsigned char *source, size_t source_length,
                                                         int fast_enabled, int zoom_enabled,
                                                         unsigned char **result,
                                                         size_t *result_length, PatchError *error) {
    char hash[65], next_hash[65];
    const unsigned char *anchors[] = {mtw_locale_label_anchor, mtw_locale_tip_anchor};
    const MtwLocaleEntry *remove[2], *add[2];
    const MtwCampaignText *input;
    const MtwTextId *output;
    unsigned char *next;
    size_t cursor = 0, written = 0, i, j;
    if (result) *result = NULL;
    if (!context || !source || !result || !result_length ||
        !patch_sha256_bytes(context, source, source_length, hash)) {
        patch_error_set(error, "invalid_argument", "Could not hash campaign localization input.", ERROR_INVALID_DATA);
        return 0;
    }
    input = mtw_campaign_text(hash, source_length);
    if (!input) {
        patch_error_set(error, "unsupported_locale", "The English campaign text has an unsupported identity.", ERROR_INVALID_DATA);
        return 0;
    }
    if ((fast_enabled != 0 && fast_enabled != 1) ||
        (zoom_enabled != 0 && zoom_enabled != 1)) {
        patch_error_set(error, "invalid_argument", "Campaign text selections must be Boolean.", ERROR_INVALID_DATA);
        return 0;
    }
    output = (input->xl ? mtw_xl_campaign : mtw_base_campaign) + fast_enabled + 2 * zoom_enabled;
    remove[0] = input->moves; remove[1] = input->zoom;
    add[0] = fast_enabled ? &mtw_moves : NULL;
    add[1] = zoom_enabled ? &mtw_zoom : NULL;
    if (!patch_alloc(context, output->length, 1, (void **)&next, error)) return 0;

    /* Replace both anchored blocks. Verify each removed byte and the final digest. */
    for (i = 0; i < 2; ++i) {
        size_t len = strlen((const char *)anchors[i]);
        size_t pos = mtw_locale_find_once(source, source_length, anchors[i], len);
        if (pos == SIZE_MAX || pos < cursor) goto mismatch;
        len += pos - cursor;
        if (len > output->length - written) goto mismatch;
        memcpy(next + written, source + cursor, len);
        written += len; cursor += len;
        for (j = 0; j < 2; ++j) {
            if (remove[j]) {
                const unsigned char *block = i ? remove[j]->tip : remove[j]->label;
                len = strlen((const char *)block);
                if (len > source_length - cursor || memcmp(source + cursor, block, len)) goto mismatch;
                cursor += len;
            }
            if (add[j]) {
                const unsigned char *block = i ? add[j]->tip : add[j]->label;
                len = strlen((const char *)block);
                if (len > output->length - written) goto mismatch;
                memcpy(next + written, block, len);
                written += len;
            }
        }
    }
    if (source_length - cursor != output->length - written) goto mismatch;
    memcpy(next + written, source + cursor, source_length - cursor);
    if (!patch_sha256_bytes(context, next, output->length, next_hash) ||
        strcmp(next_hash, output->sha256)) goto mismatch;
    *result = next; *result_length = output->length;
    return 1;
mismatch:
    patch_context_free(context, next);
    patch_error_set(error, "transform_mismatch", "Campaign text transform did not reproduce its pinned output.", ERROR_INVALID_DATA);
    return 0;
}
static inline int mtw_campaign_locale_transform(PatchContext *context,
                                                 const unsigned char *source, size_t source_length,
                                                 int enable, unsigned char **result,
                                                 size_t *result_length, PatchError *error) {
    return mtw_campaign_locale_transform_options(context, source, source_length,
                                                  enable, 0, result, result_length, error);
}
#endif
