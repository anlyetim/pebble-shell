<div align="center">

<img src="../logo.svg" width="110" alt="Pebble Shell">

# Pebble Shell App

**Pebble Shell as a standalone Windows app. No Windhawk needed.**

**English** · [Türkçe](README.tr.md) · [Back to Pebble Shell](../README.md)

### [Download PebbleShell.exe](https://github.com/anlyetim/pebble-shell/raw/main/App/PebbleShell.exe)

</div>

> [!IMPORTANT]
> **The app does not support changing Win32 themes yet.** Message boxes, right-click menus, Open and Save, Control Panel, Registry Editor and other older windows keep the look of Windows. File Explorer, Task Manager and Windows' Settings app are not themed either. The switches for them are visible in Settings but do nothing. If you want these, use the [Windhawk mod](../README.md).

## What it has

- The bar, on any edge and in six shapes
- Tiling or floating windows, workspaces and Alt+Tab
- Search, Run, emoji and clipboard panels
- Side panel with quick settings, calendar, tasks and timers
- Music, system load, session screen, nine color schemes and 12 languages

## App or mod?

| | App | [Windhawk mod](../README.md) |
| --- | :---: | :---: |
| Needs Windhawk | No | Yes |
| Bar, windows, workspaces, search, side panel | Yes | Yes |
| Themes for Win32 windows, File Explorer, Task Manager and Settings | Not yet | Yes |
| Other programs' tray icons in the bar | Not yet | Yes |
| Pebble's own notification cards | Not yet, Windows shows its own | Yes |

The two cannot run together. Turn the mod off in Windhawk before you open the app.

## How to use it

**1.** Open `PebbleShell.exe`. **Yes** installs it for your account and adds it to Start, **No** runs it from where it is. It needs no administrator rights.

**2.** For the settings, open the app a second time or use the gear in the side panel.

**3.** To start it with Windows, use **Settings > About**. This is off at first.

**4.** To close it, use **Settings > About > Close Pebble Shell**. The taskbar and hidden windows come back.

**5.** To remove it, use **Windows Settings > Apps > Pebble Shell**. This deletes its settings too.

Coming from the mod? Export your settings there under **Settings > Backup** and import them here.

## Good to know

- **It is new** and was tried on one Windows 11 computer. Please [report problems](https://github.com/anlyetim/pebble-shell/issues).
- The Windows taskbar is hidden by default. If you need its tray icons, turn it back on in Settings.
- Windows that run as administrator cannot be moved or hidden, and shortcuts do not work while one is in front.
- The app's do not disturb turns on Windows' own as well. You can switch this off under **Settings > Notifications**.
- If the app crashes, a small second copy of it brings back hidden windows and changed settings.
- Settings are kept in `%LOCALAPPDATA%\PebbleShell`. There is no telemetry and no update check.

## The warning from Windows

The file is not signed, so SmartScreen or an antivirus may warn about it. To check that you have the right file:

```powershell
(Get-FileHash .\PebbleShell.exe).Hash
```

SHA-256: `f4c380c4f418cb8cdb7a3c2021423bd92ddc006c935d1aa86798d71e9d84bbc3`

## Build it yourself

You only need Windhawk, its compiler is used. In this folder:

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

It reads [pebble-shell.wh.cpp](../pebble-shell.wh.cpp), applies the small changes in [src/patches.txt](src/patches.txt) and writes to `out`. Its SHA-256 differs from the one above.

The build also makes `PebbleShellHelper` and `PebbleShellHost` files. They are the unfinished part for themes, tray icons and notification cards, and load code into other programs. The download leaves them out.

License: [GPL-3.0](../LICENSE). Hooking uses [MinHook](third_party/minhook/LICENSE.txt). [Thanks](../README.md#thanks) to everyone whose work helped.
