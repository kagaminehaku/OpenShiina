# To do

What is planned and not done yet, roughly in the order it would be worth doing. When an item is
done, take it off here and describe it where it belongs (engine-notes.md, compatibility.md, the
README).

## Speed

On a PC the heaviest scene measured takes 2-3% of the machine at 60 frames a second. What is left
is mostly for slow phones, and should follow what their perf.log shows.

- [ ] **Re:Rem Plus's held kiss zoom** (`REM00_00.TXT:492`, 900 frames, C++ engine, 2026-12-14):
  enlarge32 went 1.44 -> 0.47 ms a call on a PC (engine frame 2.34 -> 1.46 ms) and 9.15 -> 5.31 ms
  on an Xperia 5 II (12.9 -> 9.4 ms a frame); what remains on a PC is mostly showing the frame in
  the player (C#).
- [ ] **blur32 on arm64** (Chuuni Hime no Teikoku's `KI_04.TXT`, 2,564 x 1,441, 2026-12-14): 69.1 ->
  53.9 ms a call on an Xperia 5 II at 4 threads (30.8 -> 19.5 at 1 thread; 6.1 ms on a PC). On
  big.LITTLE phones, ParallelRows' 4 threads run slower than 1 thread (53.9 against 19.5 ms, whole
  scene 48.6 against 20.4 s) because worker threads land on the little cores; changing ReadMaxParts
  affects every routine and is left for a pass of its own.
- [ ] **04C4 / 04C5 with AVX2** (left as it is: under 0.1 ms a run): on Sorcery Jokers' opening
  (4,000 frames, 2026-12-14) AVX2 is slower than the plain loops on a PC: 04C4 79 ms against 57
  (3,030 runs), 04C5 2,558 ms against 2,297 (2,966 runs); at 2,200 frames it was still faster
  (04C4 54 against 62). Worth a look only if a slow machine shows it in perf.log.
- [ ] **`00C9` on phones** (measured 2026-12-14 with `readbench` and simpleperf on an Xperia 5 II):
  Chuuni Hime's 49 `_L.s25` backgrounds (501 MB) take 8.6 ms/MB first pass (5.8 cached; 5.5 / 5.3 on
  a PC): 5.9 ms/MB (68%) is `tinfl_decompress` (`YPK` zlib in `third_party/miniz`), 2.7 ms/MB (32%)
  is first-read `/sdcard` FUSE I/O (0.31 cached), and decrypt is 0.005 ms/MB (0.07%). Ero-On! and
  Re:Rem Plus show the same split (decrypt <= 0.02 ms/MB): nothing left in the engine's own archive
  code.
- [ ] **The SCN interpreter** (measured 2026-12-14 with simpleperf on an Xperia 5 II, no
  `SCNBOOT_PROFILE`): decode, dispatch, operand reads/writes and named-variable lookup take 5.5-5.6%
  of samples on Chuuni Hime `KI_04.TXT` and 10.1-10.7% on Re:Rem Plus `REM00_00.TXT:1`
  (`ScnVm::m_handlers` is already a flat array); pixel routines, `memcpy` and zlib take the rest.
  Nothing worth reworking unless a scene is bound by it.

## One engine: the C++ core under every player

The plan, its steps and what each part of the C# engine still lacks in C++: [hybrid.md](hybrid.md)
(the C# engine kept on the branch `legacy-csharp-engine`).

## Translations

- [ ] **A translated line cut while it types** (Raillore, Vietnamese; 2026-12-13): the engine
  draws the whole line on a layer at once (layer 46, every letter where it belongs), and the
  scripts show it a cell at a time, each cell a full-width character's width (about 31 pixels),
  by the count of the line's characters. A translation's gaiji are one or two Latin letters of
  their own width, so the cells do not fall on them: "Như" showed as "Nh ư" while it typed ("Nh"
  is 42 pixels at x 68, the second cell ends at 99, "ư" starts at 110), and the error grows along
  the line; the whole line shows right once it has typed. The Japanese release (every character
  a cell) and the English one (single bytes, its own width table) are as they should be. Worse
  at a larger translation text size, but there at 100% too for a gaiji wider than a cell ("—!").
  Ways: find the scripts' reveal (in the typing frames: subpixel32, blank s25, 04E2, 04C4, 0276;
  no 0064 / 0065 boxes, no 0066, not Raillore's 39A40C text width) and map its cell edges to
  the letters' (keeps the text as it is); or lay a translation out a cell a code in such games
  (no cut, uneven spacing). To check whether other games (the one with "Nhắc tới hẹn hò ở công
  viên") reveal the same way.
- [ ] A translated scene on a phone (tried on Windows only).
- [ ] **Edit boxes** (`0960`, Iyashinbo The Motion's save comments): the players show none yet,
  so the text cannot be typed; a box over the picture taking the keyboard (and on phones the
  on-screen keyboard), its text read back by `07A9`.
- [ ] Name plates that are pictures found by name (Oreimo Plus's `NWINTBL.BIN`): the original
  names have to stay for the lookup, and the plates are pictures (below).
- [ ] Texts the scripts build from parts or draw another way (Oreimo Plus's menus):
  `strings.txt` replaces only a text that is a whole original.
- [ ] **The games whose story is in SCN modules, not scenario TXT** (Cleavage, Reika, Puri-Puri,
  Death☆Meta, the Hana no Kioku releases, Nagagutsu wo Haita Deco and the others of
  compatibility.md's notes "SCN modules"): their lines are Shift-JIS strings in the modules' code
  (Reika's SCA01.SCN: `"「……くん」_r"`), which the player already replaces when a whole one is in
  `strings.tsv`; the Translation tab lists the lines of scenario TXT only. It should read each
  module's strings (as `ScnTools dis` finds them: the operands of the text calls, with their
  codes such as `_r`) into the tables, a module as a "scenario", and play a module from its
  first line as Play from here does a scenario (SCNBOOT_MODULE's swap). Texts built at run time
  (names put in) still cannot be matched whole.
- [ ] **Fonts of one's own** (asked by players):
  - a translation's own font: a `.ttf` / `.otf` in its `translation` folder draws its letters (the
    gaiji, SkiaFonts.Latin, now the first of Segoe UI, Arial, ... the system has; FreeTypeFonts on
    the Switch), so a translation looks the same on every platform;
  - the player's choice in Settings, for each game and a default: the face that stands in for
    ＭＳ ゴシック / ＭＳ 明朝 (a file chosen on a PC or a phone, `OpenShiina/Fonts` on the Switch's
    card). Measured as MS Gothic as the stand-ins are, so a fixed-pitch face suits the games'
    layouts and a wider one can overlap: say so where it is chosen.
- [ ] In OpenShiina Tools: list the texts the scripts write themselves (the Shift-JIS strings
  passed to 0083 / 0084 / 00A0); a whole game translated (are 2,820 letter codes enough?);
  Enter to the next line; machine translation of the empty lines (the user's own key).

## Other ShiinaRio games

`Formats.Json` has the keys of 164 games; 167 releases play through (compatibility.md). For a new one:
`ScnTools opcheck`, then `tests/sweep.ps1`.

- [ ] **Keys for the 2 games without them** (Delicious Way, Mahou no Shippo na Dai Ni wa;
  compatibility.md, "No keys yet"), once their files are found. From Niflheim's WARC_unpack.c:
  the DecodeBin (0x2000 bytes) is read by the code near the constant 0x40000000; v2.50's Extra
  picture is unpacked at run time (follow `push 202` through GetProcAddress).
- [x] **Routines still without C#** (2026-11-30): every game of the library scanned (`ScnTools
  routines`), none left without one. Added,
  each checked against its x86 code (`routinecheck` on random cases, EDEN IV's rule wipe in play
  too): Love Revo's red line (GRAPH.SCN 05314, its scan had hung on the disassembler's
  quadratic overlap test); the rule wipe of EDEN IV 053B8 (EDEN V, FINAL, both Mahou no Shippo na); the thumbnails of
  Stellula Eques 2E006, Tsui☆Teru 2CB9A, Toriko no Chigiri 77D0F, both Majikan, Megane Choukyou
  70C7F, Baby BE 1BF35 and ID 21674; the blocks of Stellula Eques 2E373, Tsui☆Teru 2CE93, Megane
  Choukyou 70F13, Draculius 2D4C3, Toriko no Chigiri 77FA3 and You∽Gaku 73740; Foster's rows600
  (HK456, HK7, STAGE, Shi-Ka-E-Shi); Niwaka Ane's copy32; Najimi no Oba-chan's enlarge16. ScnBoot
  now tells a routine without a C# version when it is first called and ends with exit code 3;
  tests/sweep.ps1 and newgame.ps1 make it an error.
- [ ] **Known builds**: a game's build told by the SHA-256 (and size) of its .exe, for the
  scheme and keys (Re:Rem Plus's re-release has another DecodeBin date under the same .exe name),
  `03C2`'s value, and in the library whether that build was played through; and START.SCN's
  hash (or the archives' indexes) as the mark of the scripts a sweep ran (an update can leave the
  .exe as it is). An unknown hash only says so: the .exe name and SchemeDetector as now, never
  refused (patched, disc-free or translated .exes all differ).

## Platforms

- [ ] **Switch: the shared translations and new versions** (the desktop's and Android's are
  TranslationService and AppUpdater): HTTPS on the console (devkitPro's switch-curl with
  mbedtls), the tree of shared-translations/ read and the files checked by their git SHA-1 as
  SharedTranslations does, kept in `sdmc:/OpenShiina/Translations`, the question before a game's
  first start on the console's own screens, and a new `OpenShiina.nro` downloaded in place of the
  one the Loader title starts.

- [ ] **Switch: devhost runs and times a routine by itself**: the player started from the
  OpenShiina Loader title (it runs sdmc:/switch/openshiina/OpenShiina.nro, so no NSP to install
  again) with arguments over nxlink: a bench mode that loads the files a routine needs from one
  game and times it, without anyone opening a game on the console.
- [ ] **Switch: `00C9`'s reads on the scripts' thread**: Re:Rem Plus's corridor loads its pictures
  at once (615 ms for 8 files; the slow log names each read over 50 ms as "read: <file>"). Read
  them ahead as `00CE` does.
- [ ] **Switch: a movie's start** (1.4 s for Sorcery Jokers' opening: the whole file read, then
  the ASF parsed): read its header only, the rest as it plays.
- [ ] **Switch: Sorcery Jokers' first scenes** (4-12 frames a second: effects of 1920 x 1080
  stacked); scale32's first column with its last pixel on the GPU (db3caab) still to be checked
  on the console with gpu-check. Measured 2026-11-23 (sjslow, frames 1500-2160, handheld clocks:
  CPU 1020, GPU 307, memory 1331 MHz): 54.7 ms a frame; scale32's SSE2 build 13.3 ms a call (its
  shader 10.2: the whole screen from about 2,500 x 1,400, 660 calls the same bytes as the CPU's),
  subpixel32 8.2 (shader 5.5), the CPU's cache flushed before a run 1.6-2.0, a run queued 0.26
  and woken 0.04; 04C4 13.8 ms a frame, 00D2 7.0, 04E2 + 04C5 7.2, the picture copied 1.7, the
  GPU's drawing 0.6. Tried on scale32sse_csh, both slower or no faster, not kept: the work
  group's source pixels read once into shared memory as floats (29-39 ms a call), the bytes made
  floats without I2F (11.3). What is slow in the shader is still to find (a bench of the routine
  alone, below, would make each try seconds instead of two minutes).
- [ ] **Switch: scale32's one pass (ScaleRowDirect, 2026-11-30) checked on the console**: built,
  not run there yet; the pictures of a devrun (sjslow calls the MMX scale32 165 times) against
  ScnBoot's of the same script.
- [ ] **Switch: ID's opening (palette8 2x) in place and on several cores**: the C++ version
  writes each row into a buffer and copies it twice; written straight into the picture and its
  300 rows shared out with ParallelRows (one frame of the opening a call).

- [ ] **macOS releases, Apple's ARM Macs and Intel ones** (`osx-arm64`, `osx-x64`). In place:
  Avalonia, SkiaSharp and SDL3 ship both; the C++ engine (`libopenshiina_engine.dylib`), `mmap`
  flags/16 KB pages and `MAP_FIXED` release; names compared without case; Hiragino / Osaka among
  the Japanese stand-ins; PointerWarp through CoreGraphics; NEON on ARM / AVX2 when present;
  `~/Library/Application Support/OpenShiina` for saves; `AppUpdater` in-place `.app` bundle swap
  with `-macos-arm64`/`-macos-x64` packages; `.icns` icons (`LogoGen`), `tools/package-macos.sh`
  with ad-hoc `codesign`, `release.yml`'s `macos` job, and MoltenVK (`VK_KHR_portability_enumeration`
  / `VK_KHR_portability_subset`, `libMoltenVK.dylib` bundled).
  Still to try / check:
  - Without Apple's notarization (a paid developer account) Gatekeeper stops the first download:
    the release text says how to open it (System Settings > Privacy & Security > Open Anyway, or
    `xattr -dr com.apple.quarantine`; right-click > Open no longer does it from macOS 15).
  - The pace without `timeBeginPeriod`'s 1 ms clock, Retina (2x) with FSR and a resized window
    (the clicks of Nukitashi 2's 0456), Cmd keys, full screen, MoltenVK compute kernels on Metal,
    and ScnBoot sweeps on CI's ARM runner against the PC's pictures.
- [ ] iOS player on `OpenShiina.App`.
- [ ] The games on Linux and macOS (compatibility.md, Platforms), and the flat memory's `mmap`
  path there.
