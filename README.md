# BeamNG.drive on Apple chips

Runs the ARM64 Windows version of BeamNG.drive natively on a Mac: no Wine, no DXVK, no MoltenVK, no D3DMetal. The game's own ARM64 code runs directly on the processor; the Windows functions it calls, the graphics (Metal), sound (CoreAudio), window, input and menus are written for the Mac.

**Private.** This code exists under BeamNG's permission to adapt a licensed copy for compatibility, performance and porting. That permission covers neither redistribution nor commercial use: keep this repository private and do not pass the app on. There are no game files in here, and nothing touches the copy protection.

## What you need

- a Mac with an Apple chip and macOS 26 or newer
- your own Windows copy of BeamNG.drive, **Alpha v0.41**, with its `BinArm64` folder. The patches fit exactly this version, and the app checks it
- Xcode command line tools (`xcode-select --install`)
- the LunarG Vulkan SDK for macOS (built with 1.4.370.0), installed into `tools/shader-sdk`, so that `tools/shader-sdk/macOS/lib` exists. Only its shader compiler and SPIRV-Cross are used, not Vulkan

## Build

```sh
./build.sh      # makes ./loader
./makeapp.sh    # makes /Applications/BeamNG.app
```

## Play

Open BeamNG.app and choose the game's folder. It is asked for once; hold Option while opening to choose again. The game's folder is only read. Saves, settings and mods go to `~/Library/Application Support/BeamNG Port`.

The finished app contains everything it needs apart from the game, so it can be copied to another Mac of yours that has its own copy of the same version.

Without the app: `BNG_GAME="/path/to/BeamNG.drive" ./run.sh`. `BNG_LEVEL=west_coast_usa BNG_CAR=covet ./run.sh` goes straight into a car; the other options are listed at the top of [run.sh](run.sh).

## Known limits

- Keyboard and mouse only: no gamepad, steering wheel or force feedback yet
- Under long heavy load the Mac heats up and the frame rate drops; a frame limit and a smaller picture help (see NOTES.md)

## Files

| File | What it does |
| --- | --- |
| loader.c, seh.c, vec.inc, nearloop.inc | loads the program, patches the copy in memory, exceptions |
| win32.c, crt, files, sys, sock, pool, dinput (.inc) | Windows functions |
| mac.m, display, input, ui, gauge (.inc) | window, screen modes, keyboard and mouse, menus, dashboards |
| draw, tex, cull, pmap (.inc) | the engine's graphics on Metal |
| shader.cpp, shader.h | converts the game's shaders to Metal |
| audio.c | sound |
| macport.lua, singleLevel.lua | small scripts for the menus and the quick start |
| macapp.m, makeapp.sh | the app |
| [NOTES.md](NOTES.md) | how it all works |
