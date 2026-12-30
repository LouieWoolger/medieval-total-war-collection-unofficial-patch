; Adapted from Shogun v1.3.2 commit 013d5ed, installer-uninstall.nsh.
; NSIS self-copies to TEMP before un.onInit. $INSTDIR identifies the directory
; containing the original root uninstaller, independent of the caller's cwd.
; Never replace it from a registry entry or temporary executable directory.
; The bundled engine validates directory identity and owns all file/registry work.

Function un.Fail
    StrCpy $LogLine "result=failure child_exit=$ChildStatus $InstallError"
    ${If} $ChildStatus == "4"
    ${OrIf} $RemovalRestored == "1"
        StrCpy $LogLine "result=completed_with_warning child_exit=$ChildStatus $InstallError"
    ${EndIf}
    Call un.WriteDiagnostic
    Call un.ExplainFailure
    DetailPrint "Setup log: $LogDirectory"
    ${If} $ChildStatus == "4"
        MessageBox MB_ICONEXCLAMATION|MB_OK "The patch was removed. Some backup files may still be in the game folder. You don't need to do anything else." /SD IDOK
        SetErrorLevel 4
    ${ElseIf} $RemovalRestored == "1"
        MessageBox MB_ICONEXCLAMATION|MB_OK "The patch was removed. ${SETUP_LOG_FAILURE}" /SD IDOK
        SetErrorLevel 4
    ${ElseIf} $ChildStatus == "3"
        MessageBox MB_ICONEXCLAMATION|MB_OK "Your game files were restored. Run the uninstaller again to finish cleanup." /SD IDOK
        SetErrorLevel 3
    ${Else}
        MessageBox MB_ICONSTOP|MB_OK "$PlayerMessage" /SD IDOK
        SetErrorLevel 2
    ${EndIf}
    IfSilent 0 +2
    Quit
    Abort
FunctionEnd

Function un.onInit
    ; Removal reads the installed receipt; these valid request defaults do not
    ; select or change components during restoration.
    StrCpy $TerrainSelected "1"
    StrCpy $ScrollSelected "0"
    StrCpy $SpriteSelected "1"
    StrCpy $TutorialSelected "0"
    StrCpy $ParchmentSelected "0"
    StrCpy $EconomySelected "0"
    StrCpy $KeySelected "0"
    StrCpy $ZoomSelected "0"
    StrCpy $CreditsSelected "0"
    StrCpy $NameSelected "0"
    StrCpy $FastSelected "0"
    StrCpy $BattleIconSelected "1"
    StrCpy $OperationName "removal"
    StrCpy $ChildStatus "not-started"
    StrCpy $RemovalRestored "0"
    StrCpy $EngineUninstaller ""
    ${GetParameters} $CommandOptions
    Call un.InitializeDiagnostics
    StrCpy $LogLine "operation=uninstall target=$INSTDIR"
    Call un.WriteDiagnostic
    ${If} $DiagnosticWriteFailed == "1"
        StrCpy $InstallError "error=diagnostic_write_failed native_error=$DiagnosticNativeError"
        Call un.Fail
    ${EndIf}
    StrCpy $InstallPhase "extraction-engine"
    Call un.LogPhase
    ; The helper restores from the installed receipt and originals.
    !insertmacro MEDIEVAL_ENGINE_FILES 0 "un."
    ${If} $InstallError != ""
        Call un.Fail
    ${EndIf}
    StrCpy $EnginePayloadDirectory "$NativeDirectory"
FunctionEnd

Section "Uninstall"
    DetailPrint "Removing the patch from: $INSTDIR"
    DetailPrint "Your game and saves will be kept."
    DetailPrint "Setup log: $LogDirectory"
retryRemoval:
    StrCpy $EngineOperation "Restore"
    Call un.InvokeEngine
    ${If} $EngineExitCode != "0"
    ${AndIf} $CanRetry == "1"
        IfSilent removalFailure
        MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "$PlayerMessage$\r$\n$\r$\nSelect Retry when ready." /SD IDCANCEL IDRETRY retryRemoval
        SetErrorLevel 1
        Quit
    ${EndIf}
removalFailure:
    ${If} $EngineExitCode != "0"
    ${OrIf} $InstallError != ""
        Call un.Fail
    ${EndIf}
    StrCpy $InstallPhase "complete"
    Call un.LogPhase
    StrCpy $LogLine "result=success operation=uninstall"
    Call un.WriteDiagnostic
    ${If} $DiagnosticWriteFailed == "1"
        StrCpy $InstallError "error=diagnostic_write_failed after_restoration=1"
        Call un.Fail
    ${EndIf}
    DetailPrint "The patch has been removed."
    SetErrorLevel 0
SectionEnd

Function un.LogUserAbort
    StrCpy $LogLine "user_cancelled=1"
    Call un.WriteDiagnostic
    SetErrorLevel 1
FunctionEnd

Function un.onGUIEnd
    ${If} $LogHandle != ""
        StrCpy $LogLine "uninstaller_closed=1"
        Call un.WriteDiagnostic
        FileClose $LogHandle
        StrCpy $LogHandle ""
    ${EndIf}
FunctionEnd
