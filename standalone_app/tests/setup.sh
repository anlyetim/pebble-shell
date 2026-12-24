#!/bin/bash
# tests/setup.sh            the setup in trial mode (out/PebbleShellAppSetup.exe)
# tests/setup.sh after      updating a published version (its setup in the folder PEBBLE_FROM) with a release build made with -As (or the one in the folder PEBBLE_TO)
# tests/setup.sh newest     looking for a newer release, with a stand-in for GitHub (needs a test build, and one with -As)
# -As takes a newer version than the one in out; the last one made counts.
cd "$(dirname "$0")/.."
"/c/Program Files/Windhawk/Compiler/bin/clang++.exe" --target=x86_64-w64-mingw32 -std=c++20 -O1 -municode -static -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 tests/setup.cpp -o out/setuptest.exe -luser32 -ladvapi32 -lgdi32 -lgdiplus -lshell32 -lole32 -lversion -lws2_32 -lbcrypt -lunwind -lkernel32 || exit 1
W="$(cygpath -w "$PWD")"; rm -rf "build/setup-${1:-all}"; NEXT="$(ls -td out/as-v* 2>/dev/null | head -1)"; NEXT="${NEXT//\//\\}"; FROM="${PEBBLE_FROM:-out/deneme-v1.0.1r1}"; FROM="${FROM//\//\\}"; [ -n "$PEBBLE_TO" ] && NEXT="${PEBBLE_TO//\//\\}"
if [ "$1" = newest ]; then out/setuptest.exe "$W\\out\\PebbleShellTestAppSetup.exe" "$W\\build\\setup-newest" newest "$W\\$NEXT\\PebbleShellTestAppSetup.exe"
elif [ "$1" = after ]; then out/setuptest.exe "$W\\$FROM\\PebbleShellAppSetup.exe" "$W\\build\\setup-after" after "$W\\$NEXT\\PebbleShellAppSetup.exe"
else out/setuptest.exe "$W\\out\\PebbleShellAppSetup.exe" "$W\\build\\setup-all" "$@"; fi
