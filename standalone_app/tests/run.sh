#!/bin/bash
# tests/run.sh <scenario> [exe] [minutes idle]   look, dnd, inject, admin, windows, crash, nextstart, touchpad, glass, update (needs an older test build in out/r49, or PEBBLE_OLD=r56), settings, stress, measure (the setup: out/setuptest.exe, see tests/setup.cpp; not at the same time as these: it closes the test app)
cd "$(dirname "$0")/.."; C="/c/Program Files/Windhawk/Compiler/bin/clang++.exe"
[ out/desk.exe -nt tests/desk.cpp ] && [ out/desk.exe -nt tests/extras.h ] || "$C" --target=x86_64-w64-mingw32 -std=c++20 -O1 -municode -static -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -DPSAPI_VERSION=2 -DNTDDI_VERSION=0x0A00000C tests/desk.cpp -o out/desk.exe -luser32 -ladvapi32 -lgdi32 -lshell32 -ldwmapi -lunwind -lkernel32 || exit 1
# The small programs the injection tests dress: one 64-bit, one 32-bit, both with a classic dialog.
for b in 64:x86_64:sample 32:i686:sample32; do IFS=: read _ t n <<< "$b"; [ out/$n.exe -nt tests/sample.cpp ] || "$C" --target=$t-w64-mingw32 -std=c++20 -O1 -s -municode -mwindows -static -DUNICODE tests/sample.cpp -o out/$n.exe || exit 1; done
W="build/test-$1${2:+-$(basename "$2" .exe)}"; rm -rf "$W"; mkdir -p "$W"
out/desk.exe "$(cygpath -w "$PWD/${2:-out/PebbleShellTest.exe}")" "$(cygpath -w "$PWD/$W")" "$1" ${3:-0}
