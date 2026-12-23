<div align="center">

<img src="../logo.svg" width="110" alt="Pebble Shell">

# Pebble Shell Windhawk Installer

**Installs or updates the Windhawk version of Pebble Shell with one click.**<br>
**No Windhawk? Use the [standalone app](../standalone_app/README.md) instead.**

**English** · [Türkçe](README.tr.md) · [Back to Pebble Shell](../README.md)

### [Download PebbleShellWindhawkInstaller.exe](https://github.com/anlyetim/pebble-shell/raw/main/installer/PebbleShellWindhawkInstaller.exe)

<img src="images/ready-en.png" width="560" alt="The setup window with an Install button">

</div>

## What it does

- **Pebble Shell is not there yet:** adds it to Windhawk and turns it on.
- **It is already there:** updates it to the version in this setup. Your settings stay, only new ones are added.
- **You pasted the code into Windhawk by hand:** that copy is turned off and its settings are taken over.

The version inside is **1.0 · r49**, the same as [pebble-shell.wh.cpp](../pebble-shell.wh.cpp) in this repository.

## How to use it

**1.** Install [Windhawk](https://windhawk.net) if you do not have it. Without it the setup changes nothing and only offers the link.

<img src="images/windhawk-en.png" width="420" alt="Windhawk comes first">

**2.** Open `PebbleShellWindhawkInstaller.exe`, press **Install** or **Update**, and allow administrator access. The code is compiled on your computer, in about half a minute.

<img src="images/working-en.png" width="420" alt="Compiling"> <img src="images/done-en.png" width="420" alt="Pebble Shell is on">

**3.** To remove it, open the setup again and press **Remove**. Windhawk and your other mods stay.

<img src="images/update-en.png" width="420" alt="Update and Remove buttons"> <img src="images/remove-en.png" width="420" alt="Remove Pebble Shell?">

## Good to know

- **It is new.** Installing, updating, failing half way and removing were tried in a separate test area. A full installation with administrator access has not been tested yet. Details: [TESTING.md](TESTING.md). Please [report problems](https://github.com/anlyetim/pebble-shell/issues).
- Everything is backed up first. If a step fails, or the power goes out, the setup puts it back.
- It needs Windows 11, a 64-bit Intel or AMD computer and a normal (not portable) Windhawk 1.x. Otherwise it says so and stops.
- It downloads nothing and sends nothing. The log is `C:\ProgramData\PebbleShellSetup\setup.log` and does not contain your user name.

## The warning from Windows

The file is not signed, so SmartScreen or an antivirus may warn about it. To check that you have the right file:

```powershell
(Get-FileHash .\PebbleShellWindhawkInstaller.exe).Hash
```

SHA-256: `67908f8f593874dbc939ddcf4c9bd75c8ac2620ce2463dc322d725334829241d`

## Build it yourself

You only need Windhawk, its compiler is used. In this folder:

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

The result is in `dist`. Its SHA-256 differs from the one above, because the build time is part of the file.

License: [GPL-3.0](../LICENSE)
