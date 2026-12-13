# To do

What is planned and not done yet, roughly in the order it would be worth doing. When an item is
done, take it off here and describe it where it belongs (engine-notes.md, compatibility.md, the
README).

## Speed

On a PC the heaviest scene measured takes 2-3% of the machine at 60 frames a second. What is left
is mostly for slow phones, and should follow what their perf.log shows.

- [ ] **Re:Rem Plus's held kiss zoom** is still two to three times the original (3.1-3.3% of the
  machine against 1.0%; engine-notes.md section 7): half the frame (2.4 ms), half showing it.
- [ ] **blur32 on arm64**: 87-93 ms a call on a phone against 5.5 on a PC, whatever the JIT does.
  Time its pieces there.
- [ ] **`00C9` on phones**: the first read of a large picture takes 7 ms a MB (2.4 on a PC);
  see whether decrypting or unpacking takes it.
- [ ] **The compositor: compose only what changed.** In a scene of text 04C4 redraws the whole
  list every frame where often only the message window changes. Tried (2026-10-17), right but no
  faster, so not kept: every write marked the 4 KB pages it wrote; for each surface 04C4 kept the
  rows before and after its last composition and the entries drawn, and drew again only the
  rows of entries that changed (their 32 bytes, or a write into their picture's heap block) and
  of the surface that changed (whole rows: a run cut at the sides can take another MMX path).
  Checked against whole compositions on all 28 releases. But the surfaces drawn into are
  written over before nearly every 04C4 (Bitch Nee-chan copies surface 3 into surface 0 with
  04E2, then composes over it): comparing their rows and copying the kept ones back cost as much
  as drawing them (04C4 in the first scenario swept: Re: Rem Plus 640-700 -> 840-870 ms, Sorcery
  Jokers 9.6-10.0 -> 14.1-14.8 s, Libra 4.2-4.3 -> 5.6-5.8 s; Oreimo Plus 180-226 -> 166-204);
  keeping rows only of surfaces nothing wrote since made it as fast as before, with 0-8% of the
  rows kept. What would pay: putting off a copy such as 04E2's for the rows the next composition
  draws over anyway, which needs to know when anything reads the surface. Bitch Nee-chan's
  prologue changes most of its rows anyway (a layer of its background is drawn every frame).
- [ ] **Load in the background**: the system pictures and sounds START loads at the start (no
  scenario names them), and pictures' decoding, still on the interpreter's thread.
- [ ] **`00A1`**: every shown character is drawn again at each call.
- [ ] **The SCN interpreter**: profile the dispatch (SCNBOOT_PROFILE) on a busy scene.
- [ ] **The x86 translation**, only if a game runs a routine no signature matches: flags
  computed only where a later instruction reads them.
- [ ] **Older phones (the S7)**: Re:Rem Plus's zoom, a scene change and a movie with perf.log on;
  ParallelRows' piece size and MaxParts were measured on a PC only. FSR and Anime4K there too.
- [ ] **Routines still in plain loops** (the survey of 2026-11-30: 165 games, each one's longest
  scenario swept 2,400 frames on one core): in C#, blank s25 (8.3 s, 11,909 calls, Raillore 3.8
  s), scale16 (2.3 s, 16.6 ms a call, Ero-On! only: threads, no vectors), the rule wipe (1.4 s,
  7.7 ms a call, 45 games) and sepia (0.3 s); the rest under 0.25 s each. In C++ (the Switch's
  core) the vectors of the C# versions are not there: blend32, shift32, rulealpha, mask byte 0,
  enlarge32, subpixel32, blur32 and scale32 are plain loops (NEON only in Paint, Sprites and the
  SSE2 build of scale32), and no x86 SIMD at all. The Switch sends every large MMX scale32 to the
  GPU, measured 4 times slower there than its CPU (gpu-check: 40.45 against 9.20 ms a 100,000
  pixels): keep it on the CPU, or give the C++ core C#'s timed choice (ChooseGpu).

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
