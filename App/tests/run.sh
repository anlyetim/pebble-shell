#!/bin/bash
# tests/run.sh <scenario> [exe] [minutes idle]   look, tray, dnd, cards, inject, admin, windows, crash, nextstart, settings, measure
cd "$(dirname "$0")/.."; C="/c/Program Files/Windhawk/Compiler/bin/clang++.exe"
[ out/desk.exe -nt tests/desk.cpp ] && [ out/desk.exe -nt tests/extras.h ] || "$C" --target=x86_64-w64-mingw32 -std=c++20 -O1 -municode -static -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -DPSAPI_VERSION=2 -DNTDDI_VERSION=0x0A00000C tests/desk.cpp -o out/desk.exe -luser32 -ladvapi32 -lgdi32 -lshell32 -lunwind -lkernel32 || exit 1
W="build/test-$1${2:+-$(basename "$2" .exe)}"; rm -rf "$W"; mkdir -p "$W"
out/desk.exe "$(cygpath -w "$PWD/${2:-out/PebbleShellTest.exe}")" "$(cygpath -w "$PWD/$W")" "$1" ${3:-0}
