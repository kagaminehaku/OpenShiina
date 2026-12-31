# OpenShiina native

The engine in C++, the only one: every player runs its games on it.

- **Windows, macOS, Linux, Android**: the library `openshiina_engine` behind a C API
  (`include/openshiina.h`), called by the players and OpenShiina Tools, whose interface is C#
  (`src/OpenShiina.App`, through `src/OpenShiina.Native`).
- **Nintendo Switch**: linked into the homebrew player (`player`, libnx and deko3d).

It was written from the C# engine the players ran until 0.9.1.2, file by file (each C++ file names
the C# one it comes from), and checked against it on the same games. That engine is kept on the
branch `legacy-csharp-engine`, with the tools that compared the two.

## The boundary

| In the engine (`src`) | In the players |
|---|---|
| the SCN interpreter, its opcodes, the C++ versions of the games' embedded x86 routines | the window, showing and scaling the picture (FSR 1, Anime4K) |
| archives, encryption schemes, formats (S25, MI4, PNG, MPEG-1 and Windows Media movies) | keyboard, mouse, touch and controllers, given as Win32 window messages |
| decoding and mixing the sound | the sound device, which pulls the mixed samples |
| text and shapes drawn in the game's pictures | the font files and their rasterizer (GDI on Windows, Skia, FreeType on the Switch) |
| starting a game from its folder, its saves, file cache, reading ahead | the game library, settings, updates |
| reading and applying translation tables | downloading shared translations |
| the GPU mode's kernels (Vulkan here, deko3d in the Switch player) | whether it is on |

The interpreter has no x86 interpreter behind it: an embedded routine is found by its code's
signature and runs as its C++ version, and one without a version stops the game with an error
([adding-a-game.md](../docs/adding-a-game.md#4-routines-without-c)).

## The C API

`include/openshiina.h` says everything; in short:

| Function | What it does |
|---|---|
| `os_version` | the API's version; `os_create` refuses a player built against another |
| `os_create`, `os_destroy` | an engine for one game folder, with the player's callbacks (window title, full screen, message boxes, log lines, fonts); its end, threads included |
| `os_set` | a setting by name: the translation, file cache, controller, GPU mode... Most count only before the first frame |
| `os_frame` | one frame: running, ended, or an error |
| `os_message` | a window message in (keys, mouse, wheel, focus, close) |
| `os_picture` | the window's picture and the part that changed |
| `os_mix` | the next mixed samples, from the player's sound thread |
| `os_report` | text by name: the error, the game, the line shown, the GPU taken, where the time went |

Every call on one engine comes from one thread at a time, except `os_mix`. Text is UTF-8, and
nothing thrown crosses the boundary.

## What is where

| Folder | Contents |
|---|---|
| `src/scripting` | the interpreter (`ScnVm.*.cpp`), the embedded routines, the vector rows (`VectorRows`, `Simd.h`: SSE2 or NEON, AVX2 where the processor has it), rows shared between cores (`ParallelRows`) |
| `src/archives`, `src/io` | WARC 1.0-1.7 and every scheme of `Formats.Json` |
| `src/formats`, `src/audio` | pictures, movies (MPEG-1; WMV3 / VC-1, WMA), sound and the mixer |
| `src/game` | a game's files and settings, finding its scheme, translation tables |
| `src/platform` | GDI's text and shapes on Windows, its ellipses elsewhere, the Vulkan GPU mode |
| `src/text` | Shift-JIS, Big5, GBK and Unicode tables |
| `src/api` | the C API |
| `player` | the Switch player, and the GPU mode's shaders (`player/vulkan` for PCs, `player/compute` and `player/shaders` for the Switch) |

`Formats.Json` and the opcode tables (`ScnOps`) are the players' own, in `src/OpenShiina.Core/Data`.

## Tools

Built with everything but the Switch player (`scnrun` and `ellipsecheck` on Windows only):

| Tool | What it does |
|---|---|
| `scnboot` | runs a game without a screen, or one of its scenarios to its end; `tests/sweep.ps1` and `tests/newgame.ps1` run it. Its switches are at the top of `tools/scnboot/main.cpp` |
| `scnrun` | the first frames of a game, their opcodes and pictures (below) |
| `kernelcheck` | the vector rows against their plain loops, on random rows |
| `arcdump` | decodes every file of a game's archives and prints the SHA-256 of each (on the Switch, `arcdump.nro`) |
| `readbench` | times reading, decrypting and unpacking a game's files |
| `routinecheck` | the embedded routines' signatures against the list the C# engine's `ScnTools routines` made |
| `moviecheck`, `gaijicheck` | movies' frames and translations, printed to be compared with the C# engine's |
| `ellipsecheck`, `spacetest` | the ellipses against GDI; the scripts' 4 GB of memory against a model |

## Build

Windows, the engine library the players load and `scnboot` (MSYS2's UCRT64 cmake, Ninja and g++):

```
cmake -S native -B native/build-mingw -G Ninja -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_BUILD_TYPE=Release
cmake --build native/build-mingw
```

The GPU mode is built in when the Vulkan headers are there (`mingw-w64-ucrt-x86_64-vulkan-headers`;
`libvulkan-dev` on Linux; not on macOS).

Windows, the tools with Visual Studio 2026's C++ tools (CMake and Ninja come with it), into
`native/build`, where the players do not look:

```
native\build-pc.cmd
```

Linux (the engine library `libopenshiina_engine.so` the players load, and the PC tools: `scnboot`,
`kernelcheck`, `gaijicheck`, `spacetest`, ...), with CMake and Ninja:

```
cmake -S native -B native/build-linux -G Ninja && cmake --build native/build-linux
```

or with g++ alone, where CMake is not installed (the sources and tools are read from
`CMakeLists.txt`; run it again after a change and only what changed is built):

```
python3 native/build-linux.py
```

Both put the library in `native/build-linux`, where `dotnet build` / `dotnet publish -r linux-x64`
of the player takes it from. Every platform's folder is in `src/OpenShiina.Native/NativeEngine.targets`;
how the releases build them (Windows on ARM with llvm-mingw, macOS, Android with the NDK) is in
`.github/workflows/release.yml`.

Switch (devkitPro with `switch-dev`, run in its MSYS2 shell):

```
native/build-switch.sh
```

The build turns off fused multiply-adds (`-ffp-contract=off`): the archive keys are worked out
with doubles, and each operation must round the same on every processor.

## Run on the Switch from the PC

`devhost.nro` runs each build nxlink sends, without going back to hbmenu: it takes uploads as
hbmenu's netloader does, on the same port, and the programs it starts come back to it when they
exit (`tools/devhost/DevHostReturn.h`, called from `userAppInit`). Send it once with hbmenu's
netloader on (Y), which starts it:

```
nxlink -a <Switch IP> -p openshiina/devhost.nro native/build-switch/devhost.nro
```

then each build, while devhost waits (`-s` shows the program's output on the PC):

```
nxlink -s -a <Switch IP> -p openshiina/arcdump.nro native/build-switch/arcdump.nro
```

Later, devhost is opened from hbmenu (`switch/openshiina/devhost.nro`); + goes back to hbmenu. It
keeps the Switch from dimming and sleeping while it waits.

A path that starts with `@` is a data upload: `-p @Games/<folder>/<file>` saves the file in
`sdmc:/OpenShiina/Games/<folder>` and devhost waits for the next one. The player takes the game
folder's name as its argument:

```
nxlink -s -a <Switch IP> -p openshiina/OpenShiina.nro native/build-switch/OpenShiina.nro <folder>
```

hbmenu opened from the album runs as an applet, with about 394 MB of memory: too little for the
player (SDL and the GPU driver alone take most of it). Opened from an installed title (nx-hbloader built as an
application) it has the console's memory, about 3 GB: `tools/forwarder` builds that title,
OpenShiina Loader, which starts the player first; the player's game list opens hbmenu with −, and
HOME pauses the game, its clock and its sound.

## Checking the archives and the interpreter

```
native\tools\arccompare.ps1 -Work <temp folder> <game folder>...
```

decodes each game with ScnTools (`tools\ScnTools`, built) and with `arcdump`, and compares every
file. On the Switch: copy game folders to `sdmc:/OpenShiina/Games/<folder>`, run `arcdump.nro`
(hbmenu, or from the PC with nxlink as above), and
compare the SHA-256 it prints for each game's dump with that of the file `arcdump` writes on the PC
for the same game: the C libraries' `acos`, `log`, `exp`, `pow`, `sin` and `cos` may round their
last bit differently there. The dumps are in `sdmc:/OpenShiina/arcdump/<folder>.txt`, its output in
`log.txt` there.

The interpreter: `scnboot <game folder> <frames> <picture folder> <every>` saves the window's picture
every so many frames; run it before and after a change, and `tools/scnrun/screencompare.py <folder>
<folder>` compares the two pixel for pixel. `scnrun <src/OpenShiina.Core/Data> <game folder> <frames>
[from:to]` prints the opcodes run (`SCNRUN_PICTURES=<folder>` and `SCNRUN_EVERY` save its pictures).
ScnBoot, the C# engine's runner that gave the pictures to compare with while the core was written,
is on the branch `legacy-csharp-engine`.

Game folders on the SD card need Latin names: a folder with a Japanese name, written there from
Windows, is not seen by the Switch at all.
