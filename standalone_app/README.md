<div align="center">

<img src="../logo.svg" width="110" alt="Pebble Shell">

# Pebble Shell App

**Pebble Shell as a standalone Windows app. No Windhawk needed.**

**English** · [Türkçe](README.tr.md) · [Back to Pebble Shell](../README.md)

### [Download PebbleShellAppSetup.exe](https://github.com/anlyetim/pebble-shell/raw/main/standalone_app/PebbleShellAppSetup.exe)

<img src="images/setup-en.png" width="560" alt="The setup window with the install folder, a Start with Windows switch and an Install button">

</div>

## What it has

Everything the [Windhawk mod](../README.md) has:

- The bar, on any edge and in nine shapes, three of them glass, with other programs' tray icons; you drag its parts and buttons where you want them
- Notification center and small panels in the shape of the bar, or in one of their own
- Tiling or floating windows with smooth motion, thin or thick borders, workspaces and Alt+Tab
- Transparent windows, with a blur behind them if you like, and darker windows without the focus
- Hold Win+X or Win+Z to move or resize the window under the pointer; Win+V opens the clipboard history
- Win + mouse wheel, and three- and four-finger touchpad swipes, for workspaces and panels
- Search, Run, emoji and clipboard panels
- Side panel with quick settings, calendar, tasks and timers, and Pebble's own notification cards
- File Explorer, older windows, message boxes, Open and Save, right-click menus that slide open, Windows' Settings app and Task Manager in Pebble's colors, and Terminal, PowerShell and cmd too if you turn that on
- Music, system load, session screen, a sign for Caps, Num and Scroll Lock, nine color schemes, four included fonts and 12 languages

This is **v1.0.1**, the same version as [pebble-shell.wh.cpp](../pebble-shell.wh.cpp) in this repository.

## App or mod?

| | App | [Windhawk mod](../README.md) |
| --- | :---: | :---: |
| Needs Windhawk | No | Yes |
| Everything above | Yes | Yes |
| Its do not disturb turns on Windows' own as well | Yes, can be switched off | No |
| Task Manager in Pebble's colors | After one administrator prompt | Yes |

The two cannot run together. Turn the mod off in Windhawk before you install the app.

## How to use it

**1.** Open `PebbleShellAppSetup.exe`. Choose where to install it (your own `AppData\Local\Programs\PebbleShell` at first) and whether it starts with Windows, then press **Install**. It needs no administrator rights.

**2.** For the settings, open Pebble Shell a second time or use the gear in the side panel.

**3.** To close it, use **Settings > About > Close Pebble Shell**. The taskbar, hidden windows and every colored program go back to how they were.

**4.** To update, open a newer setup and press **Update**. Your settings stay. The setup names the version it brings and the one you have; in the app it is under **Settings > About**.

**5.** To remove it, press **Remove** in the setup, or use **Windows Settings > Apps > Pebble Shell**. This deletes its settings too.

Coming from the mod? Export your settings there under **Settings > Backup** and import them here.

## Good to know

- **It is new** and was tried on one Windows 11 computer. Please [report problems](https://github.com/anlyetim/pebble-shell/issues).
- To color the programs, two small helpers load Pebble's coloring library into them, as Windhawk does for the mod. Games and anti-cheat programs are left alone. When Pebble Shell closes or crashes, the programs take their colors back.
- Task Manager runs as administrator. To color it, turn on **Settings > System apps > Reach Task Manager**: Windows asks once and a scheduled task is set up. Removing Pebble Shell removes it.
- Touchpad gestures are off at first (**Settings > Touchpad**). While they are on, Windows' own swipes for the same fingers are off; they come back when Pebble Shell closes, crashes or is removed.
- Win+X, Win+Z and Win+V take the place of Windows' own. Change or empty them under **Settings > Shortcuts** to give them back; Win+V is Windows' while the shell's clipboard history is off.
- **Settings > System apps > Theme Terminal, PowerShell and cmd** is off at first. It changes Terminal's settings file, the colors of the old console window and PowerShell's start file. All of it is put back when you turn it off, and when Pebble Shell closes, crashes or is removed.
- Glass turns solid with the battery saver, over a remote connection and without Windows' transparency effects. Glass and blur were not tried with two displays, and not with the real Wallpaper Engine in the app.
- League of Legends is meant to be left alone, but this was not tried with the real game.
- Windows' taskbar is hidden by default; its tray icons are in the bar.
- Windows that run as administrator cannot be moved or hidden, and shortcuts do not work while one is in front.
- Settings are kept in `%LOCALAPPDATA%\PebbleShell`. There is no telemetry and no update check.

## The warning from Windows

The files are not signed, and the app loads code into other programs, so SmartScreen or an antivirus may warn about it. To check that you have the right file:

```powershell
(Get-FileHash .\PebbleShellAppSetup.exe).Hash
```

SHA-256: `bc8ca6af8d588f79a6d5bdf444c380ca1cf80cd76e84998e39b1eaac7d2281e4`

## Build it yourself

You only need Windhawk, its compiler is used. In this folder:

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

It reads [pebble-shell.wh.cpp](../pebble-shell.wh.cpp), applies the small changes in [src/patches.txt](src/patches.txt) and writes to `out`: `PebbleShell.exe`, the two helpers, the two libraries and `PebbleShellAppSetup.exe`, which carries them. The download above was built this way from the mod in this repository.

License: [GPL-3.0](../LICENSE). Hooking uses [MinHook](third_party/minhook/LICENSE.txt). The setup's look comes from [Pebble Shell Windhawk Installer](../installer/README.md). [Thanks](../README.md#thanks) to everyone whose work helped.
