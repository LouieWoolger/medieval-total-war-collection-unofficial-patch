from __future__ import annotations

import hashlib
import json
import os
from datetime import datetime, timezone
from pathlib import Path
import re
import subprocess

import pefile
from test_game_data_patch import (
    HEROES_STOCK, HEROES_FIXED, NAMES_STOCK, NAMES_CYD, NAMES_KILIJ, NAMES_FIXED,
)


ROOT = Path(__file__).resolve().parents[1]
PRODUCT = json.loads((ROOT / "config" / "product.json").read_text(encoding="utf-8"))
DIST = Path(os.environ.get("MTW_RELEASE_DIRECTORY", str(ROOT / "dist")))
INSTALLER = DIST / "Unofficial Medieval Total War Collection Patch.exe"
LEGACY_UNRELEASED_INSTALLER = DIST / "Unofficial Medieval Total War Patch.exe"


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest().upper()


def test_public_root_preserves_only_the_existing_community_documents() -> None:
    assert (ROOT / "README.md").is_file()
    assert (ROOT / "LICENSE").is_file()
    for relative in (
        "THIRD_PARTY_NOTICES.md",
        "CHANGELOG.md",
        "REFERENCE_INSTALLER_AUDIT.md",
        "FINAL_INSTALLER_VERIFICATION.md",
        "RESUME_STATE.md",
        "NEXT_ACTIONS.md",
    ):
        assert not (ROOT / relative).exists(), relative
    # Ignored local notes may remain; they must not become public source inputs.
    public_docs = subprocess.run(
        ["git", "ls-files", "--cached", "--others", "--exclude-standard", "--", "docs"],
        cwd=ROOT, capture_output=True, text=True, check=True,
    )
    assert not public_docs.stdout.strip()


def test_dist_does_not_retain_obsolete_files() -> None:
    assert not LEGACY_UNRELEASED_INSTALLER.exists()
    assert not (DIST / "SOURCE_ATTRIBUTION.md").exists()


def test_build_and_test_pipeline_contains_every_release_gate() -> None:
    text = "\n".join((ROOT / name).read_text(encoding="utf-8") for name in
                     ("build.ps1", "test.ps1", "tools/build-support.ps1"))
    for required in (
        "generate-product-nsh.ps1",
        "build-credits-payloads.ps1",
        "pytest",
        "makensis",
        "test_compiled_installer.py",
        "test_sprite_exe_patch.py",
        "test_key_exe_patch.py",
        "build-release-manifest.py",
        "audit-installer.ps1",
        "SHA256SUMS.txt",
    ):
        assert required in text
    assert "build-assets" not in text
    assert "git push" not in text.lower()
    assert "gh release" not in text.lower()


def test_release_manifest_and_checksums_match_dist() -> None:
    manifest_path = DIST / "RELEASE_MANIFEST.json"
    checksums_path = DIST / "SHA256SUMS.txt"
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    assert manifest["schema"] == "unofficial-medieval-total-war-patch-release-v2"
    product = PRODUCT
    assert manifest["product"]["version"] == product["version"]
    assert manifest["product"]["sprite_component"] == product["sprite_component_name"]
    assert manifest["product"]["tutorial_component"] == product["tutorial_component_name"]
    assert manifest["product"]["parchment_component"] == product["parchment_component_name"]
    assert manifest["product"]["battle_icon_component"] == product["battle_icon_component_name"]
    assert manifest["product"]["fast_component"] == product["fast_component_name"]
    assert manifest["product"]["zoom_component"] == product["zoom_component_name"]
    assert manifest["product"]["key_component"] == product["key_component_name"]
    assert manifest["installer"]["filename"] == INSTALLER.name
    assert manifest["installer"]["sha256"] == sha256(INSTALLER)
    assert manifest["installer"]["length"] == INSTALLER.stat().st_size
    assert manifest["runtime"]["identity"] == "R299-dust-renderer-scroll-sprite-off"
    assert manifest["battle_unit_icons"]["default_installer_selection"] is True
    assert manifest["direct_scroll_executable"]["shipped_game_executable"] is False
    assert manifest["direct_sprite_executable"]["shipped_game_executable"] is False
    assert manifest["direct_sprite_executable"]["sprite_delivery"] == "direct-exe"
    assert manifest["direct_tutorial_executable"]["default_installer_selection"] is True
    assert manifest["direct_tutorial_executable"]["patch_offset"] == 0x306A5C
    assert manifest["direct_tutorial_executable"]["shipped_game_executable"] is False
    assert manifest["character_parchment"]["default_installer_selection"] is True
    assert manifest["character_parchment"]["independent_direct_executable_fix"] is True
    assert manifest["character_parchment"]["ui_only_sha256"] == (
        "1BF4B4D8123A1218E35D8D44E16ADE55ED0BDDF1A03B109299A034092524FBFA")
    assert manifest["character_parchment"]["shipped_game_executable"] is False
    character_data = manifest["character_data_corrections"]
    assert character_data["independent_component"] is True
    assert character_data["default_installer_selection"] is True
    assert character_data["shipped_game_text_files"] is False
    assert character_data["files"]["campmap/names/DEFAULT_HEROES.TXT"]["supported_input_sha256"] == [
        HEROES_STOCK, HEROES_FIXED,
    ]
    assert character_data["files"]["Loc/Eng/NAMES.TXT"]["supported_input_sha256"] == [
        NAMES_STOCK, NAMES_CYD, NAMES_KILIJ, NAMES_FIXED,
    ]
    assert character_data["files"]["campmap/names/DEFAULT_HEROES.TXT"]["installed_sha256"] == (
        "B9BB6F6000BB426736F2E113A0D05331A014C8351AB0D8C1B3FD2FE10705ADDB")
    assert character_data["files"]["Loc/Eng/NAMES.TXT"]["installed_sha256"] == (
        "3421E5FE033FF3CD9D710FFA38F465B970060C4095C56B590C22AEDFEF4A6F15")
    helper = manifest["native_helper_build"]
    assert helper["language"] == "C99"
    assert helper["compiler"]["role"] == "native-gcc"
    assert helper["cplusplus_symbols_absent"] is True
    assert "-std=c99" in helper["flags"]
    assert not any("stdc++" in record["filename"] for record in helper["static_libraries"])
    assert helper["target"] == "i686-w64-mingw32"
    assert helper["helper"]["machine"] == "i386"
    assert helper["helper"]["clr_header_absent"] is True
    assert helper["helper"]["external_runtime_required"] is False
    assert manifest["uninstaller"]["bundled_engine"] == ["medieval_fix_patcher.exe"]
    audit = json.loads((DIST / "INSTALLER_AUDIT.json").read_text(encoding="utf-8-sig"))
    assert audit["native_helper"]["sha256"] == helper["helper"]["sha256"]
    assert audit["uninstaller"]["native_helper"]["sha256"] == helper["helper"]["sha256"]
    assert manifest["uninstaller"]["sha256"] == audit["uninstaller"]["embedded_sha256"]
    nsis_tools = {record["role"]: record for record in manifest["tools"]["executables"]}
    assert nsis_tools["nsis-compiler"]["filename"] == "makensis.exe"
    assert nsis_tools["nsis-stub"]["filename"] == "lzma_solid-x86-unicode"
    for name in ("System.dll", "nsDialogs.dll"):
        tool = nsis_tools["nsis-plugin-" + name]
        assert audit["nsis_plugins"][name] == {"sha256": tool["sha256"], "length": tool["length"]}
    assert audit["uninstaller"]["nsis_plugins"] == audit["nsis_plugins"]
    assert helper["helper"]["subsystem_version"] == [5, 1]
    assert helper["helper"]["named_imports"] and helper["helper"]["delay_imports"] == {}
    assert "src/medieval_fix_patcher.c" in helper["source_inputs"]
    assert not any(name.endswith(".cpp") for name in helper["source_inputs"])
    assert audit["uninstaller"]["engine_and_payload_match_source"] is True
    for name, record in helper["source_inputs"].items():
        assert record == manifest["source"]["files"][name]
    if os.environ.get("MTW_TEST_NATIVE_HELPER"):
        assert sha256(Path(os.environ["MTW_TEST_NATIVE_HELPER"])) == helper["helper"]["sha256"]
    report_directory = os.environ.get("MTW_TEST_REPORT_DIRECTORY")
    for stage in ("project_contracts", "native_guard", "sprite_exe", "lifecycle", "compiled_installer", "legacy_migration",
                  "legacy_cpp", "legacy_v2", "historical_state", "release_hygiene"):
        record = manifest["validation"][stage]
        assert record["status"] in {"pass", "pass-with-skips", "not-run", "incomplete", "fail"}
        count_fields = ("tests", "passed", "skipped", "failures", "errors")
        if record["status"] == "not-run":
            assert all(record[key] is None for key in (*count_fields, "report", "report_sha256"))
            assert record["reason"]
            continue
        assert all(type(record[key]) is int and record[key] >= 0 for key in count_fields)
        assert record["tests"] == sum(record[key] for key in count_fields[1:])
        if record["status"] in {"pass", "pass-with-skips"}:
            assert record["failures"] == record["errors"] == 0
            assert record["passed"] > 0
        if record["status"] == "pass":
            assert record["skipped"] == 0
        if record["status"] == "incomplete":
            assert record["passed"] == record["failures"] == record["errors"] == 0
        assert Path(record["report"]).name == record["report"]
        assert re.fullmatch(r"[0-9A-F]{64}", record["report_sha256"])
        if report_directory:
            assert sha256(Path(report_directory) / record["report"]) == record["report_sha256"]
    assert isinstance(manifest["source"]["working_tree_dirty"], bool)
    for relative, record in manifest["source"]["files"].items():
        assert not Path(relative).is_absolute() and ".." not in Path(relative).parts
        assert sha256(ROOT / relative) == record["sha256"]
        assert (ROOT / relative).stat().st_size == record["length"]
    assert re.fullmatch(r"[0-9A-F]{64}", manifest["source"]["aggregate_sha256"])
    expected_default = json.loads((ROOT / "vendor/runtime/payload-manifest-scroll-sprite-off.json").read_text(encoding="utf-8"))
    assert manifest["runtime"]["files"]["D3D9.dll"] == expected_default["files"]["D3D9.dll"]
    r185 = manifest["validation"]["r185_build"]
    assert r185["status"] in {"pass", "not-run"}
    if r185["status"] == "not-run":
        assert r185["reason"] == "No R185 rebuild evidence was supplied."
    for section, binary, payload_name in (
        ("runtime", "D3D9-scroll-sprite-off.dll", "payload-manifest-scroll-sprite-off.json"),
    ):
        expected = json.loads((ROOT / "vendor" / "runtime" / payload_name).read_text(encoding="utf-8"))
        assert manifest[section]["files"]["D3D9.dll"] == expected["files"]["D3D9.dll"]
        if r185["status"] == "pass":
            assert r185["runtime_variants"][binary]["matches_packaged_runtime"] is True
    for key, binary, payload_name in (
        ("terrain_proxy", "D3D9-scroll-sprite-off-fast.dll", "payload-manifest-scroll-sprite-off-fast.json"),
        ("standalone_proxy", "D3D9-fast-only.dll", "payload-manifest-fast-only.json"),
    ):
        expected = json.loads((ROOT / "vendor" / "runtime" / payload_name).read_text(encoding="utf-8"))
        assert manifest["fast_computer_moves"][key] == expected["files"]["D3D9.dll"]
        if r185["status"] == "pass":
            assert r185["runtime_variants"][binary]["matches_packaged_runtime"] is True
    assert manifest["fast_computer_moves"]["optional"] is True
    assert manifest["fast_computer_moves"]["shipped_game_text_file"] is False
    assert manifest["keep_campaign_zoom"]["optional"] is True
    assert manifest["keep_campaign_zoom"]["default_installer_selection"] is False
    assert manifest["keep_campaign_zoom"]["in_game_default_enabled"] is False
    zoom_names = (
        "scroll-sprite-off-zoom", "scroll-sprite-off-fast-zoom",
        "scroll-sprite-off-icon-off-zoom", "scroll-sprite-off-fast-icon-off-zoom",
        "zoom-only", "fast-only-zoom", "icon-only-zoom", "fast-icon-zoom",
    )
    assert set(manifest["keep_campaign_zoom"]["runtime_variants"]) == set(zoom_names)
    for name in zoom_names:
        expected = json.loads((ROOT / "vendor" / "runtime" /
                               f"payload-manifest-{name}.json").read_text(encoding="utf-8"))
        assert manifest["keep_campaign_zoom"]["runtime_variants"][name] == expected["files"]["D3D9.dll"]
    assert manifest["validation"]["zoom_build"]["status"] in {"pass", "not-run"}
    assert manifest["validation"]["legacy_proxy_bytes"]["status"] == "pass"
    assert manifest["validation"]["legacy_proxy_bytes"]["variant_count"] == 15
    assert manifest["validation"]["credits_build"]["status"] == "pass"
    assert manifest["validation"]["credits_build"]["variant_count"] == 16
    assert manifest["credits_illustration"]["default_installer_selection"] is True
    assert manifest["credits_illustration"]["independent_proxy"] is True
    assert len(manifest["credits_illustration"]["runtime_variants"]) == 16
    assert manifest["keybinding_customisation"] == {
        "optional": True,
        "default_installer_selection": False,
        "independent_direct_executable_fix": True,
        "preview": "keybinding-customisation.bmp",
        "shipped_game_executable": False,
    }
    assert manifest["runtime"]["dgvoodoo_version"] == "2.87.5"
    assert manifest["supported_executable_sha256"] == "23724B034F8C97094CECD5560F053864A475A88ADAD077C046B2BEB79331ACE5"
    variants = manifest["supported_executable_variants"]
    assert len(variants) == 384
    assert len({entry["sha256"] for entry in variants}) == 384
    assert sum(entry["ui"] for entry in variants) == 192
    assert sum(entry["economy"] for entry in variants) == 192
    assert sum(entry["key"] for entry in variants) == 256
    assert sum(entry["key_previous"] for entry in variants) == 128
    assert {entry["checksum_style"] for entry in variants} == {"base", "retain", "zero", "recompute"}
    assert {entry["sha256"] for entry in variants if entry["scroll"] is False and
            entry["sprite"] is False and entry["tutorial"] is False and entry["ui"] is False and
            entry["economy"] is False and entry["key"] is False and
            entry["checksum_style"] == "recompute"} == {
                "9FDA59114FB470C6E2E65AC37019D044BB775EF4B76E00E6585D790B129E3710"}
    sums = checksums_path.read_text(encoding="utf-8").splitlines()
    parsed = {line.split("  ", 1)[1]: line.split("  ", 1)[0] for line in sums if "  " in line}
    assert parsed[INSTALLER.name] == sha256(INSTALLER)
    assert parsed["RELEASE_MANIFEST.json"] == sha256(manifest_path)
    minhook_license = DIST / "MinHook-LICENSE.txt"
    expected_license = sha256(ROOT / "vendor/dust-fidelity/minhook/LICENSE.txt")
    assert parsed[minhook_license.name] == sha256(minhook_license) == expected_license
    assert manifest["documentation"][minhook_license.name]["sha256"] == expected_license


def version_strings(path: Path) -> dict[str, str]:
    pe = pefile.PE(str(path), fast_load=False)
    values: dict[str, str] = {}
    for file_info in getattr(pe, "FileInfo", []):
        for entry in file_info:
            if entry.Key == b"StringFileInfo":
                for table in entry.StringTable:
                    values.update({key.decode(): value.decode() for key, value in table.entries.items()})
    return values


def test_installer_pe_metadata_is_complete() -> None:
    values = version_strings(INSTALLER)
    assert values["ProductName"] == "Unofficial Medieval: Total War Collection Patch"
    assert values["FileDescription"] == "Unofficial Medieval: Total War Collection Patch Setup"
    assert values["CompanyName"] == "Louie Woolger"
    assert values["FileVersion"] == values["ProductVersion"] == PRODUCT["version"]
    assert values["LegalCopyright"] == "Copyright 2026 Louie Woolger"


def test_embedded_archive_contains_only_declared_runtime_and_ui_material() -> None:
    seven_zip = os.environ.get("SEVENZIP_EXE")
    if not seven_zip:
        raise AssertionError("SEVENZIP_EXE is required for the embedded-content audit")
    result = subprocess.run([seven_zip, "l", "-slt", str(INSTALLER)], text=True, capture_output=True, timeout=60)
    assert result.returncode == 0, result.stderr
    paths = [line.split(" = ", 1)[1] for line in result.stdout.splitlines() if line.startswith("Path = $PLUGINSDIR")]
    lowered = "\n".join(paths).lower()
    for required in (
        "medieval_fix_patcher.exe",
        "payload-scroll-sprite-off\\payload-manifest.json",
        "payload-scroll-sprite-off\\d3d9.dll",
        "payload-scroll-sprite-off\\dgvoodoo_d3d9.dll",
        "payload-scroll-sprite-off\\ddraw.dll",
        "payload-scroll-sprite-off\\d3dimm.dll",
        "payload-scroll-sprite-off\\dgvoodoo.conf",
        "payload-scroll-sprite-off-fast\\d3d9.dll",
        "payload-fast-only\\d3d9.dll",
        "payload-zoom-only\\d3d9.dll",
        "payload-fast-only-zoom\\d3d9.dll",
        "payload-icon-only-zoom\\d3d9.dll",
        "payload-fast-icon-zoom\\d3d9.dll",
        "payload-scroll-sprite-off-zoom\\d3d9.dll",
        "payload-scroll-sprite-off-fast-zoom\\d3d9.dll",
        "payload-scroll-sprite-off-icon-off-zoom\\d3d9.dll",
        "payload-scroll-sprite-off-fast-icon-off-zoom\\d3d9.dll",
        "compatibility.bmp",
        "campaign-scrolling.bmp",
        "character-parchment.bmp",
        "name-and-title.bmp",
        "sprite-clipping.bmp",
        "campaign-tutorial-resolution.bmp",
        "fast-computer-moves.bmp",
        "unit-balance.bmp",
        "campaign-zoom-option.bmp",
        "keybinding-customisation.bmp",
    ):
        assert required in lowered
    assert "payload-scroll-off\\" not in lowered
    for forbidden in ("medieval_tw.exe", "medieval.cfg", "~tmp.vrp", ".pdb", ".vrp", "worklog", "capture", ".ps1", ".cs", "powershell"):
        assert forbidden not in lowered


def test_distributed_runtime_and_public_files_have_no_private_paths_or_shogun_branding() -> None:
    public_files = [
        ROOT / "installer.nsi",
        ROOT / "installer-support.nsh",
        ROOT / "installer-uninstall.nsh",
        *sorted((ROOT / "src").glob("*.ps1")),
        *sorted((ROOT / "src").glob("*.cs")),
        *sorted((ROOT / "src").glob("*.c")), *sorted((ROOT / "src").glob("*.cpp")),
        *sorted((ROOT / "src").glob("*.h")),
        *sorted((ROOT / "src").glob("*.rc")),
        *sorted((ROOT / "src").glob("*.manifest")),
        ROOT / "config" / "product.json",
        ROOT / "README.md",
        ROOT / "build.ps1",
        ROOT / "test.ps1",
        ROOT / "tools" / "audit-installer.ps1",
        ROOT / "tools" / "build-release-manifest.py",
        DIST / "RELEASE_MANIFEST.json",
    ]
    combined = "\n".join(path.read_text(encoding="utf-8", errors="replace") for path in public_files).lower()
    private_root = str(ROOT).lower()
    private_home = str(Path.home()).lower()
    for forbidden in (private_root, private_home, "shogunm.exe", "total war shogun"):
        assert forbidden not in combined

    binary = INSTALLER.read_bytes()
    for forbidden in (
        str(ROOT).encode(),
        str(ROOT).encode("utf-16le"),
        str(Path.home()).encode(),
        str(Path.home()).encode("utf-16le"),
    ):
        assert forbidden not in binary


def test_public_tree_has_no_ai_tooling_attribution() -> None:
    forbidden = (
        "chat" + "gpt",
        "open" + "ai",
        "co" + "dex",
        "clau" + "de",
        "co" + "pilot",
        "language " + "model",
        "generated by " + "ai",
        "super" + "powers",
    )
    excluded = {Path(__file__).resolve(), ROOT / "README.md", ROOT / "LICENSE"}
    text_suffixes = {".c", ".cpp", ".h", ".hlsl", ".json", ".nsi", ".nsh", ".ps1", ".py", ".txt", ".rc", ".manifest"}
    for path in ROOT.rglob("*"):
        if (
            not path.is_file()
            or path.resolve() in excluded
            or ".git" in path.parts
            or "dist" in path.parts
            or "artifacts" in path.parts
            or path.suffix.lower() not in text_suffixes
        ):
            continue
        text = path.read_text(encoding="utf-8", errors="replace").lower()
        for marker in forbidden:
            assert marker not in text, f"{marker}: {path.relative_to(ROOT)}"


def test_no_remote_publish_or_install_time_download_commands() -> None:
    source_files = [
        ROOT / "installer.nsi",
        ROOT / "installer-support.nsh",
        ROOT / "installer-uninstall.nsh",
        *sorted((ROOT / "src").glob("*.ps1")),
        *sorted((ROOT / "src").glob("*.cs")),
        *sorted((ROOT / "src").glob("*.c")), *sorted((ROOT / "src").glob("*.cpp")),
        *sorted((ROOT / "src").glob("*.h")),
        *sorted((ROOT / "src").glob("*.rc")),
        *sorted((ROOT / "src").glob("*.manifest")),
        ROOT / "build.ps1",
        ROOT / "test.ps1",
        *sorted((ROOT / "tools").glob("*.ps1")),
        *sorted((ROOT / "tools").glob("*.py")),
    ]
    combined = "\n".join(path.read_text(encoding="utf-8", errors="replace") for path in source_files).lower()
    for forbidden in (
        "git push",
        "gh repo create",
        "gh release",
        "invoke-webrequest",
        "downloadfile",
        "start-bitstransfer",
        "nsisdl::",
        "inetc::",
    ):
        assert forbidden not in combined


def test_setup_and_uninstaller_embed_exact_selfcontained_native_helper(tmp_path: Path) -> None:
    import importlib.util

    helper_path = os.environ.get("MTW_TEST_NATIVE_HELPER")
    assert helper_path, "MTW_TEST_NATIVE_HELPER must identify the compiled input"
    seven_zip = os.environ.get("SEVENZIP_EXE")
    assert seven_zip, "SEVENZIP_EXE is required"
    expected = sha256(Path(helper_path))
    definition = importlib.util.spec_from_file_location("release_manifest", ROOT / "tools/build-release-manifest.py")
    module = importlib.util.module_from_spec(definition)
    definition.loader.exec_module(module)
    setup_root = tmp_path / "setup"
    subprocess.run([seven_zip, "x", str(INSTALLER), "-o" + str(setup_root), "-y"],
                   capture_output=True, text=True, check=True, timeout=60)
    plugins = setup_root / "$PLUGINSDIR"
    uninstaller = plugins / "Uninstall Unofficial Medieval Patch.exe"
    uninstaller_versions = version_strings(uninstaller)
    assert uninstaller_versions["FileVersion"] == uninstaller_versions["ProductVersion"] == PRODUCT["version"]
    removal_root = tmp_path / "removal"
    subprocess.run([seven_zip, "x", str(uninstaller), "-o" + str(removal_root), "-y"],
                   capture_output=True, text=True, check=True, timeout=60)
    assert (plugins / "payload-scroll-sprite-off" / "D3D9.dll").is_file()
    assert sha256(plugins / "MinHook-LICENSE.txt") == sha256(ROOT / "vendor/dust-fidelity/minhook/LICENSE.txt")
    assert not any(entry.is_dir() for entry in (removal_root / "$PLUGINSDIR").iterdir())
    for directory in (plugins, removal_root / "$PLUGINSDIR"):
        native = directory / "medieval_fix_patcher.exe"
        assert sha256(native) == expected
        report = module.audit_native_helper(native)
        assert report["execution_level"] == "asInvoker"
        assert report["file_version"] == PRODUCT["version"]
        assert report["clr_header_absent"] and not report["external_runtime_required"]
        assert report["subsystem_version"] == [5, 1]
        assert report["named_imports"] and report["delay_imports"] == {}
        assert len(list(directory.rglob("medieval_fix_patcher.exe"))) == 1
        assert not list(directory.rglob("*.ps1"))
        assert not list(directory.rglob("*.cs"))
        assert sha256(directory / "MinGW-w64-runtime.txt") == sha256(ROOT / "licenses/MinGW-w64-runtime.txt")


def test_native_helper_has_reproducible_timestamps() -> None:
    helper_path = os.environ.get("MTW_TEST_NATIVE_HELPER")
    assert helper_path, "MTW_TEST_NATIVE_HELPER must identify the compiled input"
    with pefile.PE(str(Path(helper_path)), fast_load=True) as pe:
        assert pe.FILE_HEADER.TimeDateStamp == 0
    assert datetime.fromtimestamp(Path(helper_path).stat().st_mtime, timezone.utc) == datetime(
        2000, 1, 1, tzinfo=timezone.utc
    )


def test_native_helper_audit_rejects_wrong_machine_clr_import_and_elevation(tmp_path: Path) -> None:
    import importlib.util
    import struct
    import pytest

    helper = Path(os.environ["MTW_TEST_NATIVE_HELPER"])
    definition = importlib.util.spec_from_file_location("release_manifest_negative", ROOT / "tools/build-release-manifest.py")
    module = importlib.util.module_from_spec(definition)
    definition.loader.exec_module(module)
    original = helper.read_bytes()
    with pefile.PE(data=original) as pe:
        machine_offset = pe.FILE_HEADER.get_field_absolute_offset("Machine")
        clr_offset = pe.OPTIONAL_HEADER.DATA_DIRECTORY[14].get_field_absolute_offset("VirtualAddress")
        import_offset = pe.get_offset_from_rva(pe.DIRECTORY_ENTRY_IMPORT[0].struct.Name)
    mutations = {}
    wrong_machine = bytearray(original)
    struct.pack_into("<H", wrong_machine, machine_offset, 0x8664)
    mutations["machine"] = wrong_machine
    clr = bytearray(original)
    struct.pack_into("<I", clr, clr_offset, 1)
    mutations["clr"] = clr
    dependency = bytearray(original)
    dependency[import_offset:import_offset + 9] = b"evil.dll\0"
    mutations["dependency"] = dependency
    assert b'asInvoker' in original
    mutations["elevation"] = original.replace(b'asInvoker', b'requireAd')
    for name, data in mutations.items():
        changed = tmp_path / (name + ".exe")
        changed.write_bytes(data)
        with pytest.raises(ValueError):
            module.audit_native_helper(changed)
