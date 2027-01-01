<div align="center">

<img src=".github/banner_07.png" alt="Vundult's M:TW Patch" width="900">

[![Downloads](https://img.shields.io/github/downloads/LouieWoolger/vundults-medieval-total-war-patch/total?style=for-the-badge)](https://github.com/LouieWoolger/vundults-medieval-total-war-patch/releases)
[![Release](https://img.shields.io/github/v/release/LouieWoolger/vundults-medieval-total-war-patch?style=for-the-badge)](https://github.com/LouieWoolger/vundults-medieval-total-war-patch/releases/latest)
[![Discord](https://img.shields.io/discord/1505490825889579018?style=for-the-badge&logo=discord&label=Discord&color=5865F2)](https://discord.gg/zKbDADqWRC)
[![Ko-fi](https://img.shields.io/badge/Ko--fi-Support-FF5F5F?style=for-the-badge&logo=ko-fi)](https://ko-fi.com/louiewoolger)

</div>

An unofficial patch for **Medieval: Total War Collection** on Steam and GOG. It improves performance, fixes crashes, unit movement and graphics problems, and adds a few optional features.

Artwork by **Ekaterina Woolger**.

## What it fixes

**Battles**

- Units go where you click, and dragging out formations works properly.
- Unit portraits no longer disappear after Alt+Tab.
- Some units get their missing weapons and shields back.
- Fallen soldiers from some units no longer disappear.
- Arquebusiers in the front rank kneel while they reload.
- Smoke and dust look right at high frame rates.

**Campaign**

- The pre-battle screen no longer crashes.
- The map scrolls at the right speed at high frame rates.
- The tutorial no longer resets your resolution to 800x600.
- The parchment background behind character attributes is back.
- Sicilian and Welsh names and titles are corrected, along with faction titles in marriage letters.

**General**

- The game runs better, with less stuttering.
- You can use a wider range of keys in the key bindings.
- Illustrations no longer flash during the end credits.

## Optional features

- **Slow Computer Moves Option:** The game normally speeds through the AI turn. This adds a campaign option to slow down AI moves so you can see what each faction is doing.
- **Keep Campaign Zoom Option:** The game normally resets your map zoom when you end the year. This adds a campaign option to keep it where you set it.
- **Huge Unit Size Cost Fix:** The game normally doubles recruitment costs, upkeep and training times on the Huge unit size setting. This keeps them the same as on Default.

## Requirements

- Windows XP SP3 or later
- Medieval: Total War Collection from Steam or GOG

The patch also works with the XL 3.0 mod and its Tyberius 2.2 add-on. If you add either one after the patch, run the patch installer again.

## Install

1. Close the game.
2. Download the installer from the [latest release](https://github.com/LouieWoolger/vundults-medieval-total-war-patch/releases/latest) and run it.
3. Check the game folder. If it's wrong, choose the folder that contains `Medieval_TW.exe`.
4. Tick the optional features you want, then click **Install**.

The installer isn't signed, so Windows may show a warning. Click **More info**, then **Run anyway**.

To update the patch or change your options, run the latest installer again.

## Uninstall

Run `Uninstall Vundult's MTW Patch.exe` in your game folder. This restores your original game files and keeps your saves.

## Help

Ask on [Discord](https://discord.gg/zKbDADqWRC) or [open an issue](https://github.com/LouieWoolger/vundults-medieval-total-war-patch/issues). If setup failed, include the newest log from `%LOCALAPPDATA%\Vundult's MTW Patch\Logs`.

## Build from source

You need these installed and in your `PATH`:

- Python 3.9 or newer with `pefile`
- NSIS 3.11 or newer
- 7-Zip
- LLVM 22.1.8
- MSYS2 with 32-bit MinGW-w64 GCC 16.1.0

Use these LLVM and GCC versions. The build checks for an exact match.

Run this from the repository folder:

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1 -NativeTerrain -BuildDirectory ..\mtw-build
```

The installer is saved to `dist\Vundult's MTW Patch.exe`.
