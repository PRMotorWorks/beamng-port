# BeamNG.drive on Apple chips

Runs the ARM64 Windows version of BeamNG.drive natively on a Mac: no Wine, no DXVK, no MoltenVK, no D3DMetal. The game's own ARM64 code runs directly on the processor; the Windows functions it calls, the graphics (Metal), sound (CoreAudio), window, input and menus are written for the Mac.

**Private.** This code exists under BeamNG's permission to adapt a licensed copy for compatibility, performance and porting. That permission covers neither redistribution nor commercial use: keep this repository private and do not pass the app on. There are no game files in here (the app only carries the game's icon), and nothing touches the copy protection.

## Just play

You need two things on the Mac you want to play on. It must have an Apple chip (M1 or newer) and macOS 26 or newer.

1. **BeamNG.app**: download `BeamNG.app.zip` from [Releases](https://github.com/PRMotorWorks/beamng-port/releases/latest) (signed in as PRMotorWorks) and double-click it to unpack.
2. **Your own BeamNG game folder**: the Windows version, with a folder called `BinArm64` inside. The port was made for and tested with **Alpha v0.41**. Other versions are started too, but may stop or misbehave, because the port changes exact places in the game's program; if one stops, a message says so.

Then:

1. Put BeamNG.app in Applications and open it.
2. If macOS blocks it, go to System Settings > Privacy & Security and click **Open Anyway**.
3. Choose your BeamNG folder when it asks. It remembers it; hold Option while opening the app to choose again.
4. Play with keyboard and mouse.

Xcode, the Vulkan SDK, the source code and Wine are not needed to play.

The first start and the first load of each map are slower, because the game's graphics code is converted once and then saved. The game's folder is only read. Saves, settings and mods go to `~/Library/Application Support/BeamNG Port`, so each Mac has its own.

## Build it yourself

Only needed to change the code or to make the app from this repository. On top of the game folder above:

- Xcode command line tools (`xcode-select --install`), for Apple's compiler
- the LunarG Vulkan SDK for macOS (built with 1.4.370.0), installed into `tools/shader-sdk`, so that `tools/shader-sdk/macOS/lib` exists. Only its shader compiler and SPIRV-Cross are used, not Vulkan; the finished app contains both

```sh
./build.sh      # makes ./loader
./makeapp.sh    # makes /Applications/BeamNG.app
```

To start without the app: `BNG_GAME="/path/to/BeamNG.drive" ./run.sh`. `BNG_LEVEL=west_coast_usa BNG_CAR=covet ./run.sh` goes straight into a car; the other options are listed at the top of [run.sh](run.sh).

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
