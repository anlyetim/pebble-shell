#!/bin/bash
# .github/publish.sh <tag>   puts the installer, the app's setup and the mod's source under one release.
# The app may come later: its setup goes in only if it is of this version. Run again when it is there.
# DRY_RUN=1 shows what would be published and changes nothing.
set -euo pipefail
tag=$1
installer=installer/PebbleShellWindhawkInstaller.exe
app=standalone_app/PebbleShellAppSetup.exe
notes=.github/release-notes/$tag.md
fail() { echo "$1" >&2; exit 1; }
# The version a program shows in its properties: ProductVersion, written in UTF-16.
# Both programs also have that word in their code, for looking at a download; only the one with a version after it counts.
version_of() {
  perl -0777 -ne 'binmode STDIN; my $k = join "", map { "$_\0" } split //, "ProductVersion"; print $1 =~ s/\0//gr if /\Q$k\E(?:\0\0)+(v\0[0-9]\0(?:[\x20-\x7e]\0)+)/' "$1"
}
# What a README says about its program.
described() { grep -q "$(sha256sum < "$1" | cut -c1-64)" "$2" || fail "$2 describes another $(basename "$1")"; }

[ -f "$notes" ] || fail "No notes: $notes"
# v1.0-r49 to v1.0-r56 were tagged with a hyphen; their programs do not name a release this way.
case "$tag" in
  v*-r*) named=no ;;
  *)     named=yes ;;
esac
if [ $named = yes ]; then
  grep -qF "constexpr wchar_t kRelease[] = L\"$tag\";" pebble-shell.wh.cpp || fail "pebble-shell.wh.cpp is not $tag"
  [ "$(version_of $installer)" = "$tag" ] || fail "The installer is $(version_of $installer), not $tag"
fi
described $installer installer/README.md
files=$(mktemp -d)
cp $installer pebble-shell.wh.cpp "$files"
if [ $named = no ] || [ "$(version_of $app)" = "$tag" ]; then
  described $app standalone_app/README.md
  cp $app "$files"
else
  echo "The app is still $(version_of $app): left out"
  # The notes must not promise a file that is not there.
  ! grep -q '^| `PebbleShellAppSetup.exe`' "$notes" || fail "$notes lists the app"
fi
cd "$files"
sha256sum * > SHA256SUMS.txt
cat SHA256SUMS.txt
cd - >/dev/null
# v1.0r57 and later: "Pebble Shell v1.0r57". Older tags like v1.0-r56 keep "Pebble Shell 1.0 r56".
case "$tag" in
  v*-r*) title="Pebble Shell $(echo "${tag#v}" | tr '-' ' ')" ;;
  *)     title="Pebble Shell $tag" ;;
esac
if [ -n "${DRY_RUN:-}" ]; then
  echo "Would publish \"$title\" with: $(ls "$files" | tr '\n' ' ')"
  exit 0
fi
if gh release view "$tag" >/dev/null 2>&1; then
  gh release upload "$tag" "$files"/* --clobber
  gh release edit "$tag" --prerelease=false --latest --title "$title" --notes-file "$notes"
  gh release delete-asset "$tag" PebbleShellWindhawkInstaller.exe.sha256 --yes 2>/dev/null || true  # now in SHA256SUMS.txt
else
  # --latest: the setups and the app ask GitHub for the latest release, and GitHub may not count v1.0.1r1 as newer than v1.0.1.
  gh release create "$tag" "$files"/* --verify-tag --latest --title "$title" --notes-file "$notes"
fi
