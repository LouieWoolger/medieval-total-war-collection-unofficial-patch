/* Exercise the helper's real executable lookup for each option mask. */
#include "../include/mtw_exe_variants.h"
#include <stdio.h>
#define FLAG(i) ((mask >> (i)) & 1u)

int main(void) {
    static const char *styles[] = {"base", "zero", "retain", "recompute"};
    unsigned int mask, i;
    for (mask = 1; mask <= 4095; ++mask) {
        for (i = 0; i < 4; ++i) {
            const MtwExeVariant *v = mtw_exe_variant_for_options_key(
                FLAG(1), FLAG(2), FLAG(3), !!i, styles[i], FLAG(4), FLAG(10), FLAG(11));
            MtwExeVariant check;
            if (!v || !mtw_exe_variant_from_hash(v->sha256, v->file_length, &check) ||
                check.scroll != FLAG(1) || check.sprite != FLAG(2) ||
                check.tutorial != FLAG(3) || check.ui != FLAG(4) ||
                check.economy != FLAG(10) || check.key != FLAG(11) ||
                check.key_previous || check.laa != !!i ||
                strcmp(check.checksum_style, styles[i])) {
                fprintf(stderr, "mask %u failed for %s\n", mask, styles[i]);
                return 1;
            }
        }
    }
    puts("4095 nonempty selections x 4 executable checksum policies passed.");
    return 0;
}
