# BeamNG.drive on Apple chips

Runs the ARM64 Windows version of BeamNG.drive natively on a Mac without the use of Wine. The game's own ARM64 executable runs directly on the chip; the Windows functions it calls, the graphics (Metal), sound (CoreAudio), window, input and menus are written for the Mac.

There are NO game files in here. You must own your own copy of BeamNG. Download it on your mac. & the program creates the configuration that is needed to execute the game from the orgin files. I don't support bmg piracy. Just buy the game. love u devs.

## Just play

You need two things on the Mac you want to play on. It must have an Apple chip (M1 or newer) and macOS 26 or newer.

1. **BeamNG.app**: download `BeamNG.app.zip` from [Releases](https://github.com/PRMotorWorks/beamng-port/releases/latest)
2. **Your own BeamNG game folder**: the Windows version, exactly **Alpha v0.41**, Future releases after that are not garunted to run. With a folder called `BinArm64` inside.

   If you own BeamNG on Steam, [Steam for Mac can download the Windows game files](docs/get-beamng-with-mac-steam.md) even if your Library shows no Install button.

Then:

1. Put BeamNG.app in Applications and open it.
2. If macOS blocks it, go to System Settings > Privacy & Security and click **Open Anyway**.
3. Choose your BeamNG folder when it asks. It remembers it; hold Option while opening the app to choose again.
4. Play with keyboard and mouse. Or controller. Steering wheel support is planned in the future.

Xcode, the Vulkan SDK, the source code and Wine are not needed to play.

The first start and the first load of each map are slower, because the game's graphics code is converted once and then saved. The game's folder is only read. Saves, settings and mods go to `~/Library/Application Support/BeamNG Port`, so each Mac has its own.

## Build it yourself cuz why the hell not. If something is broken tell ur claude code to fix it if I don't first.

- Xcode command line tools (`xcode-select --install`), for Apple's compiler
- the LunarG Vulkan SDK for macOS (built with 1.4.370.0), installed into `tools/shader-sdk`, so that `tools/shader-sdk/macOS/lib` exists. Only its shader compiler and SPIRV-Cross are used, not Vulkan; the finished app contains both

```sh
./build.sh      # makes ./loader
./makeapp.sh    # makes /Applications/BeamNG.app
```

To start without the app: `BNG_GAME="/path/to/BeamNG.drive" ./run.sh`. `BNG_LEVEL=west_coast_usa BNG_CAR=covet ./run.sh` goes straight into a car; the other options are listed at the top of [run.sh](run.sh).

## Known limits

- Game controllers that macOS knows (Xbox, PlayStation, Switch Pro) work, with vibration. No steering wheels or force feedback yet
- Under long heavy load the Mac heats up and the frame rate drops; a frame limit and a smaller picture help (see NOTES.md) If you own a MB pro. Your balling with this. I tested this on a Air so it will run on any M series mac pretty good. M1 tho idk that shits 7 years old now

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
