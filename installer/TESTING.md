# What was tested

22 and 23 December 2026, Windows 11 build 28000, Windhawk 1.7.3, x64. One computer.

## Tested on a real Windhawk

- An update from r49 to r49 with administrator access, 23 December 2026: compiled in 25 seconds, 209 settings kept, 51 added, Windhawk restarted, and the new files run in Explorer and other programs.
- `--dry-run`.

## Tested, in a separate folder and under `HKCU\Software\PebbleShellSetupTest`

- `tests/run-tests.ps1`, with a small stand-in mod: new install, update, removal, a copy pasted by hand.
- A failure on purpose at every step of install, update and removal. For update and removal also killing the program half way. Each time registry values, permissions and files were identical to before.
- Code that does not compile, portable Windhawk, no Windhawk, 32-bit Windows (simulated), Windhawk 0.9 and 3.0 (simulated): it stops and changes nothing.
- `tests/run-tests.ps1 -Real`: the real Pebble Shell code, compiled for 32 and 64 bit and installed into the test folder. With v1.0.5 (2 January 2027): 65 s and 74 s, one compiler after the other, 139 s in all, at most 1607 MB of memory. Side by side it was 74 s but 2612 MB, so the setup runs them one at a time.
- `tests/windhawk2-tests.ps1` (2 January 2027): made-up Windhawk folders that use the real compiler and engine libraries of Windhawk 1.7.3, which already has the arm64 ones. Windhawk 2.0 on x64: 32 and 64 bit, `-DWH_WINDHAWK_VERSION=0x02000000` in the DLL, runtime libraries from `ModsRuntime`, `-restart-bg`. ARM with Windhawk 1.7.3 and with 2.0: three DLLs (x86, x64, ARM64 by their file headers), arm64 runtime libraries, a failure after the arm64 file put back, updates and removal clean all three folders. Windhawk 2.0 without development tools: exit code 4 and nothing changed, in English and Turkish; removal still works. The window: "Open Windhawk", then "Install" by itself within 3 s once the tools appear. Windhawk 1.7.3 keeps `-restart -tray-only` and `0x01070300`.
- `tests/compare-exports.js`: the compiled DLLs offer Windhawk the same entry points as the hand-built v1.0.1.
- `tests/compare-settings.js`: the settings reader against js-yaml on 45 mods. 41 equal, 0 different, 4 refused because of a notation it does not support (Pebble Shell is not one of them).
- `tests/update-tests.ps1`: the newest release, against a stand-in for GitHub on 127.0.0.1 (`tests/fake-github.js`) and a stand-in newer installer built as v1.0.9 (newer than any v1.0.1rN). Newer, the same, older (never fetched), an unknown tag, offline, no answer, wrong SHA-256, a download that stops half way, a file with the right hash that names another release, no loop (the started one does not look again), only the release's own files asked for, generic user agent and no cookies. The order v1.0r58 < v1.0.1 < v1.0.1r1 < v1.0.1r10 < v1.0.2, and in the window: an answer arriving while "Remove Pebble Shell?" is open keeps the question. 27 trials, four runs without a failure. With `-Pictures` also every window state, in English and Turkish.
- `tests/restart-tests.ps1`: the "restart Windhawk" step against a stand-in windhawk.exe (`tests/fake-windhawk.cpp`) and a stand-in service state; the real Windhawk is never restarted. Works at once; hangs once, then works; stops the service and hangs (as Windhawk 1.7.3 does while its window is open), so the setup starts the service itself; hangs always, so everything is put back; ends with exit code 5; returns at once while the service comes 4 s later. Timeout, exit code and service state are logged apart, the reason has no bare error number, and no stand-in is left running. With Windhawk 2 (simulated) it uses `-restart-bg`, also for a second try; Windhawk 1.x keeps `-restart -tray-only`. 19 trials.
- Against the real github.com, 24 December 2026: a copy named v1.0r58 found v1.0.1, downloaded it through GitHub's file storage, passed the hash and version checks and started it (1 s). Not tried: a proxy, an administrator window downloading into ProgramData.
- `tests/window.ps1`: all states of the window, its buttons, the removal question and cancelling, in English and Turkish.
- Taking over from the r47 setup under its old name: undoing an install it left half done, updating and removing.

## Not tested

- On a real Windhawk: a first installation, removal, and going back after a failure.
- A clean computer with a fresh Windhawk, a real ARM64 computer, a real portable Windhawk.
- A real Windhawk 2.0: its files, registry and restart were checked only against its source (2.0 beta 1), in made-up folders. Its per-user mod settings (`Engine\Mods\<id>\Users\<sid>`) and its `userprofile.json` are not written by the setup.
- The real Pebble Shell code compiled for arm64.
- A display really set to 125 % or more, screen readers, high contrast themes.
- How SmartScreen and antivirus programs react.
- Windhawk 3.x and later: the setup stops on purpose.
