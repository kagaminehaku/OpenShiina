# Changelog

What changed in each release of OpenShiina, the newest first. The downloads are on the
[Releases](https://github.com/kagaminehaku/OpenShiina/releases) page; the state of every game is in
[docs/compatibility.md](docs/compatibility.md).

## 0.9.3 (2026-12-31)

- **Cleavage's later releases play through** (164 games, 169 releases)
  ([#9](https://github.com/kagaminehaku/OpenShiina/issues/9)): the budget release of 2007 and the
  traditional Chinese one (engine v2.37) have the same `CLEAVAGE.EXE` as the game of 2005 and other
  keys, and stopped with "start.scn (START.SCN): Invalid zlib data". When the keys a game's `.exe`
  name tells do not decode its archives, the player now takes the known keys that do; its name and
  saves stay the game's.
- **Chinese text of games without scenario files**: a game whose text is in its SCN modules, as
  Cleavage's, now has its code page (Big5 or GBK) told from the modules' strings; it showed boxes.
- **macOS: no GPU mode switch**: Settings > Graphics showed one that did nothing, as the engine has no
  GPU mode on Macs.
- **macOS: the menu bar has the program's name**: it said "Avalonia Application", with an "About
  Avalonia" (OpenShiina Tools too).
- **macOS: the settings' headings keep their marks**: in Vietnamese, "NGÔN NGỮ" showed as "NGON NGƯ".
- **macOS: a game's picture fills the window every time**: now and then a game started with its picture
  twice as large and cut off at the right and bottom, the library after it too (Avalonia 12.2.2; 12.1.3
  could keep drawing at the window's former size).
- **Quick clicks and key presses are no longer missed**: one let go within a frame (1/60 s), as a
  trackpad's tap can be, did nothing on the games' buttons.
- **Linux: updating after a game was played no longer crashes**: the update wrote over the engine
  library the running program still had loaded, and it ended with a segmentation fault as it quit.
- **Windows: updating after a game was played works**: the update could not replace the engine library
  the running program still had loaded, and left the new program beside the old engine, saying it was up
  to date. When a file cannot be replaced, the old ones are now all put back; and an update to this
  version that 0.9.2.1 left half done is finished when it first starts.
- **Linux packages**: `install.sh` gives the menu entries their icons, and the `.deb` names the C++
  runtime it needs (`libstdc++6`, `libgcc-s1`).

## 0.9.2.1 (2026-12-17)

- **Linux: games play again**: 0.9.2's engine library was built on a system with glibc 2.43 and
  would not load on Linux Mint 22, Ubuntu 24.04, Debian 12 or older ("The C++ engine's library is
  not there for this platform", and no C# engine to fall back on). It is built on glibc 2.35 now,
  and the release build checks it.
- **Updating starts the new version**: on Windows and Linux an update could stop with "Could not
  load file or assembly ..." after the new files were already in place (the running program read
  a part of itself from the file the update had just replaced). Updating from 0.9.2 or older can
  still show it once: open OpenShiina again and it is the new version.
- **Android: OpenShiina is a game for the phone**: the system's Game Mode and Game Dashboard and the
  makers' game launchers and boosters see it as one, without adding it by hand.
- **Phones with big and little cores draw on one thread**: the pixel routines no longer share their
  rows between threads there, as the other threads woke on slow, clocked-down cores and held each
  call up. On an Xperia 5 II, Chuuni Hime no Teikoku's `KI_04.TXT` takes 20.3 s instead of 49.7 s
  and Re:Rem Plus's held kiss zoom 4.4 s instead of 12.4 s (`OPENSHIINA_THREADS` still sets it).
- **Faster enlarge32 zooms**: Re:Rem Plus's held kiss zoom (`REM00_00.TXT:492`, 792 calls) runs
  1.44 -> 0.47 ms a call on a PC (SSE2 1.69 -> 0.55, 1 thread 3.85 -> 0.84; engine frame 2.34 ->
  1.46 ms) and 9.15 -> 5.31 ms on an Xperia 5 II.
- **Faster blur32 on arm64**: Chuuni Hime no Teikoku (`KI_04.TXT`, 2,564 x 1,441) runs 69.1 -> 53.9
  ms a call on an Xperia 5 II at 4 threads (30.8 -> 19.5 at 1 thread).
- **Faster pixel effects on PCs and phones**: blur32 (Chuuni Hime no Teikoku: 18.2 -> 6.3 ms a call
  on a PC, 72.2 -> 68.5 on an Xperia 5 II), rule wipe (Yoyogi Hitozuma Senmon Gakuin: 3.81 -> 0.13
  ms on a PC, 5.31 -> 1.00 on a phone), scale16 (Ero-On!: 5.41 -> 4.28 ms on a PC, 8.12 -> 6.87 on
  a phone), sepia (Chuuni Hime no Teikoku: 1.69 -> 0.60 ms on a PC, 2.62 -> 1.50 on a phone), and
  enlarge16 (Tenki Ane: 2.99 -> 0.53 ms on a PC, 4.54 -> 0.90 on a phone).
- **Calendar Girl's logo at start**: the FOSTER logo showed as coloured noise. Engine 2.02 codes its
  MI4 pictures the first of MI4's two ways, which the second reads to the end without a fault, into
  noise; the engines before 2.10 now read the first way first (every MI4 of the later engines' games
  is the second's, as before).

## 0.9.2 (2026-12-13)

- **A translation's text size** ([#7](https://github.com/kagaminehaku/OpenShiina/issues/7)):
  100 to 140%, changed while a game plays and kept for that game: Aa on the side bar on phones
  and tablets, Alt + / Alt − (Alt 0: the default) on a keyboard; the default for every game in
  Settings > Game. Only a translation's letters grow (the lines are broken by their width as
  before); the game's own Japanese text stays as it is.
- **Chinese translations in Big5 or GBK**: a game whose scenarios a Chinese translation rewrote
  (played on a Chinese Windows) showed boxes and stray kanji in place of its text, as CC Hospital's
  traditional Chinese release did. The engine tells the code page from the scenarios and steps and
  draws the text in it, with a Chinese face (MingLiU, SimSun, Noto Sans CJK TC / SC...); the
  window's title stays the game's name.
- **OpenShiina Tools plays the games again**: since the C# engine went, its translation tab plays
  them on the C++ engine, but its downloads lacked the engine's library (openshiina_engine.dll,
  .so, .dylib) beside the program.
- **GPU mode on the C++ engine (Windows x64, Linux)**: Settings > Graphics > GPU mode (Vulkan), off
  by default. The zooms a PC's graphics card does faster than its processor run on it: for now
  scale32's SSE2 build (Sorcery Jokers' zoom 3.1 -> 2.3 s on a Ryzen 5 6600H laptop's Radeon 660M);
  an integrated GPU is taken first, as it reads the game's memory where it is. Every
  kernel gives the processor's bytes (checked on a Radeon 660M and an RTX 3050). engine.log says
  which GPU was taken, or why none. Not on phones and Macs yet.
- **Translated lines no longer cut off or broken a word a line**: games that lay a message out by
  counting its characters (centring it by that width, as The Pillagers of Raillore does) placed a
  translated one, counted wider, left of the window: its first letters were cut off, every word
  went to a line of its own, or the line did not show at all (Oreimo Plus too). A translated
  message is now kept inside the window.
- **Settings the C++ engine takes**: the file cache, pausing in the background, the game
  controller and perf.log (each second's frame rate and the routines and opcodes that took the
  most time) work again on the C++ engine.
- **One engine: C++**: the players and OpenShiina Tools run every game on the C++ engine; the
  C# engine, its Engine setting and its fallback are gone (kept on the branch
  `legacy-csharp-engine`), and with it its GPU mode (Settings > Drawing), the x86 translation
  and draw-trace.log. OpenShiina Tools' "Play from here" and the line shown now run on the C++
  engine. ScnBoot and the tools that ran the C# engine are gone too; tests/sweep.ps1 and
  newgame.ps1 run the C++ core's scnboot.
- **Faster scaling of unchanged pictures**: the C++ engine gives again the last result of
  scale32 (MMX and SSE2 builds) when a game scales the same unchanged picture with the same
  arguments (Sis△Camp scales its 1920 x 1080 background every frame: about half the time; Can
  Fes! 2.4 s -> 0.9 s over a scenario, Oreimo 188 -> about 90 ms), and the index
  of WARC 1.2-1.6 archives unpacks 1.6 to 2.5 times as fast. Both ideas come from the
  [retrom-project/OpenShiina](https://github.com/retrom-project/OpenShiina) fork.

## 0.9.1.2 (2026-12-05)

- **macOS support (`macos-arm64`, `macos-x64`)**: `.app` bundles (ad-hoc signed, `.icns` icon)
  for Apple Silicon and Intel Macs on the C++ engine (`libopenshiina_engine.dylib`) with bundled
  MoltenVK portability extensions, player data in `~/Library/Application Support/OpenShiina`, and
  in-place `.app` updates in the built-in updater.
- **Terminal installers and Linux `.deb` packages**: `install.sh` (macOS / Linux) and
  `install.ps1` (Windows PowerShell) with optional OpenShiina Tools (`--tools` / `-Tools`),
  pinned versions and uninstall; `.deb` packages for OpenShiina and OpenShiina Tools in Linux
  releases (`/opt`, `/usr/bin`, desktop entry, icon, Japanese font recommendations).
- **Android display cutouts (#6)**: the app now draws edge-to-edge behind punch-hole cameras and
  notches in both the library and gameplay (`AutoSafeAreaPadding` off,
  `DisplayEdgeToEdgePreference` on, transparent system bars, `LayoutInDisplayCutoutMode` on
  Android 9+), eliminating the blank white/black strip in landscape while keeping the rail, page
  content, frame rate overlay and touch bar clear of cutouts in either landscape orientation.

## 0.9.1.1 (2026-12-03) — hotfix

A hotfix of 0.9.1: one fix, nothing else changed.

- **Text that vanished once it was shown** (engines 2.45 and older, C# and C++ alike): a sprite
  frame a game's scripts ask for and its picture lacks now gives an empty rectangle, not the last
  one found. *Classmate no Okaa-san*'s narration (most of it two lines) no longer disappears as it
  ends, nor a speaker's name; *Yoyogi Hitozuma Senmon Gakuin* keeps its speakers' names.

## 0.9.1 (2026-12-03)

- **Shared translations hold no lines of the games**: they moved from `translations/` to
  `shared-translations/`, and `text.tsv`'s `original` column there is each line's fingerprint
  (`sha256:` and 16 hex digits) instead of the line. The players (C# and C++ engines) and
  OpenShiina Tools check a line against the game by either; exporting from the game in the
  Translation tab puts the lines back. `ScnTools fingerprint` turns a table's lines into
  fingerprints. Players up to 0.9.0 keep the translations they downloaded, without updates:
  update to 0.9.1 for new shared translations and their updates.
- **New shared translations**, each of the whole game: *Raillore no Ryakudatsusha* (Japanese DL
  release) in English; *Aneiro*, *Bloody Rondo*, *Gensou no Idea*, *Shinigami no Testament*,
  *Sorcery Jokers* and *The Pillagers of Raillore* (the English release) in Vietnamese (machine
  translated, then edited). *Raillore no Ryakudatsusha*'s Vietnamese is edited now too.
- **Linux builds get the C++ engine**: `libopenshiina_engine.so` was missing from the
  `linux-x64` packages and `windows-arm64` ones took the x64 DLL, so those players ran the C#
  engine; the library is now chosen by the package's platform.
- **Linux, Android**: *Aneiro* no longer stops at its start on the C++ engine (a folder was read
  as a file); *Signalist Stars!!* no longer waits forever for a fixed-pitch Japanese font.
- **C++ engine**: *Chou Saiminjutsu Gakuen*'s web trial opens with its own scheme (it took
  *Saimin Seikatsu*'s).
- **Library**: a game whose drive is mounted after the player started shows again when the
  window comes back.
- **Switch**: the homebrew menu shows the release's version (it said 0.1.0).

## 0.9.0 (2026-12-03)

- **The players run games on the C++ engine** (Windows x64/ARM64, Linux x64, Android): the same
  core as the Switch player, behind a C API (`openshiina_engine`), with text drawn by the player's
  own SkiaFonts so desktop and phones match the C# engine. **Settings > Engine** chooses between
  the C++ engine (default) and the C# engine, and the player falls back to C# when the library is
  missing or refuses a game (OpenShiina Tools stays on C#).
- **Windows on ARM downloads (`windows-arm64.zip`)**: native ARM64 builds of both the player and
  OpenShiina Tools; the updater chooses the ARM64 package on Windows on ARM, also when updating
  from the x64 build running emulated.
- **C++ core pixel routines faster** (SSE2 / AVX2 on x86, NEON on ARM; swept across the library
  with `OPENSHIINA_VERIFY_VECTORS=1` and 0 differences):
  - `scale32` (MMX builds): *Can Fes!* 21.5 s -> 4.1 s.
  - `scale32` (SSE2 builds): *Sorcery Jokers* 3.39 s -> 2.94 s.
  - `subpixel32`: *Sorcery Jokers* 1.46 s -> 0.47 s.
  - `blur32`: *Raillore* 290 ms -> 190 ms.
  - `04C4` sprites on x86 (SSSE3 / AVX2): *Raillore* split screen 8.2 s -> 5.0 s; `0562` over: -29%.
- **Raillore no Ryakudatsusha (JP)**: `CHAP3_ACT4_EPI3` plays through out of the box (the player
  gives the later build's 550 MB picture arena when `RIO.INI` does not set
  `Opt_RealMemorySize_Free`).
- **C++ core**: blank S25 surfaces up to 1 GB (*Sorcery Jokers* `A019`), `SchemeDetector`,
  `Play from here` / line reporting, and `scnboot` sweeps.
- **Shared translations**: all 11 GRAND†CROSS games in both Vietnamese and English (*Re: Rem Plus*,
  *Oreimo Plus*, *Kuroneko Plus*, *Nyaru Plus*, *Sena Plus*, *Azu Plus*, *Homu Plus*, *Maki Fes!*,
  *Yuru Plus*, *Rikka Plus*, *Ero-On!*), *Classmate no Okaa-san* and *Toriko no Chigiri* in both
  Vietnamese and English, and 11 more games in English (*Boku Igai no Otoko o Shiranai Kanojo*,
  *Chikan Circle 2*, *Danchi Wife*, *Helter Skelter*, *Najimi no Oba-chan*, *Niizuma to
  Yuukaihan*, *ONE☆BOKU Faraway so close!*, *Otome Juurin Yuugi*, *Ran→Sem*, *Tanetsuke Mura*,
  *Tojita Sekai no Tori Colony*).

## 0.8.9 (2026-12-02)

- **Raillore no Ryakudatsusha in Vietnamese, the whole game**: the shared translation now covers
  all 130 scenarios (25,450 lines) and the 225 names, machine translated, for the Japanese DL
  release (it was chapters 1 and 2).
- **Translated text on phones as on a PC**: font weights are GDI's, regular below 600 and bold
  from it (Bitch Gakuen asks for 100: Android's Roboto, a face of every weight, drew its English
  thin, the fill lost in the outline), a bold the device lacks (Android's Japanese Noto Sans CJK)
  made as GDI makes it; the Latin font of translations follows each font's weight, not the first
  one's, and a character it lacks (♥) comes from the game's Japanese face or another that draws
  it, not as a box.
- **FSR 1 (sharpened 8) is the default scaling** on the PC and phones, as on the Switch; saved
  settings keep their choice.
- **Translations shared on GitHub** (Windows, Linux, Android): the repository's `translations`
  folder holds translations players made, and the first time a game that has one is played the
  player asks how to play it: the original, the game folder's own translation, or a shared one
  (its language, who made it, how much it covers), any of them downloaded besides. The game's
  "…" > Translation… changes it later. Downloaded translations are kept in the player's folder
  and updated in the background (on phones on Wi-Fi only, by default), never while a game waits.
  The first: Raillore no Ryakudatsusha in Vietnamese, chapters 1 and 2 (machine translated).
- **New versions from GitHub**: the player says when a newer release is out, with what changed,
  and Update downloads it and puts it in place (Windows and Linux: the program replaced and started
  again; Android: the system's installer). Settings > Game turns looking online off.

- **The Windows and Linux downloads are one program each**: OpenShiina (or OpenShiinaTools) with
  the runtime inside, next to Formats.Json and the licences, not some hundreds of files; the
  native libraries' debug symbols (100 MB) are left out, the zip is 46 MB instead of 76.
- **Heavy scenes faster**: Raillore's split screen about 24 frames a second instead of 15 on a PC
  (sprites mixed 16 bits at a time, the "mask byte 0" copy, 0562 and 055B in vectors; 04C4 shares
  the target's rows out between threads once a composition); blend32, shift32 and the rule's
  alpha in vectors (Nukitashi 2's blend32 several times faster). scale32 (the MMX builds' zoom:
  Oreimo, Sorcery Jokers, Can Fes!, Entremets) adds each destination row in one pass over its
  columns, from the source rows themselves: Sorcery Jokers' whole-screen zoom 37 ms instead of 51
  on one core, about 11 instead of 18 on all. The GPU mode's choice of the faster way leaves out
  the CPU's first run too (its code not optimised by the JIT yet), and the compositor's alpha
  pixels no longer time vectors against plain code at the first picture on CoreCLR.
- ScnTools: `routines` no longer hangs on large modules (Love Revo's: the disassembler's overlap
  test was quadratic); `routinecheck` takes "b65536+32768" (a pointer into a buffer).
  `sweep.ps1 -Only` with one scenario counts it.
- **Every routine of the library's 167 games has a native version**: 26 more (Love Revo's red
  line, a cross of five pixels a step along a Bresenham line; EDEN IV, V and FINAL's and Mahou
  no Shippo's rule wipe, thumbnails, blocks and rows of about ten games, Niwaka Ane's copy32,
  Najimi no Oba-chan's enlarge16). ScnBoot, sweep.ps1 and newgame.ps1 stop and say so when a
  game runs a routine without one.

## 0.8.8 (2026-11-28)

- **Iyashinbo The Motion's English fan translation plays through** (164 games, 167 releases): it
  stopped at once with "Unknown opcode 5059". The tool that packed its archives again stores the
  entries' signatures as they are, which the game reads and the player did not
  ([engine-notes.md](docs/engine-notes.md), "Packed again").
- **Translations: speakers' names of the form "shown/voice"** (Raillore: `【隊長/幼少グレイ】`) keep
  their "/", so the game draws only the name, finds its voice, and takes the name's translation
  from names.tsv, also when its scripts put the name in `【】` themselves.
- **Translations: a sentence with “quotes”, … or — no longer loses its end.** The game's own line
  breaks are left out until the translated sentence ends, whatever punctuation is where it breaks,
  and that punctuation is drawn at its own width in Latin text, not as a full-width character.
- **Switch: the D-pad goes from button to button.** On a screen of buttons (the title, menus, the
  save pages) the D-pad or the right stick moves the pointer to the next button that way, as on a
  console, and A presses it; the left stick still moves the pointer freely. While the story is
  read the D-pad reaches the text window's buttons too (Q.Save, Auto...), and 2 seconds after it
  was last pressed, or at a touch, the pointer leaves them and A goes on with the story.

## 0.8.7 (2026-11-24)

- **Chou Saiminjutsu Gakuen's web trial plays through** (164 games, 166 releases): its opening
  movie no longer stays black. v2.49 games repaint the window where they copy into the screen,
  as v2.50's do (every v2.49 executable read does).
- **Cleavage's save and load screens take clicks again** (after a save or a load the game no
  longer stands with only the buttons' sounds answering).
- **Tsukutori's title no longer takes a whole frame's work**: 16 fps on a PC and 1.8 s a frame on
  the Switch before, a fraction of a millisecond now (engines 2.36 and later: a frame ends where a
  task reads the mouse again).
- **The picture copies only what changed**: a screen the game invalidates whole every frame
  (Re:Rem Plus's title) is compared row by row and only the bytes that moved go on to the window,
  and the pixels are converted four at a time (SSE / NEON). Re:Rem Plus's title in a 1280 x 720
  window with the CPU renderer: 8.7% of a core before, 7.5% now (the original executable: 22-45%).
- **Oshikake! Entremets' zooms run as native code**: its three picture routines (moving by
  sixteenths of a pixel, scaling down, blending two pictures) had no C# or C++ version and ran as
  translated x86 code; each now gives the same bytes as the x86 code. So do ADVLOVE's dissolve
  (`grid24`) and ID's opening movie frames (`palette8 2x`, 400 x 300 to 800 x 600).
- ScnTools: `routines` counts the routines found by their bytes (the XOR streams) as having a C#
  version, takes several games at once and leaves padding out of the shapes; `routine --like`
  lines the two routines up (one may have instructions the other lacks); `routinecheck` takes
  work buffers (`w8192`, not compared) and prints the arguments of a case that differs.

## 0.8.6.1 (2026-11-21)

- **Raillore no Ryakudatsusha (the Japanese DL release) plays through** (164 games, 165 releases):
  its 130 scenarios swept; one needs the larger picture arena of the game's later build (RIO.INI
  `Opt_RealMemorySize_Free=550`).
- **Themes White and As the system**: a plain light theme (WCAG AA contrast throughout), and one
  that follows the system's light or dark mode as it changes (Windows, Linux, Android). The Switch
  player has the setting Theme too: as the console's own theme, dark or light.

## 0.8.6 (2026-11-21)

- **8 more games play through** (134 games, 135 releases): Reizoku, CC Hospital, Mikoko, Zansho
  Omimai Moushiagemasu, Houkago no Hoken'i, Wana, Chikan Densha Otoko Gaiden and ONE☆BOKU.
- **9 more games play through** (143 games, 144 releases), their SCN modules swept one by one:
  Hana no Kioku 1-2-3, 4-5-6 and 7, Shi-Ka-E-Shi, Mahou no Shippo na Dai Ichi wa and Dai San wa,
  Death☆Meta, Hitozuma OL and Omocha no Sensei.
- **9 more games play through** (152 games, 153 releases): Hachigatsu no Nostalgia, Calendar Girl,
  Kanawanu Koi no Monogatari, STAGE, Reika, Puri-Puri, Ayakashibito, Shinseki no Oba-san and Yakata
  Jukujo.
- **4 more games play through** (156 games, 157 releases): Baby, BE, Itsuka, Dokoka de, Chain
  Trap and Vanquish.
- **Cruise☆Cruise plays through** (157 games, 158 releases): its keys (167 schemes), its
  executable's checksum and `0295`, the engine's comb sort.
- **EDEN V and EDEN ~FINAL~ play through** (159 games, 160 releases), scene by scene.
- **Gibo to Oba, Kateinai Choukyou and Sabae no Ou play through** (162 games, 163 releases).
- **Nagagutsu wo Haita Deco plays through** (163 games, 164 releases).
- Raillore no Ryakudatsusha (the Japanese DL release) opens whole (its DecodeBin date) and plays;
  its blur runs in C#. Love Revo plays.
- Release: the Switch player (.nro) is built and published, and its NSP when the repository has
  the secret SWITCH_PROD_KEYS (native/tools/nsp/build.sh).
- A file the scripts write by its bare name goes into the save folder (EFCLIB's EFCDBG.TXT log of
  Nagagutsu wo Haita Deco and Sabae no Ou was a script error).
- `0848`-`084A`: a slot run on one window message (Love Revo's minigames).
- The old engines' `06E8` (a stream's state) read again in a frame waits for the next one:
  Calendar Girl's staff roll no longer stands in a loop that never yields.
- The old games of SCN modules go on past their first choices (the engines before 2.33 read no
  keys in their text step), Calendar Girl shows its text (2.02's `02DA` takes the list's
  address), the Hana no Kioku games no longer stand in a wait on the performance counter, and a
  text drawn at once (`0084`) no longer waits out an earlier `_w` (Puri-Puri, Hitozuma OL);
  Nagagutsu wo Haita Deco's picture routines have C# versions.
- Puri-Puri, Omocha no Sensei, Reika (its scheme fixed: all its files open now) and Nagagutsu wo
  Haita Deco start; engine 2.35 (ONE☆BOKU) has its own opcode table.
- The old engines' clock read at two places in a row gives the same time, as the engine's does; a
  game's executable is found among GameMap's .exe names only; an engine .INI may name the engine
  "Rio Shiina" (CC Hospital).

## 0.8.5 (2026-11-20)

- **EDEN IV plays through** (100 games, 101 releases): each of its 125 scenes was started from
  its scene list and plays on with no error; the last ends the game.
- **25 more games play through** (125 games, 126 releases): Manin Chijo Densha 2, Otome Chibaku
  Yuugi, Douryou no Oku-san, Niizuma to Yuukaihan, Jukubo Gui, Onedari Onapet, Yume Miru Egoist,
  Tsukutori, Classmate no Okaa-san, Wana II, both Stellula Eques games, Tsui☆Teru, Otome Juurin
  Yuugi, Chikan Circle, Tentacle Busters, the Nukitashi trial, Kichiku Nakadashi Suieibu,
  Dokodemo Sukishite, Metro Chikansen, Sis☆Pon, the three Gakuen Pets and Megane Choukyou; Wana,
  Houkago no Hoken'i and Gibo to Oba play.
- **Idol Koukai Chijoku Sex plays through** (126 games, 127 releases); Mikoko, Zansho Omimai
  Moushiagemasu and Itsuka, Dokoka de play.
- The keys of 15 more games (166 schemes): EDEN ~FINAL~ (2004, a ShiinaRio game VNDB names no
  engine for), Hachigatsu no Nostalgia, Kanawanu Koi no Monogatari, Baby, BE, Itsuka, Dokoka de,
  Mahou no Shippo na Dai Ichi wa and Dai San wa, EDEN V, Puri-Puri, Sis☆Pon, the three Gakuen
  Pets, Stellula Eques ~Shokuzai~ and Megane Choukyou; and the executables of 17 more games
  already keyed; Calendar Girl (2000) opens without keys.
- The oldest engines get their own opcode tables, read from their executables (2.02, 2.10 / 2.11,
  2.15, 2.16, 2.18, 2.19, 2.30 and a later 2.20 build), and their own opcodes: the MI4 logos of
  the engines before 2.40 (on Switch too), the flag files, the slots the mouse buttons start, a
  crossfade on a rectangle, the popup menus (kept, not shown) and more
  ([docs/engine-notes.md](docs/engine-notes.md)). Shi-Ka-E-Shi (2.15), Chain Trap, EDEN ~FINAL~,
  EDEN V, STAGE, Hachigatsu no Nostalgia, Baby, BE, Kanawanu Koi no Monogatari, the Hana no
  Kioku games, Mahou no Shippo na and Calendar Girl start.
- OpenShiina Tools packs pictures back: an .S25 can be given to Repack as PNG files of its
  frames, named as extraction names them, and the frames whose pixels changed are written
  into a new S25, compressed as the games' own (runs, one-colour runs, the "incremental" rows
  and the rows they share; about the size of the original), so menus, buttons and titles can
  be edited.

## 0.8.4 (2026-11-19)

- **12 more games play through** (99 games, 100 releases): Mimi o Sumaseba, Saint ~Aa Shu yo,
  Toriko no Chigiri, Chikan Circle 3, Niwaka Ane, Kiki Mimi, Danchi Wife, Najimi no Oba-chan,
  You~Gaku, Vestige, and both Majime to Sasayakareru games (Majikan 01 and 02, the second a new
  scheme); **EDEN IV** (2003, engine 2.20, the oldest yet) plays. What each needed is in
  [docs/compatibility.md](docs/compatibility.md), Notes.
- A script error no longer stops a game unless the game asked the engine to report them, as the
  engine does (Danchi Wife loads a background its files lack and goes on).
- `ScnTools datefind` also checks the rows of S25 pictures, which tells more games' DecodeBin
  date.
- The games are told apart by the longest name that matches their archives' (Chou Saiminjutsu
  Gakuen's trial was taken for Saimin Seikatsu), and on Linux the library's icons follow the
  case of the files' names (contributed by Furry-Monster).
- Switch: the game list shows where each game is (an SD card or the console) at the end of its
  row, and the chosen game's whole name, place and play time under the logo; devhost no longer
  crashes the program it starts (its MTP thread is ended first).

## 0.8.3 (2026-11-12)

- **21 more games play through** (87 games, 88 releases): Engage Links, Helter Skelter, Chikan
  Circle 2, Chikan Densha Otoko 2, Oshikake! Entremets, Intruder, Zettai Zetsumei Shoujo, Tsuyoimo
  x Yowaimo, Signalist Stars!!, Shuukatsu Katei Kyoushi, Kinpatsu Tarou Monogatari, Draculius,
  Mahou Shoujo no Taisetsu na Koto, Shokuinshitsu, Onegan!, Son of a ☆ Bitch, Sensei! Shite
  Ageru, Tenki Ane, Ryoumaden, Chou Saiminjutsu Gakuen and Saimin Paradise!; Yakata Jukujo and
  Chikan Densha Otoko Gaiden play. Engines 2.38, 2.40 and 2.43 run now. What each needed (the
  checksums of their start, four opcodes for every engine, the .exe names of six, their
  routines' builds) is in [docs/compatibility.md](docs/compatibility.md), Notes.
- Nukitashi 2's window size setting: after another size the clicks land where they should (the
  game sizes its window with `0A00` and reads the mouse in that window's pixels).
- A font the scripts add is found by any of its family names; the "_P" kinsoku lists are read
  as the engine reads them (apart by "//", a "/" alone one of their characters).
- StretchBlt (`051E`) copies its pixels by rows, not a byte at a time.
- The Switch player:
  - The GPU mode is on (`OpenShiina/gpu` holding "0" turns it off): the heavy pixel routines
    (scale32's MMX and SSE2 builds, scale16, enlarge32, subpixel32 and the rest) run as compute
    shaders on the scripts' memory in place, the same bytes as the CPU's (checked on the console
    with `OpenShiina/gpu-check`).
  - Faster on the CPU: the compositor's alpha pixels, `0562`'s rows and VC-1's motion
    compensation and 8 x 8 transform in NEON, the text drawn on layers in place, `00A1`'s glyphs
    drawn together, BitBlt by rows, scale32's SSE2 build 20 times faster.
  - Movies: only the frame shown is made into a picture, on the scripts' thread; a movie behind
    its clock catches up three frames a call, so Sorcery Jokers' opening no longer stands still
    at its end.
  - Re:Rem Plus's quick saves renamed by the file system (eleven at once took a quarter of a
    second); the slow log names the pictures that took long to read.
  - Settings: "Show the frame rate" and "File cache"; the screens in English or Vietnamese; the
    game's own message boxes; the play time and the game played last first in the list; R moves
    a game between the SD card and the console's storage.
  - A touch that lifts no longer leaves a button lit as if the mouse were over it; a game the
    player did not know (Draculius) is recognised again by a newer player, without asking which
    game it is.
  - devhost (the tool that puts builds and games on the console over Wi-Fi) sends files at the
    speed of the Wi-Fi and reads the SD card's folders.

## 0.8.2.1 (2026-11-10)

A hotfix of 0.8.2 for the Switch player (`OpenShiina-0.8.2.1-switch.nsp` / `.nro`); the Windows,
Linux and Android players are 0.8.2's.

- Sorcery Jokers plays: the player read its 1.8 GB archives whole to learn their sizes and ran out of
  memory at the first frame.
- The installed title (.nsp) starts its games: it now gets the process handle the scripts' memory
  needs by itself, as the homebrew loader does.
- The list of games shows each game's own name and its icon, remembers the folders it has
  recognised (Y looks at them all again), and lists the games copied to the console's own storage
  (`OpenShiina/Games` in DBI's "Nand USER") too.
- Settings (X in the list): "Scaling" (Sharp, Whole numbers, Smooth, Nearest, and now FSR 1) and
  "FSR sharpness", kept in `OpenShiina/settings.json` as the PC player keeps them.
- + while a game plays opens a menu over it, the game standing still: back to the game, the
  scaling, leave the game.
- As the PC player: sounds of other rates resampled the same way (WDL), the pictures and sounds of
  a scenario read ahead on other threads and the engine's background loader working in the
  background, Shift-JIS text decoded the same way.
- An experimental GPU mode for the heaviest pixel routines (the PC player's compute shaders), off
  unless `OpenShiina/gpu` on the SD card holds "1": not tried on a console yet.

## 0.8.2 (2026-11-08)

- **OpenShiina on the Nintendo Switch**, as homebrew: `OpenShiina-0.8.2-switch.nsp` (installed once,
  OpenShiina on the HOME menu) or `OpenShiina-0.8.2-switch.nro` (from the Homebrew Menu), the same engine
  written again in C++ (`native/`), with its own game list drawn with deko3d. Azu Plus and Bitch
  Gakuen ga Seijun na Hazu ga Nai!!? were played on a Switch Lite (sound, voices, movies); the other
  games run the same way on PC but were not tried on the console yet. How to install it and play:
  [docs/switch.md](docs/switch.md).
- Native versions of the x86 routines that the players still translated, checked against the x86
  code: Vanquish's rule wipe, Chiccha na Hanayome's square count, and the block copies, thumbnails
  and enlarge / move / scale builds of Gensou no Idea, Ren'ai Saimin, Saimin Seikatsu, Kateinai
  Choukyou, Tanetsuke Mura, Gakushoku no Oba-san The Motion, Pure Love!, Chuuchuu Nurse, Chuuni
  Hime no Teikoku and Hin wa Bokura no Fuku no Kami.

## 0.8.1 (2026-11-06)

- The games of the engines before v2.44 save again (Ayakashibito, Ao no Juuai, Vanquish,
  Cleavage, Kateinai Choukyou, Tekoire Princess!, Yoyogi Hitozuma Senmon Gakuin): their engines
  have no `AA82`, the switch the later ones set before they let their scripts write files, and
  the player wrote nothing for them: a save slot stayed empty. They write always now, as their
  engines do.

## 0.8.0 (2026-11-05)

- A game whose executable is large address aware (Nukitashi 2, Libra of the Vampire Princess,
  The Pillagers of Raillore, Sis△Camp) may use the scripts' memory above 2 GB, as on 64-bit
  Windows: Nukitashi 2's 02_C23 no longer runs out of it. The other games keep it below 2 GB.
  **Nukige Mitai na Shima ni Sunderu... 2** (2019) and **Miko Dashi** (巫女だし, of the Nakadashi
  Trilogy, 2009) play through.
- Android: the saves and settings are in `OpenShiina` on the device's storage (once all files access
  is allowed), where any file manager and a computer over USB see them and uninstalling the app
  leaves them; those of the app's own folder are copied there once. "Open the save folder" shows
  the folder in Files (it did nothing on Android); Android's backup keeps working.
- OpenShiina Tools' "Play from here" lets Ctrl go after 10 seconds when no text shows (a
  scenario that is a menu's title, as Miko Dashi's character choices): the menu takes a choice.
- The sweep's `auto` clicks (SCNBOOT_SWEEP_CLICKS=auto): when nothing new comes, the clicks go to
  the buttons the scripts tell apart (04C7) and to the places they compare the mouse with; and
  `tests/sweep.ps1 -Only / -Again` runs again only the scenarios named, or those an earlier sweep
  left stuck.
- The scale-down routine of the v2.47 zooms (Miko Dashi, Pure Love!, Imouto Smile...) takes
  the source rows and columns it reads exactly: a picture halved into the one right after it in
  memory no longer runs as x86 code.
- Android: the status bar stays hidden while OpenShiina is open, in the library too (it was
  hidden only while a game played).
- **The library has a search and an order**: the games whose name, .exe or folder has the text
  typed (full-width letters match too; Ctrl+F, Esc clears, Enter plays the game chosen), and a
  button between the one played last first and A–Z, kept in the settings.
- A game whose start compares its executable with a copy of it in its archives (Can Fes!, Saimin
  Seikatsu, Bloody Rondo, Miko Dashi) is given that copy as the executable: an .exe patched by
  another program (as for playing without the disc), or none, no longer stops it.
- The scaling-down case of the zoom of Miko Dashi, Pure Love!, Iyashinbo The Motion and
  Gakushoku no Oba-san The Motion (the v2.47 builds that keep two tables of weights) runs as C#
  code instead of x86 code.
- **Engine versions 2.33 and 2.37 run**: their opcode tables were read from their executables
  (YODUMA.EXE's code decrypted as its own start-up stub does it), with their handlers where they
  differ from the later engines' (the old movie and music-fade opcodes, gosub by index, the
  missing frames 2.37 takes without an error, the clock read in a loop).
  **Yoyogi Hitozuma Senmon Gakuin** (代々木人妻専門学院, 2006), **Cleavage** (2005) and
  **Tekoire Princess!** (てこいれぷりんせす！, 2004) play through.
- **New: Love & Piss** (Love＆Piss ～少女のガマンが世界を救う～, 2013) plays through: its keys were
  taken from its executable (decrypted as its start-up stub does it), with its DecodeBin date.
- 66 games (67 releases) now play through (the Japanese Sorcery Jokers too: its last scenario
  ends at its map of routes), **Imouto Smile** (妹スマイル, 2009), **S.D.I.-Sadistic
  Daughter Incident-** (2013) and **Sadistic Little** (サディスティックりとる, 2009) among them, their
  keys taken from their executables, and **Yokorenbo** (横恋母, 2008) and **Hana to Otome ni
  Shukufuku o** (花と乙女に祝福を, 2009): ruby text (`{...}`) is drawn now.
- Engine version 2.44 has its own opcode table (read from Yokorenbo's executable) and 2.46 runs
  with 2.47's; 2.31 has its own too (read from Kateinai Choukyou's executable). **Vanquish**
  (2004, v2.33) and **Kateinai Choukyou** (家庭内調教, 2004, v2.31) play: the opcodes their
  scripts have, Vanquish's screen crossfade and its movies, Kateinai's text drawn without
  antialiasing.
- ScnBoot: `SCNBOOT_SWEEP_FROM` starts the sweep's keys and clicks at a frame (a title's START
  clicked with `SCNBOOT_MOUSE` first); a scenario that stands still after a line of its last
  message is "done (end)", not "stuck".

## 0.7.9 (2026-11-04)

Twelve new games: 54 games (55 releases) now play through, three more play, and a written way of
trying a new game.

- **New: ten more games play through**: Rin x Sen (RIN×SEN, 2009), Last Waltz (2009), Ran→Sem
  (2010), Bloody Rondo (BLOODY†RONDO, 2011), Tanetsuke Mura (種憑け村, 2011; without its add-ons,
  which need a copy protection DLL of their own), Shojo Mama (処女ママ, 2011), Boku Igai no Otoko o
  Shiranai Kanojo (僕以外の男を知らない彼女が他の男に抱かれていた, 2012), Gohoushi Nurse (ご奉仕ナース,
  2015), Lovecha (らぶちゃ, 2016) and Nukige Mitai na Shima ni Sunderu (抜きゲーみたいな島に住んでる
  貧乳はどうすりゃいいですか?, 2018). What they needed: the engine flag their START sets from
  MouseLR_Change (`049C` / `049D`), the renderer query of `04E7`, "Play from here" for the menus
  of Guilty's and Material's games, and their picture routines (save thumbnails, masks, the
  enlargements of Nukitashi's pictures to 1600 x 900) as C# code.
- **Nukige Mitai na Shima ni Sunderu 2** and the Japanese **Sorcery Jokers** play (one scenario
  each not to its end: compatibility.md). Nukitashi 2's archives were opened with the first
  game's keys; its own scheme is used now, with its DecodeBin date. **Miko Dashi** (Nakadashi
  Trilogy) plays with the executable it shipped with: its START compares the .exe with a copy in
  its archives.
- **Yoyogi Hitozuma Senmon Gakuin** has keys now (CC Hospital's) and gets past its check of its
  executable's icon; it stands still before its title (engine v2.37). **Cleavage** (v2.33) opens
  but stops on opcodes of its engine version the player does not have yet.
- Sorcery Jokers (English): the three routines of its save thumbnail run as C# code.
- ScnTools routinecheck fills f[] too (after a `;` in the spec).
- **New: Doushite Daite Kurenai no!? (どうして抱いてくれないのっ!?, 2011)** plays through: its check
  of its executable no longer stops it with "Program Revision Error", and its save thumbnail runs
  as C# code.
- **New: Oni ga Kuru (鬼がくる。, 2017)** plays through: two functions of Windows and of its
  RIOSUB.DLL its menus and scenes call, and its picture routines as C# code.
- Chiccha na Hanayome: five more of its picture routines (in its menus and saves) run as C#
  code instead of x86 code.

### Testing games

- **A way of trying a new game, written down:** [docs/adding-a-game.md](docs/adding-a-game.md)
  gives the steps, what went wrong with the games before and what fixed it, and what to update
  once a game plays through. `tests/newgame.ps1 -Folder <game>` runs the steps on their own and
  writes a report of what is left to do.
- **New in ScnTools:** `arccheck` (whether every file of a game's archives comes out whole),
  `datefind` (the date in a scheme's DecodeBin that makes them whole, and `--apply` to write it),
  `files` / `extract` (a game's files), `routines` / `routine` (its x86 routines, their C#
  versions, and the routines of other games with the same shape), `routinecheck` (a routine's C#
  version against its x86 code on random input).

## 0.7.8 (2026-10-31)

Two new games: 42 games (43 releases) now play through; and the player's screens are easier to
read.

- **New: Saimin Seikatsu ~Kousoku dakara Shikatanai!?~ (催眠生活 ～校則だから仕方ない！？～, 2010)**
  plays through. Its check of its executable no longer stops it with "Program Revision Error".
- **New: Ren'ai Saimin ~Tsun na Kanojo ga Dereru Saimin~ (恋愛催眠～ツンな彼女がデレる催眠～, 2010)**
  plays through.
- Their picture routines (save thumbnails, the zoom and pan, the moves by a fraction of a pixel,
  the blends) run as C# code instead of translated x86 code.
- **Easier to read:** every text of the player's screens now reads at 4.5 to 1 against its
  ground or more, in the three themes, with the same colours:
  - The gold as text (Continue, the settings' group names, Undo) is a deeper gold on Parchment.
  - Play's text is dark on Parchment's gold.
  - Remove… is a lighter red on the dark themes.
- **Smoother:** the tiles, the card, the rail and the settings' page list ease to their new
  colours. A pressed card gives a little, and on a desktop the pointer is a hand over one.
- The rail marks the page shown with a gold line, as the settings' page list does.
- The card's "…" is drawn (three dots), a finger's size, with a tooltip.

## 0.7.7 (2026-10-24)

Seven new games: 40 games (41 releases) now play through.

- **New: The Pillagers of Raillore (レイルロアの略奪者, the English release)** plays through. No keys
  for its archives were known: they were taken from its executable. Its colour changes of
  pictures (RIOSUB.DLL) are in the player now, and its title no longer waits forever.
- **New: Shinigami no Testament (死神のテスタメント, 2012)** plays through.
- **New: Tojita Sekai no Tori Colony (閉じたセカイのトリコロニー, 2013)** plays through.
- **New: Kanojo ga Ore ni Kureta Mono (彼女が俺にくれたもの。俺が彼女にあげるもの。, 2014)** plays
  through.
- **New: Hana to Otome ni Shukufuku o Royal Bouquet (花と乙女に祝福を ロイヤルブーケ, 2010)** plays
  through.
- **New: Hitozuma Gui ~Manbiki G-man Chijoku Nikki~ (人妻喰い, 2008)** plays through.
- **New: Gakushoku no Oba-san The Motion (学食のおばさん The Motion, 2011)** plays through.
- **New: Ayakashibito (あやかしびと, 2005)** starts and its story plays (not every scenario was
  checked yet). No keys were known for it: its archives open with Ao no Juuai's.
- Every embedded x86 routine these games run has its C# version: none of them runs on the x86
  interpreter.

## 0.7.6 (2026-10-21)

Five new games: 33 games (34 releases) now play through.

- **New: Hin wa Bokura no Fuku no Kami (貧は僕らの福の神, 2012)** plays through.
- **New: Libra of the Vampire Princess: Lycoris & Aoi in "The Promise" PLUS Iris in "Homeworld"
  (the English fan disc, Steam)** plays through. No keys for its archives were known: they were
  taken from its executable. Its blur ran on the x86 interpreter (10-25 s a frame).
- **New: Iyashinbo The Motion (癒しん母 The Motion, 2010)** plays through, its animations too
  (MPEG-1 video streams without sound, which would not open). Its save comments are an edit box
  the player does not show yet: the comment stays empty.
- **New: Damatte Watashi no Muko ni Nare! (黙って私のムコになれ！, 2011)** plays through.
- **New: Gensou no Idea ~Oratorio Phantasm Historia~ (幻創のイデア, 2013)** plays through.
- **The README is shorter**: the list of games is in docs/compatibility.md, and the player's
  settings, controls and environment variables are in the new docs/player.md.

## 0.7.5 (2026-10-20)

A fix for devices with 16 KB memory pages.

- **Devices with 16 KB memory pages** (some newer Android phones, Apple's ARM Macs): a game
  stopped with "Could not map script memory" when it freed a large picture or file, or
  spoiled the memory just after it, as the player took memory pages to be 4 KB.

## 0.7.4 (2026-10-17)

One more game plays through: 28 games, 29 releases.

- **New: Tsugou no Ii Idol (ツゴウノイイアイドル, 2015)** plays through.

## 0.7.3 (2026-10-17)

Sorcery Jokers' movies play at full speed, and the player shows its picture with less work.

- **Sorcery Jokers' movies play at full speed.** Each movie frame is enlarged to the 1920 x 1080
  screen by a routine of the game that ran on the x86 interpreter: 540 ms a frame, so its
  movies crawled. It has a C# version now, 2.8 ms a frame, the same pictures.
- **Chuuchuu Nurse's save thumbnails** are made by C# code instead of translated x86 code (the
  same pictures).
- **The player's picture takes only what changed.** The window's picture is a texture on the
  GPU that gets only the part of each frame that changed, instead of the whole picture every
  frame (in a scene of text, often the text alone).
- **`OPENSHIINA_THREADS` counts movie decoding too:** an MPEG-1 picture is decoded on as many
  threads as the pixel routines take (4 at most by default; all the processor's before).

## 0.7.2 (2026-10-15)

Six more games play through (seven releases), and Windows Media movies play.

### Games

- **New: Libra of the Vampire Princess (the English Kyuuketsuki no Libra, Steam)** plays
  through, in its own fonts. Its archives' key had no date (65 files came out spoiled, its
  first script among them); its newer engine build takes memory, fonts, its saves folder and a
  Steam DLL in hand itself, and the player now answers all of that (the game runs without
  Steam).
- **New: Sorcery Jokers (the English release by MangaGamer, 1920 x 1080)** plays through, its
  movies too.
- **Windows Media movies play.** OpenShiina now decodes `.wmv` movies itself (WMV3 / VC-1
  pictures, WMA and WMA Pro sound), on every platform, as Windows shows them: Sorcery Jokers'
  five play, and the `.wmv` of Libra and the Bitch games decode the same as Windows' own decoder
  (where a game also ships the movie as MPEG-1, that one still plays, as before).
- **New: Puchipuchi Idol Kouhosei (ぷちぷちアイドル候補生, 2012)** plays through.
- **New: Gyaku Katei Kyoushi (逆家庭教師, 2014)** plays through.
- **New: Pure Love! (ぴゅあらっ！, 2010)** plays through: its cross-fade of two pictures
  (`0563`) is new.
- **New: School Saimin Paradise! (スク～ル催眠ぱらだいす！, 2019)** plays through. No keys
  for its archives were known: they were taken from its executable.
- **New: Sis△Camp (シス△キャン, 2020, its DL edition)** plays through. Its executable is
  packed: its keys were taken from the running game's memory.
- **Large files copied whole:** the scripts' memory copy stopped at 64 MB, which spoiled the
  rest of a larger picture and could take the game down with gigabytes of memory.
- **A game's archive of scripts is the one its RIO.INI names** (`Arc=`), where a game has two.

## 0.7.1 (2026-10-15)

- **Add games… takes a folder of games too.** Choose the folder your games are in (say
  `Games`, with `Games\Maker\Game` in it): every game up to four levels under it is added at once (a folder with
  `.WAR` files is a game; its own subfolders are not looked into), and the player says how many
  it found, added and already had, and which it could not recognise. A game's own folder is
  added as before.

## 0.7.0 (2026-10-15)

Two more games play through, and OpenShiina is now under the GNU GPL.

- **OpenShiina is now under the GNU GPL, version 3 or later** (MIT before; 0.6.0 and earlier
  stay MIT). The notices of the code ported from GARbro, WPF, FidelityFX FSR and Anime4K are in
  `THIRD-PARTY-NOTICES.md`, which the downloads carry with `LICENSE.txt`.

### Games

- **New: Chiccha na Hanayome ~Mada Mada Tsubomi da mon~ (ちっちゃな花嫁, 2017)** plays through.
  Its archives' key had the wrong date (one picture came out spoiled, and loading it took the
  game down), its story read the scene replay's scenarios, its blur ran on the x86 interpreter
  (16 s a frame), and it hides the mouse pointer after 3 s without a move.
- **New: Kyuuketsuki no Libra (吸血姫のリブラ, 2015)** plays through.
- **The games' scripts have 1.5 GB of memory** (768 MB before): Kyuuketsuki no Libra's scenes
  of large event pictures stopped with "Out of script memory". Memory is still taken only as it
  is used.
- **Updates of a game are read as the game reads them:** a file in several archives comes from
  the first the scripts mount. Aneiro's update (ANEIRO_U1.WAR) replaces two pictures it did not
  replace before.

### Testing games

- `tests/sweep.ps1` no longer fails on a scenario that left no summary.

## 0.6.0 (2026-10-13)

OpenShiina Tools plays the game it translates, and every game tried plays through.

### Games

- **All 19 games tried play through.** Ao no Juuai, Chuuchuu Nurse, Can Fes! and the three
  Bitch games too: every scenario of each was run to its end, nothing stopping (a sweep, below).
- **New: Chuuni Hime no Teikoku (厨二姫の帝国, 2018).** Its title music no longer stops it (OGV
  music copied into memory), and its blur runs as C# (12 s a frame before).
- **Bitch Gakuen no longer runs out of memory** in a scene of PRO02_02.TXT (three layers of one
  large event picture): the scripts' memory was cut into pieces by a rule for 32-bit processes.
- `docs/compatibility.md` also lists the 35 games VNDB gives the engine ShiinaRio that OpenShiina
  has no keys for yet.

### OpenShiina Tools

- **The game it translates plays in a window of its own:** ▶ Play no longer starts OpenShiina
  (nor asks where it is, as it did with the release downloads). Each save of the translation
  reaches the game playing from its next scenario.
- **Which line is this?** The game played from the tools shows the id of its line in a corner
  (`MAK00.TXT:64`), and a button in the tools goes to that line in the table.
- **Play from here (experimental, an extra still being tried):** right-click a line: the game
  opens at that line in a few seconds, without its logos or title, the scene set as the story
  sets it (what earlier scenarios and choices set is not there). Tried on the 19 games: 18 go
  straight there, Yuru Plus asks for its heroine first. Such a game's saves stay in memory; the
  player's own saves are left alone.
- **The Translation tab checks by itself:** after each save, the line at the bottom says how far
  the translation is and how many of the 2,820 letter codes it uses (⚠ from nine tenths). The
  Check and Update from the game buttons are gone: a button shows when lines do not fit, or when
  the game's scenarios differ from the table (after an update of the game), and that one asks
  before it updates the table.
- **A guide to OpenShiina Tools, with pictures** ([docs/tools.md](docs/tools.md)): opening,
  previewing and extracting a game's archives, repacking, and translating a game step by step.
  The README shows the tools and a translation in the game.

### Engine

- **64-bit only:** the players are 64-bit everywhere, and the engine's 32-bit way of mapping the
  scripts' memory is gone, with the rule that cut it into pieces (the 32-bit Android build of
  Mono too). The code is kept on the branch `legacy-32bit`.

### Testing games

- **Sweeps:** `tests/sweep.ps1 -Folder <game folder>` runs every scenario of a game through
  ScnBoot (skip held, choices made) and says which stopped or stood still, the slowest frames and
  the memory's peak ([docs/compatibility.md](docs/compatibility.md#sweeping)). ScnBoot:
  `SCNBOOT_PLAYFROM` (a game from one line), `SCNBOOT_SWEEP`, `SCNBOOT_HEAP`, `SCNBOOT_LIST`.

## 0.5.1 (2026-10-13)

- **Bitch Nee-chan no longer hangs when its sound effect SE_M004 plays** (skipping through the
  story, the window stood still with a processor core busy): the end its last Ogg page gives
  falls inside the packet before the last, which NVorbis 0.10.5 reads past and then loops on
  for ever (NVorbis issue #40). Ogg sounds are now read only up to their length.

## 0.5.0 (2026-10-13)

The player in your language.

- **The player's screens in other languages:** Settings → Appearance → Language picks the
  device's language (the default), English or Vietnamese, and changes the screens at once, on
  the desktop and on Android. OpenShiina Tools stays in English for now.
- **For translators:** the words live in `src/OpenShiina.Core/Localization/Strings.resx`
  (English); a translation is a `Strings.<language>.resx` beside it and shows in the list by
  itself. Words not translated yet show in English.
- Titles in the wordmark's font (Cinzel) only when it has all their letters, so a Vietnamese
  title is not drawn in two fonts.
- The README has screenshots, why OpenShiina exists, and this changelog.

## 0.4.1 (2026-10-13)

- The home screen's card stands level with the first row of tiles.

## 0.4.0 (2026-10-13)

A new look: the logo's colours, a home screen built around the game you are playing, and a
settings page in place of the long settings list.

### Look and home screen

- **Three themes:** Shiina (the default: the logo's wine red and gold, dark), Parchment (light)
  and Graphite (plain greys). The theme changes at once; OpenShiina Tools and the Windows title
  bar follow it.
- **The wordmark** "OpenShiina" in Cinzel, as on the logo.
- **The home screen:** a rail on the left (library, Add a game, settings), your games as tiles
  (the one played last first, each icon on its own colour) and the chosen game's card on the
  right: when it was played last, for how long, the size of the game and its saves, and **Play**
  under the right thumb on a phone.
- **Play time** is counted from this version on, while the game is in front.
- **Removing a game:** from the list only (with Undo), or its folder deleted too, and its saves if
  asked. Only a folder with the game's `.WAR` archives in it is ever deleted.

### Settings

- **A page of their own**, in sections: Appearance, Graphics, Game, Storage, Debug.
- **Phones and tablets:** two profiles first, Battery saver and Pretty; rows big enough for a
  finger.
- **Drawing uses the GPU by default** on new installs; the processor takes everything where
  there is no Vulkan.

### Android

- **Saves and settings go into Android's backup** (25 MB: the settings, then the saves of the
  games played last). Settings → Storage → Back up saves turns it off.
- Back goes from the settings to the library.

### Games

- **Can Fes! (きゃん☆フェス！)** starts. Its disc check is answered as if the disc were there, so it
  runs from a copy of its files on any platform; every routine it carries in x86 code runs as C#.

## 0.3.1 (2026-10-12)

Mostly Android: the app opens in a fraction of a second instead of six, and plays faster.

### Android

- **Opens about 6 seconds faster** (6.5 → 0.3 s on a Red Magic 9 Pro+, 7.6 → 1.4 s on a Galaxy
  S7), working around a .NET 10 Android runtime bug (dotnet/android#12826).
- **Runs on CoreCLR** instead of Mono: Bitch Nee-chan skipping through its scenes, 27 → 40 frames
  a second.
- **Scene changes wait less:** the pictures and sounds a scene names are read ahead (Bitch
  Nee-chan's event pictures, 12.3 → 3.4 s of loading over the same skipping).
- The pixel work uses NEON vector instructions.
- Updates install over the old app, downloaded or built by hand.

### All platforms

- **Settings → File cache:** Auto (by the machine's memory), or Potato to Max.
- The library opens without waiting for the GPU or the games' icons.
- `perf.log` names the slow file reads; `startup.log` times the app's start.

### Games

- **Chuuchuu Nurse** (engine v2.45) reaches its story.
- **Bitch Shimai** no longer crashes at its blur; **Bitch Gakuen** no longer crashes looking into
  its patch archives.
- `ScnTools opcheck`: checks a game's scripts against the player before it is played.

### Changed

- The Android APK is 64-bit only (arm64, x64).

## 0.3.0 (2026-10-11)

Translations, OpenShiina Tools, a logo, and one player on every platform.

### Translations

- A `translation` folder in the game's folder holds tables of the scenario lines, the speakers'
  names and the game's own texts. The player reads them as it plays; the game's files stay
  untouched.
- Any letters, Vietnamese and English included, drawn with their own widths and wrapped by words.
- Translate in **OpenShiina Tools → Translation**: search, "untranslated only", autosave, Check and
  Play. The tables are plain UTF-8 text with tabs, so a spreadsheet can fill them too.

### OpenShiina Tools (new)

- GrandCrossExtractor carried on in OpenShiina, on Avalonia, for every game the player knows:
  browse a game's `.WAR` archives, preview pictures, sounds and scripts, extract (S25 / MI4 → PNG,
  layered CGs composed, OGV → OGG, PAD → WAV) and repack (WARC 1.7).

### Games

- **Bitch Shimai ga Seijun na Hazu ga Nai!!** reaches its story; every embedded routine of the
  three Bitch games, Aneiro and Ao no Juuai runs as C#, and their menus no longer drop to one frame
  a second.
- **A game whose .exe is unknown** (renamed, or a version not listed) is found by its keys when it
  is added.
- `docs/compatibility.md` lists all 136 games with their release dates, engine versions and VNDB
  pages.

### Players

- **The WPF player is retired**: the Avalonia player runs on every platform (the WPF code is kept
  on the `legacy-wpf` branch).
- **A logo:** a locked book whose keyhole is a shii nut (椎).
- Movies open about five times faster; large pictures load in the background; memory goes back
  after a game is closed.

## 0.2.0 (2026-10-11)

ShiinaRio games beyond the GRAND†CROSS titles, a Graphics section with GPU upscalers, and players
much lighter on the processor.

### Games

- **Aneiro** (v2.49) plays through.
- **Bitch Nee-chan** and **Bitch Gakuen** (v2.50) reach their stories; **Ao no Juuai** (v2.34)
  reaches its story in the test runner.
- **Archive schemes of 138 ShiinaRio games** and every WARC version (1.0 to 1.7).

### Graphics

- **Graphics levels:** Potato, Low (sharp), Medium (FSR 1), High (FSR 1 sharpened), Max
  (Anime4K).
- **Scaling modes:** Sharp (the default: whole game pixels, smooth only where they meet), whole
  numbers, smooth, nearest, and the GPU upscalers FSR 1 and Anime4K.

### Speed

- **Every embedded x86 routine of the eleven GRAND†CROSS games runs as C#**, on vector
  instructions and several cores: Re:Rem Plus's held zoom went from 12 % of the machine to 2–3 %
  (the original game: 1 %).
- The scripts' memory is one flat block, pictures are drawn in place; only the changed part of
  the picture goes to the window; movies decode faster.

### Players

- Touch: taps counted in the game's frames, a finger held still holds the button.
- **Pause behind other windows** (on by default), and the engine's own `Background` setting.
- Android: the volume buttons work while a game runs.

## 0.1.1 (2026-10-08)

- The same code as 0.1.0, with the Android APK signed with the release key, so later versions
  install over it.

## 0.1.0 (2026-10-08)

The first release: the engine's own scripts running on Windows, Linux and Android.

### The engine

- **The SCN interpreter (ScnVm):** runs the games' own SCN bytecode, with the x86 code embedded in
  it translated to .NET at run time (X86Jit), and the hot routines written out in C#.
- Layers, blends, rule fades, the compositor, movies (both movie players, with sound), music and
  sound effects, window messages as the engine's window procedure gives them, keys, mouse,
  joystick and wheel.
- GDI's shapes drawn as Windows draws them, for the platforms without Windows.
- **GPU mode:** the heaviest pixel work as Vulkan compute shaders, each routine on whichever of the
  CPU and the GPU was faster.
- Diagnostics: the frame rate in the title, `perf.log`, `draw-trace.log`, a stall watch and crash
  reports.

### Games

- **All eleven GRAND†CROSS games play through:** Ero-On!, Azu Plus, Oreimo Plus, Homu☆Plus, Yuru
  Plus, Sena Plus, Kuroneko Plus, Nyaru Plus, Rikka Plus, Maki Fes! and Re:Rem Plus (engine
  versions 2.47, 2.49 and 2.50).

### Players

- **The Avalonia player** for Windows, Linux and macOS, and a WPF player for Windows.
- **The Android player**, with touch controls.
- **A home screen** with the games added and their icons (`library.json`); quitting a game comes
  back to it.
- **Settings:** CPU or GPU, the game's frame pace or the screen's, the game controller, the frame
  rate, and switches for bug reports.
- A release workflow: a tag builds every player and publishes them.
