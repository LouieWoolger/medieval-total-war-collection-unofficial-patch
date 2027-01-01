"""Real helper checks for the opt-in build with a supported disposable game."""
from pathlib import Path
import os
import stat

import pytest

if not os.getenv("MTW_NATIVE_PACKAGE_DIR"):
    pytest.skip("Native installer package not supplied", allow_module_level=True)

import test_c_backend_lifecycle as lifecycle
from test_lifecycle import STATE, digest, games, read_receipt, registry, relevant


@pytest.fixture
def package(monkeypatch):
    build = Path(os.environ["MTW_NATIVE_PACKAGE_DIR"])
    helper = build / "medieval_fix_patcher.exe"
    payload = (build / "native-payload" / "extracted" / "$PLUGINSDIR" /
               "payload-scroll-sprite-off")
    assert helper.is_file() and (payload / "D3D9.dll").is_file()
    monkeypatch.setattr(lifecycle, "PAYLOAD", payload)
    return helper


def test_readonly_targets_refused_before_publication(package, games):
    game = games()
    save = game / "SaveGames/personal.cpg"
    original = relevant(game)

    def readonly(path):
        return path.stat().st_file_attributes & stat.FILE_ATTRIBUTE_READONLY

    def refuse(target, operation):
        before, entry = relevant(game), registry(game)
        receipt = game / STATE / "install-manifest.json"
        saved = receipt.read_bytes() if receipt.exists() else None
        target.chmod(stat.S_IREAD)
        try:
            process, report = lifecycle.call(package, game, operation)
            assert process.returncode == 2 and report["code"] == "file_read_only"
            assert readonly(target) and relevant(game) == before and registry(game) == entry
            assert not list(game.rglob(".mtw-before-*"))
            assert (receipt.read_bytes() if receipt.exists() else None) == saved
        finally:
            target.chmod(stat.S_IREAD | stat.S_IWRITE)

    save.chmod(stat.S_IREAD)
    try:
        refuse(game / "Medieval_TW.exe", "Install")
        lifecycle.require_ok(lifecycle.call(package, game))
        refuse(game / "D3D9.dll", "Restore")
        lifecycle.require_ok(lifecycle.call(package, game, "Restore"))
        assert readonly(save) and relevant(game) == original and not registry(game)
    finally:
        save.chmod(stat.S_IREAD | stat.S_IWRITE)


def test_incomplete_campaign_data_after_xl_removal(package, games):
    game = games()
    for name in ("VIKINGS_UNIT_PROD.TXT", "CRUSADERS_UNIT_PROD11.TXT"):
        (game / name).write_bytes(b"surviving local table")
    baseline = relevant(game)
    for op in ("Inspect", "Install"):
        process, report = lifecycle.call(package, game, op)
        assert process.returncode == 2 and report["code"] == "campaign_data_missing"
        assert relevant(game) == baseline and not registry(game) and not (game / STATE).exists()
    # An unrelated mod may replace a table. Do not require stock hashes.
    marker = game / "regowner_table"
    marker.write_bytes(b"replacement")
    lifecycle.require_ok(lifecycle.call(package, game))
    marker.unlink()
    patched = relevant(game)
    for op in ("Verify", "Install"):
        process, report = lifecycle.call(package, game, op)
        assert process.returncode == 2 and report["code"] == "campaign_data_missing"
        assert relevant(game) == patched
    lifecycle.require_ok(lifecycle.call(package, game, "Restore"))
    assert relevant(game) == baseline and not registry(game)
    assert (game / "VIKINGS_UNIT_PROD.TXT").read_bytes() == b"surviving local table"


def test_settings_without_wrapper(package, games):
    game = games()
    config = game / "dgVoodoo.conf"
    original = b"private settings\x00\xff"
    config.write_bytes(original)
    baseline = relevant(game)
    process, _ = lifecycle.call(package, game, fault="crash:after-file-0")
    assert process.returncode == 97
    for operation in ("Install", "Verify", "Install", "Verify"):
        lifecycle.require_ok(lifecycle.call(package, game, operation))
        assert config.read_bytes() == original
        assert digest(game / "D3D9.dll") == digest(lifecycle.PAYLOAD / "D3D9.dll")
        assert not any((game / name).exists() for name in ("D3D8.dll", "dgVoodoo_D3D9.dll", "DDraw.dll", "D3DImm.dll"))
    receipt = read_receipt(game)
    assert not receipt["locked_settings"]
    record = receipt["files"]["dgVoodoo.conf"]
    assert record["installed_sha256"] == record["original_sha256"] == digest(config)
    assert not record["sidecar_created"]
    config.write_bytes(b"subsequent external change")
    process, report = lifecycle.call(package, game)
    assert process.returncode == 2 and report["code"] == "wrapper_conflict"
    assert config.read_bytes() == b"subsequent external change"
    config.write_bytes(original)
    lifecycle.require_ok(lifecycle.call(package, game, "Restore"))
    assert relevant(game) == baseline and not registry(game)


@pytest.mark.parametrize("wrapper", ["D3D9.dll", "dgVoodoo_D3D9.dll", "DDraw.dll", "D3DImm.dll", "D3D8.dll"])
def test_settings_do_not_authorize_wrappers(package, games, wrapper):
    game = games()
    (game / "dgVoodoo.conf").write_bytes(b"personal")
    (game / wrapper).write_bytes(b"external")
    before = relevant(game)
    process, report = lifecycle.call(package, game)
    assert process.returncode == 2
    assert report["code"] in {"wrapper_conflict", "d3d8_conflict"}
    assert relevant(game) == before and not (game / STATE).exists() and not registry(game)
    assert (game / wrapper).read_bytes() == b"external"


@pytest.mark.skipif(not os.getenv("MTW_NATIVE_INSTALLER"), reason="requires the compiled native setup")
@pytest.mark.parametrize("mask", range(8))
@pytest.mark.parametrize("key_fix", [False, True])
def test_native_setup_always_applies_required_patch_and_only_requested_options(games, mask, key_fix):
    import test_compiled_installer as compiled
    from test_lifecycle import PRODUCT, UNINSTALL

    setup = Path(os.environ["MTW_NATIVE_INSTALLER"])
    game = games("Native setup")
    initial = compiled.snapshot(game)
    options = ("fast_moves", "zoom", "economy")
    wanted = {name: bool(mask & (1 << i)) for i, name in enumerate(options)}
    # Older silent flags must not split the required patch.
    result = compiled.run_installer(
        game, installer_path=setup, terrain_fix=False, scroll_fix=False, sprite_fix=False,
        tutorial_fix=False, battle_icon_fix=False, parchment_fix=False, name_fix=False,
        credits_fix=False, key_fix=key_fix, **{name + "_fix": enabled for name, enabled in wanted.items()})
    assert result.returncode == 0, result.stdout
    receipt = read_receipt(game)
    for name in ("terrain", "scroll", "sprite", "tutorial", "battle_icon", "parchment",
                 "name", "marriage_title", "credits_flash", "key"):
        assert receipt[name + "_fix_enabled"] is True
    for name, enabled in wanted.items():
        assert receipt[name + "_fix_enabled"] is enabled
    # Verify the current keybinding patch on disk, including with 120-man balance.
    expected = [v["sha256"] for v in compiled.executable_variants()
                if all(v[k] for k in ("scroll", "sprite", "tutorial", "ui", "key"))
                and not v["key_previous"] and not v["laa"] and v["checksum_style"] == "base"
                and v["economy"] == wanted["economy"]]
    assert expected == [compiled.sha256(game / "Medieval_TW.exe")]
    variant = "payload-scroll-sprite-off" + ("-fast" if wanted["fast_moves"] else "")
    variant += ("-zoom" if wanted["zoom"] else "") + "-credits"
    extracted = Path(os.environ["MTW_NATIVE_PACKAGE_DIR"]) / "native-payload/extracted/$PLUGINSDIR"
    assert digest(game / "D3D9.dll") == digest(extracted / variant / "D3D9.dll")
    assert registry(game)["DisplayVersion"] == PRODUCT["version"] == receipt["installer_version"]
    # Omitted switches must keep the receipt. An explicit switch wins
    # without changing either of the other installed choices.
    if not key_fix:
        assert compiled.run_installer(game, installer_path=setup).returncode == 0
        kept = read_receipt(game)
        for name, enabled in wanted.items():
            assert kept[name + "_fix_enabled"] is enabled
        assert compiled.run_installer(game, installer_path=setup,
                                      fast_moves_fix=not wanted["fast_moves"]).returncode == 0
        changed = read_receipt(game)
        assert changed["fast_moves_fix_enabled"] is not wanted["fast_moves"]
        for name in ("zoom", "economy"):
            assert changed[name + "_fix_enabled"] is wanted[name]
    compiled.assert_registration(game)
    assert compiled.run_uninstaller(game, registered=True).returncode == 0
    assert compiled.snapshot(game) == initial and not registry(game)
    assert not (game / UNINSTALL).exists() and not (game / STATE).exists()


def test_moved_installation_explains_recovery_without_writing(package, games):
    import shutil
    import subprocess

    game = games()
    original = relevant(game)
    lifecycle.require_ok(lifecycle.call(package, game))
    try:
        duplicate = shutil.copytree(game, game.parent / "Moved game")
        installed = relevant(game)
        copied = relevant(duplicate)
        result = subprocess.run(
            [str(package), "--operation", "Inspect", "--target", str(duplicate),
             "--payload", str(lifecycle.PAYLOAD), "--version", lifecycle.PRODUCT["version"],
             "--output", "Human"],
            capture_output=True, text=True, encoding="utf-8", timeout=90)
        assert result.returncode == 2, result.stdout
        assert "PLAYER0 The game was moved or copied after it was patched." in result.stdout
        assert relevant(duplicate) == copied and relevant(game) == installed
        assert not registry(duplicate)
    finally:
        lifecycle.require_ok(lifecycle.call(package, game, "Restore"))
    assert relevant(game) == original and not registry(game)


@pytest.mark.skipif(not os.getenv("MTW_NATIVE_INSTALLER"), reason="requires compiled setup")
def test_silent_target_never_falls_back_to_other_game(games):
    import shutil
    import subprocess
    import test_compiled_installer as compiled

    decoy = games("Other install")
    chosen = games("Kingdom of Łódź")
    setup = decoy / "Setup.exe"
    shutil.copyfile(os.environ["MTW_NATIVE_INSTALLER"], setup)
    before, initial = relevant(decoy), relevant(chosen)
    log = chosen.parent / "logs"

    def silent(*args):
        result = subprocess.run([setup, "/S", "/LOGDIR=" + str(log), *args],
                                cwd=decoy, timeout=60)
        assert relevant(decoy) == before and not registry(decoy)
        return result.returncode

    for options in ([], ["/D="], ["/D=" + str(chosen.parent / "Missing folder")],
                    ["/D=" + str(chosen), "/D=" + str(decoy)]):
        assert silent(*options) == 2
        assert relevant(chosen) == initial and not registry(chosen)
    # INSTDIR silently removes these characters. Neither syntax may
    # redirect a typo to a valid game, including a registered one.
    for bad in '?*|<>':
        invalid = str(chosen.with_name(chosen.name[:3] + bad + chosen.name[3:]))
        for command in (["/D=" + invalid], None):
            if command is not None:
                assert silent(*command) == 2
            else:
                raw = subprocess.list2cmdline([str(setup), "/S"]) + " /D=" + invalid
                assert subprocess.run(raw, executable=str(setup), cwd=decoy, timeout=60).returncode == 2
            assert relevant(chosen) == initial and not registry(chosen)
            assert relevant(decoy) == before and not registry(decoy)
    # subprocess quotes the entire /D= switch when the path contains spaces.
    assert silent("/D=" + str(chosen)) == 0
    assert Path(read_receipt(chosen)["target_directory"]) == chosen
    assert compiled.run_uninstaller(chosen, registered=True).returncode == 0
    assert relevant(chosen) == initial and not registry(chosen)


def test_unlaunchable_removal_path_rejected_before_install(package, games, tmp_path):
    from test_lifecycle import UNINSTALL

    # Include the separator but exclude the terminating NUL.
    length = 260 - len(UNINSTALL) - 1
    game = games("x" * (length - len(str(tmp_path)) - 1))
    assert len(str(game / UNINSTALL)) == 260
    before = relevant(game)
    process, report = lifecycle.call(package, game)
    assert process.returncode == 2 and report["code"] == "remover_path_too_long"
    assert relevant(game) == before and not (game / STATE).exists() and not registry(game)


@pytest.mark.skipif(not os.getenv("MTW_NATIVE_INSTALLER") or not os.getenv("MTW_XL30_DIRECTORY"),
                    reason="requires native setup and the extracted English XL 3.0 data")
@pytest.mark.parametrize("mod_first", [True, False])
def test_native_xl30_restores_the_mod_in_either_install_order(games, mod_first):
    import test_compiled_installer as compiled

    setup = Path(os.environ["MTW_NATIVE_INSTALLER"])
    game = games("XL test")
    original = digest(game / "Medieval_TW.exe")
    if not mod_first:
        assert compiled.run_installer(game, installer_path=setup).returncode == 0
    root = Path(os.environ["MTW_XL30_DIRECTORY"])
    paths = ("Loc/Eng/CHANGES.TXT", "campmap/names/DEFAULT_HEROES.TXT",
             "Loc/Eng/NAMES.TXT", "Loc/Eng/DEFAULT_REGION_SPECIFIC.TXT")
    expected = {name: (root / name).read_bytes() for name in paths}
    for name, data in expected.items():
        (game / name).write_bytes(data)
    for enabled in (True, False):
        install = compiled.run_installer(game, installer_path=setup, fast_moves_fix=enabled,
                                         zoom_fix=enabled, economy_fix=enabled)
        assert install.returncode == 0, install.stdout
        receipt = read_receipt(game)
        for name in paths:
            record = receipt["files"][name]
            assert record["original_sha256"] == digest(root / name)
            assert record["installed_sha256"] == digest(game / name)
        assert (game / paths[2]).read_bytes() != expected[paths[2]]
    assert compiled.run_uninstaller(game, registered=True).returncode == 0
    assert all((game / name).read_bytes() == data for name, data in expected.items())
    assert digest(game / "Medieval_TW.exe") == original
    assert not (game / STATE).exists() and not registry(game)


@pytest.mark.skipif(not os.getenv("MTW_NATIVE_INSTALLER") or not os.getenv("MTW_RESHADE_DIRECTORY"),
                    reason="requires native setup and standard ReShade 6.9.0 and 6.9.1 x86 files")
@pytest.mark.parametrize("upgrade", [True, False])
def test_native_reshade_original_and_updated_sibling_survive_removal(games, upgrade):
    import test_compiled_installer as compiled

    root = Path(os.environ["MTW_RESHADE_DIRECTORY"])
    old, new = [(root / ("ReShade_Setup_6.9." + n) / "ReShade32.dll").read_bytes() for n in "01"]
    assert old != new
    setup = Path(os.environ["MTW_NATIVE_INSTALLER"])
    game = games("ReShade test")
    entry = game / "D3D9.dll"
    sibling = game / "ReShade32.dll"
    entry.write_bytes(old)
    settings = game / "ReShade.ini"
    settings.write_bytes(b"existing preset \xff")
    assert compiled.run_installer(game, installer_path=setup).returncode == 0
    assert entry.read_bytes() != old and sibling.read_bytes() == old
    if upgrade:
        sibling.write_bytes(new)
    assert compiled.run_installer(game, installer_path=setup, zoom_fix=True).returncode == 0
    assert sibling.read_bytes() == (new if upgrade else old)
    assert compiled.run_uninstaller(game, registered=True).returncode == 0
    assert entry.read_bytes() == old
    if upgrade:
        assert sibling.read_bytes() == new
    else:
        assert not sibling.exists()
    assert settings.read_bytes() == b"existing preset \xff"
    assert not (game / STATE).exists() and not registry(game)


def test_native_restore_without_output_handle_is_a_completed_warning(package, games):
    import subprocess

    game = games("No output handle")
    baseline = relevant(game)
    lifecycle.require_ok(lifecycle.call(package, game))
    startup = subprocess.STARTUPINFO()
    startup.dwFlags |= subprocess.STARTF_USESTDHANDLES
    startup.hStdInput = startup.hStdOutput = startup.hStdError = 0
    # CREATE_NO_WINDOW can supply a writable console handle on Windows 10.
    # Detach so the missing stdout path is actually exercised.
    process = subprocess.run([str(package), "--operation", "Restore", "--target", str(game),
                              "--payload", str(lifecycle.PAYLOAD), "--version", "1.0.0"],
                             startupinfo=startup, creationflags=subprocess.DETACHED_PROCESS, timeout=60)
    assert process.returncode == 4
    assert relevant(game) == baseline and not registry(game)
    assert not (game / STATE).exists()


@pytest.mark.parametrize("wrapper", [False, True])
def test_replacement_without_receipt_keeps_loose_original(package, games, wrapper):
    game = games()
    exe = game / "Medieval_TW.exe"
    proxy = game / "D3D9.dll"
    original = exe.read_bytes()
    lifecycle.require_ok(lifecycle.call(package, game))
    patched, dll = exe.read_bytes(), proxy.read_bytes()
    lifecycle.require_ok(lifecycle.call(package, game, "Restore"))
    assert original == exe.read_bytes() != patched
    loose = game / ".mtw-before-0000BE88-01DD96609642882B-00000045"
    loose.write_bytes(original)
    loose.chmod(stat.S_IREAD)
    try:
        exe.write_bytes(patched)
        if wrapper:
            proxy.write_bytes(dll)
        before = relevant(game)
        for operation in ("Inspect", "Install"):
            child, row = lifecycle.call(package, game, operation)
            assert child.returncode == 2 and row["code"] == "untracked_replacement"
            assert relevant(game) == before and not registry(game)
            assert loose.read_bytes() == original and exe.read_bytes() == patched
            assert loose.stat().st_file_attributes & stat.FILE_ATTRIBUTE_READONLY
            assert not (game / STATE / "install-manifest.json").exists()
    finally:
        loose.chmod(stat.S_IREAD | stat.S_IWRITE)


def test_c91_upgrade_table():
    """Pin all 16 verified C91 hash and size pairs in receipt index order."""
    import hashlib
    import re

    source = Path(__file__).resolve().parents[1] / "include" / "native_c91.h"
    entries = re.findall(r'\{"([0-9A-F]{64})",\s*(\d+)u\}', source.read_text())
    assert len(entries) == 16
    records = "".join(f"{h} {size}\n" for h, size in entries)
    # Calculated independently from the preceding build's actual payloads.
    assert hashlib.sha256(records.encode("ascii")).hexdigest() == (
        "cbc5068cfda79e8dc4cb5df29ce73488f3f3643b6e539778778e864e9395c198"
    )


def test_c95_upgrade_table():
    """Pin all 16 verified C95 hash and size pairs in receipt index order."""
    import hashlib
    import re

    source = Path(__file__).resolve().parents[1] / "include" / "native_c95.h"
    entries = re.findall(r'\{"([0-9A-F]{64})",\s*(\d+)u\}', source.read_text())
    assert len(entries) == 16
    records = "".join(f"{h} {size}\n" for h, size in entries)
    # Calculated independently from the preceding build's actual payloads.
    assert hashlib.sha256(records.encode("ascii")).hexdigest() == (
        "77936f81b587b65288f1c64301510c54ae49a2019a6bc025ec5eb086683caf0a"
    )


def test_c96_upgrade_table():
    """Pin all 16 verified C96 hash and size pairs in receipt index order."""
    import hashlib
    import re

    source = Path(__file__).resolve().parents[1] / "include" / "native_c96.h"
    entries = re.findall(r'\{"([0-9A-F]{64})",\s*(\d+)u\}', source.read_text())
    assert len(entries) == 16
    records = "".join(f"{h} {size}\n" for h, size in entries)
    # Calculated independently from the preceding build's actual payloads.
    assert hashlib.sha256(records.encode("ascii")).hexdigest() == (
        "bfb0b28f4e60212dc4e76baa1253c1b4fdb621051ef4d943088bd7e43f1afbbf"
    )


def test_c98_upgrade_table():
    """Pin all 16 verified C98 hash and size pairs in receipt index order."""
    import hashlib
    import re

    source = Path(__file__).resolve().parents[1] / "include" / "native_c98.h"
    entries = re.findall(r'\{"([0-9A-F]{64})",\s*(\d+)u\}', source.read_text())
    assert len(entries) == 16
    records = "".join(f"{h} {size}\n" for h, size in entries)
    # Calculated independently from the preceding build's actual payloads.
    assert hashlib.sha256(records.encode("ascii")).hexdigest() == (
        "7c17c893fa8b4452d377e2029037ee16c6c1dae3b435a47933b92905cbece941"
    )


def test_c99_upgrade_table():
    """Pin all 16 verified C99 hash and size pairs in receipt index order."""
    import hashlib
    import re

    source = Path(__file__).resolve().parents[1] / "include" / "native_c99.h"
    entries = re.findall(r'\{"([0-9A-F]{64})",\s*(\d+)u\}', source.read_text())
    assert len(entries) == 16
    records = "".join(f"{h} {size}\n" for h, size in entries)
    # Calculated independently from the preceding build's actual payloads.
    assert hashlib.sha256(records.encode("ascii")).hexdigest() == (
        "7e56c8141d50a411ff313d4b1d95a21f923bc96a9154a43748e86ac6fc450fd1"
    )


def test_c100_upgrade_table():
    """Pin all 16 verified C100 hash and size pairs in receipt index order."""
    import hashlib
    import re

    source = Path(__file__).resolve().parents[1] / "include" / "native_c100.h"
    entries = re.findall(r'\{"([0-9A-F]{64})",\s*(\d+)u\}', source.read_text())
    assert len(entries) == 16
    records = "".join(f"{h} {size}\n" for h, size in entries)
    # Calculated independently from the preceding build's actual payloads.
    assert hashlib.sha256(records.encode("ascii")).hexdigest() == (
        "2e5fb4b09c6fc2a86ade17c7911fbc3f5a44f4aecd159a50b89b14108dcc9866"
    )


def test_c101_upgrade_table():
    """Pin all 16 verified C101 hash and size pairs in receipt index order."""
    import hashlib
    import re

    source = Path(__file__).resolve().parents[1] / "include" / "native_c101.h"
    entries = re.findall(r'\{"([0-9A-F]{64})",\s*(\d+)u\}', source.read_text())
    assert len(entries) == 16
    records = "".join(f"{h} {size}\n" for h, size in entries)
    # Calculated independently from the preceding build's actual payloads.
    assert hashlib.sha256(records.encode("ascii")).hexdigest() == (
        "068e84e98f5eb983ca637b168cde8a3e9aa77a9c69bf7f9fba0be4a36bfc706d"
    )


def test_v300_upgrade_table():
    """Pin all 16 released 3.0.0 hash and size pairs in receipt index order."""
    import hashlib
    import re

    source = Path(__file__).resolve().parents[1] / "include" / "native_v300.h"
    entries = re.findall(r'\{"([0-9A-F]{64})",\s*(\d+)u\}', source.read_text())
    assert len(entries) == 16
    records = "".join(f"{h} {size}\n" for h, size in entries)
    # Calculated independently from the preceding build's actual payloads.
    assert hashlib.sha256(records.encode("ascii")).hexdigest() == (
        "abc487802c245048423fe455ce6acb15ce1332db2d91b327c21831206e427aad"
    )


@pytest.mark.parametrize("mask", range(8))
def test_upgrade_from_public_v300(games, mask):
    """Use the public setup, never the candidate as its own predecessor."""
    import test_compiled_installer as compiled

    if not os.getenv("MTW_V300_INSTALLER") or not os.getenv("MTW_NATIVE_INSTALLER"):
        pytest.skip("Requires the published v3.0.0 setup and native candidate")
    prior = Path(os.environ["MTW_V300_INSTALLER"])
    assert digest(prior).upper() == "A1443D9A1AFE8180FD494872D5B7C25DC9E6C3DE5B2E7DE2BDE7FDE7845358D0"
    setup = Path(os.environ["MTW_NATIVE_INSTALLER"])
    game = games("Released 3.0.0 upgrade")
    original = compiled.snapshot(game)
    options = ("fast_moves", "zoom", "economy")
    choice = {name + "_fix": bool(mask & (1 << i)) for i, name in enumerate(options)}
    result = compiled.run_installer(game, installer_path=prior, **choice)
    assert result.returncode == 0, result.stdout
    old = read_receipt(game)
    assert old["installer_version"] == registry(game)["DisplayVersion"] == "3.0.0"
    result = compiled.run_installer(game, installer_path=setup)
    assert result.returncode == 0, result.stdout
    current = read_receipt(game)
    assert current["installer_version"] == registry(game)["DisplayVersion"] == lifecycle.PRODUCT["version"]
    for name, selected in choice.items():
        assert old[name + "_enabled"] == current[name + "_enabled"] == selected
    assert current["installer_sha256"] == digest(setup).upper()
    assert current["files"]["D3D9.dll"]["installed_sha256"] == digest(game / "D3D9.dll").upper()
    assert compiled.run_uninstaller(game, registered=True).returncode == 0
    assert not registry(game) and compiled.snapshot(game) == original


@pytest.fixture
def tyberius():
    for key in ("MTW_NATIVE_INSTALLER", "MTW_XL30_DIRECTORY", "MTW_TYBERIUS22_DIRECTORY"):
        if not os.getenv(key):
            pytest.skip("Requires native setup, English XL and the extracted 2.2 update")
    xl = Path(os.environ["MTW_XL30_DIRECTORY"])
    addon = Path(os.environ["MTW_TYBERIUS22_DIRECTORY"])
    layer = {path: (xl / path).read_bytes() for path in (
        "Loc/Eng/CHANGES.TXT", "campmap/names/DEFAULT_HEROES.TXT",
        "Loc/Eng/NAMES.TXT", "Loc/Eng/DEFAULT_REGION_SPECIFIC.TXT")}
    return Path(os.environ["MTW_NATIVE_INSTALLER"]), layer, (addon / "Loc/Eng/NAMES.TXT").read_bytes()


def tyberius_text(raw):
    return (raw.replace(b'{"Cydwladwr" (Compatriot)}', b'{"Cydwladwr (Compatriot)"}')
               .replace(b'{"Kilij Arslan}', b'{"Kilij Arslan"}'))


@pytest.mark.parametrize("mask", range(8))
def test_tyberius_choices(games, tyberius, mask):
    import test_compiled_installer as compiled

    setup, layer, raw = tyberius
    game = games("Tyberius choices")
    names = game / "Loc/Eng/NAMES.TXT"
    for path, data in layer.items():
        (game / path).write_bytes(data)
    names.write_bytes(raw)
    before = compiled.snapshot(game)
    choices = {option: bool(mask & (1 << i))
               for i, option in enumerate(("fast_moves_fix", "zoom_fix", "economy_fix"))}
    result = compiled.run_installer(game, installer_path=setup, **choices)
    assert result.returncode == 0, result.stdout
    receipt = read_receipt(game)
    assert all(receipt[k + "_enabled"] is v for k, v in choices.items())
    assert names.read_bytes() == tyberius_text(raw) != raw
    assert compiled.run_uninstaller(game, registered=True).returncode == 0
    assert compiled.snapshot(game) == before and not registry(game)


@pytest.mark.parametrize("route", ["patch-first", "xl-first", "release-first"])
def test_tyberius_routes(games, tyberius, route):
    import test_compiled_installer as compiled

    setup, layer, raw = tyberius
    game = games("Tyberius upgrade")
    names = game / "Loc/Eng/NAMES.TXT"
    original = compiled.snapshot(game)
    if route == "release-first" and not os.getenv("MTW_V300_INSTALLER"):
        pytest.skip("Requires the original 3.0.0 package")
    prior = Path(os.environ["MTW_V300_INSTALLER"]) if route == "release-first" else setup
    if route != "patch-first":
        for path, data in layer.items():
            (game / path).write_bytes(data)
    result = compiled.run_installer(game, installer_path=prior, fast_moves_fix=True,
                                    economy_fix=True, zoom_fix=False)
    assert result.returncode == 0, result.stdout
    if route == "patch-first":
        for path, data in layer.items():
            (game / path).write_bytes(data)
    names.write_bytes(raw)
    changed = compiled.snapshot(game)
    if route != "release-first":
        blocked = compiled.run_uninstaller(game, registered=True, expect_removal=False)
        # The NSIS launcher returns while the temporary remover is running.
        assert "result=failure" in blocked.stdout and "child_exit=2" in blocked.stdout
        assert compiled.snapshot(game) == changed
    for _ in range(2):
        result = compiled.run_installer(game, installer_path=setup)
        assert result.returncode == 0, result.stdout
        state = read_receipt(game)
        assert state["fast_moves_fix_enabled"] and state["economy_fix_enabled"]
        assert not state["zoom_fix_enabled"]
        assert names.read_bytes() == tyberius_text(raw)
    assert compiled.run_uninstaller(game, registered=True).returncode == 0
    assert names.read_bytes() == raw
    for path, data in layer.items():
        if game / path != names:
            assert (game / path).read_bytes() == data
    assert not registry(game) and not (game / STATE).exists()
    assert original["Medieval_TW.exe"] == compiled.snapshot(game)["Medieval_TW.exe"]


def test_tyberius_partial_and_unknown(games, tyberius, package):
    setup, layer, raw = tyberius
    game = games("Mixed names")
    names = game / "Loc/Eng/NAMES.TXT"
    for data in (raw, raw[:-1], raw[:50] + bytes([raw[50] ^ 1]) + raw[51:]):
        names.write_bytes(data)
        before = lifecycle.tree_snapshot(game)
        process, report = lifecycle.call(package, game)
        assert process.returncode == 2 and report["code"] == "unsupported_data", report
        assert lifecycle.tree_snapshot(game) == before and not registry(game)
        for path, content in layer.items():
            (game / path).write_bytes(content)


def test_tyberius_interrupted_adoption(games, tyberius, package):
    _, layer, raw = tyberius
    game = games("Tyberius interrupted upgrade")
    (game / ".umtwp-test-fixture").write_text("disposable C compatibility fixture")
    names = game / "Loc/Eng/NAMES.TXT"
    for path, data in layer.items():
        (game / path).write_bytes(data)
    baseline = relevant(game)
    lifecycle.require_ok(lifecycle.call(package, game))
    names.write_bytes(raw)
    before, entry = relevant(game), registry(game)
    process, report = lifecycle.call(package, game, fault="throw:after-registry")
    assert process.returncode == 2 and report["rollback"] == "verified", report
    assert relevant(game) == before and registry(game) == entry
    process, _ = lifecycle.call(package, game, fault="crash:after-registry")
    assert process.returncode == 97
    for operation in ("Install", "Verify", "Install"):
        lifecycle.require_ok(lifecycle.call(package, game, operation))
        assert names.read_bytes() == tyberius_text(raw)
    lifecycle.require_ok(lifecycle.call(package, game, "Restore"))
    assert not registry(game) and names.read_bytes() == raw
    baseline["Loc/Eng/NAMES.TXT"] = digest(names)
    assert relevant(game) == baseline


def test_native_legacy_desktop_refusal(package, games):
    game = games("Platform check")
    (game / ".umtwp-test-fixture").write_text("disposable C compatibility fixture")
    before = lifecycle.tree_snapshot(game)
    process, report = lifecycle.call(package, game, fault="os:pre-win7")
    assert process.returncode == 2 and report["code"] == "platform_unsupported"
    assert lifecycle.tree_snapshot(game) == before and not registry(game)
    lifecycle.require_ok(lifecycle.call(package, game, "Inspect", "os:pre-win7"))
    lifecycle.require_ok(lifecycle.call(package, game))
    lifecycle.require_ok(lifecycle.call(package, game, "Restore", "os:pre-win7"))
    assert lifecycle.tree_snapshot(game) == before and not registry(game)
