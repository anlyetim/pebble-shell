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

The version inside is **v1.0.5**, the same as [pebble-shell.wh.cpp](../pebble-shell.wh.cpp) in this repository.

## How to use it

**1.** Install [Windhawk](https://windhawk.net) if you do not have it. Without it the setup changes nothing and only offers the link.

<img src="images/windhawk-en.png" width="420" alt="Windhawk comes first">

**2.** Open `PebbleShellWindhawkInstaller.exe`, press **Install** or **Update**, and allow administrator access. The code is compiled on your computer, in a few minutes (about 2½ on a fast computer, longer on ARM).

<img src="images/working-en.png" width="420" alt="Compiling"> <img src="images/done-en.png" width="420" alt="Pebble Shell is on">

**3.** To remove it, open the setup again and press **Remove**. Windhawk and your other mods stay.

<img src="images/update-en.png" width="420" alt="Update and Remove buttons"> <img src="images/remove-en.png" width="420" alt="Remove Pebble Shell?">

## It goes online: the newest version

From the release after v1.0.1 on, the setup asks GitHub for the newest Pebble Shell release when it opens. The window appears at once; the answer follows within a few seconds. If the release on GitHub is newer than the one inside the file, the window offers it:

<img src="images/up-newer-en.png" width="420" alt="Pebble Shell v9.9.9 is out, with Get and Install buttons">

- **Get** downloads that release's own `PebbleShellWindhawkInstaller.exe` and `SHA256SUMS.txt` from `github.com/anlyetim/pebble-shell/releases` into a new folder of its own, checks the SHA-256 and that the file names itself that release, and then starts it. The newer setup does the installing, with its own code and its own steps. It does not look again.
- **Install** next to it installs the version inside this file, without going online.
- An older or the same release on GitHub is never downloaded.
- No answer in 6 seconds, offline, a broken download or a wrong SHA-256: the window says so and offers the version inside. A file that failed the check is never started.
- It only talks to github.com over https. It sends nothing about you or your computer: plain requests with the name `PebbleShellInstaller`, no cookies.
- To skip it: `PebbleShellWindhawkInstaller.exe --no-update`.

**What the check cannot do:** the SHA-256 comes from the same place as the file. It finds broken downloads, not a GitHub account that someone else has taken over.

## Good to know

- **It is new.** A full update with administrator access went well on one Windows 11 computer. Other computers are not tested yet. Details: [TESTING.md](TESTING.md). Please [report problems](https://github.com/anlyetim/pebble-shell/issues).
- Everything is backed up first. If a step fails, or the power goes out, the setup puts it back.
- It needs Windows 11 on a 64-bit Intel, AMD or ARM computer and a normal (not portable) Windhawk 1.x or 2.x. Otherwise it says so and stops. On ARM it also compiles the ARM version, as Windhawk does.
- **Windhawk 2** comes without its development tools, and the setup needs them to compile. It then says so and shows the steps: in Windhawk, **Create a new mod**, then **Install development tools**. The **Open Windhawk** button opens it, and the setup sees the tools by itself once they are there. Nothing is changed before that.
- Without a window (`--install`, as administrator) it ends with exit code 0 done, 1 failed, 3 cancelled, 4 Windhawk has no development tools.
- Apart from asking GitHub for the newest version (above), it downloads nothing and sends nothing. The log is `C:\ProgramData\PebbleShellSetup\setup.log` and does not contain your user name.

## The warning from Windows

The file is not signed, so SmartScreen or an antivirus may warn about it. To check that you have the right file:

```powershell
(Get-FileHash .\PebbleShellWindhawkInstaller.exe).Hash
```

SHA-256: `cdc77034d88253da01bada11d9b13b9fd78dc4a444341473f4babd69424f0bbe`

## Build it yourself

You only need Windhawk, its compiler is used. In this folder:

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

The result is in `dist`. Its SHA-256 differs from the one above, because the build time is part of the file.

License: [GPL-3.0](../LICENSE)
