#!/bin/bash
# tests/selftest.sh [words]   builds tests/selftest.cpp for x64 and runs it here, with the test build in out (build.ps1 -Test).
# tests/selftest.sh --arm     puts everything an ARM computer needs for it into out/selftest-arm64. There: selftest.exe, see its head.
cd "$(dirname "$0")/.."; C="${PEBBLE_CLANG:-/c/Program Files/Windhawk/Compiler/bin/clang++.exe}"; set -e
arm=; [ "$1" != --arm ] || { arm=1; shift; }; kind=x86_64; D=out/selftest-x64; own=64; [ -z "$arm" ] || { kind=aarch64; D=out/selftest-arm64; own=Arm64; }
mkdir -p "$D"; for f in Test.exe TestHelper32.exe TestHost32.dll TestHelper$own.exe TestHost$own.dll; do cp out/PebbleShell$f "$D/"; done
build() { "$C" --target=$1-w64-mingw32 -std=c++20 -O1 -s -municode $4 -static -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -DNTDDI_VERSION=0x0A00000C "tests/$2" -o "$D/$3" -luser32 -lgdi32 -ladvapi32 -lunwind -lkernel32; }
build $kind selftest.cpp selftest.exe; build $kind sample.cpp sample.exe -mwindows; build i686 sample.cpp sample32.exe -mwindows; [ -z "$arm" ] || { build x86_64 sample.cpp samplex64.exe -mwindows; cp src/setup/../../LICENSE* "$D/" 2>/dev/null || true; ls "$D"; exit 0; }
"$D/selftest.exe" "$@"
