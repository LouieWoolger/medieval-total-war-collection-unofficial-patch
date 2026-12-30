#requires -Version 5.1
<#
.SYNOPSIS
Remove one trusted local installation and return the actual removal status.
Use the uninstaller SHA-256 recorded at installation, from a trusted copy.
Run as the installing user. A nonzero result needs attention before retrying.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string] $GameDirectory,
    [Parameter(Mandatory)][ValidatePattern('^[a-fA-F0-9]{64}$')][string] $UninstallerSHA256
)
$ErrorActionPreference = 'Stop'
$code = 2
$copy = $null
try {
    if ($GameDirectory -notmatch '^[a-zA-Z]:[\\/]' -or $GameDirectory -match '[\x00-\x1f"]') {
        throw 'Give the full path to the game folder.'
    }
    $game = Get-Item -LiteralPath $GameDirectory -Force
    if (!$game.PSIsContainer -or !$game.Parent) { throw 'Select a game folder.' }
    $root = $game.FullName.TrimEnd('\')
    $folder = Join-Path $root '.unofficial-medieval-total-war-patch'
    $manifest = Join-Path $folder 'install-manifest.json'
    $uninstall = Join-Path $root "Uninstall Vundult's MTW Patch.exe"
    foreach ($item in @($folder, $manifest, $uninstall)) {
        if ((Get-Item -LiteralPath $item -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) {
            throw 'Select the original installation without links.'
        }
    }
    for ($parent = $game; $parent; $parent = $parent.Parent) {
        if ($parent.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'Use the original folder path.' }
    }
    $record = [IO.File]::ReadAllText($manifest) | ConvertFrom-Json
    if ($record.target_directory -ne $root -or $record.status -ne 'installed' -or
        $record.owner_sid -ne [Security.Principal.WindowsIdentity]::GetCurrent().User.Value -or
        $record.uninstaller_filename -ne [IO.Path]::GetFileName($uninstall) -or
        $record.registration_key -notmatch '^UnofficialMedievalPatch-[a-f0-9]{32}$' -or
        $record.uninstaller_sha256 -ne $UninstallerSHA256) {
        throw 'Check the game folder, installing account and removal file.'
    }

    # The normal NSIS starter can exit before the child restores anything.
    # Run our verified, disposable copy synchronously with _?= last and unquoted.
    $temp = Join-Path ([IO.Path]::GetTempPath()) ('MTW-' + [guid]::NewGuid().ToString('N'))
    $null = New-Item -ItemType Directory -Path $temp -ErrorAction Stop
    Write-Output "Removal logs in $temp"
    $file = Join-Path $temp 'Remove.exe'
    [IO.File]::Copy($uninstall, $file, $false)
    $copy = $file
    $sha = [Security.Cryptography.SHA256]::Create()
    try {
        $digest = [BitConverter]::ToString($sha.ComputeHash([IO.File]::ReadAllBytes($copy))).Replace('-', '')
    } finally {
        $sha.Dispose()
    }
    if ($digest -ne $UninstallerSHA256) {
        throw 'The installed removal file has changed. Repair the patch first.'
    }
    $arguments = '/S /LOGDIR="' + $temp + '" _?=' + $root
    if ($arguments.Length + $copy.Length -ge 980) { throw 'The folder path is too long.' }
    $child = Start-Process -FilePath $copy -WorkingDirectory $temp -ArgumentList $arguments -WindowStyle Hidden -Wait -PassThru
    $code = $child.ExitCode
    if ($code -eq 0) {
        $code = 5
        $logs = @(Get-ChildItem -LiteralPath $temp -Filter installer.log -Recurse -File)
        $key = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\' + $record.registration_key
        if ($logs.Count -ne 1 -or
            ![IO.File]::ReadAllText($logs[0].FullName, [Text.Encoding]::Unicode).Contains('result=success operation=uninstall')) {
            throw 'No final success log was found. Verify removal before retrying.'
        }
        # The engine removes its own values and preserves the container and unrelated entries.
        if (Test-Path -LiteralPath $key) {
            $owned = @('DisplayName', 'DisplayVersion', 'Publisher', 'InstallLocation', 'DisplayIcon',
                'UninstallString', 'QuietUninstallString', 'NoModify', 'NoRepair', 'URLInfoAbout',
                'ProductId', 'InstallationId', 'OwnerSid')
            foreach ($name in (Get-Item -LiteralPath $key).GetValueNames()) {
                if ($owned -contains $name) { throw 'The patch registration remains. Check the removal log.' }
            }
        }
        if (Test-Path -LiteralPath $manifest) { throw 'The installation record remains. Check the removal log.' }
        if (Test-Path -LiteralPath $uninstall) { throw 'The uninstaller remains. Check the removal log.' }
        $code = 0
        Write-Output 'Removal completed and verified.'
    } else {
        Write-Warning "Removal returned $code. Check the logs before retrying."
    }
} catch {
    [Console]::Error.WriteLine($_.Exception.Message)
} finally {
    if ($copy) { Remove-Item -LiteralPath $copy -ErrorAction SilentlyContinue }
}
exit $code
