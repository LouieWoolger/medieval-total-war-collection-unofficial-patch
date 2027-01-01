Unicode true
XPStyle on

!define SOURCE_DIR "${__FILEDIR__}"
!include "include\product.nsh"
!ifndef OUTPUT_FILE
!define OUTPUT_FILE "${SOURCE_DIR}\dist\${PRODUCT_OUTPUT_FILENAME}"
!endif

!ifndef NATIVE_HELPER
!define NATIVE_HELPER "${SOURCE_DIR}\build\medieval_fix_patcher.exe"
!endif

Name "${PRODUCT_NAME}"
Caption "${PRODUCT_SETUP_CAPTION}"
OutFile "${OUTPUT_FILE}"
RequestExecutionLevel user
ManifestSupportedOS all
InstallDir ""
SetCompressor /SOLID lzma
; Packed file bytes determine the installer. Checkout timestamps must not.
SetDateSave off
ShowInstDetails show
ShowUninstDetails show
UninstallCaption "Remove ${PRODUCT_NAME}"
BrandingText " "

VIProductVersion "${PRODUCT_VERSION_QUAD}"
VIAddVersionKey "ProductName" "${PRODUCT_NAME}"
VIAddVersionKey "CompanyName" "${PRODUCT_COMPANY}"
VIAddVersionKey "FileDescription" "${PRODUCT_SETUP_CAPTION}"
VIAddVersionKey "FileVersion" "${PRODUCT_VERSION}"
VIAddVersionKey "ProductVersion" "${PRODUCT_VERSION}"
VIAddVersionKey "LegalCopyright" "${PRODUCT_COPYRIGHT}"

!include MUI2.nsh
!include LogicLib.nsh
!include nsDialogs.nsh
!include WinMessages.nsh
!include FileFunc.nsh
!include StrFunc.nsh
!include x64.nsh
!include WinVer.nsh
!include "include\ui.nsh"
${Using:StrFunc} StrStr
${Using:StrFunc} StrRep
${Using:StrFunc} StrLoc

!macro CHECK_PREVIEW_HOVER HANDLE KEY
    System::Call "*(i 0, i 0, i 0, i 0) p.r2"
    System::Call "user32::GetWindowRect(p${HANDLE}, p r2)i.r3"
    ${If} $3 <> 0
        System::Call "*$2(i.r3, i.r4, i.r5, i.r6)"
        ${If} $0 >= $3
        ${AndIf} $0 <= $5
        ${AndIf} $1 >= $4
        ${AndIf} $1 <= $6
            System::Free $2
            StrCpy $R0 "${KEY}"
            Call SetPreview
            Return
        ${EndIf}
    ${EndIf}
    System::Free $2
!macroend

!macro CHECK_PREVIEW_FOCUS HANDLE KEY
    ${If} $7 == ${HANDLE}
        StrCpy $R0 "${KEY}"
        Call SetPreview
        Return
    ${EndIf}
!macroend

!define MUI_ABORTWARNING
!define MUI_CUSTOMFUNCTION_ABORT LogUserAbort
!define MUI_ICON "${SOURCE_DIR}\assets\Hammer-Seal.ico"
!define MUI_UNICON "${MUI_ICON}"
!define MUI_WELCOMEFINISHPAGE_BITMAP "${SOURCE_DIR}\assets\welcome-finish.bmp"
!define MUI_UNWELCOMEFINISHPAGE_BITMAP "${SOURCE_DIR}\assets\welcome-finish.bmp"
!define MUI_FONT "Tahoma"
!define MUI_ABORTWARNING_TEXT "Are you sure you want to quit ${PRODUCT_SETUP_CAPTION}?"
!define MUI_WELCOMEPAGE_TITLE "Install ${PRODUCT_NAME}"
!define MUI_WELCOMEPAGE_TEXT "This patch adds fixes, better performance and optional features to Medieval: Total War Collection."
!define MUI_FINISHPAGE_TITLE "Installation complete"
!define MUI_FINISHPAGE_TEXT "Your game is patched and ready to play. Have fun!"

!define MUI_PAGE_CUSTOMFUNCTION_SHOW WelcomePageShow
!insertmacro MUI_PAGE_WELCOME
!ifdef MUI_PAGE_CUSTOMFUNCTION_SHOW
!undef MUI_PAGE_CUSTOMFUNCTION_SHOW
!endif
Page custom CompatibilityPageCreate CompatibilityPageLeave
!define MUI_PAGE_CUSTOMFUNCTION_SHOW InstallPageShow
!insertmacro MUI_PAGE_INSTFILES
!ifdef MUI_PAGE_CUSTOMFUNCTION_SHOW
!undef MUI_PAGE_CUSTOMFUNCTION_SHOW
!endif
!define MUI_PAGE_CUSTOMFUNCTION_SHOW FinishPageShow
!define MUI_PAGE_CUSTOMFUNCTION_DESTROYED FinishPageDestroyed
!insertmacro MUI_PAGE_FINISH
!ifdef MUI_PAGE_CUSTOMFUNCTION_SHOW
!undef MUI_PAGE_CUSTOMFUNCTION_SHOW
!endif
!ifdef MUI_PAGE_CUSTOMFUNCTION_DESTROYED
!undef MUI_PAGE_CUSTOMFUNCTION_DESTROYED
!endif

; The temporary uninstaller can inherit a scaled-down large icon. Ask for
; the system's small size directly from the NSIS application icon group.
Function un.SetTitleIcon
    System::Store S
    System::Call 'kernel32::GetModuleHandleW(p 0)p.r0'
    System::Call 'user32::GetSystemMetrics(i 49)i.r1' ; SM_CXSMICON
    System::Call 'user32::GetSystemMetrics(i 50)i.r2' ; SM_CYSMICON
    System::Call 'user32::LoadImageW(p r0, i 103, i ${IMAGE_ICON}, i r1, i r2, i ${LR_SHARED})p.r0'
    ${If} $0 != 0
        SendMessage $HWNDPARENT ${WM_SETICON} 0 $0
    ${EndIf}
    System::Store L
FunctionEnd

!define MUI_UNABORTWARNING
!define MUI_CUSTOMFUNCTION_UNGUIINIT un.SetTitleIcon
!define MUI_CUSTOMFUNCTION_UNABORT un.LogUserAbort
!define MUI_UNCONFIRMPAGE_TEXT_TOP "This removes the patch and restores your original game files. Your saves will be kept."
!define MUI_UNCONFIRMPAGE_TEXT_LOCATION "Game folder:"
!define MUI_PAGE_HEADER_SUBTEXT ""
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!define MUI_FINISHPAGE_TITLE "${PRODUCT_NAME} removed"
!define MUI_FINISHPAGE_TEXT "The patch was removed from:$\r$\n$INSTDIR$\r$\n$\r$\nYour original game files have been restored and your saves have been kept."
!insertmacro MUI_UNPAGE_FINISH
!insertmacro MUI_LANGUAGE "English"

Var Dialog
Var TargetText
Var BrowseButton
Var RequiredCheck
Var TerrainSelected
Var ScrollSelected
Var SpriteSelected
Var TutorialSelected
Var ParchmentSelected
Var BattleIconSelected
Var FastCheck
Var FastSelected
Var EconomyCheck
Var EconomySelected
Var KeySelected
Var ZoomCheck
Var ZoomSelected
Var CreditsSelected
!ifndef NATIVE_PAYLOAD
Var CreditsExplicit
!endif
Var PreviewBitmap
Var PreviewImage
Var PreviewTitle
Var PreviewText
Var InstalledOptions
Var ChoicesTarget
Var ChoiceDelay
Var EditedOptions
Var CurrentPreviewKey
Var LastPreviewFocus
Var PreviewFocusChanged
Var PatchPageFont
Var PatchPageTitleFont
Var PatchPageBodyFont
Var PageVisited
Var SavedTargetDir
Var SelectedComponent
Var ComponentPlatformSupported
Var EngineExitCode
Var EngineOutput
Var KofiButton
Var DiscordButton
Var KofiBadgeImage
Var DiscordBadgeImage
Var FinishBadgeHoverState
Var NameSelected

!include "installer-support.nsh"

Function SelectRequiredPatch
    StrCpy $TerrainSelected "1"
    StrCpy $ScrollSelected "1"
    StrCpy $SpriteSelected "1"
    StrCpy $TutorialSelected "1"
    StrCpy $ParchmentSelected "1"
    StrCpy $NameSelected "1"
    StrCpy $BattleIconSelected "1"
    StrCpy $CreditsSelected "1"
    StrCpy $KeySelected "1"
FunctionEnd

Function ResolveSetupTarget
    ; NSIS consumes a final unquoted /D= and removes it from $CMDLINE.
    ; Windows argv quoting can instead leave the entire switch in the
    ; options. Separate it before parsing the log directory.
    ${GetParameters} $CommandOptions
    System::Call 'kernel32::GetCommandLineW() p.r0'
    System::Call 'kernel32::lstrlenW(p r0) i.r1'
    IntCmp $1 ${NSIS_MAX_STRLEN} badTarget +1 badTarget
    ; INSTDIR is filtered by NSIS. Keep the original spelling outside
    ; any directory variable until we have compared the two paths.
    System::Call 'kernel32::lstrcpynW(w.r3,p r0,i ${NSIS_MAX_STRLEN})'
    ${StrStr} $0 "$CommandOptions" '$\"/D='
    ${If} $0 != ""
        StrCmp $INSTDIR "" +1 badTarget
        StrCpy $1 "$0" 1 -1
        StrCmp $1 '$\"' +1 badTarget
        StrLen $1 "$CommandOptions"
        StrLen $2 "$0"
        IntOp $1 $1 - $2
        StrCpy $CommandOptions "$CommandOptions" $1
        ${If} $1 != 0
            StrCpy $2 "$CommandOptions" 1 -1
            StrCmp $2 " " +1 badTarget
        ${EndIf}
        StrCpy $3 "$0" -1 4
        StrCpy $INSTDIR "$3"
        StrCmp $INSTDIR "" badTarget
    ${Else}
        ; For the built-in final /D=, CMDLINE has already lost the
        ; switch. A malformed explicit path must not trigger discovery.
        ${StrStr} $0 "$3" " /D="
        ${If} $0 != ""
            StrCpy $3 "$0" "" 4
            StrCmp $INSTDIR "" badTarget
        ${Else}
            StrCmp $INSTDIR "" +1 badTarget
        ${EndIf}
    ${EndIf}
    ; Never fall back to another installation for an ambiguous or silent
    ; request. Only interactive setup may discover a game on this PC.
    System::Call 'shlwapi::StrStrIW(w "$CommandOptions", w "/D=") p.r1'
    StrCmp $1 0 +1 badTarget
    ${If} $INSTDIR == ""
        IfSilent badTarget
        StrCpy $INSTDIR "$EXEDIR"
        Call DetectGamePath
        Return
    ${EndIf}
    StrCmpS $3 "$INSTDIR" checkedSpelling
    StrCmpS $3 "$INSTDIR\" +1 badTarget
checkedSpelling:
    ${StrStr} $0 "$INSTDIR" '$\"'
    StrCmp $0 "" +1 badTarget
    ${StrStr} $0 "$INSTDIR" "/"
    StrCmp $0 "" +1 badTarget
    StrCpy $0 "$INSTDIR" 2
    StrCmp $0 "\\" validTarget
    StrCpy $0 "$INSTDIR" 2 1
    StrCmp $0 ":\" validTarget
badTarget:
    MessageBox MB_ICONSTOP|MB_OK "Setup could not confirm the game folder. Run setup normally and select the folder containing Medieval_TW.exe." /SD IDOK
    SetErrorLevel 2
    Quit
validTarget:
FunctionEnd

Function .onInit
    Call ResolveSetupTarget
    StrCpy $OperationName "installation"
    Call InitializeDiagnostics
    ${GetOptions} $CommandOptions "/REQUIREOWNER=" $RequiredOwnerSid
    Call RequireDiagnostics
    StrCpy $InstallPhase "extraction-ui"
    Call LogPhase
    ClearErrors
    InitPluginsDir
    SetOutPath "$PLUGINSDIR"
    File /oname=compatibility.bmp "${SOURCE_DIR}\assets\compatibility.bmp"
    File /oname=fast-computer-moves.bmp "${SOURCE_DIR}\assets\fast-computer-moves.bmp"
    File /oname=unit-balance.bmp "${SOURCE_DIR}\assets\unit-balance.bmp"
    File /oname=campaign-zoom-option.bmp "${SOURCE_DIR}\assets\campaign-zoom-option.bmp"
    File /oname=discord-badge.bmp "${SOURCE_DIR}\assets\discord-badge.bmp"
    File /oname=discord-badge-hover.bmp "${SOURCE_DIR}\assets\discord-badge-hover.bmp"
    File /oname=kofi-badge.bmp "${SOURCE_DIR}\assets\kofi-badge.bmp"
    File /oname=kofi-badge-hover.bmp "${SOURCE_DIR}\assets\kofi-badge-hover.bmp"
    ${If} ${Errors}
        StrCpy $PlayerMessage "${SETUP_TEMP_FAILURE}"
        StrCpy $InstallError "error=ui_extraction_failed"
        Call FailInstallation
    ${EndIf}
    StrCpy $InstallPhase "extraction-engine"
    Call LogPhase
    !insertmacro MEDIEVAL_ENGINE_FILES 1 ""
    ${If} $InstallError != ""
        Call FailInstallation
    ${EndIf}

    !ifndef NATIVE_PAYLOAD
    Call SelectRequiredPatch
    !endif
    StrCpy $FastSelected "0"
    StrCpy $EconomySelected "0"
    StrCpy $ZoomSelected "0"
    !ifndef NATIVE_PAYLOAD
    StrCpy $CreditsExplicit "0"
    !endif
    StrCpy $0 ""
    ${GetOptions} $CommandOptions "/TERRAINFIX=" $0
    ${If} $0 == "0"
        StrCpy $TerrainSelected "0"
    ${ElseIf} $0 == "1"
        StrCpy $TerrainSelected "1"
    ${ElseIf} $0 != ""
        StrCpy $InstallError "error=invalid_terrainfix_option value=$0"
        Call FailInstallation
    ${EndIf}
    StrCpy $0 ""
    ${GetOptions} $CommandOptions "/SCROLLFIX=" $0
    ${If} $0 == "0"
        StrCpy $ScrollSelected "0"
    ${ElseIf} $0 == "1"
        StrCpy $ScrollSelected "1"
    ${ElseIf} $0 != ""
        StrCpy $InstallError "error=invalid_scrollfix_option value=$0"
        Call FailInstallation
    ${EndIf}
    StrCpy $0 ""
    ${GetOptions} $CommandOptions "/SPRITEFIX=" $0
    ${If} $0 == "0"
        StrCpy $SpriteSelected "0"
    ${ElseIf} $0 == "1"
        StrCpy $SpriteSelected "1"
    ${ElseIf} $0 != ""
        StrCpy $InstallError "error=invalid_spritefix_option value=$0"
        Call FailInstallation
    ${EndIf}
    StrCpy $0 ""
    ${GetOptions} $CommandOptions "/FASTMOVESFIX=" $0
    ${If} $0 == "0"
        StrCpy $FastSelected "0"
    ${ElseIf} $0 == "1"
        StrCpy $FastSelected "1"
    ${ElseIf} $0 != ""
        StrCpy $InstallError "error=invalid_fastmovesfix_option value=$0"
        Call FailInstallation
    ${EndIf}
    StrCpy $0 ""
    ${GetOptions} $CommandOptions "/ECONOMYFIX=" $0
    ${If} $0 == "0"
        StrCpy $EconomySelected "0"
    ${ElseIf} $0 == "1"
        StrCpy $EconomySelected "1"
    ${ElseIf} $0 != ""
        StrCpy $InstallError "error=invalid_economyfix_option value=$0"
        Call FailInstallation
    ${EndIf}
    StrCpy $0 ""
    ${GetOptions} $CommandOptions "/KEYFIX=" $0
    ${If} $0 == "0"
        StrCpy $KeySelected "0"
    ${ElseIf} $0 == "1"
        StrCpy $KeySelected "1"
    ${ElseIf} $0 != ""
        StrCpy $InstallError "error=invalid_keyfix_option value=$0"
        Call FailInstallation
    ${EndIf}
    StrCpy $0 ""
    ${GetOptions} $CommandOptions "/ZOOMFIX=" $0
    ${If} $0 == "0"
        StrCpy $ZoomSelected "0"
    ${ElseIf} $0 == "1"
        StrCpy $ZoomSelected "1"
    ${ElseIf} $0 != ""
        StrCpy $InstallError "error=invalid_zoomfix_option value=$0"
        Call FailInstallation
    ${EndIf}
    StrCpy $0 ""
    ${GetOptions} $CommandOptions "/CREDITSFIX=" $0
    ${If} $0 == "0"
        StrCpy $CreditsSelected "0"
        !ifndef NATIVE_PAYLOAD
        StrCpy $CreditsExplicit "1"
        !endif
    ${ElseIf} $0 == "1"
        StrCpy $CreditsSelected "1"
        !ifndef NATIVE_PAYLOAD
        StrCpy $CreditsExplicit "1"
        !endif
    ${ElseIf} $0 != ""
        StrCpy $InstallError "error=invalid_creditsfix_option value=$0"
        Call FailInstallation
    ${EndIf}
    StrCpy $0 ""
    ${GetOptions} $CommandOptions "/TUTORIALFIX=" $0
    ${If} $0 == "0"
        StrCpy $TutorialSelected "0"
    ${ElseIf} $0 == "1"
        StrCpy $TutorialSelected "1"
    ${ElseIf} $0 != ""
        StrCpy $InstallError "error=invalid_tutorialfix_option value=$0"
        Call FailInstallation
    ${EndIf}
    StrCpy $0 ""
    ${GetOptions} $CommandOptions "/PARCHMENTFIX=" $0
    ${If} $0 == "0"
        StrCpy $ParchmentSelected "0"
    ${ElseIf} $0 == "1"
        StrCpy $ParchmentSelected "1"
    ${ElseIf} $0 != ""
        StrCpy $InstallError "error=invalid_parchmentfix_option value=$0"
        Call FailInstallation
    ${EndIf}
    StrCpy $0 ""
    ${GetOptions} $CommandOptions "/NAMEFIX=" $0
    ${If} $0 == "0"
        StrCpy $NameSelected "0"
    ${ElseIf} $0 == "1"
        StrCpy $NameSelected "1"
    ${ElseIf} $0 != ""
        StrCpy $InstallError "error=invalid_namefix_option value=$0"
        Call FailInstallation
    ${EndIf}
    StrCpy $0 ""
    ${GetOptions} $CommandOptions "/BATTLEICONFIX=" $0
    ${If} $0 == "0"
        StrCpy $BattleIconSelected "0"
    ${ElseIf} $0 == "1"
        StrCpy $BattleIconSelected "1"
    ${ElseIf} $0 != ""
        StrCpy $InstallError "error=invalid_battleiconfix_option value=$0"
        Call FailInstallation
    ${EndIf}
    StrCpy $PageVisited "0"
    StrCpy $SavedTargetDir ""
    StrCpy $SelectedComponent "1"
    !ifndef NATIVE_PAYLOAD
    ; Preserve the older renderer's component-level silent automation only.
    ${If} ${Silent}
        Call SelectEnginePayload
        Call HydrateSavedCreditsChoice
        Return
    ${EndIf}
    !endif
    ; Neither previous component switches nor a saved Credits preference may
    ; produce a partial patch in the wizard or the native silent installer.
    Call SelectRequiredPatch
    Call SelectEnginePayload
    ${If} ${Silent}
        Call LoadInstalledOptions
    ${EndIf}
FunctionEnd

!ifndef NATIVE_PAYLOAD
Function HydrateSavedCreditsChoice
    ${If} $CreditsExplicit == "1"
        Return
    ${EndIf}
    ; NSIS IfFileExists can miss a validated receipt once a selected folder
    ; pushes its full path past MAX_PATH. Probe the exact receipt through an
    ; extended Win32 path so an existing Credits OFF choice is preserved.
    StrCpy $R0 "$INSTDIR"
    StrCpy $R1 "$R0" 4
    ${If} $R1 != "\\?\"
        StrCpy $R1 "$R0" 2
        ${If} $R1 == "\\"
            StrCpy $R0 "$R0" "" 2
            StrCpy $R0 "\\?\UNC\$R0"
        ${Else}
            StrCpy $R0 "\\?\$R0"
        ${EndIf}
    ${EndIf}
    StrCpy $R1 "$R0\.unofficial-medieval-total-war-patch-transaction"
    StrCpy $R0 "$R0\.unofficial-medieval-total-war-patch\install-manifest.json"
    System::Call 'kernel32::GetFileAttributesW(w "$R0") i.r0 ?e'
    Pop $1
    ; A first installation can stop before it writes the live receipt.
    ; Inspect validates the transaction, including the previous journal slot.
    ${If} $0 == -1
        ${If} $1 == 2
        ${OrIf} $1 == 3
            System::Call 'kernel32::GetFileAttributesW(w "$R1") i.r0 ?e'
            Pop $1
        ${EndIf}
    ${EndIf}
    ${If} $0 == -1
        ${If} $1 == 2
        ${OrIf} $1 == 3
            StrCpy $CreditsSelected "1"
            Call SelectEnginePayload
            Return
        ${EndIf}
        StrCpy $PlayerMessage "Setup could not read your saved patch settings. Check access to the game folder."
        StrCpy $InstallError "error=saved_choices_receipt_probe_failed native_error=$1"
        Call FailInstallation
    ${EndIf}
    Call SelectEnginePayload
    StrCpy $R0 "Inspect"
    Push $R0
    Call ExtractEngineResult
    ${If} $EngineExitCode != "0"
        StrCpy $InstallError "error=saved_choices_inspect_failed $InstallError"
        Call FailInstallation
    ${EndIf}
    ${If} $EngineOutput != "credits_preference=0 key_preference=0"
    ${AndIf} $EngineOutput != "credits_preference=0 key_preference=1"
    ${AndIf} $EngineOutput != "credits_preference=1 key_preference=0"
    ${AndIf} $EngineOutput != "credits_preference=1 key_preference=1"
        StrCpy $PlayerMessage "Setup could not read your earlier patch choices. Keep the recovery files and check the setup log."
        StrCpy $InstallError "error=saved_choices_missing"
        Call FailInstallation
    ${EndIf}
    ${If} $CreditsExplicit != "1"
        StrCpy $CreditsSelected "$EngineOutput" 1 19
    ${EndIf}
    Call SelectEnginePayload
FunctionEnd
!endif

Function RequireComponentPlatform
    ${If} $TerrainSelected != "1"
        Return
    ${EndIf}
    StrCpy $ComponentPlatformSupported "0"
    ${If} ${AtLeastWin7}
        StrCpy $ComponentPlatformSupported "1"
    !ifdef NATIVE_PAYLOAD
    ${Else}
        ; Use the same hidden process and diagnostic path as normal setup.
        Push $EnginePayloadDirectory
        StrCpy $EnginePayloadDirectory "$NativeDirectory"
        ; A rejected folder can leave an earlier Inspect error here.
        StrCpy $InstallError ""
        StrCpy $EngineOutput ""
        StrCpy $EngineExitCode ""
        StrCpy $ProbeLegacyDesktop 1
        Call RunHelper
        StrCpy $ProbeLegacyDesktop 0
        Pop $EnginePayloadDirectory
        ${If} $InstallError == ""
        ${AndIf} $ChildStatus != "0"
        ${AndIf} $ChildStatus != "2"
            StrCpy $InstallError "error=platform_probe_failed child_exit=$ChildStatus"
        ${EndIf}
        ${If} $InstallError != ""
            StrCpy $InstallPhase "platform-check"
            Call FailInstallation
        ${ElseIf} $ChildStatus == "0"
            StrCpy $ComponentPlatformSupported "1"
        ${EndIf}
    !endif
    ${EndIf}
    ; Restrictive capability probe on a marked disposable target. It can only
    ; refuse installation, never enable the component on an unsupported OS.
    ReadEnvStr $0 "MTW_ENABLE_LIFECYCLE_FAULTS"
    ${If} $0 == "1"
    ${AndIf} ${FileExists} "$INSTDIR\.umtwp-test-fixture"
        ReadEnvStr $0 "MTW_TEST_COMPONENT_OS"
        ${If} $0 == "pre-win7"
            StrCpy $ComponentPlatformSupported "0"
        ${EndIf}
    ${EndIf}
    ${If} $ComponentPlatformSupported != "1"
        StrCpy $SelectedComponent "0"
        !ifdef NATIVE_PAYLOAD
        StrCpy $InstallError "error=unsupported_component_os component=terrain-movement-fix minimum=Windows7 exception=WindowsXP_SP3_x86_desktop,WindowsVista_SP2_x86_x64_desktop no_selection=1"
        StrCpy $LogLine "$InstallError"
        Call WriteDiagnostic
        MessageBox MB_ICONSTOP|MB_OK "This patch needs Windows XP SP3 or later." /SD IDOK
        !else
        StrCpy $InstallError "error=unsupported_component_os component=terrain-movement-fix minimum=Windows7 no_selection=1"
        StrCpy $LogLine "$InstallError"
        Call WriteDiagnostic
        MessageBox MB_ICONSTOP|MB_OK "Use Windows 7 or later for this option." /SD IDOK
        !endif
        SetErrorLevel 2
        Quit
    ${EndIf}
FunctionEnd

Function SelectEnginePayload
    ${If} $TerrainSelected == "1"
        ${If} $FastSelected == "1"
            ${If} $BattleIconSelected == "1"
                StrCpy $EnginePayloadDirectory "$NativeDirectory\payload-scroll-sprite-off-fast"
            ${Else}
                StrCpy $EnginePayloadDirectory "$NativeDirectory\payload-scroll-sprite-off-fast-icon-off"
            ${EndIf}
        ${ElseIf} $BattleIconSelected == "1"
            StrCpy $EnginePayloadDirectory "$NativeDirectory\payload-scroll-sprite-off"
        ${Else}
            StrCpy $EnginePayloadDirectory "$NativeDirectory\payload-scroll-sprite-off-icon-off"
        ${EndIf}
    ${ElseIf} $FastSelected == "1"
        ${If} $BattleIconSelected == "1"
            StrCpy $EnginePayloadDirectory "$NativeDirectory\payload-fast-icon"
        ${Else}
            StrCpy $EnginePayloadDirectory "$NativeDirectory\payload-fast-only"
        ${EndIf}
    ${ElseIf} $BattleIconSelected == "1"
        StrCpy $EnginePayloadDirectory "$NativeDirectory\payload-icon-only"
    ${Else}
        StrCpy $EnginePayloadDirectory "$NativeDirectory\payload-fast-only"
    ${EndIf}
    ${If} $ZoomSelected == "1"
        ${If} $TerrainSelected != "1"
        ${AndIf} $FastSelected != "1"
        ${AndIf} $BattleIconSelected != "1"
            StrCpy $EnginePayloadDirectory "$NativeDirectory\payload-zoom-only"
        ${Else}
            StrCpy $EnginePayloadDirectory "$EnginePayloadDirectory-zoom"
        ${EndIf}
    ${EndIf}
    ${If} $CreditsSelected == "1"
        ${If} $TerrainSelected != "1"
        ${AndIf} $FastSelected != "1"
        ${AndIf} $ZoomSelected != "1"
        ${AndIf} $BattleIconSelected != "1"
            StrCpy $EnginePayloadDirectory "$NativeDirectory\payload-credits-only"
        ${Else}
            StrCpy $EnginePayloadDirectory "$EnginePayloadDirectory-credits"
        ${EndIf}
    ${EndIf}
FunctionEnd

Function DetectGamePath
    ${If} ${FileExists} "$INSTDIR\Medieval_TW.exe"
        Return
    ${EndIf}
    StrCpy $0 "$INSTDIR"
    Call TryDetectedGamePath
    ${If} $9 == "1"
        Return
    ${EndIf}
    ${If} ${FileExists} "$EXEDIR\Medieval_TW.exe"
        StrCpy $INSTDIR "$EXEDIR"
        Return
    ${EndIf}
    StrCpy $0 "$EXEDIR"
    Call TryDetectedGamePath
    ${If} $9 == "1"
        Return
    ${EndIf}

    SetRegView 32
    ReadRegStr $0 HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\Steam App 345260" "InstallLocation"
    Call TryDetectedGamePath
    ${If} $9 == "1"
        Return
    ${EndIf}
    ReadRegStr $0 HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Steam App 345260" "InstallLocation"
    Call TryDetectedGamePath
    ${If} $9 == "1"
        Return
    ${EndIf}

    ReadRegStr $0 HKCU "Software\Valve\Steam" "SteamPath"
    Call TrySteamRoot
    ${If} $9 == "1"
        Return
    ${EndIf}
    ReadRegStr $0 HKLM "Software\Valve\Steam" "InstallPath"
    Call TrySteamRoot
    ${If} $9 == "1"
        Return
    ${EndIf}

    ${If} ${RunningX64}
        SetRegView 64
        ReadRegStr $0 HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\Steam App 345260" "InstallLocation"
        Call TryDetectedGamePath
        ${If} $9 == "1"
            SetRegView 32
            Return
        ${EndIf}
        ReadRegStr $0 HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Steam App 345260" "InstallLocation"
        Call TryDetectedGamePath
        ${If} $9 == "1"
            SetRegView 32
            Return
        ${EndIf}
        ReadRegStr $0 HKCU "Software\Valve\Steam" "SteamPath"
        Call TrySteamRoot
        ${If} $9 == "1"
            SetRegView 32
            Return
        ${EndIf}
        ReadRegStr $0 HKLM "Software\Valve\Steam" "InstallPath"
        Call TrySteamRoot
        ${If} $9 == "1"
            SetRegView 32
            Return
        ${EndIf}
        SetRegView 32
    ${EndIf}

    SetRegView 32
    ; Some Galaxy installations have a game entry but no uninstall key.
    ; This is only a hint. The native helper still verifies the folder.
    ReadRegStr $0 HKLM "Software\GOG.com\Games\1397939414" "path"
    Call TryDetectedGamePath
    ${If} $9 == "1"
        Return
    ${EndIf}
    ReadRegStr $0 HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\1397939414_is1" "InstallLocation"
    Call TryDetectedGamePath
    ${If} $9 == "1"
        Return
    ${EndIf}
    ReadRegStr $0 HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\1397939414_is1" "InstallLocation"
    Call TryDetectedGamePath
    ${If} $9 == "1"
        Return
    ${EndIf}

    ${If} ${RunningX64}
        SetRegView 64
        ReadRegStr $0 HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\1397939414_is1" "InstallLocation"
        Call TryDetectedGamePath
        ${If} $9 == "1"
            SetRegView 32
            Return
        ${EndIf}
        ReadRegStr $0 HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\1397939414_is1" "InstallLocation"
        Call TryDetectedGamePath
        ${If} $9 == "1"
            SetRegView 32
            Return
        ${EndIf}
        SetRegView 32
    ${EndIf}

    StrCpy $INSTDIR "$EXEDIR"
FunctionEnd

Function TryDetectedGamePath
    StrCpy $9 "0"
    ${If} $0 == ""
        Return
    ${EndIf}
    ${StrRep} $0 "$0" "/" "\"
    ; Interrupted replacement can temporarily remove the EXE. Keep this folder
    ; as a candidate instead of silently selecting another registered game.
    ; Metadata presence grants no mutation authority: native Inspect/Install
    ; must validate its account, directory identity, receipt, journal and copies.
    StrCpy $R0 "$0"
    StrCpy $R1 "$R0" 4
    ${If} $R1 != "\\?\"
        StrCpy $R1 "$R0" 2
        ${If} $R1 == "\\"
            StrCpy $R0 "$R0" "" 2
            StrCpy $R0 "\\?\UNC\$R0"
        ${Else}
            StrCpy $R0 "\\?\$R0"
        ${EndIf}
    ${EndIf}
    System::Call 'kernel32::GetFileAttributesW(w "$R0\Medieval_TW.exe") i.r11'
    ${If} $R1 != -1
        Goto detectedCandidateFound
    ${EndIf}
    System::Call 'kernel32::GetFileAttributesW(w "$R0\.unofficial-medieval-total-war-patch\install-manifest.json") i.r11'
    ${If} $R1 != -1
        Goto detectedCandidateFound
    ${EndIf}
    System::Call 'kernel32::GetFileAttributesW(w "$R0\.unofficial-medieval-total-war-patch-transaction\journal.json") i.r11'
    ${If} $R1 != -1
        Goto detectedCandidateFound
    ${EndIf}
    System::Call 'kernel32::GetFileAttributesW(w "$R0\.unofficial-medieval-total-war-patch-transaction\journal.json.mtw-previous") i.r11'
    ${If} $R1 == -1
        Return
    ${EndIf}
detectedCandidateFound:
    StrCpy $INSTDIR "$0"
    StrCpy $9 "1"
FunctionEnd

Function TrySteamRoot
    StrCpy $9 "0"
    ${If} $0 == ""
        Return
    ${EndIf}

    ${StrRep} $0 "$0" "/" "\"
    StrCpy $1 "$0\steamapps\common\Total War Medieval 1 Gold"
    Push $0
    StrCpy $0 "$1"
    Call TryDetectedGamePath
    Pop $0
    ${If} $9 == "1"
        Return
    ${EndIf}

    StrCpy $1 "$0\steamapps\libraryfolders.vdf"
    ${IfNot} ${FileExists} "$1"
        Return
    ${EndIf}
    ClearErrors
    FileOpen $2 "$1" r
    ${If} ${Errors}
        Return
    ${EndIf}
    ${Do}
        ClearErrors
        FileRead $2 $3
        ${If} ${Errors}
            ${ExitDo}
        ${EndIf}
        StrCpy $4 "$3"
        Call TrySteamLibraryFolderLine
        ${If} $9 == "1"
            FileClose $2
            Return
        ${EndIf}
    ${Loop}
    FileClose $2
FunctionEnd

Function TrySteamLibraryFolderLine
    StrCpy $9 "0"
    ${StrStr} $5 "$4" "$\"path$\""
    ${If} $5 == ""
        Return
    ${EndIf}
    StrCpy $5 "$5" "" 6
    ${StrStr} $5 "$5" "$\""
    ${If} $5 == ""
        Return
    ${EndIf}
    StrCpy $5 "$5" "" 1
    ${StrLoc} $6 "$5" "$\"" ">"
    ${If} $6 == ""
        Return
    ${EndIf}
    StrCpy $5 "$5" $6
    ${StrRep} $5 "$5" "\\" "\"
    StrCpy $5 "$5\steamapps\common\Total War Medieval 1 Gold"
    Push $0
    StrCpy $0 "$5"
    Call TryDetectedGamePath
    Pop $0
FunctionEnd

Function ExtractEngineResult
    Exch $R0
    StrCpy $EngineOperation $R0
    Call InvokeEngine
    Pop $R0
FunctionEnd

; Preserve the current top-left if it still fits. rcWork is in signed screen
; coordinates and excludes the taskbar on this window's monitor.
!ifdef NATIVE_PAYLOAD
Var CompactWizard
Var WizardLayout
Var FrameWidth
Var FrameHeight

; The header, footer and navigation buttons belong to the MUI template.
; Remember their actual positions in client coordinates before laying out
; our custom page. A scaled dialog cannot be restored with 96-DPI pixels.
!macro WizardRect ID
    GetDlgItem $0 $HWNDPARENT ${ID}
    ${If} $0 != 0
        ${If} $R9 == 0
            System::Call 'user32::GetWindowRect(p r0,p r1)'
            System::Call 'user32::MapWindowPoints(p0,p$HWNDPARENT,p r1,i2)'
        ${Else}
            System::Call '*$1(i.r2,i.r3,i.r4,i.r5)'
            IntOp $4 $4 - $2
            IntOp $5 $5 - $3
            System::Call 'user32::SetWindowPos(p r0,p0,i r2,i r3,i r4,i r5,i0x14)'
        ${EndIf}
    ${EndIf}
    IntOp $1 $1 + 16
!macroend

Function WizardControls
    IntOp $1 $WizardLayout + 16
    !insertmacro WizardRect 1034
    !insertmacro WizardRect 1036
    !insertmacro WizardRect 1037
    !insertmacro WizardRect 1038
    !insertmacro WizardRect 1039
    !insertmacro WizardRect 1028
    !insertmacro WizardRect 1256
    !insertmacro WizardRect 1035
    !insertmacro WizardRect 1045
    !insertmacro WizardRect 3
    !insertmacro WizardRect 1
    !insertmacro WizardRect 2
FunctionEnd

Function SaveWizardLayout
    ; One RECT for the frame and twelve for WizardControls.
    System::Alloc 208
    Pop $WizardLayout
    ${If} $WizardLayout == 0
        MessageBox MB_ICONSTOP|MB_OK "Setup ran out of memory. Close other programs and try again."
        Quit
    ${EndIf}
    System::Call 'user32::GetClientRect(p$HWNDPARENT,p$WizardLayout)'
    System::Call '*$WizardLayout(i,i,i.r4,i.r5)'
    System::Call 'user32::GetWindowRect(p$HWNDPARENT,p$WizardLayout)'
    System::Call '*$WizardLayout(i.r0,i.r1,i.r2,i.r3)'
    IntOp $2 $2 - $0
    IntOp $3 $3 - $1
    IntOp $FrameWidth $2 - $4
    IntOp $FrameHeight $3 - $5
    System::Call '*$WizardLayout(i r2,i r3)'
    StrCpy $R9 0
    Call WizardControls
FunctionEnd

!macro PlacePatchWizard WIDTH HEIGHT
    System::Store S
    StrCpy $R0 ${WIDTH}
    StrCpy $R1 ${HEIGHT}
    Call PlacePatchWizard
    System::Store L
!macroend

Function PlacePatchWizard
    StrCpy $CompactWizard 0
    ; Width zero requests the patch page. Its controls use client pixels.
    ${If} $R0 == 0
        IntOp $R0 $FrameWidth + 894
        IntOp $R1 $FrameHeight + 624
        StrCpy $R4 1
    ${Else}
        StrCpy $R4 0
    ${EndIf}
    StrCpy $8 0x16 ; keep the old position if a query fails
    System::Alloc 40
    Pop $0
    ${If} $0 != 0
        System::Call 'user32::GetWindowRect(p$HWNDPARENT,p r0)i.r1'
        ${If} $1 != 0
            System::Call '*$0(i.r2,i.r3)'
            System::Call 'user32::MonitorFromWindow(p$HWNDPARENT,i2)p.r1'
            System::Call '*$0(i40)' ; MONITORINFO.cbSize
            System::Call 'user32::GetMonitorInfoW(p r1,p r0)i.r1'
            ${If} $1 != 0
                System::Call '*$0(i,i,i,i,i,i.r4,i.r5,i.r6,i.r7)'
                ${If} $R4 == 1
                    IntOp $R2 $6 - $4
                    IntOp $R3 $7 - $5
                    ${If} $R2 < $R0
                    ${OrIf} $R3 < $R1
                        StrCpy $CompactWizard 1
                        IntOp $R0 $FrameWidth + 754
                        IntOp $R1 $FrameHeight + 504
                    ${EndIf}
                ${EndIf}
                IntOp $6 $6 - $R0
                IntOp $7 $7 - $R1
                ${If} $2 > $6
                    StrCpy $2 $6
                ${EndIf}
                ${If} $2 < $4
                    StrCpy $2 $4
                ${EndIf}
                ${If} $3 > $7
                    StrCpy $3 $7
                ${EndIf}
                ${If} $3 < $5
                    StrCpy $3 $5
                ${EndIf}
                StrCpy $8 0x14
            ${EndIf}
        ${EndIf}
        System::Free $0
    ${EndIf}
    System::Call 'user32::SetWindowPos(p$HWNDPARENT,p0,i r2,i r3,i R0,i R1,i r8)'
FunctionEnd
!endif

Function RestoreDefaultWizard
    !ifdef NATIVE_PAYLOAD
    ; Resize while visible so XP repaints the exposed desktop.
    ${If} $WizardLayout != ""
        System::Store S
        System::Call '*$WizardLayout(i.R0,i.R1)'
        Call PlacePatchWizard
        LockWindow on
        StrCpy $R9 1
        Call WizardControls
        System::Free $WizardLayout
        StrCpy $WizardLayout ""
        LockWindow off
        System::Store L
    ${EndIf}
    !else
    LockWindow on
    System::Call 'user32::SetWindowPos(p$HWNDPARENT,p0,i0,i0,i503,i390,i0x16)'
    GetDlgItem $0 $HWNDPARENT 1034
    System::Call 'user32::SetWindowPos(p$0,p0,i0,i0,i498,i57,i0x14)'
    GetDlgItem $0 $HWNDPARENT 1036
    System::Call 'user32::SetWindowPos(p$0,p0,i0,i57,i508,i2,i0x14)'
    GetDlgItem $0 $HWNDPARENT 1037
    System::Call 'user32::SetWindowPos(p$0,p0,i15,i8,i420,i16,i0x14)'
    GetDlgItem $0 $HWNDPARENT 1038
    System::Call 'user32::SetWindowPos(p$0,p0,i23,i26,i413,i26,i0x14)'
    GetDlgItem $0 $HWNDPARENT 1039
    System::Call 'user32::SetWindowPos(p$0,p0,i453,i13,i32,i32,i0x14)'
    GetDlgItem $0 $HWNDPARENT 1028
    System::Call 'user32::SetWindowPos(p$0,p0,i8,i305,i483,i13,i0x14)'
    GetDlgItem $0 $HWNDPARENT 1256
    System::Call 'user32::SetWindowPos(p$0,p0,i8,i305,i483,i13,i0x14)'
    GetDlgItem $0 $HWNDPARENT 1035
    System::Call 'user32::SetWindowPos(p$0,p0,i8,i313,i480,i2,i0x14)'
    GetDlgItem $0 $HWNDPARENT 1045
    System::Call 'user32::SetWindowPos(p$0,p0,i0,i313,i508,i2,i0x14)'
    GetDlgItem $0 $HWNDPARENT 3
    System::Call 'user32::SetWindowPos(p$0,p0,i252,i326,i75,i23,i0x14)'
    GetDlgItem $0 $HWNDPARENT 1
    System::Call 'user32::SetWindowPos(p$0,p0,i327,i326,i75,i23,i0x14)'
    GetDlgItem $0 $HWNDPARENT 2
    System::Call 'user32::SetWindowPos(p$0,p0,i413,i326,i75,i23,i0x14)'
    LockWindow off
    !endif
FunctionEnd

!ifdef NATIVE_PAYLOAD
!macro CompactWizardItem ID X Y W H
    GetDlgItem $0 $HWNDPARENT ${ID}
    System::Call 'user32::SetWindowPos(p$0,p0,i${X},i${Y},i${W},i${H},i0x14)'
!macroend

; 760x540 fits an 800x600 desktop with a normal taskbar.
Function ResizeCompactWizard
    System::Call 'user32::SetWindowPos(p$Dialog,p0,i16,i65,i716,i384,i0x14)'
    !insertmacro CompactWizardItem 1034   0   0 754 57
    !insertmacro CompactWizardItem 1036   0  57 754  2
    !insertmacro CompactWizardItem 1037  15   8 660 16
    !insertmacro CompactWizardItem 1038  23  26 660 26
    !insertmacro CompactWizardItem 1039 704  13  32 32
    !insertmacro CompactWizardItem 1028   8 449 720 13
    !insertmacro CompactWizardItem 1256   8 449 720 13
    !insertmacro CompactWizardItem 1035   8 462 720  2
    !insertmacro CompactWizardItem 1045   0 462 754  2
    !insertmacro CompactWizardItem 3    485 470  75 23
    !insertmacro CompactWizardItem 1    565 470  75 23
    !insertmacro CompactWizardItem 2    651 470  75 23
FunctionEnd
!endif

; Keep the same controls, messages and tab order in both layouts.
!macro CompactPatchControl HANDLE X Y W H
    !ifdef NATIVE_PAYLOAD
    ${If} $CompactWizard == 1
        System::Call 'user32::SetWindowPos(p${HANDLE},p0,i${X},i${Y},i${W},i${H},i0x14)'
    ${EndIf}
    !endif
!macroend

Function ResizePatchWizard
    !ifdef NATIVE_PAYLOAD
    ; Resize while visible so XP repaints the exposed desktop.
    System::Store S
    Call SaveWizardLayout
    System::Store L
    !insertmacro PlacePatchWizard 0 0
    LockWindow on
    ${If} $CompactWizard == 1
        Call ResizeCompactWizard
        LockWindow off
        Return
    ${EndIf}
    System::Call 'user32::SetWindowPos(p$Dialog,p0,i23,i69,i848,i500,i0x14)'
    !else
    LockWindow on
    System::Call 'user32::SetWindowPos(p$HWNDPARENT,p0,i0,i0,i900,i660,i0x16)'
    System::Call 'user32::SetWindowPos(p$Dialog,p0,i0,i0,i848,i500,i0x16)'
    !endif
    GetDlgItem $0 $HWNDPARENT 1034
    System::Call 'user32::SetWindowPos(p$0,p0,i0,i0,i894,i57,i0x14)'
    GetDlgItem $0 $HWNDPARENT 1036
    System::Call 'user32::SetWindowPos(p$0,p0,i0,i57,i894,i2,i0x14)'
    GetDlgItem $0 $HWNDPARENT 1037
    System::Call 'user32::SetWindowPos(p$0,p0,i15,i8,i790,i16,i0x14)'
    GetDlgItem $0 $HWNDPARENT 1038
    System::Call 'user32::SetWindowPos(p$0,p0,i23,i26,i790,i26,i0x14)'
    GetDlgItem $0 $HWNDPARENT 1039
    System::Call 'user32::SetWindowPos(p$0,p0,i844,i13,i32,i32,i0x14)'
    GetDlgItem $0 $HWNDPARENT 1028
    System::Call 'user32::SetWindowPos(p$0,p0,i8,i572,i870,i13,i0x14)'
    GetDlgItem $0 $HWNDPARENT 1256
    System::Call 'user32::SetWindowPos(p$0,p0,i8,i572,i870,i13,i0x14)'
    GetDlgItem $0 $HWNDPARENT 1035
    System::Call 'user32::SetWindowPos(p$0,p0,i8,i585,i870,i2,i0x14)'
    GetDlgItem $0 $HWNDPARENT 1045
    System::Call 'user32::SetWindowPos(p$0,p0,i0,i585,i894,i2,i0x14)'
    GetDlgItem $0 $HWNDPARENT 3
    System::Call 'user32::SetWindowPos(p$0,p0,i628,i593,i75,i23,i0x14)'
    GetDlgItem $0 $HWNDPARENT 1
    System::Call 'user32::SetWindowPos(p$0,p0,i708,i593,i75,i23,i0x14)'
    GetDlgItem $0 $HWNDPARENT 2
    System::Call 'user32::SetWindowPos(p$0,p0,i794,i593,i75,i23,i0x14)'
    LockWindow off
FunctionEnd

Function WelcomePageShow
    Call RestoreDefaultWizard
FunctionEnd

Function InstallPageShow
    Call RestoreDefaultWizard
FunctionEnd

; Inspect validates the target, owner, receipt and any pending transaction.
; Keep command line overrides and run the normal preflight again on Install.
!macro ReadChoice FLAG VAR BIT
    StrCpy $0 ""
    ${GetOptions} $CommandOptions "/${FLAG}FIX=" $0
    ${If} $0 == ""
        IntOp $0 $InstalledOptions & ${BIT}
        ${If} $0 != 0
            StrCpy $0 "1"
        ${EndIf}
    ${EndIf}
    StrCpy ${VAR} "$0"
!macroend

Function LoadInstalledOptions
    StrCpy $InstalledOptions "0"
    ; Skip the helper for incomplete paths and folders with no patch state.
    StrCpy $0 "$INSTDIR" 2 1
    ${If} $0 == ":\"
        StrCpy $0 "$INSTDIR" 3
        System::Call 'kernel32::GetDriveTypeW(w r0)i.r1'
        ${If} $1 != 4
            System::Call 'kernel32::GetFileAttributesW(w "\\?\$INSTDIR\.unofficial-medieval-total-war-patch")i.r0'
            System::Call 'kernel32::GetFileAttributesW(w "\\?\$INSTDIR\.unofficial-medieval-total-war-patch-transaction")i.r1'
            ${If} $0 != -1
            ${OrIf} $1 != -1
                StrCpy $EngineUninstaller ""
                Push "Inspect"
                Call ExtractEngineResult
                ${If} $EngineExitCode != "0"
                    StrCpy $InstalledOptions "0"
                ${EndIf}
                ; A later folder must not inherit this inspection's error.
                StrCpy $InstallError ""
                StrCpy $PlayerMessage ""
            ${EndIf}
        ${EndIf}
    ${EndIf}
    !insertmacro ReadChoice FASTMOVES $FastSelected 1
    !insertmacro ReadChoice ZOOM $ZoomSelected 2
    !insertmacro ReadChoice ECONOMY $EconomySelected 4
    Call SelectEnginePayload
FunctionEnd

Function ChoicesPathChanged
    Pop $0
    ; Group keystrokes into one lookup. A click made after typing takes
    ; precedence even if the timer has not fired yet.
    StrCpy $ChoiceDelay "2"
    StrCpy $EditedOptions "0"
FunctionEnd

!macro DisplayChoice VAR CONTROL BIT
    IntOp $0 $EditedOptions & ${BIT}
    ${If} $0 == 0
        ${NSD_SetState} ${CONTROL} ${VAR}
    ${EndIf}
!macroend

Function RefreshChoices
    StrCpy $ChoiceDelay "0"
    ${If} $INSTDIR == $ChoicesTarget
        Return
    ${EndIf}
    StrCpy $ChoicesTarget "$INSTDIR"
    Call LoadInstalledOptions
    !insertmacro DisplayChoice $FastSelected $FastCheck 1
    !insertmacro DisplayChoice $ZoomSelected $ZoomCheck 2
    !insertmacro DisplayChoice $EconomySelected $EconomyCheck 4
FunctionEnd


Function CompatibilityPageCreate
    IfSilent compatibilitySilent compatibilityInteractive
compatibilitySilent:
    Return
compatibilityInteractive:
    ${If} $PageVisited == "0"
        StrCpy $SavedTargetDir "$INSTDIR"
        StrCpy $ChoicesTarget "$INSTDIR"
        StrCpy $EditedOptions "0"
        StrCpy $ChoiceDelay "0"
        Call LoadInstalledOptions
        StrCpy $PageVisited "1"
    ${EndIf}

    !insertmacro MUI_HEADER_TEXT "Choose your options" "Hover over an option to see what it does."
    nsDialogs::Create 1018
    Pop $Dialog
    Call ResizePatchWizard
    ${NSD_OnBack} CompatibilityPageBack

    !ifdef NATIVE_PAYLOAD
    ; This page uses pixel coordinates. Match the normal 96-DPI Tahoma
    ; metrics even on XP desktops with enlarged system fonts.
    System::Call 'gdi32::CreateFontW(i -13,i0,i0,i0,i400,i0,i0,i0,i1,i0,i0,i0,i0,w "Tahoma")p.r0'
    StrCpy $PatchPageFont $0
    System::Call 'gdi32::CreateFontW(i -16,i0,i0,i0,i700,i0,i0,i0,i1,i0,i0,i0,i0,w "Tahoma")p.r0'
    StrCpy $PatchPageTitleFont $0
    StrCpy $PatchPageBodyFont $PatchPageFont
    !else
    CreateFont $PatchPageFont "Tahoma" "10" "400"
    CreateFont $PatchPageTitleFont "Tahoma" "12" "700"
    CreateFont $PatchPageBodyFont "Tahoma" "10" "400"
    !endif

    ${NSD_CreateLabel} 0 0 100% 18 "Game folder"
    Pop $0
    !insertmacro SET_TAHOMA $0 $PatchPageFont
    ${NSD_CreateText} 0 24 688 26 "$SavedTargetDir"
    Pop $TargetText
    !insertmacro CompactPatchControl $TargetText 0 24 590 26
    !insertmacro SET_TAHOMA $TargetText $PatchPageFont
    ${NSD_OnChange} $TargetText ChoicesPathChanged
    ${NSD_CreateButton} 700 23 110 28 "Browse..."
    Pop $BrowseButton
    !insertmacro CompactPatchControl $BrowseButton 602 23 110 28
    !insertmacro SET_TAHOMA $BrowseButton $PatchPageFont
    ${NSD_OnClick} $BrowseButton BrowseTarget

    ${NSD_CreateGroupBox} 0 62 320 60 "Required"
    Pop $0
    !insertmacro CompactPatchControl $0 0 56 296 50
    !insertmacro SET_TAHOMA $0 $PatchPageFont
    ${NSD_CreateCheckbox} 12 84 295 24 "${PRODUCT_NAME}"
    Pop $RequiredCheck
    !insertmacro CompactPatchControl $RequiredCheck 10 75 276 19
    !insertmacro SET_TAHOMA $RequiredCheck $PatchPageFont
    ; A manual checkbox also stays checked when software sends BM_CLICK.
    SendMessage $RequiredCheck ${BM_SETSTYLE} ${BS_CHECKBOX} 0
    ${NSD_Check} $RequiredCheck
    EnableWindow $RequiredCheck 0

    ${NSD_CreateGroupBox} 0 130 320 118 "Optional"
    Pop $0
    !insertmacro CompactPatchControl $0 0 114 296 93
    !insertmacro SET_TAHOMA $0 $PatchPageFont
    ${NSD_CreateCheckbox} 12 150 295 20 "${PRODUCT_FAST_COMPONENT_NAME}"
    Pop $FastCheck
    !insertmacro CompactPatchControl $FastCheck 10 135 276 19
    !insertmacro SET_TAHOMA $FastCheck $PatchPageFont
    ${If} $FastSelected == "1"
        ${NSD_Check} $FastCheck
    ${EndIf}
    ${NSD_OnClick} $FastCheck PreviewFast
    ${NSD_CreateCheckbox} 12 180 295 20 "${PRODUCT_ZOOM_COMPONENT_NAME}"
    Pop $ZoomCheck
    !insertmacro CompactPatchControl $ZoomCheck 10 156 276 19
    !insertmacro SET_TAHOMA $ZoomCheck $PatchPageFont
    ${If} $ZoomSelected == "1"
        ${NSD_Check} $ZoomCheck
    ${EndIf}
    ${NSD_OnClick} $ZoomCheck PreviewZoom
    ${NSD_CreateCheckbox} 12 210 295 20 "${PRODUCT_ECONOMY_COMPONENT_NAME}"
    Pop $EconomyCheck
    !insertmacro CompactPatchControl $EconomyCheck 10 177 276 19
    !insertmacro SET_TAHOMA $EconomyCheck $PatchPageFont
    ${If} $EconomySelected == "1"
        ${NSD_Check} $EconomyCheck
    ${EndIf}
    ${NSD_OnClick} $EconomyCheck PreviewEconomy
    ${NSD_CreateGroupBox} 340 62 506 430 "Preview"
    Pop $0
    !insertmacro CompactPatchControl $0 306 56 408 320
    !insertmacro SET_TAHOMA $0 $PatchPageFont
    ${NSD_CreateBitmap} 352 92 480 270 ""
    Pop $PreviewBitmap
    !insertmacro CompactPatchControl $PreviewBitmap 350 80 320 180
    ${NSD_CreateLabel} 352 374 480 28 ""
    Pop $PreviewTitle
    !insertmacro CompactPatchControl $PreviewTitle 318 262 384 22
    !insertmacro SET_TAHOMA $PreviewTitle $PatchPageTitleFont
    ${NSD_CreateLabel} 352 404 480 80 ""
    Pop $PreviewText
    !insertmacro CompactPatchControl $PreviewText 318 287 384 78
    !insertmacro SET_TAHOMA $PreviewText $PatchPageBodyFont

    StrCpy $PreviewImage ""
    StrCpy $CurrentPreviewKey ""
    StrCpy $LastPreviewFocus ""
    StrCpy $PreviewFocusChanged "0"
    StrCpy $R0 "patch"
    Call SetPreview
    ${NSD_CreateTimer} PreviewHoverTimer 120
    nsDialogs::Show
    ${NSD_KillTimer} PreviewHoverTimer
    ${If} $PreviewImage != ""
        System::Call "gdi32::DeleteObject(p$PreviewImage)"
        StrCpy $PreviewImage ""
    ${EndIf}
    System::Call "gdi32::DeleteObject(p$PatchPageFont)"
    System::Call "gdi32::DeleteObject(p$PatchPageTitleFont)"
    !ifndef NATIVE_PAYLOAD
    System::Call "gdi32::DeleteObject(p$PatchPageBodyFont)"
    !endif
FunctionEnd

Function PreviewFast
    Pop $0
    IntOp $EditedOptions $EditedOptions | 1
    StrCpy $R0 "fast"
    Call SetPreview
FunctionEnd

Function PreviewEconomy
    Pop $0
    IntOp $EditedOptions $EditedOptions | 4
    StrCpy $R0 "economy"
    Call SetPreview
FunctionEnd

Function PreviewZoom
    Pop $0
    IntOp $EditedOptions $EditedOptions | 2
    StrCpy $R0 "zoom"
    Call SetPreview
FunctionEnd

Function PreviewHoverTimer
    ${If} $ChoiceDelay > 0
        IntOp $ChoiceDelay $ChoiceDelay - 1
        ${If} $ChoiceDelay == 0
            Call ReadChoicesTarget
            ${If} $INSTDIR != ""
                Call RefreshChoices
            ${EndIf}
        ${EndIf}
    ${EndIf}
    Call PreviewFromCursor
FunctionEnd

Function PreviewFromCursor
    ; Keep a new focus pending while the pointer is over an option. Apply it
    ; after the pointer leaves so the preview follows keyboard navigation.
    System::Call "user32::GetFocus() p.r7"
    ${If} $7 != $LastPreviewFocus
        StrCpy $LastPreviewFocus $7
        StrCpy $PreviewFocusChanged "1"
    ${EndIf}

    System::Call "*(i 0, i 0) p.r8"
    System::Call "user32::GetCursorPos(p r8)i.r9"
    ${If} $9 == 0
        System::Free $8
        Goto previewFocus
    ${EndIf}
    System::Call "*$8(i.r0, i.r1)"
    System::Free $8

    System::Call "user32::WindowFromPoint(ir0, ir1)p.r7"
    ${If} $7 == 0
        Goto previewFocus
    ${EndIf}
    ${If} $7 != $HWNDPARENT
        System::Call "user32::IsChild(p$HWNDPARENT, pr7)i.r9"
        ${If} $9 == 0
            Goto previewFocus
        ${EndIf}
    ${EndIf}

    !insertmacro CHECK_PREVIEW_HOVER $RequiredCheck "patch"
    !insertmacro CHECK_PREVIEW_HOVER $FastCheck "fast"
    !insertmacro CHECK_PREVIEW_HOVER $EconomyCheck "economy"
    !insertmacro CHECK_PREVIEW_HOVER $ZoomCheck "zoom"
previewFocus:
    ${If} $PreviewFocusChanged != "1"
        Return
    ${EndIf}
    StrCpy $PreviewFocusChanged "0"
    System::Call "user32::GetFocus() p.r7"
    !insertmacro CHECK_PREVIEW_FOCUS $FastCheck "fast"
    !insertmacro CHECK_PREVIEW_FOCUS $ZoomCheck "zoom"
    !insertmacro CHECK_PREVIEW_FOCUS $EconomyCheck "economy"
FunctionEnd

Function SetPreview
    ${If} $CurrentPreviewKey == $R0
        Return
    ${EndIf}
    StrCpy $CurrentPreviewKey "$R0"

    ${If} $PreviewImage != ""
        System::Call "gdi32::DeleteObject(p$PreviewImage)"
        StrCpy $PreviewImage ""
    ${EndIf}

    ${If} $R0 == "fast"
        ${NSD_SetText} $PreviewTitle "${PRODUCT_FAST_COMPONENT_NAME}"
        ${NSD_SetText} $PreviewText "The game normally speeds through the AI turn. This adds a campaign option to slow down AI moves so you can see what each faction is doing."
        StrCpy $1 "$PLUGINSDIR\fast-computer-moves.bmp"
    ${ElseIf} $R0 == "economy"
        ${NSD_SetText} $PreviewTitle "${PRODUCT_ECONOMY_COMPONENT_NAME}"
        ${NSD_SetText} $PreviewText "The game normally doubles recruitment costs, upkeep and training times on the Huge unit size setting. This keeps them the same as on Default."
        StrCpy $1 "$PLUGINSDIR\unit-balance.bmp"
    ${ElseIf} $R0 == "zoom"
        ${NSD_SetText} $PreviewTitle "${PRODUCT_ZOOM_COMPONENT_NAME}"
        ${NSD_SetText} $PreviewText "The game normally resets your map zoom when you end the year. This adds a campaign option to keep it where you set it."
        StrCpy $1 "$PLUGINSDIR\campaign-zoom-option.bmp"
    ${Else}
        ${NSD_SetText} $PreviewTitle "${PRODUCT_NAME}"
        ${NSD_SetText} $PreviewText "Improves performance and fixes crashes, unit movement and graphics problems."
        StrCpy $1 "$PLUGINSDIR\compatibility.bmp"
    ${EndIf}

    ${If} $1 == ""
        ShowWindow $PreviewBitmap ${SW_HIDE}
    ${Else}
        ShowWindow $PreviewBitmap ${SW_SHOW}
        !ifdef NATIVE_PAYLOAD
        ${If} $CompactWizard == 1
            ${NSD_SetStretchedBitmap} $PreviewBitmap "$1" $PreviewImage
            Return
        ${EndIf}
        !endif
        ${NSD_SetImage} $PreviewBitmap "$1" $PreviewImage
    ${EndIf}
FunctionEnd

Function BrowseTarget
    Pop $0
    ${NSD_GetText} $TargetText $1
    nsDialogs::SelectFolderDialog "Select the game folder" "$1"
    Pop $2
    ${If} $2 != "error"
        ${NSD_SetText} $TargetText "$2"
    ${EndIf}
FunctionEnd

Function ReadOptionalChoices
    ${NSD_GetState} $FastCheck $0
    StrCpy $FastSelected "0"
    ${If} $0 == ${BST_CHECKED}
        StrCpy $FastSelected "1"
    ${EndIf}
    ${NSD_GetState} $EconomyCheck $0
    StrCpy $EconomySelected "0"
    ${If} $0 == ${BST_CHECKED}
        StrCpy $EconomySelected "1"
    ${EndIf}
    ${NSD_GetState} $ZoomCheck $0
    StrCpy $ZoomSelected "0"
    ${If} $0 == ${BST_CHECKED}
        StrCpy $ZoomSelected "1"
    ${EndIf}
FunctionEnd

Function CompatibilityPageBack
    ; Preserve the raw edit, including quotes, through Back and Next.
    ; A truncated edit must never reappear as a usable shorter path.
    System::Call 'user32::GetWindowTextLengthW(p $TargetText) i.r0'
    ${If} $0 >= ${NSIS_MAX_STRLEN}
        StrCpy $SavedTargetDir ""
    ${Else}
        ${NSD_GetText} $TargetText $SavedTargetDir
    ${EndIf}
    Call ReadOptionalChoices
    Call RestoreDefaultWizard
FunctionEnd

Function ReadChoicesTarget
    StrCpy $INSTDIR ""
    ; INSTDIR is a path variable. NSIS strips a drive colon if a quote
    ; precedes it, so normalize the raw edit value before assigning it.
    System::Call 'user32::GetWindowTextLengthW(p $TargetText) i.r0'
    ${If} $0 >= ${NSIS_MAX_STRLEN}
        Return
    ${EndIf}
    ${NSD_GetText} $TargetText $2
    ; Allow a quoted folder or the executable pasted from Explorer.
    StrCpy $0 "$2" 1
    StrCpy $1 "$2" 1 -1
    ${If} $0 == '$\"'
    ${AndIf} $1 == '$\"'
        StrCpy $2 "$2" -1 1
    ${EndIf}
    ${GetFileName} "$2" $0
    ${If} $0 == "Medieval_TW.exe"
    ${AndIf} ${FileExists} "$2"
        ${GetParent} "$2" $2
    ${EndIf}
    StrCpy $INSTDIR "$2"
    ; Never use a different directory after path sanitisation.
    ${If} "$2" != "$INSTDIR"
        ${AndIf} "$2" != "$INSTDIR\"
        StrCpy $INSTDIR ""
    ${EndIf}
FunctionEnd

Function CompatibilityPageLeave
    System::Call 'user32::GetWindowTextLengthW(p $TargetText) i.r0'
    ${If} $0 >= ${NSIS_MAX_STRLEN}
        MessageBox MB_OK|MB_ICONSTOP "The folder path is too long. Choose a shorter game folder path."
        Abort
    ${EndIf}
    Call ReadChoicesTarget
    ${If} $INSTDIR == ""
        MessageBox MB_OK|MB_ICONSTOP "Choose the game folder containing Medieval_TW.exe."
        Abort
    ${EndIf}
    ; If Install beat the timer, show any changed choices before committing.
    Call ReadOptionalChoices
    Push "$FastSelected$ZoomSelected$EconomySelected"
    Call RefreshChoices
    Call ReadOptionalChoices
    Pop $R9
    ${If} "$FastSelected$ZoomSelected$EconomySelected" != "$R9"
        Abort
    ${EndIf}
    StrCpy $SavedTargetDir "$INSTDIR"
    Call RequireComponentPlatform
    Call SelectEnginePayload
retryInspect:
    StrCpy $R0 "Inspect"
    StrCpy $EngineUninstaller ""
    Push $R0
    Call ExtractEngineResult
    ${If} $EngineExitCode != "0"
        Call ExplainFailure
        ${If} $CanRetry == "1"
            MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "$PlayerMessage$\r$\n$\r$\nSelect Retry when ready." IDRETRY retryInspect
            Abort
        ${EndIf}
        MessageBox MB_OK|MB_ICONSTOP "$PlayerMessage"
        Abort
    ${EndIf}
    Call RestoreDefaultWizard
FunctionEnd

Function FinishPageShow
    Call RestoreDefaultWizard
    ; Keep the text above the badges using the same dialog units as MUI.
    System::Call '*(i120,i57,i195,i47)p.r0'
    ${If} $0 != 0
        System::Call 'user32::MapDialogRect(p$HWNDPARENT,p r0)'
        System::Call '*$0(i.r1,i.r2,i.r3,i.r4)'
        System::Free $0
        System::Call 'user32::SetWindowPos(p$mui.FinishPage.Text,p0,i r1,i r2,i r3,i r4,i0x14)'
    ${EndIf}
    StrCpy $FinishBadgeHoverState ""
    ${NSD_CreateBitmap} 120u 169u 92u 17u ""
    Pop $DiscordButton
    ${NSD_SetImage} $DiscordButton "$PLUGINSDIR\discord-badge.bmp" $DiscordBadgeImage
    ${NSD_OnClick} $DiscordButton OpenDiscordInvite
    ${NSD_CreateBitmap} 223u 169u 92u 17u ""
    Pop $KofiButton
    ${NSD_SetImage} $KofiButton "$PLUGINSDIR\kofi-badge.bmp" $KofiBadgeImage
    ${NSD_OnClick} $KofiButton OpenKofiPage
    ${NSD_CreateTimer} FinishBadgeHoverTimer 60
FunctionEnd

Function FinishPageDestroyed
    ${NSD_KillTimer} FinishBadgeHoverTimer
    ${If} $KofiBadgeImage != ""
        ${NSD_FreeImage} $KofiBadgeImage
        StrCpy $KofiBadgeImage ""
    ${EndIf}
    ${If} $DiscordBadgeImage != ""
        ${NSD_FreeImage} $DiscordBadgeImage
        StrCpy $DiscordBadgeImage ""
    ${EndIf}
FunctionEnd

Function FinishBadgeHoverTimer
    System::Call "*(i 0, i 0) p.r8"
    System::Call "user32::GetCursorPos(p r8)i.r9"
    ${If} $9 == 0
        System::Free $8
        Return
    ${EndIf}
    System::Call "*$8(i.r0, i.r1)"
    System::Free $8
    StrCpy $R0 ""
    !insertmacro CHECK_FINISH_BADGE_HOVER $DiscordButton "discord"
    !insertmacro CHECK_FINISH_BADGE_HOVER $KofiButton "kofi"
    Call SetFinishBadgeHover
FunctionEnd

Function SetFinishBadgeHover
    ${If} $FinishBadgeHoverState == $R0
        Return
    ${EndIf}
    StrCpy $FinishBadgeHoverState "$R0"
    ${If} $DiscordBadgeImage != ""
        ${NSD_FreeImage} $DiscordBadgeImage
    ${EndIf}
    ${If} $R0 == "discord"
        ${NSD_SetImage} $DiscordButton "$PLUGINSDIR\discord-badge-hover.bmp" $DiscordBadgeImage
    ${Else}
        ${NSD_SetImage} $DiscordButton "$PLUGINSDIR\discord-badge.bmp" $DiscordBadgeImage
    ${EndIf}
    ${If} $KofiBadgeImage != ""
        ${NSD_FreeImage} $KofiBadgeImage
    ${EndIf}
    ${If} $R0 == "kofi"
        ${NSD_SetImage} $KofiButton "$PLUGINSDIR\kofi-badge-hover.bmp" $KofiBadgeImage
    ${Else}
        ${NSD_SetImage} $KofiButton "$PLUGINSDIR\kofi-badge.bmp" $KofiBadgeImage
    ${EndIf}
FunctionEnd

Function OpenDiscordInvite
    Pop $0
    ExecShell "open" "${PRODUCT_DISCORD_URL}"
FunctionEnd

Function OpenKofiPage
    Pop $0
    ExecShell "open" "${PRODUCT_KOFI_URL}"
FunctionEnd

Section "${PRODUCT_NAME}" MainSection
    SectionIn RO
    Call RequireComponentPlatform
    StrCpy $InstallPhase "prepare-uninstaller"
    Call LogPhase
    ClearErrors
    ; The engine commits this root-level executable in the same transaction as
    ; payload files, private originals, receipt and Windows registration.
    WriteUninstaller "$PLUGINSDIR\${PRODUCT_UNINSTALLER_FILENAME}"
    ${If} ${Errors}
        StrCpy $PlayerMessage "${SETUP_TEMP_FAILURE}"
        StrCpy $InstallError "error=uninstaller_generation_failed"
        Call FailInstallation
    ${EndIf}
    StrCpy $EngineUninstaller "$NativeDirectory\${PRODUCT_UNINSTALLER_FILENAME}"
    DetailPrint "Installing the patch and your chosen options..."
    StrCpy $LogLine "campaign_scroll_fix_selected=$ScrollSelected"
    Call WriteDiagnostic
    StrCpy $LogLine "sprite_clipping_fix_selected=$SpriteSelected"
    Call WriteDiagnostic
    StrCpy $LogLine "campaign_tutorial_resolution_fix_selected=$TutorialSelected"
    Call WriteDiagnostic
    StrCpy $LogLine "character_parchment_fix_selected=$ParchmentSelected"
    Call WriteDiagnostic
    StrCpy $LogLine "name_and_title_corrections_selected=$NameSelected"
    Call WriteDiagnostic
    StrCpy $LogLine "fast_computer_moves_option_selected=$FastSelected"
    Call WriteDiagnostic
    StrCpy $LogLine "unit_balance_fix_selected=$EconomySelected"
    Call WriteDiagnostic
    StrCpy $LogLine "keybinding_customisation_fix_selected=$KeySelected"
    Call WriteDiagnostic
    StrCpy $LogLine "campaign_zoom_option_selected=$ZoomSelected"
    Call WriteDiagnostic
    StrCpy $LogLine "credits_illustration_fix_selected=$CreditsSelected"
    Call WriteDiagnostic
    DetailPrint "Setup log: $LogDirectory"
retryInstall:
    StrCpy $R0 "Install"
    Push $R0
    Call ExtractEngineResult
    ${If} $EngineExitCode == "740"
        Call InstallWithAdministratorPermission
    ${EndIf}
    ${If} $EngineExitCode != "0"
    ${OrIf} $InstallError != ""
        ${If} $CanRetry == "1"
            IfSilent failInstall
            MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "$PlayerMessage$\r$\n$\r$\nSelect Retry when ready." /SD IDCANCEL IDRETRY retryInstall
            StrCpy $CanRetry "0"
            StrCpy $PlayerMessage ""
            SetErrorLevel 1
            Quit
        ${EndIf}
failInstall:
        Call FailInstallation
    ${EndIf}
    StrCpy $InstallPhase "complete"
    Call LogPhase
    StrCpy $LogLine "result=success operation=install"
    Call WriteDiagnostic
    Call RequireDiagnostics
    DetailPrint "Installation complete."
    SetErrorLevel 0
SectionEnd

!include "installer-uninstall.nsh"
