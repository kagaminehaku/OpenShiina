# One engine: the C++ core under every player

The plan of moving OpenShiina's engine to C++ for every player: the Avalonia players (Windows,
Linux, Android) keep their interface in C#, and everything under it (the scripts' interpreter, its
routines, the archives and formats, sound, text) is the C++ core the Switch player already runs
on (`native/src`). A fix or a speed-up is then made once, for every player.

The C# engine as it was when the move began is kept on the branch `legacy-csharp-engine`
(2026-11-30), as WPF is on `legacy-wpf`.

## Where things stand

Both engines are kept the same by hand ("fix both"); they are about the same size:

| Part | C# (src/OpenShiina.Core) | C++ (native/src) |
|---|---|---|
| Scripting (ScnVm, routines) | 60 files, 24,600 lines | 65 files, 24,700 lines |
| Formats | 27 files, 11,800 | 30 files, 11,200 |
| Archives | 6 files, 2,900 | 10 files, 2,600 |
| Game (setup, data, threads, settings) | 14 files, 3,100 | 6 files, 1,000 |
| Audio | 3 files, 350 | 11 files, 1,200 (decoders, resampler) |
| IO, platform, text | 2,100 | 6,700 (Unicode and code page tables) |

What only the C# engine has:

- **The x86 interpreter and translator** (X86Cpu, X86Cpu.Sse, X86Jit: 1,800 lines). The C++ core
  only decodes routines to find them by signature; a routine without a native version cannot run
  there, and nothing can check a native version against its x86 code (VERIFY_NATIVE).
- **Tools' features**: Warp (Play from here, 290 lines), Lines (160), and the diagnostics: Trace,
  Diagnostics (the crash report), HeapReport.
- **SchemeDetector** (the scheme of a game GameMap does not know, by trying them).
- **Vectors on x86**: PixelRows, and the vector versions of blend32, shift32, rulealpha, mask
  byte 0, enlarge32, subpixel32, blur32 and the sprites' mixing. The C++ core has NEON only (Paint,
  Sprites, scale32's SSE2 build), and plain loops elsewhere.
- **The GPU mode on PCs and phones** (OpenShiina.Gpu, Vulkan) and its timed choice per routine
  (ChooseGpu); the C++ core has the interface (ScnAccelerator.h) with deko3d behind it, and sends
  every large call to the GPU.

What only the C++ core has: its own MP3 / Vorbis decoders and resampler, MovieAhead, the code page
and Unicode tables (C# takes them from .NET).

Measured on 2026-11-29 (Raillore's title, CPU time a frame, no drawing to a window): C# alone 19.0
ms on all cores, the C# host calling the C++ core as a DLL 10.2, C++ alone 9.7; on one core 13.0
/ 10.6 / 10.2. Calls across the boundary cost nothing measurable. The trial DLL hung when unloaded.

## The boundary

| In the C++ core | In the players |
|---|---|
| ScnVm, its opcodes and routines, x86 interpreter | window, presentation, scaling (FSR, Anime4K) |
| archives, schemes, formats (S25, MI4, PNG, movies) | input devices (they send window messages) |
| sound decoding and mixing | sound output (they pull the mixed samples) |
| text drawing in pictures (with the player's fonts) | font files and rasterizer (GDI / Skia, FreeType) |
| GameSetup, GameData, file cache, read ahead | game library, settings screens, updater |
| translation tables (reading, applying) | shared translations' downloads (SharedTranslations) |
| frame pacing (GameThread's rules) | the thread it runs on |
| the GPU mode's kernels' interface | the GPU device (Vulkan, deko3d) behind it |

The tools move to the C++ core too (decided 2026-11-30): OpenShiina Tools (its interface stays
C#, as the players') and ScnTools. Each tool moves when it is next needed, not all at once: what
it uses of the C# engine (WarcPacker, S25Encoder, PngEncoder, MediaConverter, the translation
editor's tables, ScnTools' disassembler and routine commands) is written in C++ then, and the
tool calls it through the C API (or becomes a native program, as scnrun is).

## The C API

One header (`native/include/openshiina.h`), C linkage, versioned:

- `os_create(version, callbacks, data folder, game folder)` returns a handle or an error text. The
  callbacks are a struct the player fills, as IScnHost has them: read a file (loose files of the
  game folder), saves (read, write, delete, the folder), the clock, the window title, full screen,
  a message box, log lines; fonts (a glyph's bitmap for a face, size and character); sound (open,
  write, close a stream, or the player pulls, below).
- `os_frame(handle)`: one frame (RunFrame), its result (running, ended, error with its report).
- `os_message(handle, message, wParam, lParam)`: window messages in (keys, mouse, wheel, focus,
  close), as the scripts read them.
- `os_picture(handle, &width, &height, &stride, &area)`: the window's picture where it is and the
  area changed since the last call (TakeChangedArea); valid until the next frame.
- `os_mix(handle, samples, count)`: the mixer's next samples, from the player's sound thread.
- `os_set(handle, setting, value)`: file cache size, threads, translation, frame pacing, GPU.
- `os_report(handle, what)`: perf.log's lines, the routines' times, the crash report.
- `os_destroy(handle)`: stops the core's threads (ParallelRows' pool) before the library can be
  unloaded: the trial's hang.

The C# side: a project `OpenShiina.Native` with the P/Invoke declarations (LibraryImport, a
SafeHandle), and an `IEngine` with two implementations, the C# ScnVm and the native one, so the
players can run either while the move is checked.

## Steps

### 0. Ground rules (now)

- [x] The C# engine kept on `legacy-csharp-engine`.
- [ ] From the start of step 1: engine work in C++ first; the C# engine gets only what the
  releases need until step 6, then nothing.

### 1. The library and its API

- [x] `native/include/openshiina.h` (version 1) and its implementation, `native/src/api/Engine.cpp`:
  the game started as GameSetup starts it, a host inside the library (the game's files, saves in
  a folder, the input kept from the window messages, the clock given to each frame, the core's
  mixer, GDI's text and shapes on Windows: GdiFonts and GdiShapes moved from scnrun into
  `native/src/platform`), callbacks for the title, full screen, message boxes, the mouse pointer
  and log lines. `os_set(engine, "test", "1")` runs it as ScnBoot does (music never decoded).
- [x] The shared library `openshiina_engine` in native/CMakeLists.txt, built on Windows with
  MinGW UCRT64 (g++ 16.2: MSYS2's own cmake with `-DCMAKE_SYSTEM_NAME=Windows`, or it builds for
  MSYS): one DLL of 6.9 MB, linked statically, needing only Windows' own DLLs (the UCRT, GDI),
  exporting the 9 `os_` functions. The core needed `#include <cstdint>` in ScnOpcodes.h and
  NOMINMAX defined only when MinGW's C++ library has not; the tools with `wmain` link with
  `-municode`, scnrun with dbghelp. linux-x64 not built yet.
- [x] ParallelRows' pool made at its first use and stopped by `ParallelRows::Shutdown()` (os_destroy
  of the last engine), never by a static destructor: the trial's hang at unloading.
- [x] `src/OpenShiina.Native` (C#): the declarations (LibraryImport), `NativeEngine` over a
  SafeHandle (os_destroy, then the player's host let go), the callbacks as UnmanagedCallersOnly
  functions; the DLL copied next to the program when native/build-mingw has it.
- [x] A test, `tests/OpenShiina.NativeBoot` (nativeboot, ScnBoot's arguments and SCNBOOT_PRESS):
  2026-12-01, 8 games (Oreimo Plus, Re:Rem Plus, Raillore, Sorcery Jokers, Ayakashibito v2.34,
  HK7 v2.18, Entremets, Bitch Nee-chan), 1,800 frames with Enter every 120, a picture every 60:
  all 248 pictures the same as ScnBoot's, byte for byte (`native/tools/scnrun/screencompare.py`).
- [ ] Still to try: `os_mix` (the players' sound), and the library on Linux.

### 2. What the C++ core lacks

- [ ] The x86 interpreter (X86Cpu, X86Cpu.Sse: about 1,100 lines), for VERIFY_NATIVE,
  routinecheck and routines no game seen yet has (ScnBoot stops on them; the players should
  still run them). X86Jit stays out: no routine of the library needs it.
- [x] SchemeDetector (`native/src/game/SchemeDetector`, 2026-12-02): the same schemes as the C#
  one for all 167 games of the library; the engine library and scnboot take it when GameMap does
  not know the .exe.
- [x] Warp and Lines (`ScnVm.Warp.cpp`, `ScnVm.Lines.cpp`): "Play from here", the line shown (its
  widths folded as NFKC folds them: full-width Latin, half-width kana). Trace, Diagnostics,
  HeapReport still to come.
- [ ] x86 SIMD: one layer for every processor (`scripting/Simd.h`, 2026-12-02): GCC's and Clang's
  vector types, SSE2 on x86-64, NEON on ARM64, AVX2 chosen when the program starts and the
  processor has it (`OPENSHIINA_SIMD=plain|sse2|avx2` caps it). Each kernel is written once
  (`scripting/VectorRows`): blend32, shift32, rulealpha, mask byte 0 (their rows also on several
  cores when no row written is read by another), enlarge32 (the walk across a row made a table
  of two source pixels and two weights per column, 2.9 -> 2.2 s in Raillore's split screen).
  Checked: `kernelcheck` (every build against the plain loop on random rows, byte for byte), and
  `OPENSHIINA_VERIFY_VECTORS=1`, which does every vector row again the plain way and tells a
  difference. Also on several cores now: the whole-pixel enlargements (x2, x3, x4: 1.04 -> 0.54 s)
  and blank s25's clearing (2.8 -> 1.6 s). Still plain: Paint's rows and the sprites' mixing on
  x86 (NEON on ARM only), subpixel32, blur32, scale32's MMX builds, 0562, 04C4's methods.
- [x] Where each routine runs, fixed (`GpuPlaces` in ScnVm.Accelerator.cpp) from GpuCheck's measures
  on the Switch instead of timed: scale32's MMX builds (40.45 against 9.20 ms a 100,000 pixels)
  and rotatezoom on the CPU always; subpixel32 on the GPU from 2 million pixels, enlarge32 from
  200,000, scale32's SSE2 build from 100,000 (a run's start costs the CPU's cache flush, 1.6-2.7
  ms); without a GPU, or after its kernel failed, the CPU.

### 3. The C++ core's own checks

- [x] `native/tools/scnboot` (2026-12-02): ScnBoot on the C++ core, its arguments, switches
  (LIST, PLAYFROM, SWEEP and its clicks, PRESS / MOUSE, SAVES, CACHE, STALL, PROFILE, pictures)
  and output; `tests/sweep.ps1 -Engine cpp` runs it. Oreimo Plus: the same 33 scenarios done,
  2,842 lines of 2,842, in 10 s. Not there: the "auto" clicks (ClickSeeker), SCNBOOT_MODULE,
  VERIFY_NATIVE (no x86 interpreter yet).
- [ ] routinecheck and routinebench on the C++ versions (ScnTools' specs).
- [ ] A comparison: every game of the library, the same frames from both engines, byte for byte.

### 4. The players on the C++ core

- [x] GameSession over `IGameRunner` (Core): GameThread runs the C# interpreter, the players'
  NativeGameThread the C++ engine (2026-12-03). The setting "Engine" (PlayerSettings.Engine: C++
  by default, C#), `OPENSHIINA_ENGINE=cpp|cs` for tests; a platform without the library, or a game
  the C++ engine refuses, runs on the C# one. Steps scheduled before frames (the touch controls)
  take an `IGameControl`; what only the C# interpreter has (OpenShiina Tools' Play from here and
  the line shown) keeps Tools on it.
- [x] The engine's data: Formats.Json and the opcode tables (ScnOps, kept in Core) written into
  `<the players' data>/engine`; the saves in the same `scn/<game>` folders as the C# engine's.
- [x] Sound: the Avalonia players' output pulling `os_mix`; movies are the core's own.
- [x] Translations: `os_set("translation", folder | "none")` for the one chosen (shared ones
  downloaded); Alt+Enter as WM_SYSKEYDOWN with Alt (os_message).
- [x] Windows x64: the release builds openshiina_engine.dll (MinGW UCRT64 on the runner) beside
  the .exe. Checked: Oreimo Plus from the title into the story, with its Vietnamese translation,
  closed and reopened, the program ending cleanly.
- [ ] Fonts on Linux and Android (the players' rasterizer behind a font callback: the library
  draws with GDI on Windows); the library for linux-x64, win-arm64 (llvm-mingw) and Android (NDK).
- [ ] The GPU mode (Vulkan behind the core's accelerator interface; the CPU only now), the
  joystick, the frame rate meter.
- [ ] perf.log, crash.log (now the error's text only), stall.log from `os_report`.

### 5. The whole library on it

- [ ] Every game swept on the C++ core (the release list of compatibility.md), pictures compared
  with the C# engine's; each difference found and fixed in C++.
- [ ] Android: the library built with the NDK (arm64, x64), loaded by the CoreCLR build.

### 6. The switch over

- [x] The C++ core the players' default; a release with both (the C# engine as a fallback setting:
  0.9.0 to 0.9.1.2).
- [x] Then the C# engine taken out of master (2026-12-09; it stays on `legacy-csharp-engine`, moved
  up to master's last commit with it), "fix both" ended. The players and OpenShiina Tools run the
  C++ core only: no Engine setting, no fallback, no GPU mode of the C# engine (OpenShiina.Gpu; the
  Switch keeps its compute shaders, now `native/player/compute`), no x86 translation. Tools' Play
  from here and the line shown are the C API's (`os_set` "play_from", "lines",
  "reload_translation"; `os_report` "line"). Gone with it: ScnBoot, NativeBoot, X86Gen,
  ShaderBuild, GdiEllipseCheck, and ScnTools' dis, opcheck, routines, routine, routinecheck and
  routinebench; tests/sweep.ps1 and newgame.ps1 run `native/tools/scnboot`. adding-a-game.md is on
  the C++ core; engine-notes.md and compatibility.md keep the C# file names of their time.

## Room for a second engine

Nothing of the players is ShiinaRio's own but the engine; to put another engine next to it these
places, which take ShiinaRio for granted, are made neutral (the first two are best done with
step 4, before the players depend on the API as it is):

1. **The players' boundary**: GameThread and GameSession hold the ScnVm itself (`Schedule(Action<ScnVm>)`),
   GameView calls `ReloadTranslation`, `PlayFrom` and `LineShown` on it. An `IEngine` instead: a frame,
   input, the picture and its changed area, the sound mixed, settings, shut down; what only some
   engines have (translations, going to a scenario's line, gaiji) as optional abilities the
   players ask for and hide when missing.
2. **The C API** (`openshiina.h`): `os_create` takes a ShiinaRio game folder; it should find the
   engine (or be told it). Input as Win32 window messages (`os_message`) can stay the common
   language: most Japanese visual novel engines are Win32 games.
3. **Recognising games**: `GameLibrary.Identify` wants .WAR archives, an .exe and a scheme
   (FormatManager, SchemeDetector). Engines registered as providers that each claim a folder;
   `library.json` gets an `Engine` field (none: ShiinaRio).
4. **The shared pieces named after it**: IScnHost (files, sound, movies), IScnFonts and ScnGaiji
   (GDI's terms, Shift-JIS), ParallelRows, IScnAccelerator, the performance meter: neutral names,
   the ShiinaRio-only parts split off.
5. **Translations, tools, checks, saves, docs**: translations key lines as `PRO01_01.TXT:25` with
   names.tsv and Shift-JIS (the shared catalogue needs an engine field, each engine its line
   format); OpenShiina Tools opens and repacks WARC only (an archive interface); ScnBoot,
   sweep.ps1, newgame.ps1 and ScnTools are ShiinaRio's (a new engine needs its own run harness;
   screencompare.py serves any); saves are under `scn/<game>`; compatibility.md, engine-notes.md
   and adding-a-game.md become per engine.

A new engine is written in C++ behind the same C API (the plan's "every core component C++"), so
the Switch, the PC and phones get it at once. What it is decides the interface's details: Win32
input or not, its archives, its scripts' text encoding.

## Open choices

- ~~The Windows compiler~~: decided, MinGW UCRT64 (GCC, as the Switch's devkitA64 and Linux; g++
  on the build PC already; linked statically, one DLL). Android's NDK is clang.
- ~~OpenShiina Tools~~: decided, the tools move too, each when it is next used (above).
- The GPU mode on PCs: from the start or after the switch (the C++ core on the CPU was faster than
  the C# engine with it in the trial).

## Risks

- Text and fonts: the C# engine draws with GDI on Windows (Core/Platform/GdiFonts); the core must
  give the same pixels with the players' fonts, or the comparison of step 5 shows text differing.
- Threads: the core's pool and the players' threads (the sound thread pulling, the UI thread taking
  pictures) need clear ownership; the trial's unload hang is one case.
- Android: a native library per ABI in the APK, and its size.
- Two engines during steps 1-5: the C# one must not take new engine work, or the move never ends.
