#!/bin/bash
# .github/publish.sh <tag>   puts the installer, the app's setup and the mod's source under one release.
set -euo pipefail
tag=$1
files=$(mktemp -d)
cp installer/PebbleShellWindhawkInstaller.exe standalone_app/PebbleShellAppSetup.exe pebble-shell.wh.cpp "$files"
cd "$files"
sha256sum * | tee SHA256SUMS.txt
cd - >/dev/null
# The two programs must be the ones their READMEs describe.
grep -q "$(sha256sum < installer/PebbleShellWindhawkInstaller.exe | cut -c1-64)" installer/README.md
grep -q "$(sha256sum < standalone_app/PebbleShellAppSetup.exe | cut -c1-64)" standalone_app/README.md
# v1.0r57 and later: "Pebble Shell v1.0r57". Older tags like v1.0-r56 keep "Pebble Shell 1.0 r56".
case "$tag" in
  v*-r*) title="Pebble Shell $(echo "${tag#v}" | tr '-' ' ')" ;;
  *)     title="Pebble Shell $tag" ;;
esac
notes=.github/release-notes/$tag.md
if gh release view "$tag" >/dev/null 2>&1; then
  gh release upload "$tag" "$files"/* --clobber
  gh release edit "$tag" --prerelease=false --title "$title" --notes-file "$notes"
  gh release delete-asset "$tag" PebbleShellWindhawkInstaller.exe.sha256 --yes 2>/dev/null || true  # now in SHA256SUMS.txt
else
  gh release create "$tag" "$files"/* --verify-tag --title "$title" --notes-file "$notes"
fi
