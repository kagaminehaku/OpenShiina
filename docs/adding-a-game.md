# Adding a game

How a ShiinaRio game OpenShiina has not played yet is tried, fixed and recorded. The 101 releases
that play went through these steps; most of what goes wrong with a new one is in the table of
symptoms below, with what fixed it before.

## The steps at a glance

```
dotnet build tools/ScnTools -c Release
cmake -S native -B native/build-mingw -G Ninja -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_BUILD_TYPE=Release
cmake --build native/build-mingw --target scnboot      (MSYS2 UCRT64's cmake and g++)
.\tests\newgame.ps1 -Folder "<game folder>"
```

`tests/newgame.ps1` runs every step below that needs no one at the keyboard and writes
`newgame-<folder>\report.md`: what passed, and for each finding the section of this page to
read. `-NoSweep` stops before the sweep. Nothing is written into the game folder; the tests save
in their own folders. The games run on the C++ core (`native/tools/scnboot`).

1. **The game**: its executable and engine version.
2. **Archives** (`ScnTools arccheck`): every file of the archives comes out whole with the
   game's scheme; `ScnTools datefind` when DecodeBin's date is wrong.
3. **Opcodes and DLL functions**: what the scripts use that the engine does not do yet (a
   script error on the opcode).
4. **Embedded x86 routines**: each routine the scripts call needs its C++ version.
5. **From the start** (scnboot): the logos, the title, the first scenes.
6. **The sweep** (`tests/sweep.ps1`): every scenario run to its end.
7. **The docs**, once it plays through.

The C# engine the players ran before, with the tools that ran it (ScnBoot, `ScnTools opcheck`,
`routines`, `routinecheck` against the x86 code), is on the branch `legacy-csharp-engine`.

## 1. The game

The engine version is in RIO.INI's first line (`[椎名里緒 v2.50]`; builds older than 2.4x name
the .INI after the .exe: Ao no Juuai's aoj.INI). The player picks the opcode table by it (2.31,
2.33, 2.34, 2.37, 2.44, 2.47, 2.49 and 2.50 are known; 2.36, 2.45 and 2.46 run with 2.47's; others need a
table: todo.md).

Never run a game's executable that is not what its maker shipped (a repacked or "fixed" .exe
can carry anything: Iyashinbo The Motion's was flagged). The archives and the scripts are all the
player needs; the .exe is read, not run, when a scheme has to be taken from it.

## 2. Archives

`ScnTools arccheck <game folder>` opens the archives with the scheme the .exe name gives
(Formats.Json's GameMap), or the one that decodes them when the name is unknown, and checks
every S25 (index and row tables inside the file), scenario TXT (strict Shift-JIS) and Ogg file
(page CRCs). It also lists the names found in more than one archive.

- **GameMap**: the scheme was detected, not found by the .exe name: add the .exe's name to
  Formats.Json's GameMap (the players find a game by it). "GameMap, its keys detected": the .exe
  names a game whose keys do not decode these archives (another release of it), and the first
  scheme that does lends its keys; nothing to add when every file comes out whole.
- **No scheme**: no keys for this game yet. They can be taken from the executable
  (engine-notes.md, "A scheme from the executable"; from a memory dump when the .exe is packed),
  and the ExtraCrypt from its plug-in (the `YPK` block).
- **DecodeBin's date**: arccheck says which files use the date at 0x1020; when those are the ones
  not whole, `ScnTools datefind <game folder>` finds the date that makes them whole, and
  `--apply src/OpenShiina.Core/Data/Formats.Json` gives the scheme its own DecodeBin with it
  (engine-notes.md, "DecodeBin's date"). A wrong date shows late and anywhere: a garbled script,
  a broken picture, a picture whose relocation writes over the scripts' memory (Chiccha na
  Hanayome: a process of 4 GB and frames of 30 s).
- **Files not whole** that do not use the date: another key of the scheme (ExtraCrypt, its
  seed or table, HelperKey). `ScnTools extract` takes files out to look at.
- **The same name in several archives**: the engine takes such a file from the first archive the
  scripts mount (`00DD`), in the order START mounts them; an update archive (`_U1`) comes before
  the ones it replaces files of, a scene replay's copies of the scenarios (Chiccha's `_E3`) are
  mounted only for it. Nothing to do unless the scripts read the wrong one.

## 3. Missing opcodes

An opcode no handler of the C++ engine takes, or a DLL function of `01A4` it does not do, stops
the game with a script error saying which and where (scnboot's output, the sweep's logs). For
each:

1. Read what the scripts do around it and what the opcode does in the engine: its handler's
   address is in the opcode table (`Data/ScnOps/ops_v*.tsv`), the code in an executable of that
   engine version (REMPLUS.EXE for 2.50, a memory dump for a packed one).
2. Write the handler as the engine does it, in the `native/src/scripting/ScnVm.*.cpp` file of
   its kind, with a comment saying what it is and where it was read.
3. A DLL function (user32, kernel32): what the game needs of it; a device or DRM library (HID,
   Steam) answers as when there is none.

An opcode found in a module whose code is mostly data may be data read as code (Libra's fan
disc: `000A`).

## 4. Routines without C++

Every x86 routine a game runs gets a C++ version, found by the signature of its code
(`native/src/scripting/ScnVm.NativeKernels.cpp`, `NativeRoutines.cpp`); the C++ core has no x86
interpreter, so one without stops the game: `Embedded x86 routine at module offset <offset>
(signature <signature>) needs the x86 interpreter`. tests/sweep.ps1 ends with an error listing
them (exit code 3), and newgame.ps1 makes each a finding.

- **Same shape as a routine with a C++ version**: most often that routine with its buffers
  elsewhere (Chuuni Hime's and Chiccha's blur): add the signature to it, or make it take the
  constants that differ (a size, a count: Chiccha's samples are 26 x 26 where Chuuni Hime's are
  25 x 25).
- **A new routine**: read engine-notes.md's list of routines first (the names say what they do;
  "16" in a name is the build, not the pixel size), then write it in C++ with the x86 code's
  results, byte for byte.
- **Check**: the x86 interpreter that ran a routine's own code beside its version, byte for byte
  (`SCNBOOT_VERIFY_NATIVE`, `ScnTools routines` / `routine` / `routinecheck` on random input), is
  on the branch `legacy-csharp-engine`, with the C# versions the C++ ones were written from.
  `native/tools/kernelcheck` checks the C++ vector paths against their plain loops; the
  pictures of a sweep before and after a change are compared with
  `native/tools/scnrun/screencompare.py`.

## 5. From the start

`scnboot <game folder> 6000` runs the game from START.SCN for 6000 frames (100 s of game time).
It stops on a script error with the opcode and where; the usual first stops:

- **A message box at the start**: START checks the executable (`03C2`: its checksum, read from
  the error message or the script's comparison), the disc (`0A30`) or a file. The player answers
  as the engine would for the shipped .exe (Can Fes!, Saimin Seikatsu, Chuuchuu Nurse).
- **A DLL function or an opcode**: as in step 3.
- **It stands still**: SCNBOOT_STALL=<s> stops a frame running longer and reports where the
  interpreter is; SCNBOOT_MOUSE / SCNBOOT_PRESS click or press past a screen waiting for input.

## 6. The sweep

`tests/sweep.ps1 -Folder <game folder>` runs every scenario from its first line with skip held
(compatibility.md, "Sweeping"). Every scenario "done" is the goal ("done (end)" too: it stood
still after a line of its last message).

A game whose story is in SCN modules and has no scenario TXT (Cleavage, Tekoire Princess!) cannot
be swept by sweep.ps1: run it in scnboot, with `SCNBOOT_SWEEP=1`, `SCNBOOT_MOUSE` clicking the
title's START (`frame:x,y:1`), `SCNBOOT_SWEEP_FROM` after it, and `SCNBOOT_FILES=1` to see which
modules load. Module by module: `SCNBOOT_MODULE="first.scn=module.scn"` reads another module in
place of the story's first one, and the run is done when the next one is read. Then from the title
to the end, with `SCNBOOT_SWEEP_STUCK` very large; a route's button may open only with the saves of
a run that finished another (`SCNBOOT_SAVES`).

- **Stopped**: the scenario's log (`logs\<scenario>.txt`) says where; a missing file the scripts
  ask for (`0158`) may be one read from the wrong archive (step 2).
- **Stuck / no summary**: SCNBOOT_STALL_REPORT in the log says which instructions ran; a loop
  that runs on and on over a table often means memory written over (below). A game standing at
  a screen of its own (SCNBOOT_HOT shows its loop over buttons, no file read) was opened by a
  click of the sweep's grid, or waits for a choice no place of the grid hits: sweep.ps1 runs a
  stuck scenario again with other clicks (`SCNBOOT_SWEEP_CLICKS=safe`, then `center`); when
  that is not enough, try one point at a time (`SCNBOOT_SWEEP_CLICKS=x,y`) to find the button
  and where the choices are (Doushite Daite Kurenai no!?: a button at the grid's lower right,
  choices at 30-45% of the height). `SCNBOOT_SWEEP_CLICKS=auto` finds the buttons itself when
  nothing new comes for 900 frames: the sprites `04C7` tells apart (the largest first) and the
  boxes of the places the scripts compare the mouse with; its `[auto]` lines say what it tried
  (Miko Dashi's character choices, three menus deep). Then run only the scenarios left stuck:
  `sweep.ps1 -Again <summary.tsv>` (or `-Only name,name`), not the whole game again.
- **Slow frames** (the slowest are listed): a routine on the x86 interpreter (step 4), or a
  file read again and again.
- **Lines under 90%**: choices' other branches, or messages of several lines shown together
  (the line counts are of the scenario's lines).

**Memory written over** (a table of the scripts holds pixels, values go wild): find what writes
it. A temporary check in `ScnVm.Execute` that prints the opcode after which a word of memory
changed finds the instruction; then print what that handler is given (Chiccha: `04B2` relocated
a picture whose index had a wrong dword, from DecodeBin's date). Take such checks out again.

## 7. When it plays through

1. compatibility.md: the game's row (✅, the date), a paragraph under **Notes** (engine
   version, executable, what was added for it, the sweep), its row in **Sweeping**'s table and
   date list (compatibility.md, "Updating").
2. README: the counts of games and releases that play, and of the games with keys not tried.
3. todo.md: the same counts under "Other ShiinaRio games".
4. CHANGELOG.md: under "Unreleased", the game and what was fixed for it.
5. engine-notes.md: what was learnt about the engine (an opcode, a routine, a scheme).
6. A scheme, a DecodeBin date or a GameMap name GARbro gets wrong or lacks is worth sending to
   GARbro-Mod as well.

When a fix changes code every game goes through (decryption, the archives' lookup, a handler or
a C++ routine others use), sweep the games it touches again before committing.

## Symptoms and what they were

| Symptom | What it was | Games |
|---|---|---|
| The archives do not open | the .exe not in GameMap; no scheme yet | Pure Love!, Tsugou no Ii Idol; School Saimin Paradise!, Sis△Camp, Raillore |
| A garbled script, a broken picture, memory written over, a process of gigabytes | DecodeBin's date | Bitch Nee-chan, Chiccha na Hanayome, Libra (English), Sorcery Jokers (English) |
| A file the scripts ask for is missing | a file of another archive read (mount order) | Chiccha na Hanayome |
| A message box at the start | `03C2` checksum, the disc check | Can Fes!, Chuuchuu Nurse, Saimin Seikatsu |
| "Program File Error" at the start | START compares its .exe with a copy in its archives; that copy is given for the .exe now (GameData.ExecutableCopy) | Miko Dashi (a patched .exe) |
| A script error on an opcode | a handler not written yet | most games |
| Frames of seconds, or "needs the x86 interpreter" | an x86 routine without a native version (a new build of a known one); the C# engine ran it on its x86 interpreter | Chuuni Hime, Chiccha na Hanayome, Sorcery Jokers |
| 1 frame a second in the menus | SSE2 routines on the C# engine's x86 interpreter | the Bitch games |
| Out of the scripts' memory | the heap's size; for an .exe that is large address aware, whether the flag is read (engine-notes.md, "Heap") | Bitch Gakuen, Kyuuketsuki no Libra; Nukitashi 2 (its high heap) |
| Every scenario of the sweep stuck with no line shown | "Play from here" did not find the new game in TOPMENU.SCN (ScnVm.Warp.cs) | Boku Igai no Otoko o Shiranai Kanojo |
| The archives open with another game's scheme, files not whole | GameMap lacks the .exe and the archives' names hold another game's | Nukitashi 2 |
| "Unknown opcode 5059" at the start, the files of some archives not whole, those of others whole | archives a fan translation packed again, with the entries' signature as it is (engine-notes.md, "Packed again") | Iyashinbo The Motion (English) |
