# OpenShiina native

The player's core in C++. It is the Nintendo Switch player (homebrew, libnx) and, since 0.9.0, the
engine the Windows, Linux and Android players run games on by default: the library
`openshiina_engine` behind a C API (`include/openshiina.h`), with the interface left in C#
([docs/hybrid.md](../docs/hybrid.md)). The C# engine in `src` is kept beside it (Settings > Engine,
the fallback when the library is missing or refuses a game, and OpenShiina Tools); the C++ core
follows it file by file (each C++ file names the C# one it comes from), and every part is checked
against it on the same games before it counts as done.

## What is here so far

| Part | C# | State |
|---|---|---|
| Archives: WARC 1.0-1.7, every scheme and ExtraCrypt of Formats.Json | `Archives`, `IO` | Done: on PC the 20,878 files of 15 games (the 11 GRAND†CROSS games, Vanquish, Cleavage, Ao no Juuai, Shojo Mama) the same as the C# player's; on a Switch Lite, Vanquish's the same as on PC (1.1 s) |
| The SCN interpreter: memory, heap, stack, modules, the main loop, decoding, operands; the core opcodes, the calculator, system, events, window, paint, surfaces, pictures, files, text, input, printf, sound, draw, sprites, music, menus, effects, GDI, RIOSUB, v2.50's opcodes | `Scripting/ScnVm*.cs`, `ScnOpcodes.cs` | In progress: `tools/scnrun` runs the 11 GRAND†CROSS games' first 600 frames with every opcode run as often as in ScnBoot (`ScnVm.Pending.cpp` holds what the parts not ported yet give the core) |
| The embedded routines' C++ versions: the smaller ones, and the zooms, pans, blends and blurs (subpixel32, enlarge32, scale32 and its SSE2 build, scale16, enlarge16, scale area, blend32, shift32, rule alpha, blur32, compare16, Sorcery Jokers' movie 3:2) | `Scripting/ScnVm.NativeRoutines.cs`, `ScnVm.NativeKernels.cs` and the files it calls | Done for the games run so far: the window's pictures every 10 frames the same as ScnBoot's (`SCNRUN_PICTURES`, `tools/scnrun/screencompare.py`) |
| GDI's Ellipse without Windows | `Platform/DibShapes.cs` | Done: `tools/ellipsecheck` gives the C# GdiEllipseCheck's counts against GDI (every size to 96 x 96: 8 of 9,216 differ by a pixel; circles to 1,100 across: none) |
| A game's archives as the scripts name their files | `Game/GameData.cs` | Done (used by scnrun) |
| The embedded x86 routines' signatures (what their C++ versions are found by) | `Scripting/X86Routine.cs` | Done: `tools/routinecheck`, 361 routines of 21 games the same as the C# player's (signature, instructions, calls, loops) |
| The scripts' 4 GB of memory, given in 1 MB parts on first use | `Scripting/ScnAddressSpace.cs` | Done on PC (`tools/spacetest`: 100,000 random operations against a model, discards, threads); on the Switch the parts are heap memory mapped with `svcMapProcessCodeMemory`: the same checks pass on a Switch Lite |
| A game's RIO.INI: its engine version, first script, screen size and save folder | `Game/GameSetup.cs` | Done (used by the Switch player) |
| Movies (05B5-05C3, 0514, 0516, 055E): MPEG-1 system streams, their Layer II sound | `Scripting/ScnVm.Movie.cs`, `Formats/MpegVideo.cs`, `Formats/MpegAudio.cs` | MPEG-1 done: `tools/moviecheck` gives the same SHA-256 for every frame as the C# decoder (Bitch Gakuen's opening, 2,818 frames of 1280 x 720). On the Switch a fast fixed-point inverse DCT (within IEEE 1180; `moviecheck --fast`: PSNR 59 dB at worst against the C# decoder) and the frames decoded ahead on a thread of their own (`formats/MovieAhead`): the movies have one slice a picture. Windows Media (VC-1, WMA) not yet: a .wmv with an .mpg beside it plays as that one, as in the C# player |
| The sounds: sound buffers, music streams, their mixer (Ogg Vorbis, OGV, PAD, WAVE; a movie's MPEG audio) | `Audio/*.cs`, `Formats/AudioDecoder.cs` | In progress (`src/audio`, the Switch player only): stb_vorbis and minimp3 where the C# player has NVorbis and NLayer; other rates resampled linearly |
| The pixel routines' rows on several cores | `Scripting/ParallelRows.cs` | Done: the same pieces as the C# player's, on a pool of its own (on the Switch cores 1 and 2 besides the interpreter's 0); the 11 games' pictures the same |
| The Switch player: SDL2 window and input, the Switch's shared fonts through FreeType, saves in `sdmc:/OpenShiina/Saves/<game>` | `Platform`, `Rendering` | In progress (`player/main_switch.cpp`): Azu Plus plays on a Switch Lite at 50-54 frames a second, its first route to its end |

`tools/arcdump` decodes every file of a game's archives and prints the SHA-256 of each; on the
Switch it is `arcdump.nro`.

## Build

PC (Windows, Visual Studio 2026 with the C++ tools; CMake and Ninja come with it):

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
of the player takes it from (`src/OpenShiina.Native/NativeEngine.targets`).

Switch (devkitPro with `switch-dev`, run in its MSYS2 shell):

```
native/build-switch.sh
```

The build turns off fused multiply-adds (`-ffp-contract=off`): the archive keys are worked out
with doubles, and each operation must round as in the C# player.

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

## Check against the C# player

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

The interpreter: `scnrun <src/OpenShiina.Core/Data> <game folder> <frames> [from:to]` prints the
opcodes run as ScnBoot (`tests/OpenShiina.ScnBoot`) does, and with `SCNRUN_PICTURES=<folder>` saves
the window's picture every `SCNRUN_EVERY` frames as ScnBoot's picture folder does
(`scnboot <game> <frames> <folder> <every>`); `tools/scnrun/screencompare.py <ScnBoot folder>
<scnrun folder>` compares them pixel for pixel.

Game folders on the SD card need Latin names: a folder with a Japanese name, written there from
Windows, is not seen by the Switch at all.
