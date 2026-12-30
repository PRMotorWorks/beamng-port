#!/bin/sh
# Starts the game through the native loader; BeamNG.app does the same. Without options: the main menu. The menus are the game's own pages in a Mac web view (Chromium stays off).
# BNG_GAME      folder of the installed game (default: the one chosen in BeamNG.app)
# BNG_SANDBOX   folder that holds everything the game writes (default: sandbox)
# BNG_SHCACHE   folder for converted shaders (default: shadercache; safe to delete, empty = keep none)
# BNG_LEVEL=west_coast_usa  goes straight to that map (names from content/levels); BNG_CAR=covet puts that car there (names from content/vehicles)
# BNG_FPS=30    most frames per second (default: the refresh rate chosen in the game's display settings, 60 in a window; 0 = no limit)
# BNG_MUTE=1    no sound
# To check a build: BNG_BACK=1 opens the window behind the others, BNG_FRAMES=600 stops after that many frames, BNG_SHOT=a.png then saves the last one
#   (without the menu layer), BNG_MEMLOG=1 prints frame rate and memory every 300 frames
cd "$(dirname "$0")" && d="${BNG_SANDBOX:-sandbox}" && mkdir -p "$d" || exit 1
P="$PWD"; G="${BNG_GAME:-$(cat "$HOME/Library/Application Support/BeamNG Port/gamepath.txt" 2>/dev/null)}"
[ -d "$G/BinArm64" ] || { echo "BeamNG folder not found: '$G'. Open BeamNG.app once and choose it, or set BNG_GAME."; exit 1; }
u="$d/drive_c/users/port/AppData/Local/BeamNG/BeamNG.drive/current"
# the menus: a small script in the player's own folder starts the game's page server for this Mac only
mkdir -p "$u/mods/unpacked/macport/scripts/macport" "$u/mods/unpacked/macport/lua/ge/extensions" "$u/temp"; cp macport.lua "$u/mods/unpacked/macport/lua/ge/extensions/"
echo "extensions.load('macport') setExtensionUnloadMode('macport', 'manual')" > "$u/mods/unpacked/macport/scripts/macport/modScript.lua"
export BNG_UIPORT=$((20000 + $$ % 40000)); echo "$BNG_UIPORT" > "$u/temp/port_ui.txt"
export BNG_TOOLFILE="$(cd "$u/temp" && pwd)/port_tool.txt"; echo 0 > "$BNG_TOOLFILE" # 1 while the mouse is over the Lua console or another tool of the game
export BNG_ARGS="-nocf"
if [ -n "$BNG_LEVEL" ]; then # the game's own hook for loading one map at the start
  BNG_ARGS="$BNG_ARGS -LoadSingleLevelForTextureCache"; mkdir -p "$u/lua/ge/extensions/test"; cp singleLevel.lua "$u/lua/ge/extensions/test/"; echo "$BNG_LEVEL" > "$u/temp/port_level.txt"; echo "$BNG_CAR" > "$u/temp/port_car.txt"
fi
export BNG_SHCACHE="${BNG_SHCACHE-$P/shadercache}"; [ -n "$BNG_SHCACHE" ] || unset BNG_SHCACHE
cd "$d" || exit 1
if [ -n "$BNG_OTHERVERSION" ]; then # set by the app (its log file) when the game is not the version the port was made for: say so if it does not end normally
  (while kill -0 $$ 2>/dev/null; do sleep 1; done; grep -aqE 'ExitProcess\(0\)|frames presented$' "$BNG_OTHERVERSION" || osascript -e 'display alert "BeamNG stopped" message "This version of the game is not the one the port was made for (Alpha v0.41). That is the likely cause: the port needs an update for it."') >/dev/null 2>&1 &
fi
exec "$P/loader" "$G"
