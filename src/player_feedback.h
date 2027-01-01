#ifndef MTW_PLAYER_FEEDBACK_H
#define MTW_PLAYER_FEEDBACK_H

/* The durable log retains the original code, Win32 detail and file names.
   Only these fixed messages cross the setup dialog boundary. */
static const char *mtw_player_action(const PatchError *problem, const MedievalOutcome *out, int *retry) {
    const char *code = problem->code ? problem->code : "";
    *retry = 0;
    if (out->removal_completed) return "The patch was removed. Some backup files may still be in the game folder. You don't need to do anything else.";
    if (mtw_is(out->restoration, "verified"))
        return "Your game files were restored. Run the uninstaller again to finish cleanup.";
    if (mtw_is(out->rollback, "incomplete"))
        return "Your game files are only partly restored. Run setup again before playing, and don't delete anything from the game folder.";
    if (mtw_is(code, "file_read_only"))
        return "A game file is read-only. Clear Read-only in its properties and try again.";
    if (mtw_is(code, "campaign_data_missing"))
        return "Game files are missing. Back up your saves and restore the complete game or XL installation.";
    if (mtw_is(code, "xl_repair"))
        return "XL or Tyberius was added after the patch. Finish installing the mod, run the patch installer once, then uninstall the patch.";
    if (mtw_is(code, "remover_path_too_long"))
        return "The game folder path is too long for Windows to start the uninstaller. Use a shorter folder path.";
    if (mtw_is(code, "installation_moved"))
        return "The game was moved or copied after it was patched. Move it back, uninstall the patch, then move it again.";
    if (mtw_is(code, "registry_cleanup_conflict") || mtw_is(code, "registry_invalid") ||
        mtw_is(code, "registry_verification_failed"))
        return "Windows' record of the patch has changed. Don't delete anything from the game folder. Setup log:";
    if (mtw_is(code, "diagnostic_write_failed"))
        return "Setup could not save its log. Free up some space on your Windows drive, then run setup again.";
    if (mtw_is(code, "invalid_selection"))
        return "No patch option was selected. Run the installer with its default options.";
    if (mtw_is(code, "invalid_request") || mtw_is(code, "invalid_argument"))
        return "Setup could not read the installation options. Run the installer with its default options.";
    if (mtw_is(code, "file_changed"))
        return "A game file changed during setup. Close other programs using the folder and run setup again.";
    if (mtw_is(code, "wrong_account"))
        return "The patch was installed from another Windows account. Sign in to that account and try again.";
    if (mtw_is(code, "operation_in_progress")) {
        *retry = 1;
        return "Another patch operation is in progress. Wait for it to finish.";
    }
    if (mtw_is(code, "game_running")) {
        *retry = 1;
        return problem->win32 ? "Windows could not check the game. Close the game and try again." :
                                "Close Medieval: Total War before continuing.";
    }
    if (problem->win32 == ERROR_SHARING_VIOLATION || problem->win32 == ERROR_LOCK_VIOLATION) {
        *retry = 1;
        return "A file is in use. Close the game and any programs using its files.";
    }
    if (mtw_is(code, "insufficient_space") || problem->win32 == ERROR_DISK_FULL ||
        problem->win32 == ERROR_HANDLE_DISK_FULL) {
        *retry = 1;
        return mtw_is(code, "insufficient_space") && problem->win32 && problem->win32 != ERROR_DISK_FULL ?
            "Windows could not check free space. Check that the drive is available." :
            "There is not enough free space. Free some space on the drive.";
    }
    if (mtw_is(code, "target_missing") || mtw_is(code, "not_a_directory"))
        return "Choose the game folder containing Medieval_TW.exe.";
    if (mtw_is(code, "untracked_replacement"))
        return "This game is already patched, but the patch's records are missing. Keep this folder and install on a fresh copy of the game.";
    if (mtw_is(code, "unsupported_executable"))
        return "This copy of the game isn't supported or has been modified. Use the Steam or GOG version.";
    if (mtw_is(code, "unsupported_locale"))
        return "Loc\\Eng\\CHANGES.TXT is missing or has been modified, possibly by a mod. Restore the original file, then run setup again.";
    if (mtw_is(code, "unsupported_data"))
        return "A file with character names or titles is missing or has been modified, possibly by a mod. Restore the original file, then run setup again.";
    if (mtw_is(code, "reshade_remove")) {
        *retry = 1;
        return "ReShade replaced the patch. Move D3D9.dll out of the game folder before removing the patch.";
    }
    if (mtw_is(code, "reshade_replaced")) {
        *retry = 1;
        return "ReShade replaced the patch. Move D3D9.dll out of the game folder first.";
    }
    if (mtw_is(code, "reshade_conflict")) {
        *retry = 1;
        return "Two graphics files are present. Move ReShade32.dll out of the game folder first.";
    }
    if (mtw_is(code, "wrapper_conflict") || mtw_is(code, "d3d8_conflict"))
        return "Another graphics file, such as D3D9.dll or ddraw.dll, is in the game folder. Move it out, then run setup again.";
    if (mtw_is(code, "invalid_payload"))
        return "Setup files are missing or damaged. Run a fresh copy of the installer.";
    if (mtw_is(code, "uninstaller_name_in_use") || mtw_is(code, "legacy_uninstaller_conflict"))
        return "Another file has the same name as the patch's uninstaller. Move it out of the game folder, then run setup again.";
    if (mtw_is(code, "uninstaller_changed") || mtw_is(code, "uninstaller_missing") || mtw_is(code, "migration_required"))
        return "The patch's uninstaller is missing or damaged. Run the latest installer to repair it, then try again.";
    if (mtw_is(code, "unsafe_path") || mtw_is(code, "invalid_path"))
        return "Setup can't use this folder. Choose the real game folder on a local drive, not a link or network folder.";
    if (mtw_is(code, "target_not_writable") || mtw_is(code, "elevation_required") ||
        problem->win32 == ERROR_ACCESS_DENIED || problem->win32 == ERROR_WRITE_PROTECT)
        return "Windows blocked a change. Check your write access to the game folder.";
    if (problem->win32 == ERROR_PATH_NOT_FOUND || problem->win32 == ERROR_INVALID_DRIVE)
        return "Windows cannot find the folder. Check the drive and game location.";
    if (problem->win32 == ERROR_FILENAME_EXCED_RANGE)
        return "The folder path is too long. Use a shorter game folder path.";
    if (mtw_is(code, "concurrent_change") || mtw_is(code, "reconciliation_required"))
        return "A file changed during setup. Close other programs using the game files and retry.";
    if (mtw_is(code, "verification_failed") || mtw_is(code, "transform_mismatch"))
        return "A file or setting could not be verified. Keep your backups and run the latest setup.";
    if (mtw_is(code, "allocation_failed") || problem->win32 == ERROR_NOT_ENOUGH_MEMORY ||
        problem->win32 == ERROR_OUTOFMEMORY)
        return "There is not enough memory for setup. Close other programs and try again.";
    if (mtw_is(code, "allocation_limit") || mtw_is(code, "allocation_overflow"))
        return "A required file is too large to process. Back up the game and check for changed files.";
    if (mtw_is(code, "platform_unsupported"))
        return "This patch needs Windows XP SP3 or later.";
    if (strstr(code, "recovery") || strstr(code, "receipt") || strstr(code, "snapshot") ||
        strstr(code, "backup") || strstr(code, "journal") || strstr(code, "identity"))
        return "The patch could not check its backup files. Don't delete anything from the game folder. Setup log:";
    return "The patch could not finish. Don't delete anything from the game folder. Setup log:";
}
#endif
