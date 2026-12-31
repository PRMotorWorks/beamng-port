#!/bin/sh
# Builds BeamNG.app in the folder given, default /Applications. The app holds the whole port (loader, scripts, shader converter) but no game files,
# except the icon, which is made from the installed game: for your own Macs only. Run ./build.sh first. On first start the app checks Steam before asking for the game folder.
set -e
cd "$(dirname "$0")"; A="${1:-/Applications}/BeamNG.app"; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
G="${BNG_GAME:-$(cat "$HOME/Library/Application Support/BeamNG Port/gamepath.txt" 2>/dev/null)}"; I="$G/icon-beamng.ico"
mkdir -p "$T/b/Contents/MacOS" "$T/b/Contents/Resources" "$T/i.iconset"
clang -arch arm64 -O2 -Wall -fobjc-arc macapp.m -framework AppKit -o "$T/b/Contents/MacOS/BeamNG"
if [ -f "$I" ]; then
sips -s format png "$I" --out "$T/i.png" >/dev/null
for s in 16 32 128 256 512; do sips -z $s $s "$T/i.png" --out "$T/i.iconset/icon_${s}x$s.png" >/dev/null; d=$((s*2)); sips -z $d $d "$T/i.png" --out "$T/i.iconset/icon_${s}x$s@2x.png" >/dev/null; done
iconutil -c icns "$T/i.iconset" -o "$T/b/Contents/Resources/icon.icns"
else echo "no icon: the game's folder is not known yet"; fi
R="$T/b/Contents/Resources/port"; L=tools/shader-sdk/macOS/lib; mkdir -p "$R/$L"
cp loader run.sh macport.lua singleLevel.lua "$R/"; strip -S "$R/loader" 2>/dev/null; cp -L $L/libdxcompiler.dylib $L/libspirv-cross-c-shared.0.dylib "$R/$L/" # same layout as here, because the loader looks for them there
cat > "$T/b/Contents/Info.plist" <<P
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleName</key><string>BeamNG</string>
<key>CFBundleIdentifier</key><string>local.beamng-port</string>
<key>CFBundleExecutable</key><string>BeamNG</string>
<key>CFBundleIconFile</key><string>icon</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>1.5.1</string>
<key>CFBundleVersion</key><string>7</string>
<key>LSMinimumSystemVersion</key><string>26.0</string>
<key>LSApplicationCategoryType</key><string>public.app-category.simulation-games</string>
<key>NSHighResolutionCapable</key><true/>
<key>NSRemovableVolumesUsageDescription</key><string>The BeamNG game folder you chose is there.</string>
<key>NSDocumentsFolderUsageDescription</key><string>The BeamNG game folder you chose is there.</string>
<key>NSDownloadsFolderUsageDescription</key><string>The BeamNG game folder you chose is there.</string>
<key>NSDesktopFolderUsageDescription</key><string>The BeamNG game folder you chose is there.</string>
</dict></plist>
P
plutil -lint -s "$T/b/Contents/Info.plist"
codesign -s - --force "$T/b" 2>/dev/null; codesign --verify --strict "$T/b"
[ ! -e "$A" ] || [ "$(defaults read "$A/Contents/Info" CFBundleIdentifier)" = local.beamng-port ] || { echo "$A is another program, not replaced"; exit 1; }
rm -rf "$A"; ditto "$T/b" "$A"; echo "made $A"
