#!/bin/sh
cd "$(dirname "$0")" || exit 1; SDK=tools/shader-sdk/macOS; O=${TMPDIR:-/tmp}/bngport.$$; mkdir -p "$O"
clang++ -arch arm64 -O2 -g -fno-strict-aliasing -std=c++17 -Wno-everything -I$SDK/include -c shader.cpp -o "$O/shader.o" || exit 1
clang -arch arm64 -O2 -g -fno-strict-aliasing -Wall -Wno-unused-parameter -Wno-unused-function -Wno-deprecated-non-prototype -Wno-incompatible-function-pointer-types -o loader loader.c win32.c audio.c seh.c mac.m "$O/shader.o" -fobjc-arc -framework AppKit -framework WebKit -framework Metal -framework QuartzCore -framework MetalFX -framework MetalPerformanceShaders -framework AudioToolbox -framework CoreAudio -framework GameController -framework CoreHaptics -framework IOKit \
 -lc++ -L$SDK/lib -ldxcompiler -lspirv-cross-c-shared -Wl,-rpath,@executable_path/$SDK/lib; r=$?; rm -rf "$O"; exit $r
