#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
device="${1:-booted}"
work="$(mktemp -d)"
app="$work/HeaderTest.app"
bundle="org.lcuc.headertest.t$(basename "$work" | tr -dc '[:alnum:]')"
mkdir "$app"
plutil -create xml1 "$app/Info.plist"
for field in CFBundleIdentifier:"$bundle" CFBundleName:HeaderTest CFBundleExecutable:HeaderTest CFBundlePackageType:APPL CFBundleVersion:1; do
    plutil -insert "${field%%:*}" -string "${field#*:}" "$app/Info.plist"
done
plutil -insert UILaunchScreen -xml '<dict/>' "$app/Info.plist"
sdk="$(xcrun --sdk iphonesimulator --show-sdk-path)"
{ sed 's/^__attribute__((constructor)) static void LCUCInit/static void LCUCInit/' LCUpdateChecker.m; echo; cat tests/test_download_header.m; } |
    xcrun --sdk iphonesimulator clang -target "$(uname -m)-apple-ios15.0-simulator" -isysroot "$sdk" -fobjc-arc -I. \
        -framework UIKit -framework Foundation -framework Security -framework QuartzCore -framework CoreGraphics \
        -framework UserNotifications -framework ImageIO -framework AVFoundation -framework CoreMedia \
        -framework UniformTypeIdentifiers -lcompression -x objective-c - -o "$app/HeaderTest"
codesign -s - --force "$app"
xcrun simctl install "$device" "$app"
trap 'xcrun simctl uninstall "$device" "$bundle"' EXIT
xcrun simctl launch "$device" "$bundle"
docs="$(xcrun simctl get_app_container "$device" "$bundle" data)/Documents"
for attempt in {1..120}; do
    if test -f "$docs/results"; then break; fi
    sleep 0.25
done
cp "$docs/"*.png "$work/"
echo "Screenshots in $work"
cat "$docs/results"
grep -q '^PASS' "$docs/results" && ! grep -q '^FAIL' "$docs/results"
