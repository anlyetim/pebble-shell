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
- Apps, files and shortcuts pinned to the bar; it can also show every open app, like a taskbar. Drag something onto an open app and its window comes to the front
- A dock at any edge the bar is not at, in the size you like, with your open apps and pins of its own: point at an app to see its windows and close them with a cross, and windows shrink into it (off at first)
- Ready looks with one click, and one click back: like a Mac, like Windows or like Hyprland
- Show desktop, as a button or as a strip at the end of the bar, and a light or a drop of glass that follows the pointer on glass shapes (all off at first)
- Clock and date put together by clicking: seconds, 12 or 24 hours, weekday, year and more
- Notification center and small panels in the shape of the bar, or in one of their own
- Tiling or floating windows with smooth motion, thin or thick borders, workspaces and Alt+Tab; a maximized window keeps the gaps, the border and the bar
- Window groups: Win+G puts windows into one place, like tabs, and a small notch shows them all
- Transparent windows, with a blur behind them if you like, and darker windows without the focus
- Drag, resize and change workspaces with the mouse while you hold Win, Ctrl, Alt or Shift, as you choose; Win+X and Win+Z move or resize the window under the pointer; Win+V opens the clipboard history, with the arrow keys and Enter or the mouse
- A scratchpad: one window that comes over everything and goes away again, with Win+Y; Win+Shift+Y sends the window in front there
- Win + mouse wheel, and three- and four-finger touchpad swipes, for workspaces and panels
- Search that knows apps by their short names too (lol, vscode, ps), also those you have just installed, Run, emoji and clipboard panels
- Side panel with quick settings, calendar, tasks and timers, and Pebble's own notification cards, or leave notifications to Windows
- The volume of each app, with a right-click on the volume slider; a click on an AI ring opens that AI. Claude's ring turns gray when its app has not measured for half an hour, and its panel then has a **Refresh** button that opens Claude's tray menu, while that app has a tray icon
- File Explorer, older windows, message boxes, Open and Save, right-click menus that slide open, Windows' Settings app and Task Manager in Pebble's colors, and Terminal, PowerShell and cmd too if you turn that on
- The batteries of mouse, keyboard, headphones and controllers, as far as their drivers are known; a right-click on Wi-Fi lists the networks, to join or leave them
- The weather of a place you choose, on the bar (off at first)
- Music with long titles that scroll, system load, session screen, a sign for Caps, Num and Scroll Lock, a button for the input language, ten color schemes (KATANA is new), your own ones and colors from the wallpaper, five included fonts, seven icon packs and 12 languages
- Wallpapers of its own in the colors of the theme, or a picture of yours (off at first)

This is **v1.0.5**, the same version as [pebble-shell.wh.cpp](../pebble-shell.wh.cpp) in this repository.

## App or mod?

| | App | [Windhawk mod](../README.md) |
| --- | :---: | :---: |
| Needs Windhawk | No | Yes |
| Everything above | Yes | Yes |
| Its do not disturb turns on Windows' own as well | Yes, can be switched off | No |
| Looks for a newer version by itself | Yes, can be switched off | No |
| Task Manager in Pebble's colors | After one administrator prompt | Yes |

The two cannot run together. Turn the mod off in Windhawk before you install the app.

## How to use it

**1.** Open `PebbleShellAppSetup.exe`. Choose where to install it (your own `AppData\Local\Programs\PebbleShell` at first) and whether it starts with Windows, then press **Install**. It needs no administrator rights. The setup looks for the newest release on GitHub and installs that one, even if the file you opened is older. Without a connection it installs the version inside it.

**2.** For the settings, open Pebble Shell a second time or use the gear in the side panel.

**3.** To close it, use **Settings > About > Close Pebble Shell**. The taskbar, hidden windows and every colored program go back to how they were.

**4.** When there is a newer version, Pebble Shell tells you once with a notification. Click it: the new version is downloaded, checked and installed, and Pebble Shell opens again. Your settings stay. If you put the notification away, the **Update** button waits under **Settings > About**. Opening the setup and pressing **Update** does the same. The app has this from v1.0.1r1 on; to come from v1.0.1 or older, open the new setup once.

**5.** To remove it, press **Remove** in the setup, or use **Windows Settings > Apps > Pebble Shell**. This deletes its settings and its copies of pinned shortcuts too.

Coming from the mod? Export your settings there under **Settings > About > Backup** and import them here.

## Good to know

- **It is new** and was tried on one Windows 11 computer, for ARM on a test machine. Please [report problems](https://github.com/anlyetim/pebble-shell/issues).
- **ARM computers:** on Windows 11 for ARM the same setup puts in the files for ARM64, so that Explorer and other ARM64 programs can take Pebble's colors too. Pebble Shell itself and 32-bit programs run emulated there; emulated x64 programs keep their own colors. It passed a test on a real ARM64 Windows 11 test machine, GitHub's, but has not run on somebody's own ARM computer yet. Please [report](https://github.com/anlyetim/pebble-shell/issues) what you see.
- To color the programs, two small helpers load Pebble's coloring library into them, as Windhawk does for the mod. Games and anti-cheat programs are left alone. When Pebble Shell closes or crashes, the programs take their colors back.
- Task Manager runs as administrator. To color it, turn on **Settings > System apps > More > Reach Task Manager**: Windows asks once and a scheduled task is set up. Removing Pebble Shell removes it.
- Touchpad gestures are off at first (**Settings > Keys and mouse**). While they are on, Windows' own swipes for the same fingers are off; they come back when Pebble Shell closes, crashes or is removed.
- Win+X, Win+Z and Win+V take the place of Windows' own. Change or empty them under **Settings > Keys and mouse** to give them back, Win+Y and Win+Shift+Y too; Win+G is under **Settings > Windows**; Win+V is Windows' while the shell's clipboard history is off.
- **Settings > System apps > Theme Terminal, PowerShell and cmd** is off at first. It changes Terminal's settings file, the colors of the old console window and PowerShell's start file. All of it is put back when you turn it off, and when Pebble Shell closes, crashes or is removed.
- Glass turns solid with the battery saver, over a remote connection and without Windows' transparency effects. Glass and blur were not tried with two displays, and not with the real Wallpaper Engine in the app.
- League of Legends is meant to be left alone, but this was not tried with the real game.
- The wallpaper stays when Pebble Shell closes. The one you had comes back when you turn Pebble's off, after a crash and when you remove Pebble Shell. The pictures are in `%LOCALAPPDATA%\PebbleShell\Wallpapers`; up to 40 MB of them are kept ready, and the Paint design needs about 5 MB more for a Full HD display and 18 MB for 4K. Removing Pebble Shell deletes them. This was not tried on a real desktop with the app.
- Windows' taskbar is hidden by default; its tray icons are in the bar. The dock cannot be used together with it, and never shares an edge with the bar.
- **Settings > Alerts and tools > Shown by** gives notifications back to Windows: Pebble then shows no cards, reads none and leaves Windows' do not disturb alone. Only news of a new Pebble Shell still comes as a card of its own. This and the dock, with its live previews and the shrinking windows, were not tried on a real desktop with the app.
- Windows that run as administrator cannot be moved or hidden, and shortcuts do not work while one is in front. Such a window keeps its own buttons: a hidden bar does not come up over them.
- Settings are kept in `%LOCALAPPDATA%\PebbleShell`. When you pin a shortcut that belongs to no installed app, a copy of it goes into the folder `Pins` there, so you may delete the first one. Taking it off the bar deletes the copy. There is no telemetry.
- The weather is off until you turn it on in **Settings > Bar > gear of Weather** and choose a place. Then [Open-Meteo.com](https://open-meteo.com/) is asked every 20 minutes over HTTPS with the coordinates of that place, rounded to about 1 km. While you look for a place it gets your text, the country and the language. Like every website it sees your IP address and may keep it for up to 90 days. Weather data by Open-Meteo.com (CC BY 4.0), places by [GeoNames](https://www.geonames.org/) (CC BY 4.0).

## Looking for updates

- **When:** the app asks a few minutes after it starts and then about once a day, never while a game or a full-screen program is in front. Turn it off under **Settings > About > Look for updates**. The setup asks each time you open its window.
- **What is asked:** the address `github.com/anlyetim/pebble-shell/releases/latest`, which answers with the newest version, and that release's `SHA256SUMS.txt`. The setup itself is downloaded only after you click. Nothing about you, your computer or your version is sent. As with any web page, GitHub sees your IP address.
- **What is checked:** the file must have the SHA-256 from that release and carry its version number. Otherwise it is deleted without being opened. An older version is never installed. If an update fails, the version you have goes on and tells you.
- **What this cannot do:** the SHA-256 comes from the same place as the file. It finds a broken download. It does not protect you if someone takes over the GitHub account of this project.

## The warning from Windows

The files are not signed, and the app loads code into other programs, so SmartScreen or an antivirus may warn about it. To check that you have the right file:

```powershell
(Get-FileHash .\PebbleShellAppSetup.exe).Hash
```

SHA-256: `f3997489d4c76cd3368332f9052653cac7a4b754780a10c70a2175f9b82a017e`

## Build it yourself

You only need Windhawk, its compiler is used. In this folder:

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

It reads [pebble-shell.wh.cpp](../pebble-shell.wh.cpp), applies the small changes in [src/patches.txt](src/patches.txt) and writes to `out`: `PebbleShell.exe`, the two helpers, the two libraries and `PebbleShellAppSetup.exe`, which carries them. The download above was built this way from the mod in this repository.

License: [GPL-3.0](../LICENSE). Hooking uses [MinHook](third_party/minhook/LICENSE.txt), in ARM64 programs [code of its own](src/host/hook_arm64.h). The [icons](third_party/icons/LICENSE.txt) are Material Symbols (Apache 2.0), Ionicons, Phosphor, Fluent System Icons, Tabler and Pixelarticons (MIT). The setup's look comes from [Pebble Shell Windhawk Installer](../installer/README.md). [Thanks](../README.md#thanks) to everyone whose work helped.
