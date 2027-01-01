/* Native Medieval lifecycle entry point. Copyright Louie Woolger.
   GPL-3.0; see LICENSE. The production package switches to this in Task 5. */
#include "lifecycle.h"
#include "player_feedback.h"

static int medieval_version_valid(const char *s) {
    unsigned part;
    if (!s) return 0;
    for (part = 0; part < 3; ++part) {
        if (*s < '0' || *s > '9') return 0;
        while (*s >= '0' && *s <= '9') ++s;
        if (part < 2 && *s++ != '.') return 0;
    }
    if (!*s) return 1;
    if (*s != '.' && *s != '-') return 0;
    ++s;
    if (!*s) return 0;
    for (; *s; ++s)
        if (!(*s >= '0' && *s <= '9') && !(*s >= 'a' && *s <= 'z') &&
            !(*s >= 'A' && *s <= 'Z') && *s != '.' && *s != '-') return 0;
    return 1;
}
static int medieval_field(const wchar_t *s, int request) {
    static const wchar_t *const command[] = {L"--operation", L"--target", L"--payload", L"--version",
        L"--installer", L"--uninstaller", L"--log", L"--request", L"--test-fault", L"--output", L"--require-owner",
        L"--terrain-fix", L"--scroll-fix", L"--sprite-fix", L"--fast-moves-fix", L"--tutorial-fix", L"--battle-icon-fix", L"--parchment-fix", L"--name-fix", L"--economy-fix", L"--zoom-fix", L"--credits-fix", L"--key-fix"};
    static const wchar_t *const aliases[] = {L"-Operation", L"-Target", L"-PayloadDirectory", L"-InstallerVersion",
        L"-InstallerPath", L"-UninstallerSource", L"-LogPath", L"-RequestPath", L"-TestFault", L"-OutputMode", L"-RequireOwner",
        L"-TerrainFix", L"-ScrollFix", L"-SpriteFix", L"-FastMovesFix", L"-TutorialFix", L"-BattleIconFix", L"-ParchmentFix", L"-NameFix", L"-EconomyFix", L"-ZoomFix", L"-CreditsFix", L"-KeyFix"};
    static const wchar_t *const fields[] = {L"operation", L"target", L"payload", L"version", L"installer", L"uninstaller", L"log",
        L"require_owner", L"terrain_fix", L"scroll_fix", L"sprite_fix", L"fast_moves_fix", L"tutorial_fix", L"battle_icon_fix", L"parchment_fix", L"name_fix", L"economy_fix", L"zoom_fix", L"credits_fix", L"key_fix"};
    size_t i;
    for (i = 0; i < (request ? 20U : 23U); ++i)
        if (request ? !wcscmp(s, fields[i]) : (!wcscmp(s, command[i]) || !wcscmp(s, aliases[i])))
            return request && i >= 7 ? (int)i + 3 : (int)i;
    return -1;
}
static int medieval_option_set(PatchContext *c, MedievalOptions *o, int field, const wchar_t *value, PatchError *e) {
    char *text;
    size_t length = wcslen(value), bytes;
    /* Validate even values consumed later as UTF-16 paths. */
    if (!patch_wide_to_utf8(c, value, length, &text, &bytes, e)) return 0;
    switch (field) {
    case 0: o->operation = text; break;
    case 1: o->target = value; break;
    case 2: o->payload = value; break;
    case 3: o->version = text; break;
    case 4: o->installer = value; break;
    case 5: o->uninstaller = value; break;
    case 6: o->log = value; break;
    case 7: o->request = value; break;
    case 8: o->fault = text; break;
    case 9: o->output = text; break;
    case 10: o->require_owner = text; break;
    case 11: if (strcmp(text, "0") && strcmp(text, "1")) return 0; o->terrain_fix = text[0] - '0'; o->selection_provided = 1; break;
    case 12: if (strcmp(text, "0") && strcmp(text, "1")) return 0; o->scroll_fix = text[0] - '0'; o->selection_provided = 1; break;
    case 13: if (strcmp(text, "0") && strcmp(text, "1")) return 0; o->sprite_fix = text[0] - '0'; o->selection_provided = 1; break;
    case 14: if (strcmp(text, "0") && strcmp(text, "1")) return 0; o->fast_moves_fix = text[0] - '0'; o->selection_provided = 1; break;
    case 15: if (strcmp(text, "0") && strcmp(text, "1")) return 0; o->tutorial_fix = text[0] - '0'; o->selection_provided = 1; break;
    case 16: if (strcmp(text, "0") && strcmp(text, "1")) return 0; o->battle_icon_fix = text[0] - '0'; o->selection_provided = 1; break;
    case 17: if (strcmp(text, "0") && strcmp(text, "1")) return 0; o->parchment_fix = text[0] - '0'; o->selection_provided = 1; break;
    case 18: if (strcmp(text, "0") && strcmp(text, "1")) return 0; o->name_fix = text[0] - '0'; o->selection_provided = 1; break;
    case 19: if (strcmp(text, "0") && strcmp(text, "1")) return 0; o->economy_fix = text[0] - '0'; o->selection_provided = 1; break;
    case 20: if (strcmp(text, "0") && strcmp(text, "1")) return 0; o->zoom_fix = text[0] - '0'; o->selection_provided = 1; break;
    case 21: if (strcmp(text, "0") && strcmp(text, "1")) return 0; o->credits_fix = text[0] - '0'; o->selection_provided = 1; break;
    case 22: if (strcmp(text, "0") && strcmp(text, "1")) return 0; o->key_fix = text[0] - '0'; o->selection_provided = 1; break;
    default: return 0;
    }
    return 1;
}
static int medieval_options_parse(PatchContext *c, int argc, wchar_t **argv, MedievalOptions *o, PatchError *e) {
    unsigned seen = 0;
    int i, field;
    PatchError nested = {0};
    memset(o, 0, sizeof *o); o->output = "Json";
    o->terrain_fix = 1; o->scroll_fix = 0; o->sprite_fix = 1; o->battle_icon_fix = 1; o->parchment_fix = 1; o->name_fix = 1; o->marriage_title_fix = 1;
    for (i = 1; i < argc; ++i) {
        field = medieval_field(argv[i], 0);
        if (field < 0 || i + 1 >= argc || (seen & (1U << field))) goto invalid;
        seen |= 1U << field;
        if (!medieval_option_set(c, o, field, argv[++i], &nested)) goto invalid;
    }
    if (o->request && *o->request) {
        PatchGuard guard = {0};
        wchar_t *path = NULL, *parent = NULL, *data;
        char *bytes = NULL;
        size_t size = 0, units, p, start;
        void *memory = NULL;
        int read_ok;
        if (seen & ~((1U << 7) | (1U << 9))) goto invalid;
        read_ok = patch_path_normalize(c, o->request, &path, &nested) && patch_parent_path(c, path, &parent, &nested) &&
                  patch_guard_open_internal(&guard, parent, 1, &nested) &&
                  patch_file_read(&guard, path, 65536, c, &bytes, &size, &nested);
        patch_guard_close(&guard);
        if (!read_ok || size % 2 || !patch_alloc(c, size / 2 + 1, sizeof(wchar_t), &memory, &nested)) goto invalid;
        data = memory; units = size / 2;
        for (p = 0; p < units; ++p) {
            data[p] = (wchar_t)((unsigned char)bytes[p * 2] | (unsigned char)bytes[p * 2 + 1] << 8);
            if (!data[p]) goto invalid;
        }
        {
            char *validated;
            size_t validated_length;
            if (!patch_wide_to_utf8(c, data, units, &validated, &validated_length, &nested)) goto invalid;
        }
        p = units && data[0] == 0xfeff ? 1 : 0;
        seen = 0;
        while (p < units) {
            wchar_t *key, *value, *equal;
            start = p;
            while (p < units && data[p] != L'\n') ++p;
            if (p < units) data[p++] = 0;
            key = data + start;
            {
                size_t length = wcslen(key);
                if (length && key[length - 1] == L'\r') key[length - 1] = 0;
            }
            equal = wcschr(key, L'=');
            if (!equal || equal == key) goto invalid;
            *equal = 0; value = equal + 1;
            field = medieval_field(key, 1);
            if (field < 0 || (seen & (1U << field))) goto invalid;
            seen |= 1U << field;
            if (!medieval_option_set(c, o, field, value, &nested)) goto invalid;
        }
    }
    if ((!mtw_is(o->operation, "Inspect") && !mtw_is(o->operation, "Install") && !mtw_is(o->operation, "Verify") && !mtw_is(o->operation, "Restore")) ||
        !o->target || !*o->target || !o->payload || !*o->payload || !medieval_version_valid(o->version) ||
        (!mtw_is(o->output, "Json") && !mtw_is(o->output, "Human"))) goto invalid;
    return 1;
invalid:
    patch_error_set(e, "invalid_request", "A valid operation, target, payload and patch version are required. Request fields must be unique, recognized and valid UTF-16 without embedded NUL.", nested.win32);
    return 0;
}
int wmain(int argc, wchar_t **argv) {
    MedievalOptions options = {0};
    MedievalOutcome outcome = {0};
    PatchContext arguments = {0}, output_context = {0};
    PatchError error = {0}, formatting = {0};
    PatchDiagnostics output;
    HANDLE output_handle;
    char *text = NULL;
    size_t length = 0;
    int exit_code, emitted = 0;
    SetDllDirectoryW(L"");
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
#ifdef MTW_NATIVE_PACKAGE
    /* Read-only probe for legacy setup hosts. No target or option changes. */
    if (argc == 2 && !wcscmp(argv[1], L"--probe-legacy-terrain"))
        return mtw_native_legacy_desktop() ? 0 : 2;
#endif
    if (medieval_options_parse(&arguments, argc, argv, &options, &error)) medieval_run(&options, &outcome, &error);
    else medieval_failure_result(&outcome, &options, &error, "", &formatting);
    exit_code = outcome.exit_code;
    output_handle = GetStdHandle(STD_OUTPUT_HANDLE);
    patch_diagnostics_init(&output, &output_context, output_handle, NULL);
    if (output_handle && output_handle != INVALID_HANDLE_VALUE && mtw_is(options.output, "Human")) {
        const char *message;
        if (exit_code) message = outcome.detail[0] ? outcome.detail : error.message ? error.message : "The operation could not complete.";
        else if (mtw_is(options.operation, "Install")) message = "Installed and verified the Terrain Movement Fix, recovery state and uninstaller.";
        else if (mtw_is(options.operation, "Restore")) message = MEDIEVAL_PRODUCT_NAME " removal completed. Your game and personal content are kept.";
        else if (mtw_is(mtw_s(outcome.result, "mode"), "recovery-pending")) message = "Recovery metadata validated. Setup will recover the interrupted operation before continuing.";
        else message = "Supported Medieval: Total War folder. Runtime and installation checks completed.";
        emitted = patch_diagnostics_printf(&output, "%s\n", message);
        if (emitted && *mtw_s(outcome.result, "recovery_archive"))
            emitted = patch_diagnostics_printf(&output, "Preserved files: %s\n", mtw_s(outcome.result, "recovery_archive"));
        if (emitted && *mtw_s(outcome.result, "recovery_file"))
            emitted = patch_diagnostics_printf(&output, "Preserved original: %s\n", mtw_s(outcome.result, "recovery_file"));
        if (emitted && !exit_code && mtw_is(options.operation, "Inspect")) {
            const JsonValue *choices = json_get(outcome.result, "installed_options");
            const JsonValue *credits = json_get(outcome.result, "credits_flash_fix_enabled");
            const JsonValue *key = json_get(outcome.result, "key_fix_enabled");
            if (choices && choices->type == JSON_NUMBER)
                emitted = patch_diagnostics_printf(&output, "OPTIONS %d\n", (int)choices->number);
            if (emitted && credits && key && credits->type == JSON_BOOL && key->type == JSON_BOOL)
                emitted = patch_diagnostics_printf(&output,
                    "credits_preference=%d key_preference=%d\n",
                    credits->boolean ? 1 : 0, key->boolean ? 1 : 0);
        }
        if (emitted && exit_code) {
            int retry;
            const char *action = mtw_player_action(&error, &outcome, &retry);
            emitted = patch_diagnostics_printf(&output, "PLAYER%d %s%s\n", retry,
                mtw_is(outcome.rollback, "verified") ? "The changes were rolled back. " : "", action);
        }
    } else if (output_handle && output_handle != INVALID_HANDLE_VALUE && outcome.result &&
               json_write_canonical(&outcome.document, &text, &length, &formatting)) {
        emitted = patch_diagnostics_emit(&output, text, length) && patch_diagnostics_emit(&output, "\n", 1);
    }
    if (!emitted) {
        PatchDiagnostics fallback;
        const char *message = "Diagnostic output failed. Preserve any recovery state and inspect the persistent log.\n";
        exit_code = outcome.removal_completed ? 4 : mtw_is(outcome.restoration, "verified") ? 3 : 2;
        patch_diagnostics_init(&fallback, &output_context, GetStdHandle(STD_ERROR_HANDLE), NULL);
        patch_diagnostics_emit(&fallback, message, strlen(message));
    }
    medieval_outcome_close(&outcome);
    patch_context_close(&output_context);
    patch_context_close(&arguments);
    return exit_code;
}
