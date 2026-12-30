/* Behavioural adapter for real C JSON/state/registry modules. No game mutations. */
// clang-format off: install the isolated registry routing before state headers.
#include "native_registry_override.c"
#include "medieval_state.h"
// clang-format on
#include "patch_json.h"
#include <stdio.h>

static int passed, failed;
static void check(int ok, const char *name) {
    printf("%s %s\n", ok ? "PASS" : "FAIL", name);
    if (ok)
        ++passed;
    else
        ++failed;
}
typedef struct {
    size_t calls, fail_at, live;
} AllocatorTest;
static void *test_allocate(void *user, size_t n) {
    AllocatorTest *a = (AllocatorTest *)user;
    void *p;
    if (++a->calls == a->fail_at)
        return NULL;
    p = malloc(n);
    if (p)
        ++a->live;
    return p;
}
static void test_deallocate(void *user, void *p) {
    AllocatorTest *a = (AllocatorTest *)user;
    if (p)
        --a->live;
    free(p);
}
static int json_suite(void) {
    const char *bad[] = {"",
                         "{",
                         "[",
                         "{\"a\":1,\"a\":2}",
                         "{\"a\":1,\"\\u0061\":2}",
                         "[1,]",
                         "{\"x\":1,}",
                         "01",
                         "-01",
                         "1.0",
                         "1e2",
                         "9223372036854775808",
                         "-9223372036854775809",
                         "\"\\ud800\"",
                         "\"\\udc00\"",
                         "true false",
                         "\"\\q\"",
                         "{1:2}",
                         "[+1]",
                         "NaN",
                         "\"\xc0\xaf\"",
                         "\"\x01\"",
                         "\"\xed\xa0\x80\"",
                         "\"\xf4\x90\x80\x80\""};
    const char *sample = "{\"z\":null,\"a\":[true,false,-9223372036854775808,9223372036854775807,"
                         "\"\\ud83d\\ude00\"],\"nul\":\"a\\u0000b\"}";
    const char *expected = "{\"z\":null,\"a\":[true,false,-9223372036854775808,9223372036854775807,"
                           "\"\xf0\x9f\x98\x80\"],\"nul\":\"a\\u0000b\"}";
    JsonDocument doc = {0};
    PatchError error = {0};
    char *out = NULL;
    size_t n = 0, i, calls = 0;
    check(json_parse(sample, strlen(sample), &doc, &error), "ordered signed JSON parsed");
    check(json_write_canonical(&doc, &out, &n, &error) && n == strlen(expected) && !memcmp(out, expected, n),
          "canonical order numbers surrogate and embedded NUL");
    check(json_get(doc.root, "nul")->length == 3, "decoded NUL explicit length");
    check(!json_cstring(json_get(doc.root, "nul"), &error), "C-string consumer rejects embedded NUL");
    {
        int64_t integer = 0;
        memset(&error, 0, sizeof(error));
        check(!medieval_integer(doc.root, "a", 0, &integer, &error), "JSON wrong typed accessor refused");
        memset(&error, 0, sizeof(error));
        check(!medieval_integer(doc.root, "missing", 0, &integer, &error), "JSON missing required member refused");
    }
    json_document_close(&doc);
    {
        JsonDocument other = {0};
        JsonValue *array, *item, *foreign;
        memset(&doc, 0, sizeof(doc));
        memset(&error, 0, sizeof(error));
        array = json_new(&doc, JSON_ARRAY, &error);
        item = json_number(&doc, 7, &error);
        foreign = json_number(&other, 9, &error);
        check(json_append(array, item, &error), "fresh JSON node attached");
        check(!json_append(array, item, &error), "already attached JSON node refused");
        check(!json_append(array, foreign, &error), "cross-document JSON node refused");
        json_document_close(&doc);
        json_document_close(&other);
    }
    for (i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
        memset(&doc, 0, sizeof(doc));
        memset(&error, 0, sizeof(error));
        check(!json_parse(bad[i], strlen(bad[i]), &doc, &error) && error.code &&
                  !strcmp(error.code, "receipt_invalid") && !doc.root,
              "invalid JSON rejected with no tree");
        json_document_close(&doc);
    }
    {
        char depth[90];
        memset(depth, '[', 42);
        depth[42] = '0';
        memset(depth + 43, ']', 42);
        depth[85] = 0;
        memset(&doc, 0, sizeof(doc));
        memset(&error, 0, sizeof(error));
        check(!json_parse(depth, 85, &doc, &error), "depth bound");
        json_document_close(&doc);
    }
    {
        char *many = (char *)malloc(200004);
        many[0] = '[';
        for (i = 0; i < 100001; ++i) {
            many[1 + 2 * i] = '0';
            many[2 + 2 * i] = ',';
        }
        many[200002] = ']';
        memset(&doc, 0, sizeof(doc));
        memset(&error, 0, sizeof(error));
        check(!json_parse(many, 200003, &doc, &error), "node bound");
        json_document_close(&doc);
        free(many);
    }
    memset(&doc, 0, sizeof(doc));
    memset(&error, 0, sizeof(error));
    check(!json_parse("[]", JSON_MAX_BYTES + 1, &doc, &error), "byte bound before read");
    json_document_close(&doc);
    memset(&doc, 0, sizeof(doc));
    memset(&error, 0, sizeof(error));
    check(json_parse("\xef\xbb\xbf{}", 5, &doc, &error), "UTF8 BOM accepted");
    json_document_close(&doc);
    for (i = 0; i < 200; ++i) {
        AllocatorTest a = {0};
        int ok;
        memset(&doc, 0, sizeof(doc));
        memset(&error, 0, sizeof(error));
        a.fail_at = i;
        doc.context.allocator.user = &a;
        doc.context.allocator.allocate = test_allocate;
        doc.context.allocator.deallocate = test_deallocate;
        ok = json_parse(sample, strlen(sample), &doc, &error);
        if (ok)
            ok = json_write_canonical(&doc, &out, &n, &error);
        calls = a.calls;
        if (i && i <= calls)
            check(!ok && error.code && !strcmp(error.code, "allocation_failed"),
                  "allocation failure reported");
        json_document_close(&doc);
        check(a.live == 0, "allocation failure cleanup");
        if (i > calls)
            break;
    }
    printf("RESULT passed=%d failed=%d\n", passed, failed);
    return failed ? 1 : 0;
}
static int read_input(const wchar_t *path, char **out, size_t *n) {
    FILE *f = _wfopen(path, L"rb");
    long size;
    if (!f)
        return 0;
    if (fseek(f, 0, SEEK_END) || (size = ftell(f)) < 0 || size > 2100000 || fseek(f, 0, SEEK_SET)) {
        fclose(f);
        return 0;
    }
    *out = (char *)malloc((size_t)size + 1);
    if (!*out) {
        fclose(f);
        return 0;
    }
    *n = fread(*out, 1, (size_t)size, f);
    fclose(f);
    (*out)[*n] = 0;
    return *n == (size_t)size;
}
int wmain(int argc, wchar_t **argv) {
    JsonDocument doc = {0};
    PatchError error = {0};
    char *input = NULL, *out = NULL;
    size_t n = 0, length = 0;
    int ok = 0;
    if (argc == 4 && !wcscmp(argv[1], L"--oom-state")) {
        PatchGuard guard = {0};
        size_t failure, total = 0;
        DWORD handles_before = 0, handles_after = 0;
        if (!read_input(argv[3], &input, &n) || !patch_guard_open(&guard, argv[2], &error))
            return 90;
        GetProcessHandleCount(GetCurrentProcess(), &handles_before);
        for (failure = 0; failure < 2500; ++failure) {
            AllocatorTest allocator = {0};
            MedievalIdentity identity = {0};
            MedievalReceipt receipt = {0};
            JsonValue *draft = NULL, *empty = NULL, *installed = NULL;
            PatchRegistrySnapshot snapshot = {0};
            memset(&doc, 0, sizeof(doc));
            memset(&error, 0, sizeof(error));
            allocator.fail_at = failure;
            doc.context.allocator.user = &allocator;
            doc.context.allocator.allocate = test_allocate;
            doc.context.allocator.deallocate = test_deallocate;
            identity.context.allocator = doc.context.allocator;
            ok = medieval_identity_open(&identity, &guard, &error) && json_parse(input, n, &doc, &error) &&
                 medieval_receipt_validate(&doc, doc.root, &identity, 1, &receipt, &error) &&
                 medieval_receipt_draft(&doc, &identity, &receipt, "clean", receipt.uninstaller_sha256,
                                        "1.0.0", "01234567-89ab-cdef-0123-456789abcdef",
                                        "2026-10-02T01:00:00Z", json_get(receipt.json, "locked_settings"),
                                        NULL, &draft, &error) &&
                 patch_registry_object(&doc, 0, 0, json_new(&doc, JSON_ARRAY, &error), &empty, &error) &&
                 patch_registry_validate(&identity.registry, empty, &snapshot, &error) &&
                 medieval_registry_installed(&doc, &identity, &receipt, &snapshot, "GOG", &installed, &error);
            if (ok) {
                doc.root = installed;
                ok = json_write_canonical(&doc, &out, &length, &error);
            }
            total = allocator.calls;
            if (failure && failure <= total &&
                (ok || !error.code || strcmp(error.code, "allocation_failed"))) {
                printf("FAIL allocation %u of %u error %s\n", (unsigned)failure, (unsigned)total,
                       error.code ? error.code : "none");
                ++failed;
            }
            json_document_close(&doc);
            medieval_identity_close(&identity);
            if (allocator.live) {
                printf("FAIL leaked allocation %u\n", (unsigned)failure);
                ++failed;
            }
            if (!ok && !failure) {
                printf("FAIL baseline %s\n", error.code ? error.code : "none");
                ++failed;
                break;
            }
            if (failure > total)
                break;
        }
        GetProcessHandleCount(GetCurrentProcess(), &handles_after);
        check(handles_before == handles_after, "state OOM handle cleanup");
        check(failure > total && total > 300, "all state allocation boundaries exercised");
        printf("OOM attempts=%u RESULT passed=%d failed=%d\n", (unsigned)failure, passed, failed);
        free(input);
        patch_guard_close(&guard);
        return failed ? 1 : 0;
    }
    if (argc == 2 && !wcscmp(argv[1], L"--json-suite"))
        return json_suite();
    if (argc == 2 && !wcscmp(argv[1], L"--migration-suite")) {
        PatchFileRecord current = {0};
        MedievalBaselineDecision decision;
        JsonValue *wire;
        check(!strcmp(medieval_known_d3d9_mode(
                          "E36F5C8140EB6D1DC8F35E60AB231C07DFA2EB667F9CC0A909AC2D419DE078C6"),
                      "stock-dgvoodoo"),
              "stock wrapper classification");
        check(medieval_old_patch(medieval_known_d3d9_mode(
                  "A3FFCC0BCDD74044448BF0418F0FA732594F23D025DE667172AFE118CD82F9FA")),
              "older wrapper classification");
        check(medieval_old_patch(medieval_known_d3d9_mode(
                  "AD7E922E1F160C045325E75107E507E54807F426BFD8102A1808E969AD67CFCA")),
              "v2.87.5 scroll-enabled proxy classification");
        check(medieval_old_patch(medieval_known_d3d9_mode(
                  "24E0C23B0C1424F77201A83D449D22165694D6D3535D187BC9FD3247DC2A8F0E")),
              "v2.87.5 scroll-disabled proxy classification");
        check(medieval_old_patch(medieval_known_d3d9_mode(
                  "5E0E398BB5D10F2855928844A374E966FCDC71D28EAAA0D70BA17FA7ADE8838C")),
              "v2.87.5 sprite-disabled proxy classification");
        check(medieval_old_patch(medieval_known_d3d9_mode(
                  "300373700D0868CF2B1BA94762132A781E70918A01DB873DA3E8666FCD73B8F1")),
              "v2.87.5 scroll-and-sprite-disabled proxy classification");
        check(!strcmp(medieval_known_d3d9_mode(
                  "7249A0118DAE0DAB81E2E72538F75555E09B1B72EFA6F2AFFF4E6E56812E97A8"), "r187"),
              "R187 scroll-and-sprite-enabled proxy classification");
        check(!strcmp(medieval_known_d3d9_mode(
                  "9E19B39293D61D1B4A513F1EB1EDC958A5153123741F37D28B126337CD7C59A4"), "r187"),
              "R187 scroll-disabled proxy classification");
        check(!strcmp(medieval_known_d3d9_mode(
                  "FE750F1D73D8FD4D9BA6BFB17B3B9F22ABB817DD1610C17EF2860DA7BF8BCE08"), "r187"),
              "R187 sprite-disabled proxy classification");
        check(!strcmp(medieval_known_d3d9_mode(
                  "064C234EB46ABDC690F42C5AFE0BFBC61F2D388DE63F9F28D23A27E064E0D6A7"), "r187"),
              "R187 scroll-and-sprite-disabled proxy classification");
        check(!strcmp(medieval_known_d3d9_mode(
                  "BFCE156546CF8624BD48170D56DA7AF8760E3BCFDB7944DE6888959BA87E91EA"), "r188"),
              "R188 scroll-and-sprite-enabled proxy classification");
        check(!strcmp(medieval_known_d3d9_mode(
                  "037FDF75724D5698A0C2A41DE66508C8288B470E464D5FF721ABA77CDAFBC7BC"), "r188"),
              "R188 scroll-disabled proxy classification");
        check(!strcmp(medieval_known_d3d9_mode(
                  "A57B63E4402124304B02A45305739D2606AAE7585C7395ED7F8FE77E209F78F0"), "r188"),
              "R188 sprite-disabled proxy classification");
        check(!strcmp(medieval_known_d3d9_mode(
                  "850861A4C92211099656ED76B06B8C443CEF162FEDD23AB6DE70DD7181704EDB"), "r188"),
              "R188 scroll-and-sprite-disabled proxy classification");
        check(!strcmp(medieval_known_d3d9_mode(
                  "D9C4A7D44A8DA738A25B85F4D485AE6A3E6BE2CF10D455734A2216E320F36DFC"), "r189"),
              "R189 scroll-and-sprite-enabled proxy classification");
        check(!strcmp(medieval_known_d3d9_mode(
                  "11169906D379219A80B3D3076A679656951B0E2A91FCD29D2AF53DD4DDA6814B"), "r189"),
              "R189 scroll-disabled proxy classification");
        check(!strcmp(medieval_known_d3d9_mode(
                  "30A915109049D7083EEA6E066A92AE327BC1A0C50186DB7F476393A3D26570E9"), "r189"),
              "R189 sprite-disabled proxy classification");
        check(!strcmp(medieval_known_d3d9_mode(
                  "09333B64AB577BD0DBFAFC5ACC26A8E19AFA82556FED3C414D3433B22315A243"), "r189"),
              "R189 scroll-and-sprite-disabled proxy classification");
        check(medieval_old_patch(medieval_known_d3d9_mode(
                  "09333B64AB577BD0DBFAFC5ACC26A8E19AFA82556FED3C414D3433B22315A243")),
              "R189 proxy cannot become a clean original baseline");
        check(!strcmp(medieval_known_d3d9_mode(
                  "A9CB1122929A57447719875EEF697719616003BF6B2A4E57B633B6DBF006F21E"), "r191"),
              "R191 scroll-and-sprite-enabled proxy classification");
        check(!strcmp(medieval_known_d3d9_mode(
                  "8D035A927079E8555672258C614C18876F669861A9A03859E7394A54DF41D0E9"), "r191"),
              "R191 scroll-disabled proxy classification");
        check(!strcmp(medieval_known_d3d9_mode(
                  "74813C992BDA3C877FB929168B2E65DFAA87C12EC1C7CAFD81A3343D93666074"), "r191"),
              "R191 sprite-disabled proxy classification");
        check(!strcmp(medieval_known_d3d9_mode(
                  "F8883FDECB59BD0A57B0C1B6D446A3A096F9ACF89097B784A1189F51210CE551"), "r191"),
              "R191 scroll-and-sprite-disabled proxy classification");
        check(medieval_old_patch(medieval_known_d3d9_mode(
                  "F8883FDECB59BD0A57B0C1B6D446A3A096F9ACF89097B784A1189F51210CE551")),
              "R191 proxy cannot become a clean original baseline");
        check(!strcmp(medieval_known_d3d9_mode(
                  "F5F89A35D8504CC2157A5158AFBE5E85ACFCD98A992F6538C38BDE40D0CE60FE"), "r194"),
              "R194 scroll-and-sprite-enabled proxy classification");
        check(!strcmp(medieval_known_d3d9_mode(
                  "8E02E01E38E649DD2B3A9F14E59C6D76958F08884DD43099A703BBC0A74DB8A5"), "r194"),
              "R194 scroll-disabled proxy classification");
        check(!strcmp(medieval_known_d3d9_mode(
                  "C10D1AC084C7469BBF18B92C3B7A96274971A39505524D0E30DB86CAAB616EFA"), "r194"),
              "R194 sprite-disabled proxy classification");
        check(!strcmp(medieval_known_d3d9_mode(
                  "2E0680889E855FB2E5931DC7D0971B875196E8E05231E926BF0DDA42C8FAF7FE"), "r194"),
              "R194 scroll-and-sprite-disabled proxy classification");
        check(medieval_old_patch(medieval_known_d3d9_mode(
                  "2E0680889E855FB2E5931DC7D0971B875196E8E05231E926BF0DDA42C8FAF7FE")),
              "R194 proxy cannot become a clean original baseline");
        check(!strcmp(medieval_known_d3d9_mode(
                  "BC7A0D30EF28E01715ABC05F1C298D884767760CA193B4171DF2A14FB2D4C848"), "r195"),
              "R195 scroll-and-sprite-enabled proxy classification");
        check(!strcmp(medieval_known_d3d9_mode(
                  "DAC23D50C2A024084A354527D882BE0E04BF2BDBBDA66E9CC81017D31B3C963A"), "r195"),
              "R195 scroll-disabled proxy classification");
        check(!strcmp(medieval_known_d3d9_mode(
                  "397AB7FC769D8DBA919DE2E62A7F5E0A3A32870B5733C3DCD5D43BF472AC6232"), "r195"),
              "R195 sprite-disabled proxy classification");
        check(!strcmp(medieval_known_d3d9_mode(
                  "B620EFA4334DA6D8317DD7EAEC22805F04C16A01BC947373271B7E89635EC0A9"), "r195"),
              "R195 scroll-and-sprite-disabled proxy classification");
        check(medieval_old_patch(medieval_known_d3d9_mode(
                  "B620EFA4334DA6D8317DD7EAEC22805F04C16A01BC947373271B7E89635EC0A9")),
              "R195 proxy cannot become a clean original baseline");
        check(!strcmp(medieval_known_d3d9_mode(MEDIEVAL_SPRITE_DISABLED_PROXY_HASH), "r200"),
              "R200 proxy classification");
        check(!strcmp(medieval_known_d3d9_mode(MEDIEVAL_R199_SPRITE_DISABLED_PROXY_HASH), "r199"),
              "R199 proxy classification");
        check(!strcmp(medieval_known_d3d9_mode(
                  "37F8C4CCAB491F863CC91639637876696F51C243E4E26DE0649B8B45099CBD6C"), "r198"),
              "R198 proxy remains identifiable for upgrade");
        check(!strcmp(medieval_known_d3d9_mode(
                  "B0394B8A79A178C51F8F8393B4826FB959DAE98413F6476E367C5DB8F4202AF7"), "r197"),
              "R197 proxy remains identifiable for upgrade");
        check(medieval_old_patch(medieval_known_d3d9_mode(MEDIEVAL_TERRAIN_FAST_PROXY_HASH)),
              "R200 Terrain and Fast proxy cannot become a clean original baseline");
        check(!strcmp(medieval_known_d3d9_mode(MEDIEVAL_R202_TERRAIN_ICON_HASH), "r202"),
              "R202 proxy classification");
        check(medieval_old_patch(medieval_known_d3d9_mode(MEDIEVAL_R201_TERRAIN_ICON_HASH)),
              "Released R201 proxy cannot become a clean original baseline");
        check(medieval_old_patch(medieval_known_d3d9_mode(MEDIEVAL_R202_TERRAIN_ICON_HASH)),
              "R202 proxy cannot become a clean original baseline");
        check(!strcmp(medieval_known_d3d9_mode(MEDIEVAL_R292_TERRAIN_ICON_HASH),
                      "r292-dust-alpha"), "previous Credits-off proxy classification");
        check(medieval_old_patch(medieval_known_d3d9_mode(MEDIEVAL_R292_TERRAIN_ICON_HASH)),
              "previous Credits-off proxy remains an upgrade source");
        check(!strcmp(medieval_known_d3d9_mode(mtw_runtime_proxy_variants[0].sha256),
                      "r299-dust-renderer"), "current Credits-off proxy classification");
        check(!medieval_old_patch(medieval_known_d3d9_mode(mtw_runtime_proxy_variants[0].sha256)),
              "current Credits-off proxy is not historical");
        {
            size_t i;
            for (i = 0; i < sizeof(mtw_r293_feature_proxy_variants) / sizeof(mtw_r293_feature_proxy_variants[0]); ++i) {
                const MtwR293FeatureProxyVariant *v = &mtw_r293_feature_proxy_variants[i];
                const char *mode = medieval_known_d3d9_mode(v->sha256);
                check(!strcmp(mode, "r293-feature-old") && medieval_old_patch(mode),
                      "released R293 independent proxy remains an upgrade source");
                current.exists = 1;
                current.length = (int64_t)v->file_length;
                strcpy(current.sha256, v->sha256);
                decision = medieval_baseline_decision("D3D9.dll", &current, mode, "");
                check(!decision.preserve_current && decision.archive_current &&
                      !strcmp(decision.baseline_kind, "older-patch-archived"),
                      "released R293 independent proxy cannot become a clean baseline after receipt loss");
                check(mtw_r293_feature_proxy_for_options(0u, v->fast, v->icon, v->zoom, v->credits) == v &&
                      !mtw_r293_feature_proxy_for_options(1u, v->fast, v->icon, v->zoom, v->credits),
                      "R293 history preserves exact independent option flags");
            }
            for (i = 0; i < sizeof(mtw_r293_terrain_proxy_variants) / sizeof(mtw_r293_terrain_proxy_variants[0]); ++i) {
                const MtwR293TerrainProxyVariant *v = &mtw_r293_terrain_proxy_variants[i];
                const char *mode = medieval_known_d3d9_mode(v->sha256);
                check(!strcmp(mode, "r293-terrain-old") && medieval_old_patch(mode),
                      "released R293 Terrain proxy remains an upgrade source");
                current.exists = 1;
                current.length = (int64_t)v->file_length;
                strcpy(current.sha256, v->sha256);
                decision = medieval_baseline_decision("D3D9.dll", &current, mode, "");
                check(!decision.preserve_current && decision.archive_current &&
                      !strcmp(decision.baseline_kind, "older-patch-archived"),
                      "released R293 Terrain proxy archives exact bytes after receipt loss");
                check(mtw_r293_terrain_proxy_for_options(1u, v->fast, v->icon, v->zoom, v->credits) == v &&
                      !mtw_r293_terrain_proxy_for_options(0u, v->fast, v->icon, v->zoom, v->credits),
                      "R293 history preserves exact Terrain option flags");
            }
            for (i = 0; i < sizeof(mtw_r294_terrain_proxy_variants) / sizeof(mtw_r294_terrain_proxy_variants[0]); ++i) {
                const MtwR294TerrainProxyVariant *v = &mtw_r294_terrain_proxy_variants[i];
                const char *mode = medieval_known_d3d9_mode(v->sha256);
                check(!strcmp(mode, "r294-terrain-old") && medieval_old_patch(mode),
                      "previous R294 Terrain proxy remains an upgrade source");
                current.exists = 1;
                current.length = (int64_t)v->file_length;
                strcpy(current.sha256, v->sha256);
                decision = medieval_baseline_decision("D3D9.dll", &current, mode, "");
                check(!decision.preserve_current && decision.archive_current &&
                      !strcmp(decision.baseline_kind, "older-patch-archived"),
                      "previous R294 Terrain proxy archives exact bytes after receipt loss");
                check(mtw_r294_terrain_proxy_for_options(1u, v->fast, v->icon, v->zoom, v->credits) == v &&
                      !mtw_r294_terrain_proxy_for_options(0u, v->fast, v->icon, v->zoom, v->credits),
                      "R294 history preserves exact Terrain option flags");
            }
            for (i = 0; i < sizeof(mtw_r295_terrain_proxy_variants) / sizeof(mtw_r295_terrain_proxy_variants[0]); ++i) {
                const MtwR295TerrainProxyVariant *v = &mtw_r295_terrain_proxy_variants[i];
                const char *mode = medieval_known_d3d9_mode(v->sha256);
                check(!strcmp(mode, "r295-terrain-old") && medieval_old_patch(mode),
                      "previous R295 Terrain proxy remains an upgrade source");
                current.exists = 1;
                current.length = (int64_t)v->file_length;
                strcpy(current.sha256, v->sha256);
                decision = medieval_baseline_decision("D3D9.dll", &current, mode, "");
                check(!decision.preserve_current && decision.archive_current &&
                      !strcmp(decision.baseline_kind, "older-patch-archived"),
                      "previous R295 Terrain proxy archives exact bytes after receipt loss");
                check(mtw_r295_terrain_proxy_for_options(1u, v->fast, v->icon, v->zoom, v->credits) == v &&
                      !mtw_r295_terrain_proxy_for_options(0u, v->fast, v->icon, v->zoom, v->credits),
                      "R295 history preserves exact Terrain option flags");
            }
            for (i = 0; i < sizeof(mtw_r296_terrain_proxy_variants) / sizeof(mtw_r296_terrain_proxy_variants[0]); ++i) {
                const MtwR296TerrainProxyVariant *v = &mtw_r296_terrain_proxy_variants[i];
                const char *mode = medieval_known_d3d9_mode(v->sha256);
                check(!strcmp(mode, "r296-terrain-old") && medieval_old_patch(mode),
                      "previous R296 Terrain proxy remains an upgrade source");
                current.exists = 1;
                current.length = (int64_t)v->file_length;
                strcpy(current.sha256, v->sha256);
                decision = medieval_baseline_decision("D3D9.dll", &current, mode, "");
                check(!decision.preserve_current && decision.archive_current &&
                      !strcmp(decision.baseline_kind, "older-patch-archived"),
                      "previous R296 Terrain proxy archives exact bytes after receipt loss");
                check(mtw_r296_terrain_proxy_for_options(1u, v->fast, v->icon, v->zoom, v->credits) == v &&
                      !mtw_r296_terrain_proxy_for_options(0u, v->fast, v->icon, v->zoom, v->credits),
                      "R296 history preserves exact Terrain option flags");
            }
            for (i = 0; i < sizeof(mtw_r297_terrain_proxy_variants) / sizeof(mtw_r297_terrain_proxy_variants[0]); ++i) {
                const MtwR297TerrainProxyVariant *v = &mtw_r297_terrain_proxy_variants[i];
                const char *mode = medieval_known_d3d9_mode(v->sha256);
                check(!strcmp(mode, "r297-terrain-old") && medieval_old_patch(mode),
                      "previous R297 Terrain proxy remains an upgrade source");
                current.exists = 1;
                current.length = (int64_t)v->file_length;
                strcpy(current.sha256, v->sha256);
                decision = medieval_baseline_decision("D3D9.dll", &current, mode, "");
                check(!decision.preserve_current && decision.archive_current &&
                      !strcmp(decision.baseline_kind, "older-patch-archived"),
                      "previous R297 Terrain proxy archives exact bytes after receipt loss");
                check(mtw_r297_terrain_proxy_for_options(1u, v->fast, v->icon, v->zoom, v->credits) == v &&
                      !mtw_r297_terrain_proxy_for_options(0u, v->fast, v->icon, v->zoom, v->credits),
                      "R297 history preserves exact Terrain option flags");
            }
            for (i = 0; i < sizeof(mtw_r298_terrain_proxy_variants) / sizeof(mtw_r298_terrain_proxy_variants[0]); ++i) {
                const MtwR298TerrainProxyVariant *v = &mtw_r298_terrain_proxy_variants[i];
                const char *mode = medieval_known_d3d9_mode(v->sha256);
                check(!strcmp(mode, "r298-terrain-old") && medieval_old_patch(mode),
                      "previous R298 Terrain proxy remains an upgrade source");
                current.exists = 1;
                current.length = (int64_t)v->file_length;
                strcpy(current.sha256, v->sha256);
                decision = medieval_baseline_decision("D3D9.dll", &current, mode, "");
                check(!decision.preserve_current && decision.archive_current &&
                      !strcmp(decision.baseline_kind, "older-patch-archived"),
                      "previous R298 Terrain proxy archives exact bytes after receipt loss");
                check(mtw_r298_terrain_proxy_for_options(1u, v->fast, v->icon, v->zoom, v->credits) == v &&
                      !mtw_r298_terrain_proxy_for_options(0u, v->fast, v->icon, v->zoom, v->credits),
                      "R298 history preserves exact Terrain option flags");
            }
            for (i = 0; i < sizeof(mtw_runtime_proxy_variants) / sizeof(mtw_runtime_proxy_variants[0]); ++i)
                check(!medieval_old_patch(medieval_known_d3d9_mode(mtw_runtime_proxy_variants[i].sha256)),
                      "current Credits-off payload cannot be mistaken for R293 history");
            for (i = 0; i < sizeof(mtw_credits_proxy_variants) / sizeof(mtw_credits_proxy_variants[0]); ++i)
                check(!medieval_old_patch(medieval_known_d3d9_mode(mtw_credits_proxy_variants[i].sha256)),
                      "current Credits-on payload cannot be mistaken for R293 history");
        }
        check(!strcmp(medieval_known_d3d9_mode(MEDIEVAL_R291_TERRAIN_ICON_HASH),
                      "r291-deployment-stage-sync"), "previous Credits-off proxy classification");
        check(medieval_old_patch(medieval_known_d3d9_mode(MEDIEVAL_R291_TERRAIN_ICON_HASH)),
              "previous Credits-off proxy remains an upgrade source");
        check(!strcmp(medieval_known_d3d9_mode(MEDIEVAL_R290_TERRAIN_ICON_ZOOM_HASH),
                      "r290-zoom-tooltip"), "previous Credits-off terrain remains identifiable");
        check(medieval_known_old_runtime("D3D9.dll", MEDIEVAL_R290_TERRAIN_ICON_ZOOM_HASH, ""),
              "R290 Credits-off proxy is recognized as an older patch");
        check(!strcmp(medieval_known_d3d9_mode(MEDIEVAL_R288_ICON_ONLY_HASH),
                      "r288-key-customisation"), "R288 Credits-off proxy remains identifiable");
        check(medieval_known_old_runtime("D3D9.dll", MEDIEVAL_R288_ICON_ONLY_HASH, ""),
              "R288 Credits-off proxy is recognized as an older patch");
        check(!strcmp(medieval_known_d3d9_mode(
                          "AADC364E2C602B82586ED6328E6CA4DA40167E1F031F74941F462BEE68C046F2"),
                      "r237-key-customisation"), "previous key proxy remains identifiable");
        check(medieval_old_patch("r237-key-customisation"),
              "previous key proxy cannot become a clean original baseline");
        check(!strcmp(medieval_known_d3d9_mode(mtw_credits_proxy_variants[0].sha256),
                      "r299-dust-renderer-credits"), "current Credits-on proxy classification");
        check(!strcmp(medieval_known_d3d9_mode(mtw_r292_credits_proxy_variants[0].sha256),
                      "r292-credits-old"), "previous Credits-on proxy classification");
        check(medieval_old_patch("r292-credits-old"),
              "previous Credits-on proxy remains an upgrade source");
        check(!strcmp(medieval_known_d3d9_mode(mtw_r291_credits_proxy_variants[0].sha256),
                      "r291-credits-old"), "previous Credits-on proxy classification");
        check(medieval_old_patch("r291-credits-old"),
              "previous Credits-on proxy remains an upgrade source");
        check(!strcmp(medieval_known_d3d9_mode(mtw_r290_credits_proxy_variants[0].sha256),
                      "r290-credits-old"), "previous Credits-on proxy classification");
        check(medieval_old_patch("r290-credits-old"),
              "previous Credits-on proxy cannot become a clean original baseline");
        check(!strcmp(medieval_known_d3d9_mode(MEDIEVAL_R289_ZOOM_ONLY_HASH),
                      "r289-persistent-zoom"), "previous zoom proxy classification");
        check(medieval_old_patch(medieval_known_d3d9_mode(MEDIEVAL_R289_ZOOM_ONLY_HASH)),
              "previous zoom proxy cannot become a clean original baseline");
        check(!strcmp(medieval_known_d3d9_mode(mtw_r289_credits_proxy_variants[8].sha256),
                      "r289-credits-old"), "previous Credits-on proxy classification");
        check(!strcmp(medieval_known_d3d9_mode(mtw_previous_credits_proxy_variants[0].sha256),
                      "r287-credits"), "previous Credits-on proxy classification");
        check(!*medieval_known_d3d9_mode("unknown"), "unknown wrapper refused");
        current.exists = 1;
        current.length = 42;
        memset(current.sha256, 'A', 64);
        strcpy(current.identity, "00000000:0000000000000001");
        decision = medieval_baseline_decision("D3D9.dll", &current, "r185", current.sha256);
        check(!decision.preserve_current && decision.archive_current,
              "older patched runtime cannot become clean original");
        strcpy(current.sha256, MEDIEVAL_R290_TERRAIN_ICON_ZOOM_HASH);
        decision = medieval_baseline_decision("D3D9.dll", &current,
                                             medieval_known_d3d9_mode(current.sha256), "");
        check(!decision.preserve_current && decision.archive_current &&
              !strcmp(decision.baseline_kind, "older-patch-archived"),
              "R290 proxy with lost receipt is archived rather than restored");
        strcpy(current.sha256, MEDIEVAL_R288_ICON_ONLY_HASH);
        decision = medieval_baseline_decision("D3D9.dll", &current,
                                             medieval_known_d3d9_mode(current.sha256), "");
        check(!decision.preserve_current && decision.archive_current &&
              !strcmp(decision.baseline_kind, "older-patch-archived"),
              "R288 proxy with lost receipt is archived rather than restored");
        strcpy(current.sha256, MEDIEVAL_R201_TERRAIN_ICON_HASH);
        decision = medieval_baseline_decision("D3D9.dll", &current,
                                             medieval_known_d3d9_mode(current.sha256),
                                             MEDIEVAL_R202_TERRAIN_ICON_HASH);
        check(!decision.preserve_current && decision.archive_current &&
              !strcmp(decision.baseline_kind, "older-patch-archived"),
              "released R201 proxy with lost receipt is archived rather than restored");
        strcpy(current.sha256, MEDIEVAL_R202_TERRAIN_ICON_HASH);
        decision = medieval_baseline_decision("D3D9.dll", &current,
                                             medieval_known_d3d9_mode(current.sha256),
                                             MEDIEVAL_R202_TERRAIN_ICON_HASH);
        check(!decision.preserve_current && decision.archive_current &&
              !strcmp(decision.baseline_kind, "older-patch-archived"),
              "current R202 proxy with lost receipt is archived rather than restored");
        memset(current.sha256, 'A', 64);
        decision = medieval_baseline_decision("dgVoodoo.conf", &current, "r185", "BBBB");
        check(decision.preserve_current && decision.archive_current,
              "personal configuration preserved and archived");
        decision = medieval_baseline_decision("dgVoodoo.conf", &current, "clean", current.sha256);
        check(decision.preserve_current && !decision.archive_current, "clean preinstall file retained");
        wire = medieval_record_json(&doc, &current, &error);
        doc.root = wire;
        check(wire && wire->count == 3 && !json_get(wire, "identity"),
              "transient file identity excluded from v2");
        json_document_close(&doc);
        printf("RESULT passed=%d failed=%d\n", passed, failed);
        return failed ? 1 : 0;
    }
    if (argc == 4 && !wcscmp(argv[1], L"--case-alias")) {
        PatchGuard guard = {0};
        MedievalIdentity identity = {0};
        char *alias = NULL;
        size_t size;
        ok = patch_guard_open(&guard, argv[2], &error) && medieval_identity_open(&identity, &guard, &error) &&
             patch_wide_to_utf8(&identity.context, argv[3], wcslen(argv[3]), &alias, &size, &error);
        if (ok) {
            int same = medieval_pinned_case_alias(&identity, alias);
            guard.identity[0] ^= 1;
            printf("%d %d\n", same, medieval_pinned_case_alias(&identity, alias));
        }
        medieval_identity_close(&identity);
        patch_guard_close(&guard);
        return ok ? 0 : 2;
    }
    if (argc >= 3 && (!wcscmp(argv[1], L"--identity") || !wcscmp(argv[1], L"--receipt") ||
                      !wcscmp(argv[1], L"--journal") || !wcscmp(argv[1], L"--draft") ||
                      !wcscmp(argv[1], L"--installed-registry") || !wcscmp(argv[1], L"--archive"))) {
        PatchGuard guard = {0};
        MedievalIdentity identity = {0};
        MedievalReceipt receipt = {0};
        MedievalJournal journal = {0};
        ok = patch_guard_open(&guard, argv[2], &error) && medieval_identity_open(&identity, &guard, &error);
        if (ok && !wcscmp(argv[1], L"--identity")) {
            doc.root = json_new(&doc, JSON_OBJECT, &error);
            ok = json_set(&doc, doc.root, "target",
                          json_string(&doc, identity.target, identity.target_length, &error), &error) &&
                 json_set(&doc, doc.root, "directory_identity", json_text(&doc, guard.identity, &error),
                          &error) &&
                 json_set(&doc, doc.root, "owner_sid", json_text(&doc, identity.owner_sid, &error), &error) &&
                 json_set(&doc, doc.root, "registration_key",
                          json_text(&doc, identity.registration_key, &error), &error);
        } else if (ok) {
            ok = argc >= 4 && read_input(argv[3], &input, &n) && json_parse(input, n, &doc, &error);
            if (ok && (!wcscmp(argv[1], L"--receipt") || !wcscmp(argv[1], L"--draft") ||
                       !wcscmp(argv[1], L"--installed-registry"))) {
                ok = medieval_receipt_validate(&doc, doc.root, &identity, 1, &receipt, &error);
                if (ok && argc == 5 && !wcscmp(argv[4], L"originals"))
                    ok = medieval_receipt_verify_originals(&identity, &receipt, &error);
                if (ok && !wcscmp(argv[1], L"--draft")) {
                    JsonValue *draft = NULL;
                    ok = medieval_receipt_draft(
                        &doc, &identity, &receipt, "clean", receipt.uninstaller_sha256, "1.0.0",
                        "01234567-89ab-cdef-0123-456789abcdef", "2026-10-02T01:00:00Z",
                        json_get(receipt.json, "locked_settings"), NULL, &draft, &error);
                    if (ok) {
                        doc.root = draft;
                        ok = json_seal(&doc, draft, &error);
                    }
                } else if (ok && !wcscmp(argv[1], L"--installed-registry")) {
                    JsonValue *values = json_new(&doc, JSON_ARRAY, &error), *before = NULL, *installed = NULL;
                    PatchRegistrySnapshot snapshot;
                    ok = patch_registry_object(&doc, 0, 0, values, &before, &error) &&
                         patch_registry_validate(&identity.registry, before, &snapshot, &error) &&
                         medieval_registry_installed(&doc, &identity, &receipt, &snapshot, "GOG", &installed,
                                                     &error);
                    if (ok)
                        doc.root = installed;
                }
            } else if (ok && !wcscmp(argv[1], L"--archive")) {
                MedievalArchive archive = {0};
                ok = medieval_archive_validate(&doc, doc.root, &identity, &archive, &error);
            } else if (ok) {
                if (argc == 5 && !wcscmp(argv[4], L"native32-schema"))
                    identity.registry.os64 = 0;
                ok = medieval_journal_validate(&doc, doc.root, &identity, &journal, &error);
                if (ok && argc == 5 && wcscmp(argv[4], L"native32-schema"))
                    ok = medieval_journal_verify_copies(&identity, &journal, argv[4], &error);
            }
        }
        if (ok)
            ok = json_write_canonical(&doc, &out, &length, &error);
        if (ok)
            fwrite(out, 1, length, stdout);
        else
            printf("ERROR %s\n", error.code ? error.code : "unknown");
        free(input);
        json_document_close(&doc);
        medieval_identity_close(&identity);
        patch_guard_close(&guard);
        return ok ? 0 : 2;
    }
    if (argc == 5 && !wcscmp(argv[1], L"--legacy-enumerate")) {
        PatchGuard guard = {0};
        MedievalIdentity identity = {0};
        JsonValue *found = NULL;
        if (!isolated_registry_begin(argv[2]))
            return 93;
        ok = patch_guard_open(&guard, argv[3], &error) && medieval_identity_open(&identity, &guard, &error);
        if (!wcscmp(argv[4], L"native32"))
            identity.registry.os64 = 0;
        if (ok)
            ok = medieval_legacy_registrations(&doc, &identity, &found, &error);
        if (ok) {
            doc.root = found;
            ok = json_write_canonical(&doc, &out, &length, &error);
        }
        if (ok)
            fwrite(out, 1, length, stdout);
        else
            printf("ERROR %s\n", error.code ? error.code : "unknown");
        json_document_close(&doc);
        medieval_identity_close(&identity);
        patch_guard_close(&guard);
        isolated_registry_close();
        return ok ? 0 : 2;
    }
    if (argc == 4 && !wcscmp(argv[1], L"--oom-registry")) {
        PatchRegistry registry = {0};
        JsonDocument desired = {0};
        DWORD before = 0, after = 0;
        size_t failure, total = 0;
        if (!isolated_registry_begin(argv[2]) || !read_input(argv[3], &input, &n) ||
            !json_parse(input, n, &desired, &error))
            return 93;
        if (!patch_registry_init(&registry, &error))
            return 94;
        GetProcessHandleCount(GetCurrentProcess(), &before);
        for (failure = 0; failure < 2500; ++failure) {
            AllocatorTest allocator = {0};
            allocator.fail_at = failure;
            memset(&error, 0, sizeof(error));
            registry.allocator.user = &allocator;
            registry.allocator.allocate = test_allocate;
            registry.allocator.deallocate = test_deallocate;
            ok = patch_registry_set(&registry, "LocalMachine", "Registry32", "Task3", desired.root, &error);
            total = allocator.calls;
            if (failure && failure <= total &&
                (ok || !error.code || strcmp(error.code, "allocation_failed"))) {
                printf("FAIL registry allocation %u code %s\n", (unsigned)failure,
                       error.code ? error.code : "none");
                ++failed;
            }
            if (allocator.live) {
                printf("FAIL leaked registry allocation %u\n", (unsigned)failure);
                ++failed;
            }
            if (!failure && !ok) {
                printf("FAIL baseline registry %s\n", error.code ? error.code : "none");
                ++failed;
                break;
            }
            if (failure > total)
                break;
        }
        GetProcessHandleCount(GetCurrentProcess(), &after);
        check(before == after, "registry OOM handle cleanup");
        check(failure > total && total > 50, "all registry allocation boundaries exercised");
        printf("OOM attempts=%u RESULT passed=%d failed=%d\n", (unsigned)failure, passed, failed);
        free(input);
        json_document_close(&desired);
        isolated_registry_close();
        return failed ? 1 : 0;
    }
    if (argc >= 5 && !wcsncmp(argv[1], L"--live-", 7)) {
        PatchRegistry registry = {0};
        PatchContext context = {0};
        char *view = NULL;
        size_t vn;
        JsonValue *snapshot = NULL;
        if (!isolated_registry_begin(argv[2]))
            return 93;
        ok = patch_registry_init(&registry, &error) &&
             patch_wide_to_utf8(&context, argv[3], wcslen(argv[3]), &view, &vn, &error);
        if (!wcscmp(argv[4], L"native32")) {
            registry.os64 = 0;
            registry.delete_ex = NULL;
        } else if (!wcscmp(argv[4], L"no-delete-ex"))
            registry.delete_ex = NULL;
        if (ok && !wcscmp(argv[1], L"--live-set")) {
            ok = argc == 6 && read_input(argv[5], &input, &n) && json_parse(input, n, &doc, &error);
            if (ok)
                ok = patch_registry_set(&registry, "LocalMachine", view, "Task3", doc.root, &error);
        } else if (ok) {
            ok = patch_registry_snapshot(&registry, &doc, "LocalMachine", view, "Task3", &snapshot, &error);
            doc.root = snapshot;
            if (ok)
                ok = json_write_canonical(&doc, &out, &length, &error);
            if (ok)
                fwrite(out, 1, length, stdout);
        }
        if (!ok)
            printf("ERROR %s\n", error.code ? error.code : "unknown");
        free(input);
        json_document_close(&doc);
        patch_context_close(&context);
        isolated_registry_close();
        return ok ? 0 : 2;
    }
    if (argc == 3 && !wcscmp(argv[1], L"--key")) {
        PatchContext context = {0};
        char key[57], mutex[64];
        wchar_t *normalized = NULL;
        ok = patch_path_normalize(&context, argv[2], &normalized, &error) &&
             patch_registry_identity(&context, normalized, key, mutex, &error);
        if (ok)
            printf("%s\n%s\n", key, mutex);
        else
            printf("ERROR %s\n", error.code ? error.code : "unknown");
        patch_context_close(&context);
        return ok ? 0 : 2;
    }
    if (argc != 3 || !read_input(argv[2], &input, &n))
        return 90;
    ok = json_parse(input, n, &doc, &error);
    if (ok && !wcscmp(argv[1], L"--registry-compare")) {
        PatchRegistry registry = {0};
        PatchRegistrySnapshot a = {0}, b = {0};
        int strict = 0, expected = 0;
        ok = patch_registry_init(&registry, &error) &&
             patch_registry_validate(&registry, json_get(doc.root, "a"), &a, &error) &&
             patch_registry_validate(&registry, json_get(doc.root, "b"), &b, &error) &&
             patch_registry_equal(&registry, &a, &b, &strict, &error) &&
             patch_registry_expected_equal(&registry, &a, &b, &expected, &error) &&
             json_set(&doc, doc.root, "strict", json_bool(&doc, strict, &error), &error) &&
             json_set(&doc, doc.root, "expected", json_bool(&doc, expected, &error), &error);
    }
    if (ok && !wcscmp(argv[1], L"--registry")) {
        PatchRegistry registry = {0};
        PatchRegistrySnapshot snapshot = {0};
        ok = patch_registry_init(&registry, &error) &&
             patch_registry_validate(&registry, doc.root, &snapshot, &error);
    }
    if (ok && !wcscmp(argv[1], L"--seal"))
        ok = json_seal(&doc, doc.root, &error);
    if (ok)
        ok = json_write_canonical(&doc, &out, &length, &error);
    if (ok)
        fwrite(out, 1, length, stdout);
    else
        printf("ERROR %s\n", error.code ? error.code : "unknown");
    free(input);
    json_document_close(&doc);
    return ok ? 0 : 2;
}
