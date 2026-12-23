# What was tested

22 and 23 December 2026, Windows 11 build 28000, Windhawk 1.7.3, x64. Without administrator access; the real Windhawk data was only read.

## Tested, in a separate folder and under `HKCU\Software\PebbleShellSetupTest`

- `tests/run-tests.ps1`, with a small stand-in mod: new install, update, removal, a copy pasted by hand.
- A failure on purpose at every step of install, update and removal. For update and removal also killing the program half way. Each time registry values, permissions and files were identical to before.
- Code that does not compile, portable Windhawk, no Windhawk, ARM64 (simulated): it stops and changes nothing.
- `tests/run-tests.ps1 -Real`: the real Pebble Shell code, compiled for 32 and 64 bit and installed into the test folder. 25 seconds, at most 1242 MB of memory.
- `tests/compare-exports.js`: the compiled DLLs offer Windhawk the same entry points as the hand-built r49.
- `tests/compare-settings.js`: the settings reader against js-yaml on 45 mods. 41 equal, 0 different, 4 refused because of a notation it does not support (Pebble Shell is not one of them).
- `tests/window.ps1`: all states of the window, its buttons, the removal question and cancelling, in English and Turkish.
- `--dry-run` on a real Windhawk.
- Taking over from the r47 setup under its old name: undoing an install it left half done, updating and removing.

## Not tested

- A real installation: administrator access, writing to `C:\ProgramData` and HKLM, restarting Windhawk, and the DLLs compiled by this setup running in Windhawk.
- Going back after a real failed restart of Windhawk.
- A clean computer with a fresh Windhawk, real ARM64, a real portable Windhawk.
- A display really set to 125 % or more, screen readers, high contrast themes.
- How SmartScreen and antivirus programs react.
- Windhawk 2.x: the setup stops on purpose.
