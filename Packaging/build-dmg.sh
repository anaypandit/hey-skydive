#!/bin/bash
# Package the exact previously built app. No install, launch or change to its signature.
set -euo pipefail
cd "$(dirname "$0")/.."
app="Hey Skydive.app"
src="$PWD/.build/$app"
out="$PWD/.build/Hey-Skydive.dmg"
codesign --verify --strict "$src"
test "$(plutil -extract CFBundleIdentifier raw "$src/Contents/Info.plist")" = local.voicecomputer.HeySkydive
envdir="$PWD/.build/dmg-env"
if [[ ! -x "$envdir/bin/python" ]]; then python3 -m venv "$envdir"; fi
"$envdir/bin/python" -m pip install --disable-pip-version-check --only-binary=:all: \
    --require-hashes -r Packaging/requirements.txt
stage=$(mktemp -d "$PWD/.build/disk.XXXXXXXX")
mount="$stage/mount"
mounted=0
cleanup() {
    if [[ "$mounted" = 1 ]]; then hdiutil detach "$mount" || return 1; fi
    if [[ "$stage" = "$PWD"/.build/disk.* && -d "$stage" ]]; then
        find -x "$stage" -depth -delete
    fi
}
trap cleanup EXIT
swiftc -module-cache-path .build/swiftcache Packaging/InstallerArtwork.swift -o "$stage/artwork"
"$stage/artwork" "$stage"
ditto --norsrc --noextattr "$src" "$stage/$app"
"$envdir/bin/dmgbuild" -s Packaging/dmg-layout.py -D "stage=$stage" "Hey Skydive" "$stage/Hey-Skydive.dmg"
image="$stage/Hey-Skydive.dmg"
hdiutil verify -quiet "$image"
mkdir -p "$mount"
hdiutil attach -readonly -nobrowse -noautoopen -mountpoint "$mount" "$image" -quiet
mounted=1
test "$(readlink "$mount/Applications")" = /Applications
test ! -x "$mount/Security.inetloc"
cmp "$stage/Security.inetloc" "$mount/Security.inetloc"
test "$(plutil -extract URL raw -o - "$mount/Security.inetloc")" = \
    'x-apple.systempreferences:com.apple.settings.PrivacySecurity.extension?Security'
test -x "$mount/$app/Contents/MacOS/HeySkydive"
test -f "$mount/.background.tiff"
test -f "$mount/.DS_Store"
test -f "$mount/.VolumeIcon.icns"
codesign --verify --strict "$mount/$app"
diff -qr "$src" "$mount/$app"
ditto "$mount/$app" "$stage/check/$app"
codesign --verify --strict "$stage/check/$app"
diff -qr "$src" "$stage/check/$app"
cmp LICENSE "$mount/$app/Contents/Resources/LICENSE"
cmp THIRD_PARTY.md "$mount/$app/Contents/Resources/THIRD_PARTY.md"
hdiutil detach "$mount" -quiet
mounted=0
mv "$image" "$out"
cp "$stage/download-mac.png" .build/download-mac.png
cp "$stage/open-anyway.png" .build/open-anyway.png
shasum -a 256 "$out"
