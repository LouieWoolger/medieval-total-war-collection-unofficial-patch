from __future__ import annotations

import json
from pathlib import Path
import re


ROOT = Path(__file__).resolve().parents[1]
SCRIPT = ROOT / "installer.nsi"


def script_text() -> str:
    return "\n".join(path.read_text(encoding="utf-8") for path in (
        SCRIPT, ROOT / "installer-support.nsh", ROOT / "installer-uninstall.nsh"))


def control_rect(text: str, kind: str, label: str) -> tuple[int, int, int, int]:
    match = re.search(
        rf'\$\{{NSD_Create{kind}\}}\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+)\s+"{re.escape(label)}"',
        text,
    )
    assert match, f"Missing {kind} control: {label}"
    return tuple(map(int, match.groups()))


def test_patch_choices_fit_inside_their_group_borders() -> None:
    text = SCRIPT.read_text(encoding="utf-8")
    required = control_rect(text, "GroupBox", "Required")
    optional = control_rect(text, "GroupBox", "Optional")
    preview = control_rect(text, "GroupBox", "Preview")
    assert required[1] + required[3] + 8 <= optional[1]
    for group in (required, optional, preview):
        assert group[1] + group[3] + 8 <= 500, "Group border extends into the page edge"

    preview_block = re.search(
        r'\$\{NSD_CreateGroupBox\}[^\n]*"Preview"(.*?)StrCpy \$PreviewImage',
        text,
        re.DOTALL,
    )
    assert preview_block
    preview_children = re.findall(
        r'\$\{NSD_Create(?:Bitmap|Label)\}\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+)\s+""',
        preview_block.group(1),
    )
    assert len(preview_children) == 3
    px, py, pw, ph = preview
    for child in preview_children:
        x, y, width, height = map(int, child)
        assert px + 8 <= x and x + width + 8 <= px + pw
        assert py + 8 <= y and y + height + 8 <= py + ph, "Preview content covers its border"

    for group, labels in (
        (required, ("${PRODUCT_NAME}",)),
        (optional, (
            "${PRODUCT_FAST_COMPONENT_NAME}", "${PRODUCT_ZOOM_COMPONENT_NAME}",
            "${PRODUCT_ECONOMY_COMPONENT_NAME}",
        )),
    ):
        gx, gy, gw, gh = group
        spans = []
        for label in labels:
            x, y, width, height = control_rect(text, "Checkbox", label)
            assert gx < x and x + width < gx + gw, label
            assert gy < y and y + height + 8 <= gy + gh, label
            spans.append((y, y + height, label))
        spans.sort()
        for (_, previous_bottom, previous_label), (next_top, _, next_label) in zip(spans, spans[1:]):
            assert previous_bottom <= next_top, f"{previous_label} overlaps {next_label}"


def test_identity_is_centralized_and_unicode_mui2_metadata_is_complete() -> None:
    product = json.loads((ROOT / "config" / "product.json").read_text(encoding="utf-8"))
    text = script_text()
    assert '!include "include\\product.nsh"' in text
    assert "Unicode true" in text
    assert "!include MUI2.nsh" in text
    assert '!define MUI_FONT "Tahoma"' in text
    assert "SetCompressor /SOLID lzma" in text
    assert "RequestExecutionLevel user" in text
    assert "RequestExecutionLevel highest" not in text
    assert 'VIProductVersion "${PRODUCT_VERSION_QUAD}"' in text
    for key in ("ProductName", "CompanyName", "FileDescription", "FileVersion", "ProductVersion", "LegalCopyright"):
        assert f'VIAddVersionKey "{key}"' in text
    assert product["output_filename"] not in text


def test_wizard_matches_reference_structure_and_atomic_component_model() -> None:
    text = script_text()
    assert "!insertmacro MUI_PAGE_WELCOME" in text
    assert "Page custom CompatibilityPageCreate CompatibilityPageLeave" in text
    assert "!insertmacro MUI_PAGE_INSTFILES" in text
    assert "!insertmacro MUI_PAGE_FINISH" in text
    assert "!insertmacro MUI_UNPAGE_CONFIRM" in text
    assert "!insertmacro MUI_UNPAGE_INSTFILES" in text
    assert "!insertmacro MUI_UNPAGE_FINISH" in text
    assert "i900,i660" in text
    assert "i848,i500" in text
    assert '${NSD_CreateBitmap} 352 92 480 270' in text
    product = json.loads((ROOT / "config" / "product.json").read_text(encoding="utf-8"))
    assert product["product_name"] == "Vundult's M:TW Patch"
    assert product["setup_caption"] == "Vundult's M:TW Patch Setup"
    assert product["output_filename"] == "Vundult's MTW Patch.exe"
    assert re.fullmatch(r"\d+\.\d+\.\d+", product["version"])
    assert product["version_quad"] == f'{product["version"]}.0'
    assert product["uninstaller_filename"] == "Uninstall Vundult's MTW Patch.exe"
    assert product["component_name"] == "Terrain Movement Fix"
    assert 'Section "${PRODUCT_NAME}" MainSection' in text
    assert "SectionIn RO" in text
    assert '${NSD_CreateCheckbox} 12 84 295 24 "${PRODUCT_NAME}"' in text
    assert "Var RequiredCheck" in text
    assert "Var TargetText" in text
    assert "Var BrowseButton" in text


def test_detection_uses_evidenced_gog_and_steam_paths_plus_manual_browse() -> None:
    text = script_text()
    assert '$EXEDIR\\Medieval_TW.exe' in text
    assert "SetRegView 32" in text
    assert 'Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\1397939414_is1' in text
    assert 'ReadRegStr $0 HKLM' in text
    assert "nsDialogs::SelectFolderDialog" in text
    assert 'Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Steam App 345260' in text
    assert "libraryfolders.vdf" in text
    assert "Total War Medieval 1 Gold" in text
    assert "SHOGUN" not in "\n".join(line for line in text.splitlines() if not line.lstrip().startswith(";")).upper()


def test_required_patch_cannot_be_cleared_by_navigation_or_saved_choices() -> None:
    installer = SCRIPT.read_text(encoding="utf-8")
    assert 'Caption "${PRODUCT_SETUP_CAPTION}"' in installer
    assert ' - Native Terrain experiment' not in installer
    assert 'Recommended' not in installer
    page = installer.split("Function CompatibilityPageCreate", 1)[1].split("FunctionEnd", 1)[0]
    assert page.count("${NSD_CreateCheckbox}") == 4
    assert page.split('"Optional"', 1)[0].count("${NSD_CreateCheckbox}") == 1
    assert 'SendMessage $RequiredCheck ${BM_SETSTYLE} ${BS_CHECKBOX} 0' in page
    assert '${NSD_Check} $RequiredCheck' in page
    assert 'EnableWindow $RequiredCheck 0' in page
    assert '${NSD_GetState} $RequiredCheck' not in installer
    assert '${NSD_Uncheck} $RequiredCheck' not in installer
    assert "Call HydrateSavedCreditsChoice" not in installer.split("Function CompatibilityPageCreate", 1)[1]
    apply = installer.split("Function SelectRequiredPatch\n", 1)[1].split("FunctionEnd", 1)[0]
    assert re.findall(r'StrCpy \$(\w+)Selected "1"', apply) == [
        "Terrain", "Scroll", "Sprite", "Tutorial", "Parchment", "Name", "BattleIcon", "Credits", "Key"]
    assert 'Call SelectRequiredPatch\n    Call SelectEnginePayload' in installer
    assert 'StrCpy $CreditsSelected "0"' in (ROOT / "installer-uninstall.nsh").read_text(encoding="utf-8")


def test_steam_detection_precedes_gog_across_registry_views() -> None:
    text = script_text()
    detect = text.split("\nFunction DetectGamePath\n", 1)[1].split("FunctionEnd", 1)[0]
    steam_hits = [
        match.start()
        for match in re.finditer(
            re.escape("Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Steam App 345260"),
            detect,
        )
    ]
    gog_hits = [
        match.start()
        for match in re.finditer(
            re.escape("Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\1397939414_is1"),
            detect,
        )
    ]
    assert len(steam_hits) == 4
    assert len(gog_hits) == 4
    assert max(steam_hits) < min(gog_hits)


def test_payload_and_engine_are_embedded_without_forbidden_game_files() -> None:
    text = script_text()
    for name in ("dgVoodoo_D3D9.dll", "ddraw.dll", "D3DImm.dll", "dgVoodoo.conf"):
        assert f'vendor\\runtime\\{name}' in text
    assert 'vendor\\runtime\\D3D9-scroll-sprite-off.dll' in text
    assert 'vendor\\runtime\\D3D9-scroll-off.dll' not in text
    assert 'vendor\\runtime\\payload-manifest-scroll-off.json' not in text
    assert 'File /oname=medieval_fix_patcher.exe "${NATIVE_HELPER}"' in text
    assert 'File /oname=MinGW-w64-runtime.txt "${SOURCE_DIR}\\licenses\\MinGW-w64-runtime.txt"' in text
    for dependency in ("install-engine.ps1", "lifecycle.ps1", "lifecycle-transaction.ps1", "lifecycle-registry.ps1", "lifecycle-native.cs"):
        assert dependency not in text
        assert not (ROOT / "src" / dependency).exists(), "Superseded production runtime must remain retired"
    assert "powershell.exe" not in text.lower()
    assert "-ExecutionPolicy" not in text
    assert "!insertmacro MEDIEVAL_ENGINE_FILES 1" in text
    assert "!insertmacro MEDIEVAL_ENGINE_FILES 0" in text
    for forbidden in ("Medieval.Cfg", "~tmp.vrp", "D3D8.dll", ".pdb"):
        assert f'File "{forbidden}"' not in text
    assert "Medieval_TW.exe" not in "\n".join(
        line for line in text.splitlines() if re.search(r"^\s*File(?:\s|$)", line)
    )


def test_campaign_scroll_is_included_in_the_required_patch() -> None:
    product = json.loads((ROOT / "config" / "product.json").read_text(encoding="utf-8"))
    text = script_text()
    assert product["scroll_component_name"] == "Campaign Map Scroll Fix"
    assert '"/SCROLLFIX="' in text
    assert 'Var TerrainSelected' in text
    assert '"/TERRAINFIX="' in text
    assert 'payload-scroll-off' not in text
    assert 'terrain_fix=$TerrainSelected' in text
    assert 'scroll_fix=$ScrollSelected' in text
    assert 'payload=$EnginePayloadDirectory' in text
    assert (ROOT / "vendor/runtime/payload-manifest-scroll-off.json").is_file()
    assert (ROOT / "vendor/runtime/D3D9-scroll-off.dll").is_file()


def test_required_section_only_shows_the_locked_patch() -> None:
    text = SCRIPT.read_text(encoding="utf-8")
    required = text.split('"Required"', 1)[1].split('${NSD_CreateGroupBox}', 1)[0]
    assert re.findall(r'\$\{NSD_Create(\w+)\}', required) == ["Checkbox"]
    assert '"${PRODUCT_NAME}"' in required
    assert 'Hover over a fix' not in text
    assert 'All eight fixes' not in text
    assert '${NSD_CreateTimer} PreviewHoverTimer 120' in text
    assert '${NSD_KillTimer} PreviewHoverTimer' in text
    assert '!insertmacro CHECK_PREVIEW_HOVER $RequiredCheck "patch"' in text
    assert '${NSD_SetText} $PreviewTitle "${PRODUCT_NAME}"' in text
    assert 'File /oname=compatibility.bmp' in text
    for handle in ("$FastCheck", "$ZoomCheck", "$EconomyCheck"):
        assert f'!insertmacro CHECK_PREVIEW_FOCUS {handle}' in text
        assert f'!insertmacro CHECK_PREVIEW_HOVER {handle}' in text


def test_sprite_crash_fix_is_included_in_the_required_patch() -> None:
    product = json.loads((ROOT / "config" / "product.json").read_text(encoding="utf-8"))
    text = script_text()
    assert product["sprite_component_name"] == "Pre-battle Screen Crash Fix"
    assert 'Var SpriteSelected' in text
    assert '"/SPRITEFIX="' in text
    assert 'payload-scroll-sprite-off' in text
    assert 'Pre-battle Screen Crash Fix requires Terrain Movement Fix' not in text
    image = (ROOT / "assets" / "sprite-clipping.bmp").read_bytes()
    assert image[:2] == b"BM"
    assert int.from_bytes(image[18:22], "little") == 480
    assert int.from_bytes(image[22:26], "little") == 270


def test_fast_computer_moves_is_an_independent_optional_choice() -> None:
    product = json.loads((ROOT / "config" / "product.json").read_text(encoding="utf-8"))
    text = script_text()
    assert product["fast_component_name"] == "Slow Computer Moves Option"
    assert 'StrCpy $FastSelected "0"' in text
    control_rect(text, "Checkbox", "${PRODUCT_FAST_COMPONENT_NAME}")
    assert '"/FASTMOVESFIX="' in text
    assert '${NSD_GetState} $FastCheck' in text
    assert '!insertmacro CHECK_PREVIEW_HOVER $FastCheck "fast"' in text
    assert '${NSD_SetText} $PreviewTitle "${PRODUCT_FAST_COMPONENT_NAME}"' in text
    assert ('The game normally speeds through the AI turn. This adds a campaign option '
            'to slow down AI moves so you can see what each faction is doing.') in text
    assert 'payload-fast-only' in text and 'payload-scroll-sprite-off-fast' in text
    assert 'fast_moves_fix=$FastSelected' in text
    assert 'File /oname=fast-computer-moves.bmp' in text


def test_tutorial_resolution_is_included_in_the_required_patch() -> None:
    product = json.loads((ROOT / "config" / "product.json").read_text(encoding="utf-8"))
    text = script_text()
    assert product["tutorial_component_name"] == "Campaign Tutorial Resolution Fix"
    assert 'StrCpy $TutorialSelected "1"' in text
    assert '"/TUTORIALFIX="' in text
    assert 'tutorial_fix=$TutorialSelected' in text
    assert 'StrCpy $TutorialSelected "0"' in (ROOT / "installer-uninstall.nsh").read_text(encoding="utf-8")


def test_unit_balance_is_an_optional_independent_choice() -> None:
    product = json.loads((ROOT / "config" / "product.json").read_text(encoding="utf-8"))
    text = script_text()
    support = (ROOT / "installer-support.nsh").read_text(encoding="utf-8")
    assert product["economy_component_name"] == "Huge Unit Size Cost Fix"
    assert 'StrCpy $EconomySelected "0"' in text
    control_rect(text, "Checkbox", "${PRODUCT_ECONOMY_COMPONENT_NAME}")
    assert '${NSD_GetState} $EconomyCheck' in text
    assert '!insertmacro CHECK_PREVIEW_HOVER $EconomyCheck "economy"' in text
    assert 'If you switch this option with paid orders in progress, cancelling them may refund a different amount.' not in text
    assert 'Saved campaign orders may block removal' not in text
    assert 'File /oname=unit-balance.bmp' in text
    assert 'StrCpy $1 "$PLUGINSDIR\\unit-balance.bmp"' in text
    assert 'economy_fix=$EconomySelected' in support
    assert '/ECONOMYFIX=$EconomySelected' in support
    assert 'StrCpy $EconomySelected "0"' in (ROOT / "installer-uninstall.nsh").read_text(encoding="utf-8")


def test_campaign_zoom_is_an_independent_optional_choice() -> None:
    product = json.loads((ROOT / "config" / "product.json").read_text(encoding="utf-8"))
    text = script_text()
    support = (ROOT / "installer-support.nsh").read_text(encoding="utf-8")
    assert product["zoom_component_name"] == "Keep Campaign Zoom Option"
    assert 'StrCpy $ZoomSelected "0"' in text
    control_rect(text, "Checkbox", "${PRODUCT_ZOOM_COMPONENT_NAME}")
    assert '${NSD_GetState} $ZoomCheck' in text
    assert '!insertmacro CHECK_PREVIEW_HOVER $ZoomCheck "zoom"' in text
    assert 'File /oname=campaign-zoom-option.bmp' in text
    assert 'zoom_fix=$ZoomSelected' in support
    assert '/ZOOMFIX=$ZoomSelected' in support
    assert 'StrCpy $ZoomSelected "0"' in (ROOT / "installer-uninstall.nsh").read_text(encoding="utf-8")


def test_keybinding_customisation_is_part_of_the_required_patch() -> None:
    product = json.loads((ROOT / "config" / "product.json").read_text(encoding="utf-8"))
    text = script_text()
    support = (ROOT / "installer-support.nsh").read_text(encoding="utf-8")
    assert product["key_component_name"] == "Extended Keybinding Support"
    assert '$KeyCheck' not in text
    assert 'PRODUCT_KEY_COMPONENT_NAME' not in text
    assert 'keybinding-customisation.bmp' not in text
    assert '$KeySelected' not in text.split('Function ReadOptionalChoices', 1)[1].split('FunctionEnd', 1)[0]
    assert 'key_fix=$KeySelected' in support
    assert '/KEYFIX=$KeySelected' in support
    assert 'StrCpy $KeySelected "0"' in (ROOT / "installer-uninstall.nsh").read_text(encoding="utf-8")


def test_character_parchment_is_included_in_the_required_patch() -> None:
    product = json.loads((ROOT / "config" / "product.json").read_text(encoding="utf-8"))
    text = script_text()
    assert product["parchment_component_name"] == "Character Parchment Fix"
    assert 'StrCpy $ParchmentSelected "1"' in text
    assert '"/PARCHMENTFIX="' in text
    assert 'parchment_fix=$ParchmentSelected' in text
    assert 'StrCpy $ParchmentSelected "0"' in (ROOT / "installer-uninstall.nsh").read_text(encoding="utf-8")
    assert "parchment background behind character attributes" in (ROOT / "README.md").read_text(encoding="utf-8")


def test_name_corrections_are_passed_to_the_installer_helper() -> None:
    product = json.loads((ROOT / "config" / "product.json").read_text(encoding="utf-8"))
    text = script_text()
    assert product["name_component_name"] == "Name and Title Fix"
    assert 'Sicilian and English name corrections are included with any selected fix' not in text
    assert 'name_fix=$NameSelected' in (ROOT / "installer-support.nsh").read_text(encoding="utf-8")
    assert '/NAMEFIX=$NameSelected' in (ROOT / "installer-support.nsh").read_text(encoding="utf-8")


def test_engine_drives_inspect_install_and_restore_with_uninstaller() -> None:
    text = script_text()
    assert '--request "$NativeDirectory\\request.ini"' in text
    assert 'operation=$EngineOperation' in text
    assert 'StrCpy $R0 "Inspect"' in text
    assert 'StrCpy $R0 "Install"' in text
    assert 'StrCpy $EngineOperation "Restore"' in text
    assert '--output Human' in text
    assert 'WriteUninstaller "$PLUGINSDIR\\${PRODUCT_UNINSTALLER_FILENAME}"' in text
    assert 'StrCpy $EngineUninstaller "$NativeDirectory\\${PRODUCT_UNINSTALLER_FILENAME}"' in text
    assert 'Section "Uninstall"' in text
    assert not re.search(r'^\s*(WriteRegStr|WriteRegDWORD|DeleteRegKey)\b', text, re.MULTILINE)
    assert 'ReadRegStr $INSTDIR' not in text
    assert 'uninstaller=$EngineUninstaller' in text
    assert 'result=success operation=uninstall' in text
    assert 'child_pid=' in text and 'child_exit=' in text
    assert 'CreateProcessW' in text and 'WaitForSingleObject' in text
    assert 'FileWriteUTF16LE /BOM $RequestHandle' in text
    assert '$ChildStatus == "4"' in text
    assert 'result=completed_with_warning child_exit=$ChildStatus' in text


def test_removal_warning_distinguishes_finished_removal_from_pending_cleanup() -> None:
    failure = script_text().split("Function un.Fail\n", 1)[1].split("FunctionEnd", 1)[0]
    messages = failure.split("Call un.ExplainFailure", 1)[1]
    completed, warnings = messages.split('${ElseIf} $RemovalRestored == "1"', 1)
    log_only, incomplete = warnings.split('${ElseIf} $ChildStatus == "3"', 1)
    cleanup, failed = incomplete.split("${Else}", 1)
    assert '${If} $ChildStatus == "4"' in completed
    assert "The patch was removed. Some backup files may still be in the game folder. You don't need to do anything else." in completed
    assert "The patch was removed. ${SETUP_LOG_FAILURE}" in log_only
    assert "SetErrorLevel 4" in completed and "SetErrorLevel 4" in log_only
    assert "Your game files were restored. Run the uninstaller again to finish cleanup." in cleanup
    assert "SetErrorLevel 3" in cleanup
    assert '"$PlayerMessage"' in failed and "SetErrorLevel 2" in failed
    assert "The patch was removed." not in incomplete


def test_setup_messages_share_write_failures_and_append_the_log_location_once() -> None:
    text = script_text()
    helper = (ROOT / "src/player_feedback.h").read_text(encoding="utf-8")
    advice = "Free up some space on your Windows drive, then run setup again."
    log = f"Setup could not save its log. {advice}"
    assert f'!define SETUP_LOG_FAILURE "{log}"' in text
    assert f'!define SETUP_TEMP_FAILURE "Setup could not write to its temporary folder. {advice}"' in text
    assert f'return "{log}";' in helper
    for reason, message in (
        ("ui_extraction_failed", "SETUP_TEMP_FAILURE"),
        ("engine_directory_resolution_failed", "SETUP_TEMP_FAILURE"),
        ("engine_extraction_failed", "SETUP_TEMP_FAILURE"),
        ("engine_request_open_failed", "SETUP_TEMP_FAILURE"),
        ("engine_request_write_failed", "SETUP_TEMP_FAILURE"),
        ("uninstaller_generation_failed", "SETUP_TEMP_FAILURE"),
        ("console_log_open_failed", "SETUP_LOG_FAILURE"),
        ("console_log_flush_failed", "SETUP_LOG_FAILURE"),
        ("helper_log_missing", "SETUP_LOG_FAILURE"),
    ):
        before = text.split('StrCpy $InstallError "error=' + reason, 1)
        assert len(before) == 2 and before[0].rstrip().endswith('StrCpy $PlayerMessage "${%s}"' % message), reason
    assert "Part of setup could not start. Your antivirus may have blocked it." in text
    assert 'StrCpy $PlayerMessage "Setup could not confirm the result. Setup log: $LogDirectory"' in text
    for message in (
        "The patch could not check its backup files. Don't delete anything from the game folder. Setup log:",
        "Windows' record of the patch has changed. Don't delete anything from the game folder. Setup log:",
        "The patch could not finish. Don't delete anything from the game folder. Setup log:",
    ):
        assert helper.count(f'return "{message}";') == 1
    assert "$LogDirectory" not in helper
    assert 'StrCpy $0 "$PlayerMessage" 10 -10' in text
    assert text.count('StrCpy $PlayerMessage "$PlayerMessage $LogDirectory"') == 1


def test_finish_badges_have_hover_images_and_current_links() -> None:
    text = script_text()
    product = json.loads((ROOT / "config" / "product.json").read_text(encoding="utf-8"))
    for name in ("discord-badge.bmp", "discord-badge-hover.bmp", "kofi-badge.bmp", "kofi-badge-hover.bmp"):
        assert name in text
    assert "FinishBadgeHoverTimer" in text
    assert product["discord_url"] == "https://discord.gg/zKbDADqWRC"
    assert product["kofi_url"] == "https://ko-fi.com/louiewoolger"
    assert 'ExecShell "open" "${PRODUCT_DISCORD_URL}"' in text
    assert 'ExecShell "open" "${PRODUCT_KOFI_URL}"' in text


def test_setup_and_removal_messages_for_windows_and_mods() -> None:
    helper = (ROOT / "src/player_feedback.h").read_text(encoding="utf-8")
    lifecycle = (ROOT / "src/lifecycle.h").read_text(encoding="utf-8")
    windows = "This patch needs Windows XP SP3 or later."
    remove = ("XL or Tyberius was added after the patch. Finish installing the mod, "
              "run the patch installer once, then uninstall the patch.")
    missing = ("Tyberius 2.2 needs XL 3.0, but some of XL's text files are missing or changed. "
               "Reinstall XL, then Tyberius, and run setup again.")
    assert f'MessageBox MB_ICONSTOP|MB_OK "{windows}" /SD IDOK' in script_text()
    assert f'return "{windows}";' in helper
    assert f'return "{remove}";' in helper
    assert f'"xl_repair", "{remove}"' in lifecycle
    assert f'"unsupported_data", "{missing}"' in lifecycle


def test_collection_patch_wizard_uses_current_wording() -> None:
    text = script_text()

    assert '!define MUI_ABORTWARNING_TEXT "Are you sure you want to quit ${PRODUCT_SETUP_CAPTION}?"' in text
    assert '!define MUI_WELCOMEPAGE_TITLE "Install ${PRODUCT_NAME}"' in text
    assert '!define MUI_WELCOMEPAGE_TEXT "This patch adds fixes, better performance and optional features to Medieval: Total War Collection."' in text
    assert '!define MUI_FINISHPAGE_TEXT "Your game is patched and ready to play. Have fun!"' in text
    assert '!insertmacro MUI_HEADER_TEXT "Choose your options" "Hover over an option to see what it does."' in text
    assert '${NSD_CreateLabel} 0 0 100% 18 "Game folder"' in text
    assert '"Safety"' not in text
    assert '${NSD_SetText} $PreviewTitle "${PRODUCT_NAME}"' in text
    assert "Windows XP is not supported." not in text
    assert "$PreviewWarningText" not in text
    assert "Improves performance and fixes crashes, unit movement and graphics problems." in text
    assert "This removes the patch and restores your original game files. Your saves will be kept." in text
    assert "Installing the patch and your chosen options..." in text
    assert 'DetailPrint "Installation complete."' in text
    assert 'DetailPrint "Windows will ask for permission to update an older version of the patch."' in text
    assert 'DetailPrint "Removing the patch from: $INSTDIR"' in text
    assert 'DetailPrint "Your game and saves will be kept."' in text
    assert 'DetailPrint "The patch has been removed."' in text
    assert 'Your original game files have been restored and your saves have been kept.' in text
    assert 'DetailPrint "Setup log: $LogDirectory"' in text

    readme = (ROOT / "README.md").read_text(encoding="utf-8")
    repository = "LouieWoolger/vundults-medieval-total-war-patch"
    repo_url = f"https://github.com/{repository}"
    downloads_badge = f"https://img.shields.io/github/downloads/{repository}/total?style=for-the-badge"
    release_badge = f"https://img.shields.io/github/v/release/{repository}?style=for-the-badge"
    assert '<img src=".github/banner_07.png" alt="Vundult\'s M:TW Patch"' in readme
    assert (ROOT / ".github" / "banner_07.png").is_file()
    assert f"[![Downloads]({downloads_badge})]({repo_url}/releases)" in readme
    assert f"[![Release]({release_badge})]({repo_url}/releases/latest)" in readme
    assert f"[latest release]({repo_url}/releases/latest)" in readme
    assert f"[open an issue]({repo_url}/issues)" in readme
    assert "https://img.shields.io/discord/1505490825889579018?style=for-the-badge" in readme
    assert "https://img.shields.io/badge/Ko--fi-Support-FF5F5F?style=for-the-badge" in readme
    assert "An unofficial patch for **Medieval: Total War Collection** on Steam and GOG." in readme
    assert "choose the folder that contains `Medieval_TW.exe`" in readme
    assert "dgVoodoo" not in readme
    assert "- Windows XP SP3 or later" in readme.splitlines()
    assert "build.ps1 -NativeTerrain" in readme
    assert "Run `Uninstall Vundult's MTW Patch.exe` in your game folder." in readme
    assert "Vundult's MTW Patch.exe" in readme
    assert [line for line in readme.splitlines() if line.startswith("## ")] == [
        "## What it fixes",
        "## Optional features",
        "## Requirements",
        "## Install",
        "## Uninstall",
        "## Help",
        "## Build from source",
    ]
    for bloated_section in (
        "## Supported game build",
        "## Repair",
        "## Verify",
        "## Troubleshooting",
        "## Credits and licensing",
        "## Version history",
    ):
        assert bloated_section not in readme


def test_installer_has_no_network_fetch_telemetry_or_developer_paths() -> None:
    combined = "\n".join(
        path.read_text(encoding="utf-8", errors="replace")
        for path in (SCRIPT, ROOT / "installer-support.nsh", ROOT / "installer-uninstall.nsh", *sorted((ROOT / "src").glob("*.ps1")), *sorted((ROOT / "src").glob("*.c")), *sorted((ROOT / "src").glob("*.cpp")), *sorted((ROOT / "src").glob("*.h")))
    )
    lowered = combined.lower()
    for forbidden in (
        "downloadfile",
        "inetc::",
        "nsisdl::",
        "invoke-webrequest",
        "start-bitstransfer",
        "telemetry",
        "analytics",
    ):
        assert forbidden not in lowered
    assert not re.search(r"(?i)\b[a-z]:[\\/]", combined)


def test_native_helper_resources_and_source_build_are_explicit() -> None:
    build = "\n".join((ROOT / name).read_text(encoding="utf-8") for name in
                      ("build.ps1", "test.ps1", "tools/build-support.ps1"))
    for required in ("GccPath", "WindresPath", "-dumpmachine", "i686-w64-mingw32",
                     "-std=c99", "-municode", "-static", "-static-libgcc",
                     "-D_WIN32_WINNT=0x0501", "-ladvapi32", "-lrpcrt4", "-lversion",
                     "medieval_fix_patcher.c", "medieval_fix_patcher.rc", "NATIVE_HELPER",
                     "MTW_TEST_NATIVE_HELPER", "MTW_CC", "native-build.json",
                     "tests/test_c_backend_platform.py", "tests/test_c_backend_state.py",
                     "tests/test_c_backend_lifecycle.py"):
        assert required in build
    for obsolete in ("CxxPath", "MTW_CXX", "cc1plus", "libstdc++", "-std=c++17", "medieval_fix_patcher.cpp"):
        assert obsolete not in build
    product = json.loads((ROOT / "config/product.json").read_text(encoding="utf-8"))
    version_quad = product["version_quad"]
    manifest = (ROOT / "src/medieval_fix_patcher.manifest").read_text(encoding="utf-8")
    assert 'level="asInvoker"' in manifest
    assert f'version="{version_quad}"' in manifest
    resource = (ROOT / "src/medieval_fix_patcher.rc").read_text(encoding="utf-8")
    resource_version = version_quad.replace(".", ",")
    assert f"FILEVERSION {resource_version}" in resource
    assert f"PRODUCTVERSION {resource_version}" in resource
    for field in ("FileVersion", "ProductVersion"):
        assert f'VALUE "{field}", "{product["version"]}\\0"' in resource
    assert "Vundult's M:TW Patch" in resource
    assert 'medieval_fix_patcher.manifest' in resource


def test_scaled_wizard_preserves_template_and_fits_both_client_areas() -> None:
    text = script_text()
    saved = re.findall(r"!insertmacro WizardRect (\d+)", text)
    assert len(saved) == len(set(saved))
    allocation = int(re.search(r"Function SaveWizardLayout\s+.*?System::Alloc (\d+)", text, re.S)[1])
    assert allocation >= (1 + len(saved)) * 16
    assert "MapWindowPoints(p0,p$HWNDPARENT" in text
    assert "System::Free $WizardLayout" in text
    assert "MapDialogRect(p$HWNDPARENT" in text
    widths = re.findall(r"IntOp \$R0 \$FrameWidth \+ (\d+)", text)
    heights = re.findall(r"IntOp \$R1 \$FrameHeight \+ (\d+)", text)
    assert len(widths) == len(heights) == 2
    panels = re.findall(r"SetWindowPos\(p\$Dialog,p0,i(\d+),i(\d+),i(\d+),i(\d+),i0x14\)", text)
    assert len(panels) == 2
    for i, name in enumerate(("ResizePatchWizard", "ResizeCompactWizard")):
        body = text.split(f"Function {name}\n")[1].split("FunctionEnd")[0]
        controls = re.findall(r"CompactWizardItem\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+)", body)
        controls += re.findall(r"GetDlgItem \$0 \$HWNDPARENT (\d+)\s+System::Call 'user32::SetWindowPos\(p\$0,p0,i(\d+),i(\d+),i(\d+),i(\d+)", body)
        assert {item[0] for item in controls} == set(saved)
        width, height = int(widths[i]), int(heights[i])
        x, y, w, h = map(int, panels[1-i])
        assert x + w <= width and y + h <= height
        for ident, left, top, cx, cy in controls:
            assert int(left) + int(cx) <= width
            assert int(top) + int(cy) <= height
            if ident in ("1", "2", "3"):
                assert int(top) > y + h
