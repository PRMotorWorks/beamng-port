# BeamNG native Mac port: graphics notes (build 332972, addresses are image-relative)

How the port works and what was found on the way, in the order it was built; early sections describe early states. Numbers were measured with a version that held more measuring switches than this one.
- Adapter type 4 = Metal (0 Vulkan, 1 D3D11, 2 D3D12, 3 Null). Type 3 makes the window manager keep the window hidden.
- Device slot 5 = drawing on/off (byte +0x80). The Null version always writes off, so the canvas presents but never draws.
- Command buffer: slot 20 = current render target, slot 21 = clear(flags, rgba, stencil, depth), slot 14 on shaders = layout, slot 19 = compile.
- Shader status byte +0x30: 2 = ready. Shaders are empty placeholders for now.
- Canvas render 0x3be4f0; its clear color is stored at 0x2a66024.
- `-nocf` (renamed from the engine's `-noui`) turns Chromium off but keeps the game viewport.
- audio.lua:43 crashes when no sound provider exists, which stops `canvas:showWindow()`. Fixed in memory when opened (files.inc, FIX table).
- Command-buffer slots (names from reading the D3D11 versions): 1 set pipeline, 2 set shader, 3 and 52 bind shader data (NOT draws), 5 set constants, 9 set state, 11 flush state, 12 copy resource, 22/23 debug marker begin/end, 27 scissor, 29 dispatch, 31 draw(type,start,prims), 32 draw indexed, 57 index buffer.

## First shader on screen (draw.inc)
- Shader used: `postFx/passthruP.hlsl` (copies an image to the screen). It draws to the window every frame; `colorV/colorP` compile but nothing at startup uses them.
- Binding calls (slots 3 and 52): stage 2 = GRAPHICS, anything else = compute. Element = {object, slot}; order is constants, textures, samplers, read/write.
- Slot 5 = small per-draw constants; its size is not passed, so it is taken from the converted shader.
- Null device gaps filled: slot 19 forgets the pixel format (6th argument; stored at texture +0xb8), 22 picks a format, 42 binding list, 44 constant buffer start data, 56 pipeline, 58 sampler.
- Number tables (formats 0x2f718e0, blend/cull/address/vertex types 0x2d2e0c8..0x2d2e1d0) are filled by the engine's own 0xc85ea8 and 0xd1e568; plain data, called at startup.
- State block settings sit at object +0x30: blend +8/+0x10/+0x30/+0x50, cull +0x118, write mask +0xe8.., samplers +0x158 (0x48 bytes each).
- Two `defaultMat.hlsl` variants are refused by Metal: a texture list overlaps texture 17 (register spaces are dropped in shader.cpp).

## Compute passes
- The engine's compute shaders run on Metal: about 31 runs and 8 copies per frame (ambient occlusion, light clusters, fog, caustics, exposure, bloom, tone mapping, motion blur, FXAA). None is skipped at startup.
- Slots: command buffer 29 = dispatch (group counts), 12 = copy(dst, src), target slot 15 = copy the target or the window into a texture. Device 45 = data buffer, buffer slot 14 = upload. Bindings with stage != 2 are compute.
- Device slot 23 (state block): the Null version drops the requested settings and keeps defaults, which gave wrong blending and samplers. We copy the 0x5e0 byte description to +0x30 (object is 0x610 bytes).
- Images start as zero. An empty texture slot reads as zero, as in Direct3D. Copies between different formats use a small Metal shader of ours.
- At this stage the window is black: the scene starts black and only hidden shapes are drawn into it (see Meshes).
- Not yet: push constants, cube textures, mip levels, partial copies (slot 13), slot 14, textures from files (caustics reads two as zero).

## Meshes
- Indexed, instanced draws with depth work (command buffer slot 32). At startup the engine draws one real model per frame, twice (depth and surface pass, then color): 11 copies of its route marker arrow, 88 triangles each.
- They are invisible because the game itself shrinks them to 3e-16 until a route is active.
- Per-instance data: the Null device installs NullInstanceDataManager (0x1c8ec90), whose methods are empty, so draws got no list and a garbage count. We fill slots 2 and 4 (add rows) and 5 (new frame) the way InstanceDataManagerVK does: rows of 144 bytes, up to 29127 per page, bound as t3 in register space 4, pages reused after three frames. In a row the position is floats 12-14.
- Device slot 30 (new index buffer): argument 7 is the data, argument 8 points to the flags. Slot 28 is the vertex version.
- Register spaces: 0 shared, 1 scene, 2 material, 3 draw, 4 instances. Metal numbers textures in sequence; shader.h records which register each one is.
- Targets with several color images, blending per image, depth, stencil, depth bias, culling (clockwise is front, as in Direct3D) and scissor are written. Stencil, bias and scissor have not been confirmed by a picture yet.
- Not yet: textures from files, lights (the empty scene has none), several vertex streams, indirect draws.

## Images from files (tex.inc)
- The engine reads and unpacks image files itself. Device slot 19 gets `a` = table of {pointer, row pitch, slice size}, one entry per mip per array layer; `b` = mip count (0 = make the mips). For 3D images the slice size is the whole size, so rows * pitch is used instead.
- Profile flags at +0xc: bit 5 system memory, 6 render target, 8 static, 14 use sRGB, 15 use linear, 17 compute output. The sRGB choice is applied to the format stored at texture +0xb8; mip count at +0x90.
- Formats: BC1-BC7 (Metal reads them directly on Apple Silicon), D16, BGRA sRGB, 565, 5551, 9E5.
- Texture slots: 16 lock, 17 lock for reading, 18 unlock, 19 partial update (rect x,y,w,h). Written, but nothing calls them yet: UNTESTED.
- Cube images: vtable 0x1c8f120, slots 13 (file with six faces, UNTESTED), 14 (six images), 15 (empty), 16 size, 19 (one mip as compute output). Faces can be drawn into (the game does this for live reflections once the car moves); a target whose image is a cube has another object layout, so size and format come from our own list (null target slots 11, 12).
- Command buffer slot 5 = push constants (index, data, size); Metal buffer 29.
- Material images are the list `materialTexture` from t14, space 2. The test shape uses t_mm_gate_pillar_e, which is plain white there, so it looks white.
- Checked against macOS's own decoder: 4 DDS files (BC1, BC3, BC7) differ by at most 2 of 255, the PNG by 1.

## Loading a level
- `BNG_LEVEL=smallgrid ./run.sh` loads a map without a vehicle. It uses the game's own test hook (`-LoadSingleLevelForTextureCache`) and our `singleLevel.lua`, copied into the sandbox. Without a vehicle the map starts the camera at height 0, inside the ground.
- The loading screen waits for an answer from the web menu; the script calls `core_gamestate.loadingScreenActive()` in its place.
- `ShowCursor` must keep a real counter: the engine calls it in a loop until the result is below 0.
- Vertex elements with a name the GPU does not know (TANGENTW, StartEndFading) are texture coordinates with that index.
- Texture lookup by name (shader slot 16, `sh_handle` in mac.m): name+"Tex" first, then the name. Without it the sunlight pass gets no images and draws black. Lookups of constants by name ("$...") still go to the Null version and find nothing.
- Clear (command slot 21) must clear every attached color image; otherwise the specular light image adds up until the picture is white.
- Exposure is computed on the GPU and read back by the CPU: needs data buffer slots 16/17 and real fences (Null fence slots 11 issue, 12 status 1 waiting / 2 done, 13 wait).
- Partial copies: command slot 13. 24-bit RGB images get a fourth channel on load. SPIRV-Cross writes an array of packed_float3 as one vector; fixed in the text in shader.cpp.
- Not tested: shadows (this map has nothing that casts one), other maps, terrain, vegetation, water.

## Quitting
- The close button, Cmd+Q and Quit in the Dock all send the engine WM_CLOSE, so its full shutdown runs and ends in ExitProcess(0).
- Two parts are absent in the port and the engine shuts them down without checking; loader.c patches both in memory: the physics interface (0x1432c8, does call it once it exists) and ModuleCEF, the browser (0xd3a328, skipped when its manager at 0x2a49930 is null).
- Every C++ thread ends in FreeLibraryAndExitThread. `thread_end` in win32.c runs the exe's TLS callbacks (reason 3), then the FlsAlloc callbacks, then wakes waiters.
- The file watcher cancels its request and waits for the event: CancelIo must set it. Folder watches still never report a change.
- Console functions answer "no console".

## A car, and driving it
- `BNG_LEVEL=smallgrid BNG_CAR=covet ./run.sh`. The physics (libbeamng.arm64.dll) is loaded as a second image by loader.c; its C runtime functions are in crt.inc.
- Car bodies are bent by a compute shader that writes into the vertex buffer. Buffers touched by a GPU copy or compute become GPU-owned (`meshgpu`), until the CPU locks them again.
- Depth first, color after only where depth is EQUAL: vertex shaders are compiled with invariant position and strict math, or panels become see-through.
- Null render target: size, format, color, depth (slots 11, 12, 16, 17) must answer; empty entries in the target list must be skipped.
- Occlusion queries (device slot 54) always answer "visible"; the engine only uses them for light flares. Hidden objects are skipped by our own test, see Bigger maps.
- Binding lists keep plain pointers that outlive images and buffers. `dead` in draw.inc remembers deleted ones, which then read as nothing.
- Metal copies buffers only in multiples of 4 bytes; other sizes go through a small compute shader (`bytecopy`).
- Input: the engine takes key presses from window messages (input.inc makes them from Mac events), but only for devices that DirectInput announced. dinput.inc is a small DirectInput that announces keyboard0 and mouse0 and never reports state. No wheels.
- Controllers: pad.inc answers the four XInput functions the engine loads by name with Apple's GameController framework (up to 4 pads), and vibration with Core Haptics. The engine only looks at empty places again after WM_DEVICECHANGE 0x8000/0x8004 with a HID device interface record. A lost pad reports "nothing pressed" for 0.3 s before it is gone, otherwise the engine keeps the last throttle or brake. shouldMonitorBackgroundEvents is on, because an Xbox pad did not work for the player without it; padact still keeps input to the game in front. The first 40 inputs go into the log. Tested with a real Xbox Wireless Controller; PlayStation and Switch pads are untested.
- The menu key maps normally sit on top and take numpad 2 4 6 8; `menuKeysOff` in singleLevel.lua switches them off, as the web menu would. Remove it once menus exist.
- Default keys: numpad 2 4 6 8 turn the camera, arrows drive and steer, space handbrake, P parking brake, C camera, R reset.
- Not tested: real mouse use in the view, crashes into objects, other cars, other maps with a car.

## Memory
- Null render targets do nothing when their last reference goes (slot 1); it must be the engine's delete (0x13f9c0), as in the Direct3D class. Without it every frame left about 14 targets and two window-sized images behind: 250 MB per second. All other replaced Null classes delete correctly.
- The drawing thread gets one autorelease pool per frame (`framepool` in mac.m).
- `BNG_MEMLOG=1` prints frame rate and memory every 300 frames.
- The game sends every log line a second time through OutputDebugString; that copy is dropped.

## Speed
- Measured with one car on smallgrid (about 1280 draws a frame), window 1280x720 on a 120 Hz display: 45 frames/s before, 120 (the display's limit) after. About 8 ms GPU per frame; the drawing thread is idle half the time.
- 90% of the drawing thread was our own `encode_draw`. What helped: shader constants go into reused 4 MB blocks (`room`, `cbuf`, `blkframe`) instead of a new Metal buffer each; pipelines, passes and depth states are found by binary keys (`PKey`, `RKey`) instead of text; the vertex layout is only built for a new pipeline.
- Never create Metal objects or strings per draw. To profile: `sample $(pgrep -x loader) 5`; `BNG_MEMLOG=1` prints frame rate and memory.

## Bigger maps
- small_island (3 GB) and west_coast_usa (about 7 GB, 6000 draws a frame) load, draw and can be driven. The car starts at the map's defaultSpawnPointName.
- `BNG_FPS` caps the frame rate (60 unless set, 0 = display limit): `presentDrawable:afterMinimumDuration:`.
- pool.inc: the Windows thread pool calls. Task queue in crt.inc: tasks wait for other tasks, so threads are added whenever none is idle; a fixed number of 4 hung the physics collision build.
- shader.cpp keeps finished shaders in shadercache/ (checked against source, options and every included file). Raise CACHEVER when the conversion changes. Island start: 46 s -> 5 s.
- 0x13d1088 (UseWICFiltering) patched to "no", so the game's own mipmap code makes the terrain textures. The game compresses these once per map and keeps them under current/temp.
- Empty BC textures (`blankbc`) are the targets of the terrain texture lists. 1D textures are treated as 2D (sea color strip).
- Second vertex list (cmdbuf +0xc0, `INSTBUF`): one entry per copy, for distant trees and lines. The engine leaves old lists bound, so it counts only when the first list has too few inputs.
- "kind differs (wants 1, is 3)" notes: terrain lists left in slots of other materials. No visible effect found.
- Hidden objects (cull.inc): the engine's own GPU test is off here and never looks for covered objects, so ours does it. Each mesh part gets a box. Before a draw, the box is placed with the numbers the shader uses (`placing()` in shader.cpp says which vertex shaders do that) and tested against the edges of the view, then against a coarse copy (8x8 pixels per cell, farthest depth) of a depth image from a few frames ago, widened for the camera's movement. Boxes that fall between pixel centers are skipped too. In doubt, it draws.
- Checked by drawing the skipped objects after all and counting their pixels, while driving: island 144,000 skips, 0 with pixels; city 669,000 skips, 4 with pixels, at most 7 pixels each.
- Tried and dropped: skipping covered shadow casters. It took out about 400 more draws in the city, but the shadow pass did not get measurably faster.
- Lookups (pmap.inc, `resolve` in draw.inc): engine object -> Metal object through plain pointer tables plus a small cache that is only valid while `mapgen` stays the same. Bound objects are plain, uncounted references, so a removed object must go through `bury()`: it is released at the start of the next frame by `binds_clean()`, after the binding lists were cleaned of it.
- Clears are not passes of their own any more (`clearlater`): the next pass that draws into the image starts with the clear. Every other use of the frame must go through `frame()`, which carries out waiting clears first.
- Old against new, no frame limit, same evening: city 35 -> 53 frames/s, 147 -> 103 million processor cycles per frame, GPU 19.1 -> 16.4 ms, 7190 -> 5930 draws. Island 65 -> 45 million cycles, GPU 14.0 -> 12.6 ms, about 65 to 79 frames/s depending on heat (old 68 to 73). A hot Mac drops to about 34 in the city (old 26). Compare builds by cycles per frame (proc_pid_rusage), not frame rate.
- Limits now: the city is held by the main thread, more than a third of it the game's own code; the island by the GPU.
- SRW locks are atomic now and only wake when someone sleeps. Do not edit run.sh while it is starting: sh reads it line by line.

## Sound (audio.c)
- FMOD is inside the game program and talks to Windows audio objects (WASAPI). Ours sit on a CoreAudio output unit, 48 kHz stereo float, with a ring buffer. The memory log says how much was played and how much was missing.
- The game mutes itself with the FMOD parameter `g_GameLoading` until the loading screen reports that it is gone. Without menus singleLevel.lua resets it.
- Small DLLs (BeamNGBlendLayerDSP, fmodGain, fmodDistanceFilter) have code and data 4 KB apart; `shared()` in the loader shifts the image until they do not share a 16 KB page.

## Menus and driving display (ui.inc, sock.inc, macport.lua)
- The game can serve its pages to outside browsers (`utils/wsUtils`). macport.lua, installed as a mod in the player folder, starts that server; a see-through WKWebView over the Metal layer loads the page.
- That server can run Lua, so: sockets only reach 127.0.0.1 and other addresses are refused, and every request must carry a random token. Online features (login, repository, multiplayer) therefore do not work.
- Anything that opens a Mac menu or bubble runs its own event loop and freezes the game. Autocorrect and suggestions are off (this program only) and the right-click menu is blocked. Plain HTML drop-downs (`<select>`) would still do it while open; not tested.
- `BNG_LEVEL` starts the map through `freeroam_freeroam.startFreeroam`. With `core_levels.startLevel` the driving features are missing and the car list loads forever.
- Checked with scripted clicks: main menu, Options, map list and Start Freeroam, pause menu, map screen, car list, search by typing, Spawn New, resize, Cmd+Q and close button.
- Missing: screens inside cars that are web pages (`UI texture '@covet_gauges_odo' not found`). They need the page drawn into a Metal texture.

## Several cars
- One physics thread per car, about 2000 steps per second whatever the frame rate. 95% of their time is the game's own code, so the loader costs next to nothing there. The main thread waits for all cars before it draws, in short rounds.
- `tune_physics` in loader.c changes the copy of libbeamng.arm64.dll in memory. (1) 492 calls to one-instruction helpers become that instruction. (2) The search for close collision triangles (0x2b614, tools/nearloop.s) imitated an Intel instruction; now the box is picked without a jump and tested with one ARM compare. 400,000 random lists give the same hits as the original.
- Ten cars, 20 frames/s asked for: 10.6 -> 8.95 billion cycles per second for the whole program. Measured twice each.
- Metal calls go through a queue to a helper thread (`qmain`), values that did not change are not sent again (about 19,800 per frame with ten cars), neighbouring parts are joined (few). Within one run, alternating every 60 frames, this gains 0 to 5%: small.
- Anything that releases a Metal object must keep it until the next frame start (`keepf`, `bury`), because the helper may still need it. The queue is emptied before a pass ends.
- Giving every thread the top priority made ten cars slower.
- Compare only within one run or after cooling: the fast cores drop from 3.7 to 1.6 GHz on this fanless Mac.

## BeamNG.app and the resize crash (27 Dec 2026)
- Outdated since 28 Dec 2026, see "One app for any of my Macs": the app now holds its own copy of the loader.
- Crash after resizing the window (SIGNAL 11 at image+0xc9ee64): the game's ImGui then moves the minimap into an extra window. When that window closes, the game handles its last message later and asks for the window's object (GetWindowLongPtr -21), already freed. Windows answers 0 for a destroyed window; ours gave the old pointer. Fixed in mac.m (`dead`).

## Minimap (27 Dec 2026)
Path: compute shader texDrawPrim writes an image, command slot 14 copies it to "sdfMinimap", an ImGui window shows it, uiComposite_fragment puts ImGui's picture on the window. Five things were wrong:
- shader.cpp `freeslot`: a texture without a register was numbered together with the samplers (t1 instead of t0), so ImGui read our blank image. Also applied to common/worldBillboard. The three cached conversions made with the wrong slot were replaced.
- draw.inc `cb_stretch`: command-buffer slot 14 (args: source, destination; stretches if sizes or formats differ) was empty.
- loader.c, patch at 0xd5f4d4 (in-memory copy only): ImGui always behaves as in full screen, no windows of its own. Editor tools therefore stay inside the game window.
- mac.m: a repaint message (WM_PAINT) now follows every resize. The game takes over its stored window size only there (0xc97c18 -> 0xc97870), and ImGui reads that size every frame (0xd68d94).
- ui.inc `ui_over`, draw.inc `overtex`: ImGui's picture goes on a see-through layer above the page view, as the page draws the minimap's dark disc. Clicks pass through it.
Checked: small_island and west_coast_usa, driving, 1280x720 to 1500x850 and back, Metal checker, clean quit, page click through the layer, speed equal (72 frames/s uncapped on small_island before and after).

## Full screen, dashboards and speed (27 Dec 2026)
- **Dashboards (gauge.inc):** odometers, digital dashes and sat-navs are web pages; each runs in its own hidden web view and is copied into the car's texture. Values are sent only after the page's setup call.
- **Keys:** the page asks for raw key events while a key is being chosen; those are now sent. Bindings are saved by the game in `keyboard.diff`.
- **Display (display.inc):** the game now sees the real screen (name, sizes, 60 Hz and the highest rate). Fullscreen and Borderless are a window that covers the screen, not a separate Mac space. A smaller Fullscreen picture is enlarged by MetalFX. The frame limit follows the chosen refresh rate; 60 in a window.
- **Render scale:** Options > Graphics, antialiasing "fsrCustom" (FSR 3 as game shaders) draws the scene smaller and rebuilds it at full size. Three of its shaders count in an image from many threads; they need Metal 3.1 (`tomsl` in shader.cpp translates just those again) and the ShaderAtomic usage on R32Uint images.
- **Hidden objects with a render scale:** `mainview()` in cull.inc recognises the smaller main picture. Before, covered objects were never skipped there.
- **Per draw work:** `setb` skips a slot that already holds the same object (`rstamp` rises with a new frame or any object made/removed); `tinfo` keeps image sizes; the pipeline key is hashed only as far as it is used.
- **Frame in pieces:** `piece()` commits after about 700 draws, and everything before waiting for the window. No measurable gain so far, kept because the GPU never waits for the window image.
- **Measured, west_coast_usa, 1920x1080 full screen, no limit, cool Mac:** 38 frames/s native (GPU 26 ms), 44 with fsrCustom at 67 % (GPU 22.6 ms). Before this work 36 to 37 native. Main thread 18 ms, before 19.5 to 21. The GPU is the limit. small_island: 46 before (native), 51 with fsrCustom.
- **Heat:** without a fan the Mac throttles after minutes at full speed (`ProcessInfo.thermalState` goes to fair while `pmset` shows nothing). Compare settings inside one run, on a cool Mac.
- **Tried, no gain, removed:** fast arithmetic and no pixel shader for shadow passes; covering only the used part of the 8192x8192 lamp shadow sheet (it is used to its edge).
- **Left to try:** each frame's car-body compute queues behind the previous frame's last effects, so about 4 ms of shadow geometry overlaps nothing. Fix: a second command queue plus a fresh vertex buffer per frame for car bodies. MetalFX temporal scaling could replace fsr3Accumulate (2 ms).

## Crash after 16 minutes and "Error loading vehicle" (27 Dec 2026)
- **`STOP: too many code ranges`:** `VirtualFree` never released anything and code blocks stayed in a list of 1024. Every car that came or went added some, so traffic filled it. Now blocks are tracked with their size (`VMB`, `XR` in win32.c) and really released. `VirtualQuery` must report the whole block: LuaJIT releases by the size it reports, and with 4 KB pages it kept using memory that was gone.
- **Traffic cars stopping with "Error loading vehicle: simple_traffic, corrupted files":** the files are fine. LuaJIT's ARM64 interpreter lacks a jump in JFORI for loops with a non-integer start beyond the end, so the body runs once (`for i = math.huge, 1` in ai.lua, chase mode). `fix_luajit` in loader.c reorders three instructions at +0x2d18 in the exe and libbeamng, in memory only. The Windows ARM version has the same code.
- Checked: 13 loop variants correct; cars replaced over and over (5200 blocks released, 1 to 2 code ranges in use); eight cars chasing on east_coast_usa without script errors.

## Overlapping frames (27 Dec 2026)
The M4 can work on the geometry of a new frame while the pixels and effects of the last one are still running. It did not, for three reasons, all found with a two-frame timeline and a small test:
- **Clears in a pass of their own.** An empty pass that only clears an image the last frame still reads makes the *next* pass on that image wait for the end of that frame, geometry included. Waiting clears used to be carried out by any copy or dispatch; now only by work that uses the same image (`frameuse`, `frame2` in draw.inc), so the drawing pass does the clear itself.
- **Copying over buffers in use** (`stb_upload`). Full uploads now go into a fresh shared buffer that takes the old one's place; binding lists refresh through `mapgen`.
- **Copying the cleared window image** at the start of a frame: the copy now becomes a clear of the other image (`copyclear`).
Geometry is processed strictly in line, so a single blocked pass holds up everything behind it, also of the next frame.
- West Coast 1920x1080, fsrCustom 67 %, cool Mac: 24.7 -> 22.7 ms and 23.7 -> 21.8 ms per frame in two runs; Small Island 2 to 4 %. The main thread needs about 20 ms of that, so it is the next limit.

## Processor time per frame (27 Dec 2026, evening)
Main thread on West Coast from about 20.6 to 15 to 16 ms. What it was:
- **Imitated Intel vector instructions** (vec.inc, about 12 % of the main thread): the game's "is this box in view" test (0x23c75c) and nine helpers behind it (0x106aa48..) ran 60 instructions per addition. Replaced in memory by the M4's own. Compared on 200,000 random cases each: same bits.
- **Lookups thrown away**: every image made or deleted (3 per frame) emptied the whole object table (4000 repeat lookups per frame). Now `notice(o)` forgets one object only (pmap.inc, `forget` in draw.inc). Samplers and more than 64 changes at once still empty all of it.
- The same texture list bound again is skipped (`last`, `lastts` in setb); the hidden-object test handles a box's eight corners at once (`corners8`); measured boxes are checked again only after a mesh changed (`meshgen`); waiting clears are compared only with newly bound images (`clrgen`).
- 64 KB work areas dropped every frame are kept and reused (`bigget`, `bigkeep` in win32.c), up to 48 blocks.
- Measured old/new/old/new, 1280x720 fsrCustom 50 %: 57, 71, 55, 61 frames/s. At 1920x1080 with 67 % the graphics chip is the limit (about 22 ms), so the frame rate there stays the same. Five cars at 1920x1080: 17 -> 18.5 frames/s, main thread 54 -> 43 ms (one warm run each).
- What is left of ours is flat: no source line above 2 % of the main thread.

## Several cars, and heat (28 Dec 2026)
- Five cars on West Coast (1920x1080, fsrCustom 67 %): about 41 frames/s on a cool Mac. The 18.5 given above was measured while the cars were still loading; ignore it. The cars do not hold each other up: a thread each, about half busy; the main thread is the limit through 800 extra draws per car.
- After about two minutes of play it falls to 14 to 18, and one car without a cap from 46 to about 26. Instructions per frame stay the same: it is heat. The clock goes from 3.9 to 1.7 GHz, then macOS nearly stops using the fast cores (main thread 25 % of its time there).
- Watts, cool: five cars no cap 25 (graphics 12.5, processor 6.8, memory 5.6), five cars at 30 frames/s 20, one car at 30 frames/s 14. What the Mac holds for good: about 7 to 9.
- Long runs of 3.5 minutes: one car with `BNG_FPS=30` stays at 29 to 30. Five cars with it hold 30 for a while, then 17 to 18; with fsrCustom 50 % about 19.
- Car threads run at the utility class. Five cars at 30 frames/s held about 20 s longer (one run each), game time still equals real time.

## Graphics heat and memory traffic (28 Dec 2026)
- **What sets the watts is the graphics clock, not single steps.** As soon as there is a serious load macOS runs the graphics chip at levels 13 to 15 of 15. One car, 1920x1080, fsrCustom 67 %, 30 frames/s: busy 85 % of the time, 6.2 W. Leaving out one group of steps after another: no single group changes it by more than about 0.3 W. A frame in one piece costs more (7.0 W), so the pieces stay.
- A program cannot ask for a lower clock: `newPerformanceStateAssertion` needs an Apple entitlement and is refused. Not worked around.
- What helps is a smaller picture together with a cap. One car, 30 frames/s, 1280x720 with fsrCustom 50 %: 2.9 W. **Five cars at that setting held 29 to 30 frames/s for 3 minutes (one run)**; at 1920x1080 they fall to 17 to 19. At the end the main thread needed 31 of 33 ms, so there is little left over.
- Done: images start without "writable by compute" (which switches off the lossless compression) and are swapped once when compute first writes to them (`writable` in draw.inc, about 90 to 140 swaps, mostly at the start); full-screen steps do not load what they overwrite; single-triangle steps leave out a depth image they do not use. Measured old/new/old/new: memory 3.78 -> 3.65 W, graphics unchanged at 6.3 W, GPU 22.5 -> 22.1 ms.

## One app for any of my Macs (28 Dec 2026)
- `makeapp.sh` builds `/Applications/BeamNG.app` (63 MB) from `macapp.m`: loader, scripts and the two shader converter libraries are inside, no game files except the icon. **After `./build.sh` also run `./makeapp.sh`, else the app keeps the old loader.** `run.sh` in this folder still uses the loader here.
- First start asks for the game's folder. It also accepts a folder above it (Steam, drive_c) or inside it. Hold Option at the start to choose again.
- Every game version is started. The app still compares the SHA-256 of `BeamNG.drive.arm64.exe` and `libbeamng.arm64.dll` with the version the patches were made for (Alpha v0.41). After a game update: adapt the patches, then the two sums in `macapp.m`. If they differ, `run.sh` only shows a message when the game does not end normally. Most addresses are fixed numbers, so expect a new version to need work.
- Settings: `~/Library/Application Support/BeamNG Port/`: `gamepath.txt` (game), optional `datapath.txt` (where sandbox, shadercache and app.log live; default is that same folder). On this Mac datapath.txt names this folder, so the old settings stay in use.
- Needs macOS 26 and an Apple chip.
- Tested here: wrong folder, wrong version, missing drive, first start with empty settings and shader cache under another path, map with a car. Not tested: a second Mac, choosing the folder by hand in the window.

## Mods: EarthNG (real places from OpenStreetMap)
- Tested with EarthNG 1.4.2, planet and proving ground, in a test profile: landing map, landing, driving. Put the ZIPs unopened into the player's `mods` folder. Real cities not tested.
- It needed two fixes: `winmm.dll` is now answered in `mod()` (LuaJIT's profiler takes its timer from there and calls it without checking), and `fc_status` hands over the current command buffer when the game keeps asking for it (the game's own screenshots waited forever).
- `BNG_LEVEL` starts too early for maps that come from mods: choose them in the menu.

## Mods: BeamNG.Earth

Streams real places while driving. Its companion program (Python plus a Rust module) runs natively on the Mac and talks
to the game over 127.0.0.1:47613. Checked with 1.11.6-beta. Needed from the port: `CopyFileW` (the game copies files once
the area has loaded; without it the port stopped there). The companion program needs the game folder in
`BNGEARTH_GAME_DIR`, else the ground textures made from the game's own files are missing. Building its native module needs
CMake besides Rust. Its engine patches are not used.
- Lua console (the ` key): it failed every frame, because `ffi.C` asks GetProcAddress for a function the game's own program exports (ImGuiInputTextCallbackLua) and ours only looked in the DLLs and the port. The console's text box also needs typed characters (WM_CHAR, input.inc `typed`); the same key closes it only through them. macport.lua writes temp/port_tool.txt (1 or 0) while the mouse is over a tool of the game, so that clicks do not also reach the page behind. Extensions may not use ffi.cdef.
