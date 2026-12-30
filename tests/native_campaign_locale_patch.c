#include "../src/campaign_locale_patch.h"
#include <stdio.h>

/* Build each historical fixture directly from the two insertion points.
 * The pinned identity is checked before testing it as a migration source. */
static int fixture(PatchContext *ctx, const unsigned char *base, size_t size,
                   const MtwTextId *id, unsigned char **out, PatchError *e) {
    const MtwCampaignText *row = mtw_campaign_text(id->sha256, id->length);
    const unsigned char *anchors[] = {mtw_locale_label_anchor, mtw_locale_tip_anchor};
    size_t cursor = 0, written = 0;
    char hash[65];
    if (!row || !patch_alloc(ctx, id->length, 1, (void **)out, e)) return 0;
    for (int k = 0; k < 2; ++k) {
        size_t count = strlen((const char *)anchors[k]);
        size_t pos = mtw_locale_find_once(base, size, anchors[k], count);
        if (pos == SIZE_MAX || pos < cursor) return 0;
        count += pos - cursor;
        if (count > id->length - written) return 0;
        memcpy(*out + written, base + cursor, count);
        cursor += count;
        written += count;
        for (int j = 0; j < 2; ++j) {
            const MtwLocaleEntry *entry = j ? row->zoom : row->moves;
            if (entry) {
                const unsigned char *block = k ? entry->tip : entry->label;
                count = strlen((const char *)block);
                if (count > id->length - written) return 0;
                memcpy(*out + written, block, count);
                written += count;
            }
        }
    }
    if (size - cursor != id->length - written) return 0;
    memcpy(*out + written, base + cursor, size - cursor);
    return patch_sha256_bytes(ctx, *out, id->length, hash) && !strcmp(hash, id->sha256);
}

int main(int argc, char **argv) {
    PatchContext ctx = {0};
    PatchError error = {0};
    PatchGuard guard = {0};
    wchar_t *path = NULL, *parent = NULL;
    char *bytes = NULL;
    size_t size = 0;
    int xl = argc == 3 && !strcmp(argv[2], "xl"), ok = 0;
    const MtwTextId *ids = xl ? mtw_xl_campaign : mtw_base_campaign;
    const size_t count = xl ? 7 : sizeof(mtw_base_campaign) / sizeof(*mtw_base_campaign);
    unsigned char *target[4] = {NULL};
    if ((argc != 2 && !xl) || !patch_utf8_to_wide(&ctx, argv[1], strlen(argv[1]), &path, &error) ||
        !patch_parent_path(&ctx, path, &parent, &error) ||
        !patch_guard_open(&guard, parent, &error) ||
        !patch_file_read(&guard, path, ids[0].length, &ctx, &bytes, &size, &error)) goto done;
    for (int mask = 0; mask < 4; ++mask) {
        size_t n;
        if (!mtw_campaign_locale_transform_options(&ctx, (unsigned char *)bytes, size,
                mask & 1, mask >> 1, &target[mask], &n, &error) || n != ids[mask].length) goto done;
    }
    if (memcmp(bytes, target[0], size)) goto done;
    for (size_t i = 0; i < count; ++i) {
        const MtwTextId *source = xl && i >= 4 ? mtw_xl_campaign_c95 + i - 3 : ids + i;
        unsigned char *input;
        if (!fixture(&ctx, (unsigned char *)bytes, size, source, &input, &error)) goto done;
        for (int mask = 0; mask < 4; ++mask) {
            size_t n;
            unsigned char *result;
            if (!mtw_campaign_locale_transform_options(&ctx, input, source->length,
                    mask & 1, mask >> 1, &result, &n, &error) ||
                n != ids[mask].length || memcmp(result, target[mask], n)) goto done;
            patch_context_free(&ctx, result);
        }
        patch_context_free(&ctx, input);
    }
    target[1][100] ^= 1u;
    {
        size_t n;
        unsigned char *result;
        if (mtw_campaign_locale_transform(&ctx, target[1], ids[1].length, 0, &result, &n, &error) ||
            !error.code || strcmp(error.code, "unsupported_locale")) goto done;
    }
    ok = 1;
done:
    printf("campaign locale transform: %s%s%s\n", ok ? "PASS" : "FAIL",
           !ok && error.message ? " - " : "", !ok && error.message ? error.message : "");
    patch_guard_close(&guard);
    patch_context_close(&ctx);
    return ok ? 0 : 1;
}
