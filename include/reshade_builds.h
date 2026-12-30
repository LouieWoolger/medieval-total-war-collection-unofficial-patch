#ifndef MTW_RESHADE_BUILDS_H
#define MTW_RESHADE_BUILDS_H
#include <string.h>
/* Official standard 32-bit binaries from the 6.9.0 and 6.9.1 installers.
   This exact list is used both when planning a change and at runtime. */
static inline int mtw_reshade_build(const char *hash) {
    return !strcmp(hash, "9C8ACB80DBE72A59205625A1CD3E5495064D47AA0E43515241E427D4592B4C19") ||
           !strcmp(hash, "8F696784A60B5CB6F9AA8E7C6C68F3481D27075D80C8BC8994AC9649F1E9025A");
}
#endif
