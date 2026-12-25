#!/bin/bash
# tests/run.sh <scenario> [exe] [minutes idle]   look, dnd, inject, admin, windows, crash, nextstart, touchpad, glass, floats, games, capture, bar, terminal, focus, clear, indicators, language, wallpaper, pins, slide, drop, drag, fresh (needs a test build with -As and a newer version; the last one made counts), update (needs an older test build in out/r49, or PEBBLE_OLD=r56), settings, stress, measure (the setup: out/setuptest.exe, see tests/setup.cpp; not at the same time as these: it closes the test app)
cd "$(dirname "$0")/.."; C="${PEBBLE_CLANG:-/c/Program Files/Windhawk/Compiler/bin/clang++.exe}"
[ out/desk.exe -nt tests/desk.cpp ] && [ out/desk.exe -nt tests/panel.h ] && [ out/desk.exe -nt tests/wall.h ] && [ out/desk.exe -nt tests/pins.h ] && [ out/desk.exe -nt tests/names.h ] && [ out/desk.exe -nt tests/extras.h ] && [ out/desk.exe -nt tests/games.h ] && [ out/desk.exe -nt tests/behind.h ] && [ out/desk.exe -nt tests/fresh.h ] && [ out/desk.exe -nt tests/github.h ] && [ -f out/stand.exe ] || { "$C" --target=x86_64-w64-mingw32 -std=c++20 -O1 -municode -static -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -DPSAPI_VERSION=2 -DNTDDI_VERSION=0x0A00000C tests/desk.cpp -o out/desk.exe -luser32 -ladvapi32 -lgdi32 -lshell32 -ldwmapi -lws2_32 -lbcrypt -lversion -lunwind -lkernel32 && "$C" --target=x86_64-w64-mingw32 -std=c++20 -O1 -municode -mwindows -static -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -DPSAPI_VERSION=2 -DNTDDI_VERSION=0x0A00000C tests/desk.cpp -o out/stand.exe -luser32 -ladvapi32 -lgdi32 -lshell32 -ldwmapi -lws2_32 -lbcrypt -lversion -lunwind -lkernel32; } || exit 1
# The small programs the injection tests dress: one 64-bit, one 32-bit, both with a classic dialog.
for b in 64:x86_64:sample 32:i686:sample32; do IFS=: read _ t n <<< "$b"; [ out/$n.exe -nt tests/sample.cpp ] || "$C" --target=$t-w64-mingw32 -std=c++20 -O1 -s -municode -mwindows -static -DUNICODE tests/sample.cpp -o out/$n.exe || exit 1; done
[ "$1" != pins ] || powershell -NoProfile -Command '$l=(New-Object -ComObject WScript.Shell).CreateShortcut("$PWD\out\pinlink.lnk"); $l.TargetPath="$PWD\out\sample32.exe"; $l.Arguments="probe one"; $l.Save()'
# Another session's tests use the same hidden desktop and the same names: wait until they are done (10 minutes at most).
for ((i = 0; i < 300; i++)); do n=$(tasklist //NH //FI "IMAGENAME eq desk.exe" | grep -c desk.exe); m=$(tasklist //NH //FI "IMAGENAME eq PebbleShellTest.exe" | grep -c PebbleShellTest); [ $((n + m)) = 0 ] && break; sleep 2; done; [ $((n + m)) = 0 ] || { echo "another test is still running"; exit 1; }
export PEBBLE_DESK="${PEBBLE_DESK:-PebbleTestApp}"  # a hidden desktop of this folder's own
export PEBBLE_NEXT="$(cd out && ls -td as-v* 2>/dev/null | head -1)"
W="build/test-$1${2:+-$(basename "$2" .exe)}"; rm -rf "$W"; mkdir -p "$W"
for try in 1 2 3 4 5; do  # 99: the other test took the single place between our look and our start
out/desk.exe "$(cygpath -w "$PWD/${2:-out/PebbleShellTest.exe}")" "$(cygpath -w "$PWD/$W")" "$1" ${3:-0}; code=$?
  [ $code = 99 ] || exit $code; sleep 15; rm -rf "$W"; mkdir -p "$W"
done; exit 99
