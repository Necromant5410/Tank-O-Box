#!/bin/bash
set -eu
cd "$(dirname "$0")"
if ! xcrun --find clang >/dev/null 2>&1; then
  echo "Установите инструменты Apple командой xcode-select --install и повторите сборку."
  exit 1
fi
if [[ ! -f campaign.h || ! -f assets.bin || ! -f geometry.bin || ! -d Sounds ]]; then
  echo "Сначала выполните import_game.py согласно README.md."
  exit 1
fi
dest=$(mktemp -d "$PWD/Local.XXXXXX")
app="$dest/Tank-o-Box.app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
cp Info.plist "$app/Contents/"
cp Tank.icns "$app/Contents/Resources/"
cp -R Sounds "$app/Contents/Resources/"
xcrun clang -O2 -arch arm64 -mmacosx-version-min=15.0 -fno-objc-arc mac.m art.S -framework Cocoa -framework CoreGraphics -o "$app/Contents/MacOS/Tank"
/usr/bin/codesign --force --sign - "$app"
/usr/bin/codesign --verify --strict "$app"
echo "$app"
/usr/bin/open "$app"
