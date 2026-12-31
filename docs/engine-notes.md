# ShiinaRio engine notes

Research notes on the ShiinaRio (椎名里緒) engine as its games use it, for OpenShiina (the player
and OpenShiina Tools) and the SCN tools (`tools/ScnTools`): archives and their keys, pictures,
scenarios, the SCN bytecode and the x86 code embedded in it, and how the player runs them.

Most of it was first worked out on the eleven GRAND†CROSS "Plus" games OpenShiina started with
(engine v2.47, v2.49 and v2.50; "the eleven games" below), and has held for the games tried since
(Aneiro, the three Bitch games, Ao no Juuai on v2.34: see compatibility.md). A game's name in a
note says where something was found, not that it holds for that game alone; what differs between
engine versions or builds says so. Facts marked *(verified)* were checked against the eleven
games' data or the engine code; everything else is an inference and says so.

These notes were written with the C# engine, which the players ran until 0.9.1.2 and which is
kept on the branch `legacy-csharp-engine`: the files they name (`ScnVm.Text.cs`, ScnBoot's
switches, `OPENSHIINA_X86JIT`...) are that engine's. The C++ core (`native/src/scripting`) has
the same files as `.cpp`, each naming the C# one it was written from. What the C++ core and its
players are made of: [native/README.md](../native/README.md).

## 1. Archives

Each game folder holds `*_D.WAR` (UI graphics), `*_G.WAR` (CG, sprites, backgrounds; Azu Plus also
keeps voice/BGM here), `*_M.WAR` (BGM, SE), `*_S.WAR` (compiled scripts `.SCN`), `*_T.WAR`
(scenario `.TXT`, Shift-JIS) and `*_V.WAR` (voice `.OGV`). Movies are loose `mv\*.mpg` files.
Script paths use prefixes: `e\` and `b\` and `c\` = images in `_G`, `v\` = voice, `m\` = BGM,
`se\` = sound effects, `mv\` = movies, `d\` = `_D`, `p\` = scenario TXT, `t\` = SCN.

**The schemes** (Core `Data/Formats.Json`, read by `Archives/FormatManager.cs`): each game's keys
of its archives (CryptKey, HelperKey, Region, DecodeBin, ShiinaImage, its ExtraCrypt) and the
.exe names that tell the game (GameMap). It is the ShiinaRio part of GARbro's scheme database
(`Formats.dat`, BinaryFormatter) as JSON, with what the games share kept once, as Formats.dat
keeps it: `SharedData` (byte arrays of several schemes, hex; a scheme's field says `"@name"`:
one Region for all, three DecodeBins, three DecodeTables, a CryptKey) and `CommonImages` (the
parts of the ShiinaImage games share, base64: a 33,438-byte one, and a 49,790-byte one of older
games); a scheme's ShiinaImage is the first `CommonLength` bytes of its `Common` and its own
`Tail` (base64), checked against `Length` and `Sha256` as it loads (there were ShiinaImage/*.bin
and *.tail files next to it before). 138 schemes (2026-10-10): the eleven GRAND†CROSS games as
we have them (Ero-On!, Homu Plus, Sena Plus and Rikka Plus recovered from their executables;
Nyaru Plus with the DecodeBin GARbro gets wrong) and 127 more from GARbro-Mod's Formats.dat v148
(`tools/SchemeImport merge`: its schemes we do not have; read with System.Formats.Nrbf, no
GARbro build; a merge of its own result gives the same file). Their extra ciphers: all of
GARbro-Mod's, PostAdler / PreAdler / Binbo / Count / AltCount / Ushimitsu / Nukitashi2 / Saimin
ported for them (not checked against those games' archives: none is here). 102 GameMap entries.
By engine version: 30 below 2.39, 26 from 2.39 to 2.46, 35 2.47-2.48, 18 2.49, 29 2.50 and
later. The interpreter knows the opcodes of 2.31, 2.33, 2.34, 2.37, 2.44, 2.47, 2.49 and 2.50 (ScnOpcodes
picks 2.47's for 2.36, 2.45 and 2.46 too): the others need more (todo.md).

**DecodeBin's date.** The DecodeBins of all schemes are the same but for one dword at 0x1020, a
date of the engine's build (0x20161012 for Chiccha na Hanayome and Signalist Stars!!, 0x20171006
for Chuuni Hime, 0x20170505 for Libra of the Vampire Princess, the English Kyuuketsuki no Libra:
worked out from its English text, "The moon looks e[....]more beautiful tonight."; 0x20160725
for the English Sorcery Jokers, from "Re:D E[....]ant", Elephant; 0x20190512 for School Saimin
Paradise!, found by trying the dates of 2010-2022 on its TXT files). Decrypt2 (entries flagged 0x40000000) XORs the 64 dwords at 0x200-0x2FF of a
file with DecodeBin's dword at (the dword 0x100 bytes before) & 0x1FFC, so a wrong date spoils 4
bytes of the few files whose selector there is 0x1020 (3% of them), and nothing shows until the
game uses one: Nyaru Plus's RULE213.S25, start.scn of Bitch Nee-chan, Chiccha na Hanayome's
st\lis_1Z.s25 (an unused frame slot of its index read as 0x1E1206, a frame whose relocation then
wrote over the scripts' stack). GARbro's schemes take the shared DecodeBin with Nyaru Plus's old
0x20080214 (54 of them) unless one was worked out: the right date makes such a file come out
whole (a slot of an S25's index that should be 0, Ogg page CRCs, strict Shift-JIS), and the value
there is the right date XOR the wrong one.

**A scheme from the executable** (School Saimin Paradise!, 2026-10-15; GARbro has none). Its
v2.50 SUKUPARA.EXE carries all of it in the clear: the HelperKey is the 20 bytes 12 after the IEND
of its first PNG (0xE712C); the ShiinaImage is the common 33,438-byte JPEG and the bytes after it
up to the length a small routine gives (`mov eax, imm / and eax, 0FFFFh / ret`, 63,938 bytes);
its ExtraCrypt is a plug-in packed in a `YPK` + 01h zlib block (0xD4934), with a config block
before it ("cdaudio", flags, the unpacked size, the seed 0x671CF724): a MakiFesCrypt whose
DecodeTable is the raw bytes of the PNG in the plug-in (its header's dwords at 0x10 and 0x14 give
where the PNG starts and ends). CryptKey and Region are the ones all schemes share. Its 561
S25, 47 TXT and 2 OGV come out whole. Sis△Camp's SISCAMP_DDL.exe (2020) is packed, but
running it unpacks it in memory, laid out as Sukupara's file is (the same offsets): a memory
dump of the game at its title (Task Manager, "Create dump file") gave the same parts, the seed
0x166BD4C2 (the dword 12 bytes before the YPK block, as in Sukupara; the one before it is
another field here) and a 4,162-byte PNG; its plug-in's code is Sukupara's. Its DecodeBin's
date 0x20201020 came from the six files that read that slot, all S25 whose slot falls in a
frame's table of rows: each row is a 16-bit length and that many bytes, the next row right
after, so the right offset is known and XORing it with the decoded one gives the date (all six
agree). Its 674 S25, 67 TXT and 26 OGV come out whole. Libra of the Vampire Princess's English
fan disc (LIBRAeSe.exe, 2017) is laid out as its main game's LIBRAeS.exe, which is as Sukupara's:
the HelperKey 12 bytes after the first IEND, the image's length from the routine at 0x75A10
(46,962), the seed 12 bytes before the YPK block at 0xD4934; its plug-in holds the shared
DecodeTable's PNG and after it a MakiFesCrypt's code (the main game's: a YuruPlusCrypt's).
The Pillagers of Raillore (RAILLOREe.exe, the English Raillore no Ryakudatsusha, 2025) is laid out
the same: the HelperKey 12 bytes after the first IEND, the image's length (45,492) from the
routine at 0x75A10, its plug-in at 0xD4934. The plug-in is a small bytecode machine whose
program is the Japanese release's AltCountCrypt; its DecodeBin's date is 0x20210815, which the
executable holds too.
Love & Piss's LOVEPISS.EXE (Bonbon Company, v2.49, 2013) is encrypted by a `.riox` stub as
Chuuchuu Nurse's (`.text` and the first 0x30000 bytes of `.data`, one key running over both,
from 0xF1C97F95; ~crc 0x1A787D24; then 44F902). Decrypted, it is laid out as Hin wa Bokura no
Fuku no Kami's BINBO.EXE (the same stub; its parts found where its scheme's are): the HelperKey
the 20 bytes 4 after the first IEND, the ShiinaImage the common JPEG up to the length its routine
gives (`mov eax, 10233h / and eax, 0FFFFh`: 563 bytes, less than the JPEG), and a plug-in the
same as Binbo's (BinboCrypt). Its DecodeBin's date 0x20130723 came from LOVEPISS_G's
EFF_009.S25, whose row 158 started outside the file: the right start is row 157's end.
Imouto Smile's IMOSMILE.EXE (C:drive. / Citoron Soft, v2.47, 2009) is encrypted the same way
(the key from 0x39C739C5, ~crc 0x16DFD191); its HelperKey is 4 bytes after the first IEND too, its
ShiinaImage the common JPEG alone (33,438 bytes), with no plug-in and no file flagged for
Decrypt2. Tekoire Princess!'s TEKOIRE.EXE (propeller, v2.37, the budget release of 2006) is
encrypted as YODUMA.EXE (`.text` alone) and opens with CC Hospital's keys, as Yoyogi does.

**WARC versions** (Archives/WarcOpener.cs, from GARbro's ArcWARC.cs and ArcWARC1.0.cs), all
eight open: 1.7 (the index zlib-packed; the eleven games), 1.2-1.6 (the index packed with a
range coder), 1.1 (the index as it is, 16-byte names, no keys: EncryptionScheme.Warc110) and 1.0
(Forest's archives, ShiinaRio's predecessor: the index at the dword at 8, XORed with FE E5,
records of a 16-byte name, offset and size; "Ylz" entries packed with a 16-bit-control LZ, XOR
E6). The range coder of 1.2-1.6 is Schindler's (32-bit, a byte at a time) over 257 symbols (the
bytes and an end mark) with a quasistatic model (totals of 4096, counts halved at rescales 36
symbols apart at first, twice as far each time, up to 2000): Archives/WarcRangeDecoder.cs,
written for OpenShiina from that description, not from GARbro's port (KogadoCocotte.cs, under
the GPL v2; OpenShiina was MIT then). Checked against GARbro's decoder run as a program (its built
ArcFormats.dll through reflection, scratch rangetest): 3,600 random inputs of 2 to 60,000
bytes, 5.6 MB out, every output the same, also where it does not fit (0). Archives
of 1.0 and 1.1 need no scheme: a game with no GameMap entry gets one without keys named after
its folder (FormatManager.SchemeForArchive, used by the library, both players and ScnBoot), so
its saves have a folder of their own. With keys, the scheme the .exe name tells is tried on a few
files first (SchemeDetector.Fitting): another release can have the same .exe name and other keys
(Cleavage's v2.37 releases), and then gets those of the first scheme that decodes its files, under
the name the .exe tells. 1.0 and 1.1 checked on archives made as the formats are
(scratch oldwarc: both versions, a Ylz entry); none of those games is here (Forest's, before
ShiinaRio). Of 1.2-1.6, Ao no Juuai's archives are 1.5 and the game plays through.

**Packed again** (from 1.2 on). An entry starts with its signature (`YH1`, `YPK` or `YLZ` and a
byte that says whether its data is XORed) and its unpacked size; the games' own signatures are
XORed with (unpacked size ^ 0x82AD82), low 24 bits. Archives packed again by other tools can
store the signature as it is: Iyashinbo The Motion's English fan translation has its new
entries so, with flags 0x00000003 (not encrypted: bit 31 clear), and the game's executable
plays it. WarcOpener takes the signature as it is when the XORed one is not a packed entry's
and it is; GARbro does not (its entries come out still packed, START.SCN read as opcode 0x5059,
"YP").

## 2. S25 layered images *(verified)*

Frames are grouped by their slot number in the S25 header:

| Slots | Meaning |
|---|---|
| 0-99 | base pictures (alternatives, all with the same size and offset) |
| 100-199, 200-299, ... 900-999 | layer 1, 2, ... (mouth, eyes, arms, effects - meaning depends on the file) |
| 1000+ | not part of the picture (hit masks, ...) |

Each frame is drawn at its own screen offset. UI sprite sheets (`SYSTEM`, `RUBY`, `THSAVE`...) are
not layered: rejected because their "bases" differ in size/offset or slots run across a hundred
boundary (99 and 100 both used).

Which combinations are shown is written in the scenario: `$L_MONT,<plane>,<file>,x,y,?,m,<base>,<l1>,<l2>,...`
(also `$L_CHR ...,m,...` for sprites). Value v at position k = slot k*100+v; -1 or a missing value
switches the layer off. All ~4000 such commands in the eleven games point at existing slots. Zoomed CGs
(`EV02_02L`, `..M`) are never named in the script; the engine swaps them in, and they share the
slot table of the unzoomed file, so they use its combinations. Oreimo's sprite `KIR.S25` is
changed with `$L_MONT,1,,0,0,0,M,101` (upper-case M, no file): these are expression codes,
looked up in `MONTBL.BIN` (in `_T`) *(verified)*:

- 100,000 entries of 8 bytes, then a string table (`st\kir.s25`, `f\0.s25`, `st\kir_L.s25`).
- Entry = u16 offset of the S25 name in the string table, u16 offset of a face picture name,
  u32 with six 5-bit slot values (base, layers 1-5; 31 = layer off). All `FF` = unused code.
- Oreimo: 101-107 = mouth 100 + eyes 200-206, 121-127 = the same with blush (300),
  151-157 / 171-177 = open mouth 101; 2xx = the same on the zoomed `kir_L.s25`.
- Oreimo's scripts use only these codes (101-107 and 155, all on `KIR.S25`), never the `m` form,
  so the extractor's "Compose layers" reads them through `MontageTable` too: 8 pictures of
  `KIR.S25` instead of its 11 separate frames.

About 3,700 eye/mouth frames of the other games are never used by any script combination.
Possibly blink / lip-sync frames switched by the engine, or simply unused art - **unknown**.
Oreimo has none: its only expression sprite `KIR.S25` has 11 frames (base, mouths 100 / 101,
eyes 200-206, blush 300), and the 8 expression codes its scripts use cover all of them; the open
mouth is chosen by the script (code 155), not switched by the engine.

**Writing an S25** (Core `Formats/S25Encoder.cs`, 2026-11-19; the files of Ran→Sem, 774 S25 and
510,156 rows, as the model). A frame: width, height, x, y, flags (0x80000000 "incremental" in all
but 18 of 2,692 frames), the file offset of each row; a row: a 16-bit length (the bytes after it,
pad included, in every row) and runs, each header at an even offset, `method << 13 | skip << 11 |
count` (count 0: 32 bits follow; no file needs it, their runs being at most the width, 800),
its data `skip` bytes on. The data of methods 3, 4 and 5 is always at a multiple of 4 (skip 0 or
2); method 2's is not (skip 0 to 3). A run of one colour (3 / 5) is never shorter than 12
pixels: shorter ones stay among the literal pixels (2 / 4), whose differences pack better.
Rows the same are named again, within a frame (29,821) and across frames (12,080), 37,503 of
them with runs of method 2 or 4 although the engine delta-decodes such a row in place once for
each time it is named (FUN_00403430, section 10): such a row named n times holds the
differences taken n times, so that it is right after the n sums (GARbro's reader counts the
names for that). The encoder does the same: transparent pixels (all four bytes 0) as method 0,
opaque ones as 2 / 3, any other as 4 / 5, rows the same named again (a summed one kept apart
from the others and its differences taken as often as it is named). All 774 files decode to
the same pixels after it, in 99.8% of the bytes of the originals (99.8% too once zlib-packed as
the archives keep them); Danchi Wife's four menu pictures written again show the same screens
in ScnBoot (33 of 33).

## 3. Scenario TXT

Lines are commands `$NAME,args`, speaker lines `【name】`, dialogue `「...」`, narration, or
comments `;`. Every non-empty text line is one message (one click); no message spans two lines.
Comments carry the writers' notes (`;【...】` = scene title, `;/// 差分：... ///` = CG variant
wanted here, `;※i ...` = director's instructions, `;;$L_MONT...` = disabled command).
`①` in the text is the heart gaiji (`GAIJI.S25` in `_D`). Oreimo Plus: 35 files, ~15,000
lines, 2,842 messages. Command use in Oreimo Plus, as the scripts read them:

| Command | Uses | Arguments and meaning |
|---|---|---|
| VOICE | 1116 | `file, loop, slot, wait` - voice of the next message |
| DRAW_EX | 592 | `kind, rule S25, ms, hide window` - replace the screen and wait: kind 0 cross-fade, 1 cut, 2 rule wipe bright parts first, 47 dark parts first (section 8) |
| L_BG | 352 | `file, reset, x, y, zoom%` - background plane 0; reset 0 also clears planes 1-9 (face overlays like `ev01_01` would otherwise stay) |
| L_CHR | 372 | `plane, file (empty = clear), x, y, type[, m, slots...]` - type = plane transition on the next DRAW (0 = 500 ms cross-fade) |
| A_CHR | 334 | `code, plane, ...` - plane animation, queued until the next DRAW (section 8) |
| DRAW | 200 | show the prepared picture at once and start the queued animations; does not wait |
| WAITA | 152 | wait for animations that are not background ones (wf = 0), finite loops and a non-looping movie |
| WAIT | 120 | `ms` |
| WINDOW | 118 | `0` = hide the message window (the next message shows it) |
| EFECT | 67 | `n, ...` - screen effect, the engine waits: 0 / 1 / 2 shake (16 / 32 / 8 px), 12 zoom pulse (section 8) |
| L_MONT | 54 | `plane, file, x, y, ?, m/M, ...` - section 2 |
| EX | 36 | `9,0,count,width` / `9,1,slot,file` / `9,2,speed` / `9,4` = background scroll setup, picture, start (px/s, positive moves the picture right), end; `10,2,var,value` = set `_Dvar`; `2,0` = wait for a key; `4` = ? |
| L_MOVIE / WAIT_L_MOVIE | 36 / 18 | `plane, mv\file.mpg (empty = stop), loop, ?` / `plane` = wait for the end of the current round |
| MUSIC / MUSIC_FADE | 31 / 32 | `file (empty = stop), loop, fade-in ms` / `[ms]` |
| SE / SE_FADE | 25 / 7 | `file (empty = stop), mode (0 once, 1 loop, 2 once and wait, 3 load only), channel` / `ms, channel` |
| PRELOAD | 18 | `file` - cache hint |
| LABEL / CJUMP / EVENT_BLOCK | 4 | `n` / `_D710==0, label` / `1, label` = skipping inside the block jumps to the label |

`A_CHR` codes are listed in section 8 (read from START.SCN).

The message window is `SYSTEM.S25` (in `_D`) slot 0 at (70,451). Name plates are slot 29 + n,
where n comes from `NWINTBL.BIN` (0x24-byte entries: Shift-JIS name, u32 n): 俺 = 30, 桐乃 = 31,
ＰＣ = 32. Route menu buttons are slots 400 + 10·i (+1 highlighted), text choices use slot 311
with the text drawn on it.

Every resource Oreimo Plus references exists (1,515 files).

## 4. SCN bytecode *(verified on the eleven games' SRC_MAIN.SCN, 0 decode errors)*

The engine interprets **TXT at run time**; the SCN files are the engine's own script code:

| File | Role |
|---|---|
| START.SCN | engine library: TXT command implementations, text system, UI, saves, CG list |
| SRC_MAIN.SCN | game flow: which TXT runs, choice menus, ending, staff roll |
| PLAUNCH.SCN | script number -> TXT file (save loading) |
| LAUNCH.SCN | event-number dispatcher |
| TOPMENU.SCN | logo, caution, title screen |
| EFCLIB.SCN | visual effects, calls GDI (`gdi32.dll`) directly |

**Instruction** = u16 opcode + operands. **Operand** = type byte + payload (self-delimiting):

| Type (low bits) | Payload | Meaning |
|---|---|---|
| 0x02/0x06/0x08/0x0A/0x0C/0x0E (+1 = dereference) | u16 index | variable in one of six areas (printed g/s/l/a/f/b) |
| 0x04 (0x05 = deref) | i32 | immediate |
| 0x10 | NUL-terminated string | string literal |
| 0x11 | optional '.', NUL-terminated string | expression text, e.g. `_D780|(1<<_D990)` |
| 0x12 (0x13 = deref) | name up to NUL or `}` (03CE / 03CF's declarations: up to NUL, `}` and all) | named variable |
| flag 0x80 | | address relative to the script base (jump targets are `0x84 <i32>`) |
| flag 0x40 | | take the address (GetVarAdr) |

Opcode tables (`tools/ScnTools/tables/ops_*.tsv`) give each opcode's operand signature:
`V` = operand, `bN` = N raw bytes. Variable-length instructions handled by hand:

| Opcode | Layout |
|---|---|
| 0x3CE / 0x3CF | global / local declarations: u16 count + count operands |
| 0x283 callmod | V V, u16 argc, argc operands |
| 0x259 switch | u32 table end, index V, case targets V... up to the end |
| 0x209 case | u32 address of the index operand (inside a 0x208), u32 target, values V... , 0xFF, u32 next case |
| 0x2DB | printf-like message: operands until a 0xFF byte |
| 0x1F4 if | V, cmp byte (0 == 1 != 2 >= 3 > 4 <= 5 < 6 & 7 \|, unsigned), V, u32 target taken when the condition is FALSE |

No fall-through after 0x0000 (end), 0x0258 (goto), 0x026C (ret), 0x026D (ret value), 0x0209, and
`if` with constant operands that is always false. Code embeds data after jumps: choice texts,
u32 address tables (`f = idx<<2; f += TABLE; f = *f; goto f`), callback records, even native x86.

Named opcodes (handler read): 0000 end, 0001 loadmod, 01F4 if, 0208 caseidx, 0209 case,
0258 goto, 0259 switch, 0267 gosub, 026C ret, 026D retv, 0283 callmod, 02D1 strcpy,
02D5 lea (address of string), 0302 load (`dst = *src`), 0303 store, 0316/0317 stack alloc/free,
038E mov (`src, dst`), 038F addr, 0393 add, 0394 sub, 0396 and, 0397 or, 0399 neg, 039A shr,
039B shl, 03CE global, 03CF local, 03DE eval.

### Engine builds

Opcode tables come from the unpacked executables by `ScnTools opscan`: emulate the dispatcher
for all 65,536 values, then count operand reads (GetVar / SetVar / GetVarAdr) and raw reads of
the script pointer `[ctx+10h]` along each handler.

| | Sena Plus dump | Oreimo Plus dump |
|---|---|---|
| Interpreter | FUN_00428c30 | FUN_00423940 |
| GetVar / SetVar / GetVarAdr | 416000 / 415ab0 / 415e60 | 414e30 / 4148e0 / 414ca0 |
| Context register in handlers | EBP | EBX (EDI = &ctx->pc) |
| Valid opcodes | 1,658 | 704 |

**v2.45** (Chuuchuu Nurse's CHUCHU.EXE, 2008): its code is encrypted. The entry point is in a
section `.riox` whose stub XORs `.text` (0x6DD30 bytes at 401000) and the first 0x30000 bytes of
`.data` (at 475000) with the low byte of a key that goes k = k * 5 + 0x3711 a byte (from
0xB319DD13), runs a CRC-32 over the decrypted bytes (~crc must be 0x83497733) and jumps to
43E0F8. Decrypted that way (a scratch riox_decrypt.py), the interpreter is FUN_0041E4E0, laid out
as Oreimo's (context in EBX, EDI = &ctx->pc; GetVar 412BF0, SetVar 4126A0, GetVarAdr 412A60,
dispatch from 41E53C, invalid 424870): `ScnTools opscan <exe> 41e4e0 41e53c 41e503 424870 412bf0
4126a0 412a60 <out> 41e58e EBX EDI` gives 679 opcodes, every one of them v2.47's with the same
operands, so v2.45 uses ops_v247.tsv. The game also checks the executable (`03C2`, below): its
START wants v ^ 306723180 = -462117567, the CRC-32 of the decrypted code (BaseOfCode, SizeOfCode)
XOR that of 0x8000 bytes of `.data` at 47B774 (FUN_00430100 and the engine's init at 408A21).

**v2.35** (ONE☆BOKU's one.EXE, 2005, not packed; table Data/ScnOps/ops_v235.tsv): laid out as
v2.39 (DECO.EXE): the interpreter FUN_0041BB40 takes the slot (the current one at 718E18), the tasks
0x44 bytes from 713744, GetVar 40F260, SetVar 40EB60, GetVarAdr 40F080, any other opcode 2 at 41D1B0:
`ScnTools opscan one.EXE 41bb40 41bbbb 0 41d1b0 40f260 40eb60 40f080 <out> 0 None None 713744`
gives 555 opcodes, v2.34's with the same operands but for 0046-004A, 00AA-00B1, 045C and a few more
new, and 007D-0080 gone. Its music has one stream as v2.34's, so 2.35 is one of the old engines
(ScnVm.OldEngine: below 2.36). CC Hospital's CCH.EXE (2006, `.riox` over `.text` alone: 0x638E0 bytes
at 401000, the key from 0x0BA84018, the CRC 0x7528E2CE) is v2.37 (`opscan 41cbf0 41cc73 0 41e3d1
4100a0 40f9a0 40fec0 ... 727fb4`: ops_v237's 568 opcodes and 0A64 / 0A65, which its scripts do not
use); its START runs `004B` (0x41DD72: the main loop's Sleep after the window's messages, from the
.INI's CPUSleepFor; `004A` reads whether the pause every n instructions is on, `004C` the ms).

The old engines' clock (`03BD`) read again where it was read already in a frame waits for the next
frame (their polling loops), but read at another place in the same frame it gives the same time:
Puri-Puri's START (v2.34, 0x2A185 / 0x2A18A) reads it twice in a row and waits until the two agree.
The mouse (`0456`, `0458`), the other clocks (`03BC`, `03B6`), a movie's state (`05B9`) and a
stream's (`06E8`) read again by a task in one frame wait for the next too: Calendar Girl's staff
roll (v2.02, STAFF.SCN 0x1625) loops on `06E8` alone, with no wait, until its music ends.

**v2.34** (Ao no Juuai's aoj.EXE, 2005, not packed; `ScnTools opscan aoj`, table Data/ScnOps/ops_v234.tsv):
the tasks are a global array, not a context register: FUN_0041e5c0 takes a slot, its script
pointer is at 71E0E4 + slot * 0x44 (the current slot at 7237B8), the opcode is read at 41E5E2
and dispatched from 41E5F5 through compares and byte-indexed jump tables to `jmp` into handlers
that are functions of their own; GetVar 40D700, SetVar 40D000 and GetVarAdr 40D520 take &pc on
the stack; an invalid opcode returns 2 (41F32B). opscan follows that with a new mode, the
script pointer's global address (PcGlobal): any access at that displacement, and [r] for a
register lea'd from it, is the script pointer, and a function given &pc reads through its
first argument. 543 opcodes, 526 handlers; 534 of them numbered as in v2.47, 523 of those with
v2.47's operands (the variable-length ones as ScnOpcodes' overrides read them). The 11 that
differ do: music has one stream (0686 file, 0687, 0688 none, 0689, 068A, 068B: one operand
fewer, no stream handle), 055A takes one operand and 055B none, 04BD 11, 04EC 9 and 0B7D 13.
New in v2.34 only: 007D-0080 (3 operands each), 060E-0610 (none), 0614 (one), 077B (four).
Ao no Juuai boots with it and stops at 0A28 (frame 0): an opcode every version has (one
operand, a string copied to 722B5C) that the GRAND†CROSS games never use.

**v2.33** (Cleavage's CLEAVAGE.EXE, 2005; Vanquish's VANQ.EXE is the same build; table
Data/ScnOps/ops_v233.tsv): laid out as v2.34 (`ScnTools opscan CLEAVAGE.EXE 41e4f0 41e525 0
41f27c 40d6b0 40cfb0 40d4d0 ...`), 542 opcodes, v2.34's but for 06EC, which it lacks.

**v2.31** (Kateinai Choukyou's KATEI.EXE, 2004, not packed; table Data/ScnOps/ops_v231.tsv): the
interpreter is FUN_00417340 (the slot as its argument, the current one at 69BB80), the tasks 0x40
bytes from 6968B4 (their script pointer), GetVar 40B020, SetVar 40A980, GetVarAdr 40AE40, any
other opcode 2 (417FDE): `ScnTools opscan KATEI.EXE 417340 41736d 0 417fde 40b020 40a980 40ae40
<out> 0 None None 6968b4`. 481 opcodes, every one of them v2.33's; opscan reads the jumps
(01F4, 01FE, 01FF, 0209, 0212, 0213, 0259, 0263) and 03CF without the offsets before their
operands, which they have as in v2.33 (the scripts decode only so), so the table takes v2.33's
operands for them.

**v2.30** (EDEN ~FINAL~'s EDENF.EXE, 2003, not packed; table Data/ScnOps/ops_v230.tsv): laid out as
v2.31, the opcode read in the interpreter itself (FUN_00416E40: the slot as its argument, the current
one at 698340, the tasks 0x40 bytes from 693074, their script pointer first), dispatched from the
`and eax, 0FFFFh` at 416E6D by compares and byte-indexed jump tables to `jmp`s into handlers of their
own; GetVar 40AD90, SetVar 40A840, GetVarAdr 40AC10, any other opcode 2 (417ADE): `ScnTools opscan
EDENF.EXE 416e40 416e6d 0 417ade 40ad90 40a840 40ac10 <out> 0 None None 693074` gives 481 opcodes,
v2.31's but for `FE11`, which reads one operand (as v2.20's); the jumps and `03CF` take v2.31's
operands, which opscan does not see in these builds either. Chain Trap's CTRAP.EXE (built 2003-06, the game out
in 2004; RIO.INI v2.30 too) is an earlier build (the interpreter at 416C60, GetVar 40AC80, SetVar 40A780, GetVarAdr 40AB30,
invalid 4178F4, tasks from 691104): the same table but for `0014` and `03CF`, which it lacks.

**v2.20** (EDEN IV's EDEN4.EXE, 2003, not packed; table Data/ScnOps/ops_v220.tsv): laid out as
v2.31 (the interpreter FUN_004147D0 takes the slot, the current one at 6868F0, the tasks 0x40 bytes
from 681664, GetVar 409AD0, SetVar 409670, GetVarAdr 409980, any other opcode 2 at 4153FB), but a
`pop esi` sits between the compare and the first jump of the dispatch, which opscan takes for a
handler: on a copy with that byte moved before the `and` (the same code) `ScnTools opscan <copy>
4147d0 414802 0 4153fb 409ad0 409670 409980 <out> 0 None None 681664` gives 445 opcodes, v2.31's
but for `0795` (no operand) and `FE11` (one); the jumps take v2.31's operands, as there. EDEN V's
EDEN5.EXE is the same build. Hachigatsu no Nostalgia's ADVLOVE.EXE and STAGE's STAGE.EXE (both
2003) are a later v2.20 build (the interpreter at 414EF0, GetVar 40A1D0, SetVar 409D70, GetVarAdr
40A080, invalid 415B23, tasks from 6826B4): the same table but for two more, `0582` (two operands)
and `0598` (three), which ops_v220.tsv has with that build's handlers.

**The engines before 2.20** (none packed; tables read the same way, the jumps given v2.20's
operands): v2.19 (Hana no Kioku 4-5-6's HK456.EXE, ops_v219.tsv, 443 opcodes), v2.18 (Hana no
Kioku 7's HK7.EXE, ops_v218.tsv, 453; Mahou no Shippo na Dai San wa's SPN3.EXE is the same build),
v2.16 (Itsuka, Dokoka de's ID.EXE, ops_v216.tsv, 430; Mahou no Shippo na Dai Ichi wa's SPN1.EXE
has the same table) and v2.15 (Shi-Ka-E-Shi's FKS.EXE, ops_v215.tsv, 429) are laid out as v2.20,
the `pop esi` in the dispatch too. v2.11 (Baby, BE's BBB.EXE, ops_v211.tsv, 395; Kanawanu Koi no
Monogatari's OWD.EXE lacks two of them, 07EE and 07EF), v2.10 (Hana no Kioku 1-2-3's HK123.EXE: 388,
all of them v2.11's, so v2.10 takes ops_v211.tsv) and v2.02 (Calendar Girl's CG.EXE, ops_v202.tsv,
374) have an `add esp, 4` there instead, moved before the `and` the same way, and give a bad opcode
2 at the end of a jump table (HK123 415236, CG 41414C). From one version to the next a few opcodes
come and go (v2.18 has 23 more than v2.16, the 13-operand 0B73-0B85 are v2.15 to v2.18 only); every
opcode two of them share has the same operands, but for `0154` and `0158` (one operand fewer in
v2.15 and v2.16). The disassembler (and the player, ScnVm.OldEngine) read 04BD as v2.34 does and
names up to their first `}` for every engine before 2.35.

The old engines' own opcodes (ScnVm.OldEngines.cs, from EDEN4.EXE): `0474` / `0475` slot: the slot
the left / right mouse button starts at once (the window procedure, 0x41B7BF / 0x41B874 ->
FUN_00416520); `0138` / `0139` name: the flag file read / written (5,008 bytes: s[0..999] and
a[0..999], then 8 zero bytes) and `013A` / `013B` name the system flag file (4,008: b[0..999]),
"Not Flag file." / "Not System Flag file." for a file of another length; with `0136`'s switch on
each byte is XORed with a key from rand() and 0xF4, the key ^ 0xB1 and a sum of the bytes ^ 0xD3,
XORed with 0x4BC57D21, after them (FUN_00403320; FUN_00403380 undoes it and does not look at the
sum); `02E9` v: the task's data pointer; `03CA` / `03CB`: QueryPerformanceCounter / Frequency; `050C`
x, y, from, fx, fy, w, h, to, tx, ty, ms, flags: 050A on a rectangle (FUN_00406A20); `053C`:
ScrollWindowEx; `0119` folder, name: a file of the archives copied out (Itsuka, Dokoka de's
present\); `0191` name: a function of the library `0190` loaded, called with the addresses of b[],
a[], s[], f[] and the stack (Itsuka's SUBLIB.DLL!GetFreeDiskSpace: the free bytes into b[990],
b[991]); `0A3D` folders: more folders whose archives are looked in (another game's install folder,
from the registry); `08A2` / `08B6`: CreatePopupMenu / TrackPopupMenu, the Foster games' right-click
menu (kept as handles, as the window menu is). Through `01A4` Hana no Kioku 4-5-6 calls user32's
DrawMenuBar and ModifyMenuA, Nagagutsu wo Haita Deco GetSystemMetrics.
v2.02 reads `02DA`'s third operand (wvsprintf's argument list) with GetVarAdr (CG.EXE 0x40AED0):
Calendar Girl gives the variable, not its address; v2.10 on read its value. Hana no Kioku's START
waits 4 ms in a loop of `03CA` reads that never yields (0x08B3E): the player's counter goes on by
100 us at each read. `0084` draws a whole text in one loop (aoj.EXE 0x40EA73), a character delay of
an earlier `_w` waited out in real time; the scripts' clock stands within a frame, so the player
turns the waits off for it.

**v2.44** (Yokorenbo's YOKOREN.EXE, 2008, not packed; table Data/ScnOps/ops_v244.tsv): laid out
as v2.45's (`ScnTools opscan YOKOREN.EXE 41cca0 41ccfc 41ccc3 422d96 412630 4120f0 4124a0 <out>
41cd4e EBX EDI`, the addresses found by matching Chuuchuu Nurse's functions' first bytes): 661
opcodes, v2.47's operands but for `04EC` (nine, as v2.34's), with nine v2.47 lacks (0576, 0577,
060E-0610, 0614, 077B, 09F7, 0A01; five of them v2.34's too) and without 52 of v2.47's.
**v2.46** (Hana to Otome ni Shukufuku o's HANAOTO.EXE, 2009, `.riox` as v2.45's): 687 opcodes,
every one of them v2.47's with the same operands, so v2.46 uses ops_v247.tsv as v2.45 does.

**v2.37** (Yoyogi Hitozuma Senmon Gakuin's YODUMA.EXE, 2006; table Data/ScnOps/ops_v237.tsv):
encrypted as v2.45's, by a `.riox` stub over `.text` alone (0x57630 bytes at 401000, the key
from 0x0A1DC0F8, ~crc 0xA08BD6C8, then 457FDE). Decrypted, its interpreter is laid out as
v2.45's (a context register, handlers inside the interpreter's function): 568 opcodes, v2.47's
operands but for 04EC, 055A and 055B, which are v2.34's, and five of v2.34's that v2.47 lacks.
Its handlers are the newer ones too: below 2.35 (`ScnVm.OldEngine`) the player takes v2.34's
handlers where they differ (a task wait ends the frame, names are read up to `}`, `051E`
invalidates); v2.37's scripts read the clock twice in a row expecting the same value (`03BD`), as
the newer engines give it.

**v2.39** (Nagagutsu wo Haita Deco's DECO.EXE, 2007; table Data/ScnOps/ops_v239.tsv): `.riox` as
v2.45's (`.text` 0x65580 bytes at 401000, then 0x27000 of `.data` at 46D000). Decrypted, it is laid
out as v2.34 (aoj.EXE): the interpreter FUN_0041D7D0 takes the slot (the current one at 77D26C),
the tasks 0x4C bytes from 77737C, GetVar 410B80, SetVar 410490, GetVarAdr 4109A0, any other opcode
2 at 422A94: `ScnTools opscan <decrypted> 41d7d0 41d81b 0 422a94 410b80 410490 4109a0 <out> 0 None
None 77737c` gives 579 opcodes, v2.37's and 11 more (013C, 013D, 03C2, 04DD, 04DE, 055C, 055D,
0576, 0577, AA82, D382), the jumps with v2.37's operands, 055A and 055B with v2.47's (5 and 8).
Sabae no Ou (v2.36) and Deco use opcodes the later games do not: `0064` l, t, r, b / `0065` v, the
box and the bytes of the character just drawn, for the record's after-character slot (aoj.EXE
0x40E330 / 0x40E3C0: the text step keeps them at 0x4F7EF4 just before it runs the slot); `007A` x,
y, left, the record's position (FUN_00427320: the record's dwords 0x5A, 0x5B and 0x59); `00AA` /
`00AE` r, g, b, its text / background colour (the bytes at 0x144 / 0x14D, colour flags 1 / 2);
`06EB` s, v, how long a stream has played in ms (FUN_0043F880, -1 without one); `077C`,
SetWindowPos.

Of the 704 opcodes both builds know, 699 have the same signature; 0x02DB (varargs, overridden),
0x04E7, 0x05D5, 0x05D6, 0x0C30 differ (Oreimo is the older engine). Either table decodes Oreimo's
SRC_MAIN identically; use the game's own table when one exists.

Decoding coverage of Oreimo's SCN: LAUNCH 100 %, PLAUNCH 97 %, EFCLIB 95 %, SRC_MAIN 83 % (rest is
data), START 54 %, TOPMENU 56 % - START and TOPMENU still have unhandled special instructions.

## 5. A game's flow: SRC_MAIN.SCN (Oreimo Plus as the example)

1. Start: `b[250]` (scenario number) indexes a 40-entry address table - resumes a saved game.
2. Run a TXT: set `filename = "p\oreXX.txt"`, `msg_no`, `msg_gno`, `save_no`, then `gosub 240`.
3. `ore01.txt`, then the menu: `callmod 203` with the 8 choice texts (頑張って考える, 公園に行く,
   コンビニに行く, 桐乃の学校を見学, 桐乃の部活を見学, ラブホに行きたい, レンタルルームへ, アキバへ行く);
   `a[780]` is the bitmask of routes already played (the menu shows only the rest), the
   result `g$sel` goes to `a[990]`, `eval "_D780|(1<<_D990)"` marks it, `switch` jumps to the route.
4. Each route runs `oreNN-01/-02/-03.txt` and returns to the menu. Routes 04, 06, 07 have a
   choice 中に出す / 外に出す after `-02` leading to `-02b` / `-02c` (`-02d` also exists).
5. When `a[780] == 255`: `ore10.txt` (ending), then back to `topmenu.scn`. The staff roll is
   part of `ore10.txt` itself (`e\staff_1-5.s25` with `$WAIT` and the music `m\oreplus_02`,
   then a click wait). The staff roll code in SRC_MAIN (L_02080: `staff0-5.s25`,
   `vor0x.ogv`, "staff.asm") is never called: it is a template shared by the engine's games.

## 6. The player

OpenShiina runs the game's own SCN files (START.SCN, TOPMENU.SCN, EFCLIB.SCN, SRC_MAIN.SCN, ...)
in an interpreter of the engine's bytecode (section 10), so every screen, effect and menu is the
game's own. It is split in two projects:

- `OpenShiina.Core` (`net10.0`, no WPF): archives and decryption (`Archives/`), decoders
  (`Formats/`), the game folder (`Game/GameData.cs`, `PlayerFolders`), the SCN interpreter with
  its embedded x86 code (`Scripting/`). The platform supplies the window, input, sound and fonts
  through `IScnHost`, `IScnSound`, `IScnMusic`, `IScnFonts`, `IScnShapes`.
- Both players run the interpreter on a thread of its own (Core `Game/GameThread.cs`), one
  engine frame per frame the window draws (and at least one every 1/60 s), and take the picture
  as BGRA; window events and messages (focus, Alt+Enter, keys, mouse buttons, the wheel) are
  queued for that thread, the title and the game's end posted back. Slow frames no longer hold up
  the window's input, moving or resizing. They show the window's picture (ScnVm.Window: what
  WM_PAINT has put there, see section 10), not the display surface. The X button sends WM_CLOSE to the scripts first
  (`GameThread.RequestClose`): the window closes when they let it (START saves its system data
  then), and at once when the game no longer runs or on a second try before they answer.
- `OpenShiina.App` (Avalonia, every platform) with the head `OpenShiina.Desktop` (Windows,
  Linux, macOS): `GameSession` holds the GameThread and the host;
  `GameView` shows the picture scaled and passes on keys, mouse, touch (a tap counted in the
  game's frames, not ms, so a slow phone's scripts see it: the pointer there for 2 frames, then
  the button down for 2; a finger held still 0.3 s holds the left button), the wheel and joystick 0
  (`SdlJoystick`: SDL3's first joystick, axes 0 / 1 and buttons 1 / 2, polled each frame the
  window draws) (`InputState`, Windows virtual keys; `0457` moves the system pointer with `PointerWarp`: SetCursorPos, XWarpPointer,
  CGWarpMouseCursorPosition, none on Wayland and phones, where the scripts see the new position
  until the pointer moves); sound is the Core mixer (`Audio/ScnMixer.cs`) on SDL3
  (`SdlAudioOutput`); text is `SkiaFonts`: GDI's font calls on SkiaSharp, with a Japanese
  stand-in for a missing face, measured as MS Gothic (cell = em, ascent 0.859 em, average width
  half an em); shapes are Core's `Platform/DibShapes.cs` (GDI's Ellipse, worked out from Windows' pixels).
- `OpenShiina.Windows` (WPF; retired after 0.2.0, on the branch `legacy-wpf`: what this file
  says of the WPF player is how it was): `Scn/ScnWindow.cs` lets the GameThread run a frame on each frame
  WPF renders (Rendering raised twice for one RenderingTime counts once); sound through the same
  mixer on NAudio's wave output; text and shapes with GDI (Core `Platform/GdiFonts.cs`,
  `GdiShapes.cs`, Windows only), pixel for pixel as the games. Keys, mouse buttons and the
  joystick are read as the engine reads them, when the scripts ask: GetAsyncKeyState,
  joyGetPosEx(0) (a reading kept 4 ms; after a failure, no joystick for a second), the pointer
  with GetCursorPos / ScreenToClient against the picture's place in the client area. Keys, mouse
  buttons, the wheel and Alt+Enter also go to the scripts as window messages. (Before the thread, WPF's key events and `Mouse.LeftButton`
  changed only after the frame, so with slow frames a released Ctrl stayed held.)
- **Scaling** (2026-10-10; Core `Game/PictureScaling.cs`, setting "Scaling" in settings.json).
  At a scale that is not a whole number (x1.77 in a 1684 x 1061 window, x3.6 full screen on 4K)
  nearest-neighbour makes some game pixels one screen pixel wider than others (uneven strokes),
  bilinear blurs. Sharp (the default until 0.8.9, when FSR 1 sharpened became it, as on the
  Switch): whole game pixels as far as they fit, the rest bilinear.
  The Avalonia player (`GamePicture`, its own control drawing with SkiaSharp) runs the "sharp
  bilinear" shader (SkSL: within each game pixel the sampling point is its middle, on its edges
  it slides towards the next one over 1 / scale of a pixel, so only the screen pixels on an edge
  are mixed; Skia runs it on the GPU, or the CPU); the WPF player multiplies the picture by the
  whole part of its scale on the CPU (at least 2 above x1, so the bilinear rest makes it
  smaller) and lets WPF draw it with linear filtering. Whole numbers: x1, x2... centred with
  black around (nearest). Smooth: Catmull-Rom (Avalonia), WPF's high quality (Fant). Nearest:
  as before. The pointer follows the picture's place (`PictureScaling.Placement`, in screen
  pixels). The WPF player is per-monitor DPI aware (app.manifest, PerMonitorV2): it was system
  aware, so Windows stretched its window again on a screen with another scale.
- **Upscalers and graphics levels** (2026-10-11; App `Upscalers.cs`, Core
  `Game/GraphicsQuality.cs`, settings "Scaling" Fsr / Anime4K and "FsrSharpness"). Avalonia
  only, as SkSL runtime effects on the GPU context Skia draws the window with
  (`ISkiaSharpApiLease.GrContext`; without one, or for a picture not enlarged, they draw as
  Sharp; the WPF player maps them to Sharp, `PictureScaling.ForCopy`). FSR 1: EASU (ffx_fsr1.h's
  32-bit path: 12 taps, the Lanczos-like window stretched along the edge, deringed to the 4
  nearest) to the target's device pixels, then RCAS when the sharpness is 1-10 (0.2 stops a
  step, 10 the strongest). Anime4K v3.2 Upscale CNN x2 (S): four 3 x 3 convolution layers (CReLU,
  RgbaF16 surfaces) at the picture's size, depth-to-space adding their detail to the picture
  doubled, then Catmull-Rom to the window. Each pass draws into a surface kept by name (made
  again when the size or the GPU context changes); the result is kept until the picture, the
  size or the setting changes. A builder per shader is kept for good: an `SKRuntimeShaderBuilder`
  owns its effect, and one left to the finalizer freed the static effect (crashes in
  `sk_runtimeeffect_get_uniform_byte_size` after a minute); the child shaders made from GPU images
  are disposed on the render thread after each pass. The settings show levels (Potato: nearest,
  Low: sharp, Medium: FSR without sharpening, High: FSR sharpness 8, Max: Anime4K; Custom when
  the advanced settings match none) and the rest under Advanced graphics. Checked on Bitch
  Nee-chan's title (1280 x 720 to 1920 x 1017, Intel UHD): 60 fps in all three, about 75 MB
  (FSR) and 135 MB (Anime4K) more than Sharp.
- Both players start on a home screen of the games added (Core `Game/GameLibrary.cs`:
  library.json in the player folder with each game's folder, scheme name, .exe and when it was
  played; the .exe's icon read by `Formats/ExeIcon.cs` from its PE resources, without Windows):
  Avalonia's `LibraryView`, WPF's `LibraryWindow`. A folder on the command line plays at once.
- Both players open one sound output for the whole game (`ScnMixer`, 44.1 kHz stereo; sound
  buffers and music streams are voices of it). Opening a WaveOutEvent per sound took 17-33 ms
  (107 ms the first time) on the window's thread and made every hover sound drop frames.

An earlier player (2026-10-03 to 10-07, "Play Story", `OpenShiina.exe --story`) rewrote the
story engine in C# instead: StoryPlayer, ScnMachine (SRC_MAIN only), StageMath, its own WPF
screens. It was removed on 2026-10-07 once the SCN interpreter played Oreimo Plus through; it is
in the git history. What it found about the engine is in sections 3, 8 and 9.

## 7. Tools

Of the commands below, `opscan`, `arccheck`, `datefind`, `files` and `extract` are in today's
`tools/ScnTools`. The others (`dis`, `opcheck`, `routines`, `routine`, `routinecheck`,
`routinebench`), ScnBoot, the logs and variables under "Finding problems", ShaderBuild and the C# GPU
mode are the C# engine's, on the branch `legacy-csharp-engine`. The C++ core's own tools
are in [native/README.md](../native/README.md#tools), the variables players read today in
[player.md](player.md#environment-variables).

```
dotnet run --project tools/ScnTools -- opscan oreimoplus <OREIMOPLUS_dump_SCY.exe> ops.tsv
dotnet run --project tools/ScnTools -- dis tools/ScnTools/tables/ops_oreimoplus.tsv out.txt SRC_MAIN.SCN
dotnet run --project tools/ScnTools -c Release -- opcheck [-o <folder>] <game folder>...
dotnet run --project tools/ScnTools -c Release -- arccheck <game folder>
dotnet run --project tools/ScnTools -c Release -- datefind <game folder> [--apply <Formats.Json>]
dotnet run --project tools/ScnTools -c Release -- files <game folder> [pattern]
dotnet run --project tools/ScnTools -c Release -- extract <game folder> <pattern> <out folder>
dotnet run --project tools/ScnTools -c Release -- routines <game folder> [--like <game folder>...]
dotnet run --project tools/ScnTools -c Release -- routine <game folder> <module> <offset> [--like <game folder> <module> <offset>]
dotnet run --project tools/ScnTools -c Release -- routinecheck <game folder> <module> <offset> <l[] spec> [cases]
dotnet run --project tools/ScnTools -c Release -- routinebench <game folder> <module> <offset> <l[] spec> [runs]
```

The steps of trying a new game with them, and `tests/newgame.ps1` that runs them all:
adding-a-game.md. `arccheck` checks every S25, TXT and Ogg file of a game's archives with its
scheme and says which use DecodeBin's date; `datefind` works that date out (section 1,
"DecodeBin's date"); `routines` lists the x86 routines the scripts call (`0276`) with their
signatures and C# versions, and matches those without one against other games' by their shape
(the instructions without their numbers); `routine --like` shows where two differ;
`routinecheck` runs a routine's C# version and its x86 code (ScnVm.RunRoutine) on random input
and compares every byte, for routines no run reaches; `routinebench` times a routine's C# version
(the same spec, its ranges drawn once; OPENSHIINA_THREADS=1 for one core), for trying a change in seconds.

`opcheck` (ScnTools/OpCheck.cs) reads every SCN of a game's archives, disassembles it with the
player's own opcode table for the game's engine version, and lists the opcodes ScnVm has no
handler for (ScnVm.HasHandler) and the DLL functions of 01A4 it does not do (ScnVm.HasDllFunction),
with where they are; `-o` writes the disassembly. A handler that is there but wrong in a case
does not show.

Finding problems:

- **crash.log** (save folder): on a script error both players append `ScnVm.CrashReport`: the
  module and offset of the address, whether the code there is still as loaded (the changed
  bytes), the task's module, base, pc and previous instruction, and the 64 latest embedded
  routine calls with their l[0..13], marking those that point into the damage. ScnBoot prints it.
- **stall.log** (save folder, both players): a frame that runs over 5 s gets where the
  interpreter is and the instructions it ran most in the next 2 s (GameThread's stall watch).
- **OPENSHIINA_PERF** (`Game/PerfMeter.cs`, both players): frames a second and the slowest frame
  in the title (on unless `0`); `log` also writes perf.log every second (slowest engine and
  picture times, main-loop rounds, heap in use, the costliest opcodes, C# routines and x86
  routines); timing every opcode halves the interpreter's speed. OPENSHIINA_X86JIT=0 keeps
  embedded x86 on the interpreter; OPENSHIINA_DATA moves the save folder (tests);
  OPENSHIINA_JOYPAD=0 hides the joystick from the scripts, =ini follows RIO.INI's Joypad.
  OPENSHIINA_PAINT=surface shows the display surface every frame instead of the window's
  picture (ScnVm.Paint), to tell a drawing problem from a repainting one.
  OPENSHIINA_TRACE=draw keeps the latest 200,000 drawing events (text started and where it
  ended, 0078, 04C4 / 04C5, 04C6, 04E2, 04F6, 07D0 and every rectangle invalidated, WM_PAINT,
  the window messages and what the message slot of 07E4 answered, with frame, round, slot and
  offset) and writes them to draw-trace.log in the save folder when the game closes
  (ScnVm.Trace.cs).
- **ScnBoot** (`tests/OpenShiina.ScnBoot`, `scnboot [folder] [frames] [picture folder] [every]`,
  60 frames a second of virtual time): SCNBOOT_PRESS="frame:vk[:frames],...",
  SCNBOOT_MOUSE="frame:x,y[:buttons[:frames]];...", SCNBOOT_SURFACES=1,2 (save more surfaces),
  SCNBOOT_INI="Key=value;..." (RIO.INI as the scripts read it, e.g. MovieMode=2),
  SCNBOOT_TRACE="from:to" (time and main-loop rounds of each frame), SCNBOOT_JIT=0|sync,
  SCNBOOT_JOY="frame:x,y[:buttons[:frames]];..." (joystick 0, 0-65535, read whatever RIO.INI says),
  SCNBOOT_WHEEL="frame[:-],..." (a notch away from / towards the user), SCNBOOT_CLOSE=frame
  (WM_CLOSE; presses and clicks are sent as window messages too), SCNBOOT_FOCUS="frame:0|1,..."
  (focus lost / back), SCNBOOT_HOT="from:to" (every instruction run in those frames, by module
  and offset), SCNBOOT_FILE="name=file;..." (a file of the archives read from a file on disk
  instead, e.g. a test scenario as REM00_00.TXT; the game folder is not touched); frame_NNNN.png is the window's picture (ScnVm.Window), _sK the surfaces asked for,
  SCNBOOT_VERIFY_NATIVE=1, SCNBOOT_PROFILE=1, SCNBOOT_STALL / SCNBOOT_STALL_REPORT (section 10),
  SCNBOOT_GPU=1 (the GPU mode; with SCNBOOT_VERIFY_NATIVE=1 the GPU's bytes are checked against
  the x86 code), SCNBOOT_GPUCHECK=cases (GpuCheck.cs: every GPU kernel against the CPU code on
  random pictures and rectangles, byte for byte, then the time of a large case each way; runs no
  frame).
- `tools/ShaderBuild`: compiles the GPU mode's GLSL compute shaders (src/OpenShiina.Gpu/Shaders,
  *.comp) to SPIR-V (*.spv, kept in the repository and embedded) with shaderc.
- **The GPU mode** (`IScnAccelerator`, `src/OpenShiina.Gpu`; 2026-10-07): Vulkan 1.0 compute on
  the best real GPU (discrete before integrated, never a software one). A C# routine keeps its
  tables and its reads and writes of the scripts' memory, gathers what the shader needs straight
  into mapped buffers (host-visible, cached: on a desktop card the shader reads them over PCIe,
  cheaper than the CPU writing into the card's memory) and writes the output back. Kernels
  (Shaders/, one invocation a destination pixel): `scale` (scale32 and scale16; the MMX code's
  16-bit sums wrap, and sums modulo 65536 do not depend on their order, so the bytes are the
  same), `enlarge16`, `subpixel32` (with its unpacked edge pixels), `rotatezoom` (0574; the
  64-bit steps in 32-bit halves). Each routine chooses CPU or GPU by timing its first large calls
  both ways (ScnVm.Accelerator.cs; perf.log says what it chose): on an RTX 2070 against 6 cores,
  1280 x 720, scale32 6.0 / 2.1 ms (CPU / GPU), scale16 6-8 / 2-3.5, enlarge16 1.1 / 2.4,
  subpixel32 1.0 / 2.9, 0574 1.5 / 4.5: routines that only mix a few pixels lose more to the
  copies over PCIe than they gain (a phone's GPU shares the CPU's memory). For the CPU mode too,
  enlarge16 and 0574 now share their rows out between the cores (2.5 -> 1.1 ms, 2.7 -> 1.5 ms;
  0574 row by row as before when its source and destination share memory).
- **The compositor on all cores** (04C4 / 04C5, ScnVm.Sprites.cs): the sprites stay in order,
  but each row of a frame goes into its own destination row, so a large frame's rows are shared
  out between the cores (per-thread row buffers). The pictures of
  ScnBoot runs are the same as before (Re: Rem Plus's zoom, 109 frames; Oreimo's park route to
  frame 8000, 161 frames), the compositor's time 5.6 -> 2.1 s and 5.5 -> 3.1 s. The GPU would
  have to take whole surfaces there and back for each call, as the pictures live in the scripts'
  memory, so it stays on the CPU.
- **More of the time found by SCNBOOT_PROFILE** (2026-10-08): `010E` (a file exists) decoded the
  whole file to know (64 ms for some of Re: Rem Plus's); it asks the archive's index now, as
  `0158` does. `04F6` / `0500` (BlendRows, two surfaces mixed in a fade) went row by row through
  local functions: tight loops now, the rows on all cores where no row reads what another
  writes (the source the destination itself or apart from it), 6.1 -> 0.9 ms at 1280 x 720
  (600 random cases the same as before, sources a few rows off the destination among them).
  The key stream XOR of 9 games' START (Oreimo 75C3D: 0xD94A4 dwords, a count of each game) is
  found by its bytes with the count left open and runs as C# (`xorstream`, 21 -> 3 ms a call;
  SCNBOOT_VERIFY_NATIVE on Oreimo's park route). `0294` with a slot that is "0276 compare16 / end
  f[0]" (Re: Rem Plus, Maki Fes!) compares in C# and leaves the slot as its last run would
  (l[0], l[1], f[0], its end): the same sorted table, 0.65 s -> 80 ms at start. `06D6` looked
  slow in ScnBoot only: its test host measures each piece of music with NVorbis; the players
  only read the file.
- **From a Galaxy S7's perf.log** (Exynos 8890, Mono, 2026-10-08; Maki Fes!): Release builds of
  the Android player use LLVM (6.2 -> 18.4 fps over the session with today's changes). Then:
  `CopyMemory` (04E2's rows, 02C6) made a buffer a call - page to page now (`MoveMemory`: exact
  memmove, 3,000 random cases); Maki Fes! / Re: Rem Plus have v2.50's own subpixel32 (START
  850F8 / 85C68: its loop over the rows from two source rows draws one row fewer and the
  partly covered bottom row is not drawn; `Subpixel32(v250)`, 387 random cases the same as the
  x86 code; translated it took 93 ms a call there); the MPEG-1 decoder decodes a picture's slices
  on as many cores as the pixel routines take (ParallelRows.MaxParts, OPENSHIINA_THREADS: until
  2026-10-17 on all of them; ed.mpg 0.80 ms a picture on 4, 0.71 on 12, 2.11 on 1, the same bytes;
  it has about 3 slices a picture) and ToBgr24 shares its rows out (7.1 -> 2.8 ms a
  1280 x 720 frame, the same bytes on all 3,115 frames); Ogg sounds are decoded as they play
  (ScnMusic.Source) instead of all at 06B1 (100 ms a voice there; only the headers are read
  first); 051E's stretches copied a pixel through a 3-byte array (CopyPixel24 now); 0568
  (RuleBlend) goes in 64 KB parts on all cores where its inputs are the output or apart from it
  (19.4 -> 4.0 ms, 300 random cases the same). ScnBoot's pictures of Re: Rem Plus's zoom and
  Oreimo's park route are the same as before all of these.
- **The game's pace** (GameThread, PlayerSettings.FramePacing, 2026-10-08): the players ran a
  frame for every refresh of the screen (WPF's CompositionTarget.Rendering, Avalonia's animation
  frames), four times the engine's pace on a 240 Hz screen, and drew all the time. The engine's
  loop sleeps with Sleep(1) (a tick of the Windows clock, 15.6 ms), so it goes at about 60 a
  second and next to no processor while it waits. Now by default the interpreter's thread keeps
  that pace itself (60 a second, later when 002A asks to sleep longer; timeBeginPeriod(1) on
  Windows, so that 1/60 s is not two ticks) and posts each new picture (FrameReady), which the
  window draws then; "every refresh" is still a setting. Thread pool workers no longer spin for
  work (UnfairSemaphoreSpinLimit 0), and the BGR to BGRA copy of a picture is a store a pixel.
  Re: Rem Plus's title (animated, 60 new pictures a second), whole machine (12 threads): Avalonia
  11.4% -> about 3%, WPF about 3% (it was 2.7-6.6% depending on the moment).
  The original REMPLUS.EXE (through Locale Emulator) at the same title: 2.9-3.0%.
- **Against the original in a heavy scene** (2026-10-10; i7-10750H, 12 threads, 1920 x 1080 at
  96 dpi). Re: Rem Plus's prologue kiss (REM00_00 text 114: `$A_CHR,50,2,640,360,130,3000,1`)
  held at 130 %: the scripts enlarge the picture every frame (enlarge32, START 866A8). Save slot 1
  made in ScnBoot (scratch sessions/2026-10-10-measure: savedata, zoom.ps1 loads it from the title
  and clicks once, then measures the process 10 s; the original reads the save through its
  registry DataPath pointed to a temporary folder for the run). The original runs as
  administrator (no clicks or closing from another program): zoom.ps1 -Manual watches the
  window until its picture is the held zoom and counts only the seconds it stays.
  Whole machine / one core: original 1.0% / 12%; WPF 12.0-12.1% / 145%; Avalonia 12.6% / 151%
  (both 60 fps, slowest frame 6.5-8.2 ms; working sets 297-339 MB alike). Per frame in ScnBoot
  (cpuframe.ps1): 18 ms of processor for 2.6 ms of wall time; on two threads (thread pool forced
  to one worker) 13.5 ms of processor, 7 ms wall, 6 of them enlarge32 (op 0276). The original
  spends about 2 ms a frame. enlarge32 is the MMX code done on 64-bit integers (X86Ops.Pmullw,
  Paddw, Psrlw, Packuswb: four lanes by shifts and masks), tens of operations a pixel, about six
  times the MMX; Parallel.For in bands of 16 rows adds about 5 ms of processor a frame. The zoom
  itself (3 s from 100 to 130 %) is cheap (0.7 ms a frame).
- **Vectors, fewer pieces, the changed part** (2026-10-10, after the measure above).
  - enlarge32's pixels are Vector128 of 16-bit lanes (lanes 0-3 used): pmullw, paddw, psrlw are
    one instruction each, and as the values packed never pass 255 packuswb is a narrowing. The
    same numbers (enl32test: 1,195 random cases against the x86 code, none differ); a 1280 x 720
    130 % zoom 12 -> 2.6 ms on one thread. subpixel32 already did its whole pixels on vectors;
    only its two edge pixels a row use X86Ops.
  - ParallelRows (Scripting/ParallelRows.cs) shares every pixel routine's rows (enlarge16/32,
    scale16/32, subpixel32, the compositor, BlendRows, RuleBlend, rotatezoom, ToBgr24, the WPF
    whole-number copy): equal pieces of at least 262,144 pixels, at most four, else the calling
    thread. Bands of 16 rows on 12 threads cost more processor than they saved. On the held
    zoom (ScnBoot, one frame): one thread 2.3 ms processor and wall, two or three pieces 2.4
    for 1.3 ms, four 3.3 for 1.5 ms, twelve 4.1 for 0.9 ms. OPENSHIINA_THREADS sets the most
    pieces (1: everything on the interpreter's thread). ScnBoot has the players'
    UnfairSemaphoreSpinLimit 0 now, so cpuframe.ps1 measures what they spend.
  - Held zoom, per frame in ScnBoot: 18 ms of processor for 2.6 ms wall -> 2.4 ms for 1.1-1.4.
    The players (zoom.ps1, two runs each): WPF 12.0% of the machine / 145% of one core ->
    2.2-2.4% / 26-29%, Avalonia 12.6% / 151% -> 3.1-3.3% / 37-40%, both 60 fps, slowest frame
    3.0-4.3 ms; the original 1.0% / 12%. Of the WPF player's 26-29%, about 14 is the frame
    (2.4 ms at 60 a second), the rest showing it (the whole picture changes every frame there).
  - The compositor (Re: Rem Plus's first route, 12,000 frames, one thread: 04C4 24.4 -> 14.9 s,
    about 1.1 ms a call for some 950,000 pixels): runs of one colour (method 3) are filled by
    copying what is filled after itself; pixels with an alpha each (method 4, and blend
    0x40000000's, alpha through T1) go four at a time: all 0xFF (88% of them in Re: Rem Plus)
    copies the colours with one shuffle, all 0 leaves the picture, else d + ((s - d) a >> 8) on
    twelve 32-bit lanes with the 0xFF ones copied. 200,000 random rows the same as the byte
    formula (scratch drawtest). Runs average 25 pixels (copies), 148 (one colour), 637 (alpha).
  - MPEG-1: the IDCT on Vector128<double>, two outputs a vector, each the sum of the same
    products in the same order (no fused multiply-add), so the same rounding; prediction with
    the formula chosen outside the loops; ToBgr24 four pixels at a time on 32-bit lanes. The
    same bytes on every frame of four movies (Re: Rem Plus, Maki Fes!, Azu Plus; scratch
    mpegbench), decoding 11.5 -> 7.1 ms a 1280 x 720 frame (ev02_mv1), 4.2 -> 2.0 (ed.mpg).
  - The changed part only (ScreenArea): ScnVm.TakeChangedArea gives the bounding rectangle of
    what WM_PAINT and BltToWindow changed since the last call (all of it at first). GameThread
    converts to BGRA only that part and what its back buffer lacks (the area of the frame
    before), and keeps what changed since the window took a picture; TakeFrame copies that
    into the window's buffer and gives it; the WPF player writes and marks only that part of
    its bitmap (and of the multiplied one), the Avalonia player writes it into its picture's
    pixels and draws only that part into its texture (GamePicture.FrameTexture: a GPU surface,
    or a raster one without a GPU) on the render thread. Its texture read back after every
    change was the picture (Pure Love!'s title and first scene, Re: Rem Plus's first scene:
    3,976 changes, 1,687 of them a part). Re: Rem Plus's first scene waiting for a click (the
    cursor turns, a 44 x 48 part): 14.7% of one core -> 12.0% (four runs of 30 s each, 13.0-16.9
    against 10.7-14.2). SCNBOOT_AREAS=1 checks it: a copy updated only in the areas given is the picture
    after every frame (Re: Rem Plus's first route and zoom, Oreimo's park route: no frame
    missed). In Re: Rem Plus's first route a third of the frames change under a tenth of the
    screen (the text), two thirds all of it (the scenes move).
  - Checked: ScnBoot's pictures of Re: Rem Plus's zoom (105) and first route (121) and Oreimo's
    park route (61) the same as before, and of all eleven games from their title for 6,000
    frames (61 each, built from the commit before; scratch allgames.sh) the same.
- **enlarge32** (ScnVm.Enlarge32.cs, 2026-10-08): the enlarging case of the zoom and pan, Oreimo
  START 77108 / Re: Rem Plus 866A8, in 10 of the eleven games (not Ero-On!, which has enlarge16), three
  builds (v2.47, v2.49, v2.50 signatures). A table of the destination columns that mix two source
  columns (an accumulator that loses sW a pixel, weights acc * 257 / sW by scale32's reciprocal
  division; the partly covered first and last columns their own, alpha lane scaled by the part),
  then rows of five kinds (partly covered top and bottom, from one source row or two mixed;
  whole rows from one or two), each with the x86 code's MMX formulas and its quirk (a used-up
  partly covered first column makes the rows from one source row take that pixel again). Each
  build checked against its x86 code on the interpreter (150 random cases each, 899 for Re:
  Rem Plus's). Re: Rem Plus's kiss zoom in the prologue ($A_CHR 50 to 130 %): 50 ms a frame
  translated, 9 ms with the C# version (4 ms the routine; rows on all cores).
- `tools/X86Gen` (an embedded routine to C# ahead of time; X86Jit now does it at run time) and
  `tools/GdiEllipseCheck` (DibShapes against GDI, and `dump` of what GDI draws).

## 8. START.SCN / EFCLIB.SCN findings (v2.47's START, read from Oreimo Plus)

Read from START.SCN with ScnTools after fixing 0x280 (`N2V`), 0x281 (`V V N2V`, local call) and
following `op_000C id, label` (function registration) as code. Command table at 0x3B020
(name + id); dispatcher `case idx@39C96`. Handlers: L_BG 3D467, L_CHR 3E0A5, DRAW 4192D,
DRAW_EX 423F5, EFECT 42EC3, SE 454A6, EX 46E58, A_CHR 4766C, WAITA 41B0B, L_MONT 3FA48.

- **Action queue**: A_CHR / L_BG / L_CHR / EX,9 push numbers with `callmod 0,321`; `$DRAW`
  (function 312) draws, then runs the queue (323, at 637D3) into 384-byte plane records at `b[980]`.
  Per-frame update = function 220 (L_133CD).
- **A_CHR last argument (wf)**: 1 = background animation (WAITA does not wait, a click does not
  end it); 0 = normal (WAITA waits, click finishes it). `$DRAW` itself never waits.
- **A_CHR 1-6** `cycles (0 = forever), amplitude, period ms (min 30)`; phase = elapsed % period:
  1 y -= sin(pi*ph/P)*A; 2 y += same; 3/4 triangle ±A/2 on y/x; 5 y -= sin(2pi*ph/P)*A/2;
  6 x += sin(2pi*ph/P)*A/2. 0 = stop at end of the current cycle, 9 = stop now.
- **A_CHR 40** target rect, **41** source rect (1/16 px), **42/43/44** pan to rect with easing
  linear / 1-cos (ease-in) / sin (ease-out).
- **A_CHR 60-63** rule fade of a plane: 60/62 in, 61/63 out then remove; 62/63 reversed rule.
  Plane update 13DB7: trs = 511·e/d (record +332 != 0, out) or 511 - 511·e/d (in), 0 = shown.
  16D5E calls the MMX routine 796E5 on the plane's alpha with imin / imax = 0 / trs (trs < 256)
  or trs - 256 / 255, rule value m (255 - m when record +336 says reversed): m >= imax keeps the
  alpha, imin < m < imax scales it by (m - imin + 1)·(0x8080 / (imax - imin + 1)) >> 15 (bias
  0 when imin = 0), m <= imin clears it. So bright rule pixels appear first and vanish last.
- **A_CHR 100-129** = function 306 (L_674FE) type c-100; **150** = type 13 (fade out, then
  remove plane), **151** = type 19 (fade in, default 1000 ms), **152** = type 0 (plane
  cross-fade, default 500). Type table at 0x680F0: 1-3,15 slide in from (0,800)/(-800,0)/(800,0)/
  (0,-800) easing 1; 4-6,16 slide out + remove; 7-9,17 / 10-12,18 same with easing 3; 20-23 /
  24-27 easing 2; 14 / 28 / 29 = move from the current position, easing 1 / 3 / 2, default 500.
  Move easing: 1 linear, 2 = end-cos(pi t/2)(end-start), 3 = sin(pi t/2). Fades are linear.
- **A_CHR 90,plane,ch** replays sound slot ch+11 at every loop cycle (footsteps), 91 stops.
- **L_BG** `file, reset, x, y, zoom%(100)`; reset 0 clears planes 1-9. **L_CHR** 5th arg =
  function-306 type (0 = 500 ms plane cross-fade on DRAW).
- **DRAW_EX** `kind, rule, ms, hidewindow`: always blocking (click ends it). kind 0 cross-fade,
  1 instant cut, 2 rule wipe, 47 same reversed; 37/48 also rule. 4th arg hides the message window.
  Rule blend (exe 437B40): weight of new = clamp(t + rule - 256, 0, 256)/256, t 0..511 -> kind 2:
  **bright rule pixels change first**; kind 47: dark first. Soft edge = full 256 levels.
- **EFECT n** (function 217, blocking): 0/1/2 = EFCLIB 34 shake with zoom-in a = 16/32/8 px,
  offsets (0,-a) (-a/2,-a/2) (-a,-a) (-a/2,-a/2), 15 fps, 2 rounds; 12 = EFCLIB 35 zoom pulse
  crop 16z x 12z, z = 1,2,3,2,1 at 15 fps; 4 white / 5 red 50 ms flash; 3 / 6 = EFCLIB 21
  with 255: native code at EFCLIB 1E9E XORs every screen byte with 255 (negative), held 50 /
  1000 ms, then the screen saved in VRAM 1 comes back.
- **EX,9** `0,count,width` / `1,slot,file` / `2,speed` / `4`: speed = px per second, sign =
  direction (positive moves the picture right). **SE** `file, mode (0 once, 1 loop, 2 once and
  wait, 3 load only), channel` (slot = channel + 11). **MUSIC** `file, loop, fade-in ms`.
  **VOICE** `file, loop, slot, wait`. **SE_FADE** `ms, channel`.

## 9. Games of one engine version alike (survey of the eleven games, 2026-10-03)

| Engine (START.SCN) | Games | TXT command table vs Oreimo |
|---|---|---|
| v2.47 | Oreimo Plus, Azu Plus | Azu: no `L_MONT`, `WAIT_L_MOVIE` (40 commands) |
| v2.49 | Homu, Yuru, Nyaru, Rikka, Sena, Kuroneko Plus | identical (42 commands, same ids) |
| v2.49 | ERO-ON | subset (34 commands, PRELOAD renumbered) |
| v2.50 | Maki Fes!, Re: Rem Plus | 53 commands: adds `WAITSE L_DELAY FADEVOICE L_SMOVIE L_ZBG L_ZBG2 LOOP DATE DELAYRUN DELAYRESET REGMSG L_PRIORITY`; opcodes numbered apart from v2.49 above 0C30 (section 10, "Engine v2.50") |

Every scenario command used in any game is in that game's table. Beyond what the Oreimo
player handles, the scripts use:

- `L_MONT ...,m,slots` (9 games; slot lists, section 2) instead of Oreimo's `M` codes.
- A_CHR 02 / 05 (loops, formulas known), 10, 11, 20, 50, 144 (Rikka); 43 / 44 (known).
- DRAW_EX kinds 11, 16, 17, 44, 45; EFECT 16, 17 (ERO-ON), 29 (Re: Rem); `EX,10,0`; SE mode 2.
- v2.50 only: `L_DELAY` (Maki Fes 133 uses), `DELAYRESET`, `MOVIE`; Re: Rem also `FACE`, `EMOTION`.

SRC_MAIN.SCN of every game follows the Oreimo pattern (opening, route menu that hides played
routes, ejaculation choices, ending). Across the eleven games they use few instructions: mov / local / if /
goto / gosub / lea / switch / case / eval and arithmetic; TXT files run through `gosub 240`
(357 calls), menus through `callmod 0,203` or `callmod 0,270`; the rest is the staff roll's
drawing. The old story player (section 6) ran this subset with its `ScnMachine`:

- The script starts with `goto table[b[250]]` (table of code addresses): b[250] is the scene
  number set before each `gosub 240`, so loading a save (its a[] / b[] restored) or starting a
  chapter (b[250] = its scene) restarts SRC_MAIN and lands on that file, after the b[160] auto
  save request.
- `callmod 0,203,#5, mode, ?, table, kind, mask`: the table is a count byte and the option
  strings; kind 0 = text, 1 = text with the options in `mask` greyed (slot 314 at 160/255),
  >= 2 = pictures from SYSTEM.S25 400 (+10 per option; START 7031A). The answer goes to `g$sel`.
- Expressions: `_Dn` = a[n] (also the `_D` variables of the scenario files), `_Sn` = b[n],
  `_Ln` = f[n], `_Zn` = l[n], `{name}`, `shl(x,y)`.
- Drawing / staff roll instructions are skipped; the time (op 03BD) advances 100 ms per read.

### Text, choices, L_MONT (read for the old story player)

- **Message text** (style bank 0, START 22393): font `b[150]` = ＭＳ ゴシック, `_H24_X11_XZ23_Y29`
  (24 px glyphs, advance 11 half width / 23 full width, 29 px lines), white, text area from
  (126,456), 575 wide, right margin `_l` 701. Edge by `b[159]`: 0 none (default), 1 black shadow
  at (1,1), 2 outline. Speed `_w` = `b[3]` (default 2) x 18 = 36 ms per character. Kinsoku table
  `_P` at 222C4: no line start `。，、．：；゛゜ヽヾゝゞ々）〕］｝〉》」』】°′″℃￠％‰”―　・` and small kana,
  no line end `（〔［｛〈《「『【￥＄￡`. Gaiji `①...` = frames of `GAIJI.S25`; click wait icon =
  `SYSTEM2.S25` slot 20.
- **Choices** (function 203, 062A4): picture buttons in a fixed 2 x 4 grid, 391 x 86 px apart,
  plus the frame offset; played options stay visible with slot + 3 at alpha 160 and cannot be
  chosen. Text choices: slot 311 / 312 rows 100 px apart, first at
  y = 250 - (96 + (n - 1) * 100) / 2 - 48; text ＭＳ ゴシック 31 px (`_H31_X15_XZ30`), black
  shadow (1,1), centred between x 240 and 560 at row y + 32.
- **L_MONT** (function 304) queues like L_CHR (10001): its 5th argument is the plane
  transition of function 306, so an expression change cross-fades 500 ms on `$DRAW` unless
  A_CHR 152 gives another time.
- **Title** (TOPMENU.SCN): voice `d\CMA002`, `d\logo_gc` (1 s fade, 3 s), `d\white` (0.4 s),
  `d\caution` (0.6 s fade, until a click), `d\white`, then TITLE.S25 slot 0 with `m\oreplus_01`.
  Buttons (function 230) are TITLE.S25 slot groups 10 スタート, 20 ロード, 30 オプション, 80 おわる
  (slot + 1 = larger highlighted picture). After the ending SRC_MAIN loads topmenu.scn again.
- **Save / load pages** (function 247, 27D3C): SYSTEM.S25 2010 SAVE / 2011 LOAD, 2 x 5 slots with
  hit boxes 2200 (300 x 88 at 57,57, transparent) moved 352·col, 101·row; slot numbers 2300 + page
  (2309 = AUTO1-9 and QUICK); gold frame 2230 on the slot under the mouse; NEW 2220 on the slot
  saved last (b[219]); page tabs 2030 + 10·k (PAGE 1-9, AUTO; +1 highlighted, +2 current), BACK
  2170. Slots are page·10 + n; 90-98 = AUTO1-9, 99 = QUICK (QSAVE / QLOAD, no dialog). Saving
  over a slot and loading ask nothing. The message stored with a save is cut after 22 bytes + "...".
  900 = backlog page, 1000 = OPTION page. A player save is {file, message number, routes played};
  loading replays the file silently to that message.
- **Auto save** (function 197, 2DBD2): SRC_MAIN sets b[160] = 1 before every `gosub 240` except
  the opening (ore01); the message routine (3D1B1) then auto saves at that file's first message:
  slots 90-97 move down one (98 dropped) and the save goes to 90 (AUTO1).
- **Save thumbnail** (2CBF4): THSAVE.S25 is loaded as bank 26. Planes 9 down to 0: the first
  whose picture is in the table at 2D173 (141 event CGs) gives frame n; on plane 0 a playing
  movie (b[19] & 2, name b[420]) is looked up in the next table (24 `mv\*.mpg`, frame 3000 + n)
  instead. Then for that plane and the planes above, a picture of the third table (9 CGs) adds
  frame 2000 + n at (x·100/800, y·75/600). No match: the screen scaled to 100 x 75.
- **YES / NO dialog** (function 244, 231F4, argument = question slot): records bank 27 slot 0 (the
  screen), SYSTEM.S25 10 twice (black, alpha 128), the question 231 終了しますか？ (QUIT, title
  おわる) / 232 タイトルへ戻りますか？ (TITLE, only when b[167] = 0), buttons YES 220-222 at (293,229)
  and NO 210-212 at (427,229); a right click or NO returns -1.
- **Message window bar**: SYSTEM.S25 120 QSAVE, 130 QLOAD, 100 AUTO, 80 SAVE, 90 LOAD, 150 SKIP,
  140 OPTION, 110 TITLE, 190 QUIT, 180 × (hide window); +1 highlighted, +2 on.
- **OPTION page** (1000): volume knobs 1600 / 1400 / 1500 (music, voice, SE; 197 px range, arrows
  +10 / +20), ON 1820 / 1800 / 1810 and OFF +3, screen mode 1940 full / 1930 window, message
  speed 1130 高速 ... 1100 遅い (`_w` 0 / 18 / 36 / 54 ms), auto wait 1230 ... 1200, message skip
  1300 既読 / 1310 未読, TITLE 1050, BACK 1060. Engine defaults: sliders b[1] / b[2] / b[5] =
  19 / 39 / 26 of 49, speed b[3] = 2 (標準).
- **Backlog page** (900, semi-transparent): back 910, up / down 950 / 960, knob 901 between TOP and
  END; names in `_c255,240,0` (yellow). 2200 is the "NEW" frame of the newest save slot.

## 10. Running the SCN files themselves (approach 2) - opcode survey, 2026-10-06

Goal: run START.SCN, TOPMENU.SCN and EFCLIB.SCN of each game in the interpreter, as the
engine does, instead of reimplementing their behaviour by hand (sections 6 and 8). All 66 SCN
files of the eleven games were disassembled with ScnTools (Oreimo / Azu with the Oreimo table,
the others with the Sena table):

- **Opcode numbers are shared by v2.47 and v2.49** (not v2.50: see "Engine v2.50" below): the Oreimo table (v2.47, 704
  opcodes) is a subset of the Sena table (1,658); only 5 opcodes (02DB, 04E7, 05D5, 05D6,
  0C30) have different operands.
- **Oreimo's six files use 247 distinct opcodes** (START 237, TOPMENU 60, EFCLIB 50, SRC_MAIN
  51, PLAUNCH 27, LAUNCH 17). The eleven games together use 273; 234 are used by every game.
- Beyond Oreimo's set: Homu, Yuru, Nyaru, Sena, Kuroneko 1 opcode each; Rikka 2; ERO-ON and Azu
  3; Maki Fes! 22 and Re: Rem Plus 21 (engine v2.50). Running Oreimo's files covers almost all
  of the other games.
- 56 of Oreimo's opcodes were run by the old `ScnMachine` (flow, variables, arithmetic,
  strings, calls); 29 have names. The list with uses per file is `docs/scn-opcodes.tsv`.

The handlers of opcodes below 0x561 are not in the Ghidra decompile (its jump table has "too
many branches"): they are read from the x86 at the handler addresses of the opcode table, and
the functions they call from the decompile. First findings:

- `0002 slot, name`: loads another SCN module into one of the 1,000 script slots
  (executable memory, like `loadmod`).
- `000C id, label`: registers a script function (section 8).
- `0066`, `0078`, `0079`, `0083`, `00A0`, `00B4`, `00B6`: a text-file reader (per-file
  records at 0x4C7D28, current file in context +0xFF8): START.SCN parses the scenario TXT
  itself, character by character (Shift-JIS aware).
- `0032` / `0033`: clear / set a global flag (0x487F28).

### The interpreter as the executable runs it (OpenShiina.Core/Scripting/ScnVm)

- **Slots**: 1,000, each both a module and a task (context records of 0x101C bytes). Boot:
  RIO.INI `Scn=start.scn` is loaded into slot 0 and started (the built-in default name is
  autoexec.scn). `0001 slot, file` loads a file into a slot and starts it; `0002` loads without
  starting; `000C id, label` makes slot `id` run a label of the current module (its parent is
  the current slot; with bit 31 set the label is an absolute address); `000D slot` starts a
  slot from its entry; `0009 slot` resets its stack and named variables.
- **Calls**: per-slot return stack of 1,000 dwords (a push goes down). `0262 label`: push base,
  push pc, jump. `0267 slot` (gosub): the same, then run the slot's code (base = its module).
  `026C`: pop pc, pop base. `026D n`: the same, then drop n values. `0283 result, slot, #n, args`
  (callmod) / `0281 result, label, #n, args`: frame {result address, args (first argument at the
  top), n} in the context, then like gosub; `0280 #n vars` takes the arguments, `0285 v` stores v
  into the result address and returns.
- **Variables** (GETV / SETV / GETADR at 414E30 / 4148E0 / 414CA0): g, b, a arrays and s byte
  flags are global; f is 1,000 dwords per slot; l is on the slot's stack at the stack top +
  index (`0316 n` salloc / `0317 n` sfree move the top); named variables live in per-slot scope
  tables (`03CF local #n names`, `#0` leaves the scope; `03CE global`), `{name}` falls back to a
  global. Odd operand kinds dereference; flag 0x80 adds the base of the running module; a string
  operand's value is its address; 0x11 is an expression.
- **Scheduler**: every frame each running slot (flags bit 0, not 2 or 8) runs until it yields:
  after `0034` (the frame wait), after every instruction while `0033` is in force (`0032` ends
  it), after the instruction budget, or when a handler returns 1 (quit) / 2 (script error).
  `0000 v` ends the task; a non-zero v quits.
- **Expressions** (rio/Calc.cpp, FUN_00403340): doubles; `+ -` bind loosest, every other binary
  operator shares one level, left to right; `,` sequences; assignments `= += -= *= /= %= &= |=
  ^=`; `?:`. Terms: numbers (decimal, 0x, fractions), `_Xnnn` (exactly three digits: D = a, L =
  f of the slot, M = g, S = b, Z = l) with suffix f / i / o (float bits, signed, plus the slot's
  module base), `{name}`, the calculator's letter registers (double arrays, `dim(A[n])`) and
  sin asin cos acos tan atan atan2 sqrt int rnd rand pow fabs abs log ceil floor shl shr sar
  RGB min max peekb peekw peek dim -( !( ~(. Oreimo uses rnd, sin, RGB, sqrt and - + * / | &.
- **Core opcodes read so far**: 01F4 / 01FE / 01FF if with unsigned / signed / float compare;
  0212 offset, n + 0213 counter, target (a counted loop that keeps its counter in the code);
  0398 xor, 039D rotate left; 0302-030B load / store dword, byte, word, with offsets; 02C6
  memmove, 02C7 memset; 02D0 strlen, 02D1 strcpy, 02D3 strcat, 02D4 strcmp, 02D6 stricmp;
  02E4 / 02E5 / 02E8 a per-slot data reader; 03AC rand() % n, 03AE srand (MS C runtime rand);
  03BD time in ms; 03B7 / 03B8 local date / time; 03D0 leave scopes; 02EE / 02EF save /
  restore the 0033 flag; 001E / 001F set / clear task flag 4; 03DE "expression", mode,
  result: mode 0 stores the value as an int (truncated), mode 1 as the bits of a float, which
  START reads back with `_Xnnnf` (the phase of the A_CHR 1-6 loops, eased slides and pans, the
  1/16-pixel positions: 86 of its 231 evals).
- **Input**: 03E8 key state of a virtual key; 03E9 button mask (keyboard and joypad); 03EA the
  same with key repeat; 03EB mask waits for buttons.
- **Embedded x86** (`0276 label`): calls machine code inside the module with a pointer to
  {b, a, s, f of the slot, the stack top}. Oreimo has 19 such routines (17 in START, 2 in
  EFCLIB): 75A84 CPUID (bits: 1 Intel, 2 AMD, 10h MMX, 20h SSE, 40h SSE2, 80h SSE3, 100h SSSE3,
  200h SSE4.1, 400h SSE4.2, 800h SSE4a; stored in gCPUID), 796E5 the MMX blend of rule fades,
  EFCLIB 1E9E the negative; the others are still to be read. They work on picture buffers in
  script memory, so they have to be reimplemented one by one.

### Start-up of START.SCN (as ScnBoot runs it, 2026-10-06)

- Checks: engine version `03C0` (247), window size `09F6` (RIO.INI 800 x 600), colour depth
  `09E2` (GetDeviceCaps BITSPIXEL >= 16), DirectDraw `06C2` / DirectSound `06A4` ready, no other
  copy running (`07B2` FindWindow), `D382` / `AA82` switches (AA82 enables file writes; the
  engines before v2.44 have no AA82 and always write, as the player does for a table without it).
- Azu Plus also checks the executable: `03C2 v` gives 0x13B41BC, a checksum the engine makes at
  start (FUN_004374D0 / FUN_004085C0: checksums of its code, its "riox" section and its version
  resource), and START 0x002F0 stops with "Program Revision Error" unless v ^ 306723180 is
  1804523910 (or when bit 0 of 0x487F24 from `03C0` is set). Each game's START has its own value
  (Chuuchuu Nurse's: -462117567, section 4 "v2.45"): OpenShiina gives the unchanged executable's
  checksum by game (`ScnVm.Game`, the scheme's name; ScnVm.System.cs), Azu Plus's for a game it
  does not list. Can Fes! also reads its executable whole (kernel32 GetModuleFileNameA: the
  .exe's name in the game folder, from GameMap) and compares it with a copy in CANFES_D.WAR.
- Registry (`00FA` key, `00FF` exists, `00FE` string, `00FD` number): HKCU\software\<brand>\
  <title> (GrandCross for the eleven games), DataPath (the save folder; START appends `oreimoplus_save.bin`) and InstMode (0 - one
  install choice in SETUP.INI). OpenShiina emulates it: DataPath is the host's save folder.
- Settings: `0104 "RIO.INI"` then `0107 section, key, v` = GetPrivateProfileInt (default = v).
  Keys read: FullScreen, WideMode, SSE2, MovieMode, KeyRepeatDelay / Speed, CacheSize(NA)...
- System save: `010E` exists, `0154` open (offset, size, packed size, handle), `0156` read,
  `0155` close, `0158` size, `0123` delete, `00D2 buffer, n, file` write. A file of the wrong
  size is deleted and START starts from defaults. The file is unpacked by embedded routine 75C3D.
- Surfaces: `0546 n` makes surface n the window size (descriptor at 0x7DDF90 + n * 0x2C:
  HBITMAP, HDC, pixels, BITMAPINFO, palette, flags | 2, DirectDraw surface, width, height, bpp,
  pitch), a top-down DIB of RIO.INI `Bpp` bits (default 24: BGR, pitch 2400). Oreimo makes 2, 3,
  4, 7, 8, 20, 21; the engine itself makes 0 to RIO.INI `Vram` - 1 (default 2) at start-up:
  0 is the screen (0x13B43E4 = the shown surface), 1 the composed picture. `04B5 n, count` / `04B6 n`: tables of
  32-byte entries at 0x7DC938[n].
- `0500 level`: surface 0 = surface 1 at a brightness (0 black, 255 copy, else FUN_004396F0:
  with MMX, (v * (level * 256 / 255)) >> 8 per byte in 8- and 4-byte blocks, bytes outside them
  by the table level * v / 255; 256 or the last level again: nothing).
- Window events: each runs a slot to its end (FUN_0042BF60): WM_TIMER the slot of `0AF0`
  (Oreimo 193, every 100 ms from `0AFA id, ms, v`; `0AFB` KillTimer), Alt+Enter `0794`
  (252), focus back `076C` (253: music on, play time counted again), focus lost `076D` (254:
  music paused; 0x488090 runs in WM_ACTIVATEAPP's active branch, 0x488094 in the other - they
  were swapped here until 2026-10-07, so music stopped when the window got the focus back),
  the players count a minimised window as not in front (Windows can activate it again while
  minimised; the original then gets WM_ACTIVATEAPP false as the next window is activated) and
  take the focus from the activation events themselves, since IsActive is not always up to
  date while they are raised (coming back to the window left the game paused),
  WM_CLOSE `078A` (255), and
  every message first `07E4` (248; see "Window messages" below). `00DD` mounts each WAR archive; `0A8D` detaches the IME.
- The main loop is not tied to frames: it pumps messages and runs every task once per round
  (`0033` makes tasks yield after every instruction, `0032` ends that); pictures reach the
  window only through the drawing opcodes.
- **The main loop as REMPLUS.EXE runs it** (v2.50, 2026-11-22). WinMain (0x441A8F) calls
  0x432710 when RIO.INI's `ScriptThread` is 0 (the default; else a thread of its own, 0x4413D0,
  runs it while the window's thread waits in GetMessage): rounds for ever, each over the slots -
  a sleeping one (flag 2, `0028`) is woken when its time is up, one with a text step (flag 8)
  takes a step, a running one (flag 1) goes into the interpreter 0x4297D0, which runs it until
  `0034`, or one instruction while `0033`'s flag (0x4C21E8) is set, or `Turbo` instructions
  (0x4C2394, RIO.INI or the command line; 1 when not given). After each round 0x4137E0 empties the
  message queue (PeekMessage / Dispatch; WaitMessage while the window is behind with Background
  0) and sleeps `CPUSleepPM` ms (0x4C2390: RIO.INI, `004B` sets it, `004C` reads it; 1 when not
  given); `0034` does the same (0x425B10), so a task's loop that yields goes round about once a
  millisecond with the CPU asleep most of the time. The window is painted by WM_PAINT where it
  was made invalid. Re:Rem Plus's START keeps GDI in a window of the game's size and picks
  OpenGL, else Direct3D, only full screen (`04E8 3, ...` / `04E8 2, 2, 2`, to stretch the
  picture): the scripts' drawing is on the CPU either way. Measured on its title (the window in
  front, 1280 x 720; the process's CPU time over the span, % of one core): REMPLUS.EXE 22-45%
  (one thread; a third of it kernel time, its Sleep and GDI); OpenShiina 0.8.6.1 with Potato and
  the CPU renderer 8.7%, with only the rows' changed bytes copied and counted as changed
  (ScnVm.Paint, PixelRows) 7.5%. Skipped with Ctrl from START to the route choice: REMPLUS.EXE
  71-85% a second, OpenShiina 40-113% (its loading on threads of its own), about the same CPU
  time in all; standing at the route choice, both about 0%. A window of another size costs
  OpenShiina more with the CPU renderer: the picture is scaled in Skia's raster (91% in a window
  of about 490 x 490).
- Here a frame of 2.36 and later ends at a picture shown, or where a task reads the mouse
  (`0456`, `0458`) again at the same place in a later round of the frame (ScnVm.MouseRead):
  Tsukutori's title (its buttons, the mouse and seven `0034` a turn, nothing drawn while the
  pointer stands still) ran all of a frame's 20,000 rounds, 0.1 s a frame on a PC and 1.8 s
  on the Switch; now 14 rounds, 0.05 ms.
- A text's skip keys (`_s`) are read only while it has waits to cut: `0084` draws with them off,
  so its read only took the press from the scripts' `03EA` (one key-repeat state, caller
  0x100). The engine reads them there too (CLEAVAGE.EXE 0x424748), but its loops go round about
  once a millisecond and draw a button again at its animation's pace; here a loop goes round
  once a frame and draws the button under the pointer every time - Cleavage's save and load
  screens (the slot drawn with `0084` just before their `03EA`) never saw a click.

### Text, pictures, sound, input (ScnVm, 2026-10-06)

- **Text records** (0x4C7D28, 0x161C bytes, 38 of them; 18-37 are scratch copies for measuring
  a line): font fields for CreateFontA, colours (text 0x144, edge 0x147, shadow 0x14A, background
  0x14D), position, pitch, waits, kinsoku lists, the text pointer (+0x160). `0096 n` picks the
  task's record, `0084 surface, text` lays out and draws at once (-1: control codes only),
  `0083 surface, text` draws over frames (task flag 8: the main loop runs one text step a round),
  `00A0 text` / `00A1 slot, v` keep a snapshot and redraw it incrementally, `0066` reads a
  character, `0078 x, y` / `0079 x, y` position, `00B4` / `00B6` layer and offset.
- **Control codes** (FUN_00431960): `_F face/ _H height _h width _f weight _I _o _q quality
  _q+ / _q- antialias _c r,g,b[,a] _ca _E r,g,b,dx,dy (edge) _S r,g,b,dx,dy[,a] (shadow) _b
  (background) _e effects _X pitch[,spacing] _XZ wide pitch _Y / _R line height _x _y _l right
  edge _i indent _P kinsoku lists (separated by //) _w ms per character _W ms wait _s skip keys
  _t / _t/ / _t! callback slots _a align (measures the line in a scratch record) _r new line
  _g layer _d _p fixed extent _u ruby record _( _) save / restore position _Z _z _A _K _k`;
  outside them `*n` / `+n text/` macros, `@` katakana, `|` full-width, `$`, `{ruby}`, `~`.
  Numbers are FUN_004317F0 (decimal, 0x hex, "," "." " " end them, `{name}` reads a variable).
- **Glyphs**: GetGlyphOutlineA GGO_GRAY8_BITMAP (0-64) of the record's font, cached per record,
  blended by the engine (FUN_004325A0): a = (v * 255 >> 6) * alpha >> 8, d += (c - d) * a >> 8
  in unsigned 32-bit arithmetic; edges / shadow are the same glyph drawn first at offsets. Fonts
  are made lazily; a font handle deleted by the alignment measure stays dead in the record (GDI
  semantics kept). Half-width characters are made full-width with the table at 0x485504.
- `02DB dest, format, args` = wsprintfA through the engine's "call a DLL function" path;
  `02DA dest, format, list` = wvsprintfA.
- **Pictures**: slots 0xBCF2F0[0..256]. `04B0 n, file` loads an S25 file as it is, turns frame
  and row offsets into pointers (FUN_00439DD0), clears the magic and delta-decodes rows of
  frames with flag 0x80000000 in place, once per row reference (FUN_00403430). `00C9 file, v`
  loads a file into memory, `04B2 n, address` makes it slot n. `055A n, w, h, bytes, frames`:
  a blank picture of raw rows (code 0x80000000 | (w * 4 + 6), w, pixels). Pixel (x, y) of a
  frame = row pointer + 8 + x * bytes (FUN_00410520). `04CE n`: surface n black.
- **Sprite lists**: `04B8 n` current list, `04B9 n, v` its table, `04BA` empty, `04BB n` / `04BC v`
  count, `04BD slot, frame, flags, priority, x, y, -, extra` add (32-byte entries), `04C4 n`
  composes the list into surface n (FUN_00439E10): shown entries (flags bit 31) in increasing
  unsigned priority, each through FUN_0043A040. The executable picks its kernels by its own CPU
  check (0x494F40: 1 PentiumPro, 2 MMX, 4 SSE = 7 on any current PC, path 0x4409E0); with no
  blend mode the runs are: 0-1 transparent, 2 BGR copy, 3 one BGR, 4 ABGR each (255 copies,
  0 skips, else d + ((s - d) * a >> 8)), 5+ one ABGR blended the same way (alpha 255 included).
  The MMX blocks give the same bytes as the scalar code. Blend modes (bits 28-30 with alpha
  bits 0-8, table set-up 0x44346A) and modes 0x0C000000: see "More opcodes and compositor modes"
  below.
- Picture queries and the rest of the list opcodes: `04C9 slot, frame, v` (1 when the frame
  exists), `04C8 slot, frame, l, t, r, b` / `04CB slot, frame, w, h` (frame offset and size,
  FUN_004116A0; a missing frame is a script error), `04C5 n, l, t, r, b` (compose with a clip
  rectangle), `04C6 n, show` (surface 0 = surface n at the last `0500` brightness, always
  redone), `04C7 x, y, v` (FUN_004114B0: from the highest priority down, shown or not, the
  first entry with a run of method >= 1 under the point gives its word 6; -1 for none; a missing
  picture or frame ends the search), `04D3` / `04D4` (0x4880B0 / 0x4880B4).
- Mouse: `0456 x, y` cursor in client pixels (scaled back in full screen), `0457 x, y` sets it,
  `0459 v` DirectInput buttons (1 left, 2 right, 4 middle; 0x13B52BC swaps left and right),
  `0492 x, y` window point -> picture point ((v - offset) / scale, in place).
- `04E2 dst, x, y, w, h, src, sx, sy`: rectangle copy (clipped to dst only, FUN_00417900);
  `04F6 dst, x, y, A, ax, ay, B, bx, by, w, h, a, b`: dst = A * a / (a + b) + B * b / (a + b)
  (FUN_004396F0; B with bit 31 = a grey level). MMX is used when 0x13B5300 is set (RIO.INI MMX,
  default on): blocks (A * m + B * (256 - m)) >> 8 with m = a * 256 / (a + b), the bytes before
  an 8-byte aligned destination and the last 1-3 from two tables built by stepping a counter
  (FUN_004396B4). `07D0 l, t, r, b` = InvalidateRect (the frame is shown); `002A ms` = Sleep.
- **Sound effects**: DirectSound buffers 0x7DAC20[0..256]; files are made RIFF WAVE first (PAD,
  OggS and OGV decoded). `06A6 n, file`, `06B1 n, address` make a buffer, `06A7 n, flags` plays
  from the start (1 loop), `06A8` stops, `06A9 n, cB` volume, `06AF n, v` DSBSTATUS (-1 none),
  `06B0` releases, `06A5` releases all. Values above 0xFFFF are buffers themselves.
- **Music streams** ("Synthia PCM", FUN_00453220 / 00454FB0 ...): `06D6 source, flags, v` opens
  a stream (flag 1: source is a file in memory from `00C9`, else a file name; Oreimo passes 9)
  into the table at 0xBCDF44; `06D9 s, flags` plays from the start (2 loop, bits 16-23 loop
  count; the handler adds 0x10 / 0x40 / 0x80 from engine settings), `06DA` stops, `06DB` /
  `06DC` pause / resume (status bit 4; START does it on losing / getting the focus), `06DF s, v`
  volume 0-100 through the table at 0x4A15E0 (1000 * log2(v / 100) hundredths of a dB, 0 =
  -10000), `06E8 s, v` status (1 playing), `06D8` closes, `06EF s, start ms, loop ms, count`
  (-1 keeps a value; an error on streams that are not compressed). START's music routine
  (0x202C2) loads `m\*.ogv` with 00C9, opens it with flags 9, sets 06EF and plays.
- **Input** (FUN_00413630, DirectInput scan codes): 1 up, 2 down, 4 left, 8 right, 0x10 cancel
  (X, right button), 0x20 decide (Z, space, return, left button), 0x40 Esc / Home / Numpad 0,
  0x80 End, 0x100 Ctrl, 0x200 Tab, 0x800 middle button, joystick 0 too. Key repeat
  (FUN_00413810): a press at once, then after KeyRepeatDelay (300) every KeyRepeatSpeed (50 ms).
  `03E8 vk, v` GetAsyncKeyState, `03E9 v` buttons, `03EA v` with repeat, `03EB mask` waits for a
  release and then a press.
- **Joystick** (same function, v2.47 and v2.49 alike): only when RIO.INI's Joypad (or Joystick,
  read after it) is not 0, winmm `joyGetPosEx(0)` with X / Y / buttons: X < 0x2000 left, X >
  0xDFFF right, Y < 0x4000 up (not 0x2000), Y > 0xDFFF down, button 1 0x20, button 2 0x10; any
  of them sets 0x13B4404 ("the joystick is in use", read by `03F2` and the engine's own menus;
  the window procedure clears it on mouse moves and clicks, sets it on keys). All eleven games
  ship with Joypad=0; the players read the joystick anyway (OPENSHIINA_JOYPAD), ScnBoot as RIO.INI says.
- **0x400** is never in the mask `03E9` gives, though START's button routine (0x1871D) keeps it
  with the held bits (`and 1295`). The window procedure (0x435xxx, not in Ghidra's output) ORs
  0x420 into the masks 0x13B43FC / 0x13B4400 on WM_LBUTTONDBLCLK (0x20 on a left press, 0x10
  right, 0x800 middle); only the engine's built-in menus read those (FUN_00411770 / FUN_00411B40,
  opcodes `0B72` / `0B86`, which none of the eleven games uses).
- **Window messages** (window procedure 0x4355B0; Ghidra leaves it out, read from the x86):
  every message first goes to the slot of `07E4` (0x4880A8) with l[0] the window, l[1] the
  message, l[2] wParam, l[3] lParam pushed on its stack; an "end" other than 0 takes the message.
  Then the slots of `0849` (message -> slot pairs, 0x7DB128; `0848` clears, `084A` message, slot
  removes, slot -1 every one of the message), each pushed the same four, until one takes the message
  (Aneiro's v2.49 0x43E0D2; Love Revo's minigames register WM_DESTROY and WM_LBUTTONDOWN so), then the engine's own handling: WM_CLOSE runs the slot of `078A` and closes
  only when its end is not 0 (no slot: closes); WM_ACTIVATEAPP the focus slots; WM_PAINT (after
  `07D0`'s InvalidateRect) shows the back surface; WM_xBUTTONDOWN / UP keep the button masks
  0x13B52AC (held) / 0x13B52B0 (pressed since the last read) / 0x13B43FC / 0x13B4400 (with 0x20,
  0x10, 0x800, and 0x420 for a double click); WM_MOUSEMOVE clears 0x13B4404.
  START's message slot (248, 0x17D11) takes nothing (end 0) but watches: WM_ACTIVATEAPP (b[17]
  bit 4: read the keys; START sets it at boot too), WM_MOUSEWHEEL (b[18] |= 1 away from the
  user, 2 towards: its button engine (0x7CDED) gives the turns to buttons - a turn away opens
  the backlog, as in the game), WM_LBUTTONDOWN / WM_RBUTTONDOWN (end AUTO / SKIP, b[226] = 0),
  WM_KEYDOWN 'A' (AUTO on / off: b[226] 2) and 'S' (SKIP on / off: b[226] 1), and WM_PAINT
  (in SKIP with b[240] & 2: a clock drawn with sprites 4100+). Oreimo's START closes
  with slot 255 (0x01363): it saves its system data (`gosub 330` / `333`), frees its blocks and
  ends with 1 - no question asked; a game closed without it loses what it keeps there.
  ScnVm: `Notify` (focus, Alt+Enter as WM_SYSKEYDOWN), `WindowMessage` (keys, buttons, wheel),
  `CloseWindow`; WM_PAINT is sent at the start of the frame after `07D0`, WM_TIMER before the
  timer slot. Checked in ScnBoot: a turn away opens the backlog, 'S' skips to the first choice,
  'A' turns AUTO on, closing writes the save file (it did not before).
- **Focus** (2026-10-10). RIO.INI's `Background` (read at start into 0x13B43D0, then `07E5` /
  `07E6`) is what `07E8` gives; START puts it in b[17] bit 1 (Re:Rem Plus 0x00B08; bit 2: in
  front). The focus slots (Re:Rem Plus 0x04B75 back, 0x04BFE lost; Oreimo Plus 0x01289 /
  0x012F0) do nothing when it is set; when it is not, losing the focus pauses the music (`06DB`)
  and the movie (`callmod 364`), takes the time from b[52] (the scripts' clock is now - b[52]) and
  empties the file cache (Re:Rem Plus L_24EF1, Oreimo Plus L_1F30C); getting it back adds the
  time to b[52] and resumes music and movie. The scripts count on the engine standing still
  meanwhile: on WM_ACTIVATEAPP the window procedure (0x435858) keeps "in front" in 0x13B43C8
  and, with Background 0, in 0x13B43CC, and the main loop (FUN_00412880) waits for messages
  while 0x13B43CC is 0. `07E8` gave the never-set 0x13B43D0 and nothing stood still, so every
  game ran the slots while going on: animations jumped by the time behind, a movie went black.
  Background is 1 in eight games, 0 in Ero-On, Azu Plus and Oreimo Plus. ScnVm.Paused: behind,
  with Background 0 or the setting "Pause behind other windows" (on by default), GameThread runs
  no frames, the scripts' clock (ScnVm.Clock, 03BD and every timing) stands still and the mixer
  is silent without reading its voices, so the game goes on where it was (b[52] moves by
  nothing). Checked in ScnBoot (SCNBOOT_FOCUS, SCNBOOT_PAUSE): Re:Rem Plus's first route and
  Oreimo Plus's park route with the focus lost for 5-8 s at a time give the pictures of a run
  without (Oreimo: a line's text appearing a frame or two later, the cache read again). The mouse buttons the engine reads
  (FUN_00413630) come from WM_xBUTTONDOWN / UP (0x13B52AC), not GetAsyncKeyState: the press on
  the title bar that brings the window back is no click (the WPF player counts a button only
  when it went down in the window; it skipped a line).
- **The window's picture** (ScnVm.Paint.cs): the engine draws into the display surface
  (0x13B43E4, a DIB) and the window shows it only where it is repainted. With RIO.INI's `Render`
  unset (all eleven games; 0x487F30 = -1) WM_PAINT is GDI (FUN_0040DB10: BeginPaint, the
  surface blitted, EndPaint), so only the invalid region changes (Render 1-3 = DirectDraw /
  Direct3D / OpenGL blit all of it). What invalidates: `07D0 l, t, r, b`; `04C6 n, 1`, `0568`
  and `056C` into the display surface (all of the window); `0564` / `0566` (they draw on the
  window and invalidate their rectangle); text drawn by the engine into the display surface
  without a layer (the character's rectangle, FUN_00417560); full screen on / off. `07D1` is
  UpdateWindow (WM_PAINT at once); otherwise WM_PAINT comes at the next pump of the queue, after
  the round. OpenShiina adds one of its own: `04E2` into the display surface invalidates where
  it copied (see "04E2 into the display surface repaints there" below). Sprites, fades (`04F6`), BitBlt / StretchBlt, fills and movies only draw into
  surfaces. The hosts show ScnVm.Window, so what the original never put on the screen stays
  off it: the save screen's cursor (START 0x2BE6C, frame 2230 of slot 20, 49..365 x 49..153)
  is drawn after the slot (57..357 x 57..145) is composed again, and only the slot is
  invalidated - showing the whole surface left an orange ring after the pointer moved away.
- **0083 waits** (2026-10-07): the task stops at `0083` until the main loop has drawn its text
  (flag 8, a step a round); a slot run to its end (events, callbacks) draws it at once. Until
  then the task ran on, so each `0083` replaced the text of the one before it unfinished: the
  backlog (START 0x2FE10: 【, name, 】, _r, a measuring pass, the line) showed only the last
  line it drew - the voiced lines, drawn again every frame (menu item flag 256), lost theirs.
- **04E2 into the display surface repaints there** (2026-10-07, OpenShiina's own, not the
  executable's): START's fade into the title (slot 212, 0x197AF) under Ctrl (skip) copies the
  title into the display surface with `04E2` and no `07D0`, after the title menu (0x7C7D4 /
  0x7C7FC) has saved the composed title to surface 1, put the old picture back from surface 4
  and let a WM_PAINT show it: the window stayed white but where the pointer went over buttons.
  Not checked against the original.
- **Text over rounds**: `0083` text goes on a character a round, and the engine's rounds take
  no time; the backlog draws its lines again every frame, so a frame that ended at the
  `07D0` showed them half drawn (the first line came and went). RunFrame now goes on with rounds
  while a task's text goes on without waiting for time (text that waits between characters
  still appears over time).
- **Wheel** in the engine: WM_MOUSEWHEEL also sets 0x13B52B4 to 1 (away from the user) or -1,
  read only by text: with `_s` key 8 a turn ends the text's waits (FUN_00432F00), and `0083`
  clears it. START's message window sets `_s13` (decide, Ctrl, wheel), but that only counts
  when the engine types the line (`0083` at 0x0486B, when b[240] & 2 is clear); in normal play
  START shows the line itself, a character at a time fading in (0x0579F: `00A0` / `00A1`, the
  characters drawn as sprites), and ends that on a click, Return or Ctrl read with `03E9`.
- **Heap** (2026-10-07): GlobalAlloc / VirtualAlloc blocks come from ScnVm.Allocate and go back
  with ScnVm.Free: `04B1` and every opcode that puts a new picture into a slot (`04B0`, `055A`,
  `055C`, `04B2`) free the slot's picture - also a block `04B2` put there: START loads pictures
  with its cached loader (callmod 215), `04B2`s them and frees them only with `04B1`, never
  `02BD` - `02BD` frees a block of `02BC` / `00C9` / `00CE` (slots showing it no longer own it,
  so it is not freed twice), `0547` and a surface made again free the surface's bitmap. Free ranges are
  merged and used again (best fit) and kept zero (whole pages given back to the system). Before, the heap
  only grew: after a long play it reached the modules' code at 0x40000000 and pictures were
  written over START.SCN (unknown opcodes in START). Running into the code now stops with "Out
  of script memory". The heap is 0x10000000-0x70000000 (1.5 GB; 768 MB until 2026-10-15, when
  Kyuuketsuki no Libra's scenes of large event pictures asked for more: 688 MB in use and a
  block of 126 MB), the code 0x70000000 on: every address below 0x80000000, as in the engine's
  process (not large address aware), so that none reads as a negative number. An .exe that is
  large address aware (IMAGE_FILE_LARGE_ADDRESS_AWARE, bit 0x20 of the PE file header's
  Characteristics: NUKITASHI2.EXE, LIBRAeS.exe, RAILLOREe.exe, SISCAMP_DDL.exe; none of the other
  games' 138) had the 4 GB of a 32-bit process on 64-bit Windows, and Nukitashi 2's 02_C23.TXT
  needs it: 1,125 MB in use, 288 MB free in 41 ranges below the code (the largest 35 MB), and it
  asks for a block of 190 MB (2026-11-05). For such a game, when the heap below the code has no
  room, blocks go on in a high heap, 0x90000000-0xFF000000 (1.7 GB): it does not cross
  0x80000000, so two addresses compared as signed numbers (the C# routines' tests of a source
  and a destination apart, the scripts' own) keep their order, and the modules' code keeps 512
  MB below it ("Out of module memory" past that). GlobalMemoryStatusEx, GetSystemInfo and
  VirtualQuery then give a 4 GB address space. The flag is read from the .exe in the game folder
  (the one GameMap names), else from its copy in the archives, else from the scheme's
  `"LargeAddressAware": true` in Formats.Json (the four above), when the heap below the code is
  first full; a game it is not set for stays below 2 GB.
- Named variables (`03CF local`) live in per-slot scopes; their memory is used again when the
  scope is left (the start-up fade alone declares thousands in a few seconds).
- Status: START, TOPMENU's logo, white and caution screens run and are pixel-identical to the
  extractor's pictures (ScnBoot saves the shown surface as PNG; `OpenShiina.exe` shows it).
  Music streams run too (the title track, 281 s, loops). The title screen with its menu runs;
  against the 1.5 player's title only 858 pixels on anti-aliased button edges differ by 1-2
  (ScnVm uses the executable's d + ((s - d) * a >> 8)).

### Into the game (ScnVm, 2026-10-06)

- **Embedded x86** now runs on an interpreter (Scripting/X86Cpu, Iced for decoding) over the VM's
  flat memory: integer, string and MMX instructions; `cpuid` reports "GenuineIntel" family 6 with
  FPU, CMOV and MMX only, so Oreimo's CPUID routine gives 0x11 and every script takes its MMX
  paths (the SSE paths in the eleven games are never run). A survey of the 230 routines of the eleven
  games (57,393 instructions) found about 100 mnemonics; xmm ones only on SSE2 paths.
- Title menu: the menu engine (START 230, "menu5.asm") selects with the mouse (`04C7` hit test)
  or the keyboard cursor; decide (0x20) acts only on the item under the cursor. Moving with the
  keyboard puts the mouse on the item's middle (`0457`), so the hit test follows.
- `00C8 file, address` loads a file into script memory; `04B1 n` frees a picture slot; `055B
  slot, frame, x, y, w, h, colour` fills a rectangle (4 bytes a pixel: the dword; 3 bytes: its
  bytes 2, 3, 1); `055C slot, surface` copies a surface into a new picture; `0560` / `0561` set /
  get a frame's offset; `0FD4` row bytes; `0BCF` strncmp, `0BD4` strstr; `02C1` GlobalMemoryStatus;
  `03EC` DirectInput key with repeat; `00CE`-`00D1` background file loader (see "0158" below);
  `0A30` / `0A31` disc check / extra folder (`0A30 file, dest`: "X:\" of the CD / DVD drive
  holding the file; Can Fes! then wants canfes.bin's size from `0158`, compares it with a
  number, and gives the drive to `0A31`. The machine's CD / DVD drives are looked in (Windows);
  without the disc the player answers with a drive of its own (Q:), whose files, any name, are
  the size the scripts compare them with: the next instructions after `0158` are looked through
  (up to 8, to a jump) for an `if` (01F4 / 01FE) between the size and a number, and the size is
  that number (one more for >, one less for <; 1 without a comparison: ScnVm.VirtualDiscSize);
  `00DF archive` unmounts one (the engine's list of mounted archives). The engine looks a file
  up in the archives mounted, in the order mounted: Aneiro's START mounts its update
  ANEIRO_U1.WAR after _T and before _G / _V, whose pictures and voices it replaces; Chiccha na
  Hanayome's menus swap CHIPPANA_T.WAR for _E3.WAR (the scene replay's own copies of the
  scenarios, which name voices the game does not have) and back. The player opens every archive
  and takes a file in several of them from the first mounted (GameData.Mount); it took the
  first by the archives' names before (2026-10-14), so Aneiro showed two pictures of before its
  update, and Chiccha's story read the replay's scenarios.
- **32-bit pictures** (text and button layers): `0562 picture, frame, x, y, slot, frame` draws a
  frame over one (FUN_004436F0 / 004437C0, one entry): source alpha 0 skips, 255 or a transparent
  destination copies, else a = (0xFE01 - (255-sa)(255-da)) * 0x10203 >> 24 (32 bits) and each
  channel (s sa 255 + (255-sa) da d) * (2^24 / a) >> 32. Text drawn into a layer ("_g n,i" /
  `00B4`) uses tables made at start-up (FUN_00408EB0): share[da | sa << 8] = trunc(255 * (A/B) /
  (1 - A + A/B)) with A = sa/255, B = da/255 (255 when da = 0), alpha = 255 - (255-da)(255-sa)/255.
- `0563 dst, frame, x, y, A, frame, ax, ay, B, frame, bx, by, w, h, a, b` (v2.47, FUN_0041F410 ->
  FUN_004111A0; Pure Love!'s cross-fade of two pictures) mixes two 32-bit pictures into a third:
  each byte, alpha too, (A a >> 8 & 0xFF) + (B b >> 8 & 0xFF), at most 255. The rectangle is
  clipped to dst's frame (FUN_00417790), A's and B's places moving with its left and top edges.
- Compositor mode 0x40000000 (alpha a): tables T1 = a/256 and T2 = (256-a)/256 stepped as in
  FUN_004396B4; BGR runs blend two sources ((s a + d (256-a)) >> 8 in MMX blocks, T1[s] + T2[d] at
  the edges), one-colour runs add (c a >> 8) to T2[d] (MMX (d (256-a) >> 8) in 8-pixel groups
  from an 8-byte aligned pixel when 15 or more), alpha runs use T1[alpha].
- Status: clicking Start runs the opening: the first scene with Kirino, the message window,
  the name icon and the first line ("たまには、俺達もどっか出かけるか") are drawn; it waits for a click.
- Compositor mode 0x20000000 (alpha a, clamped to 256; a = 0 draws plainly): the colours of the
  sprite are mixed with a tint colour (entry +0x1C, blue / green / red) before drawing: c' =
  T2[c] + T1[t] with the tables of mode 0x40000000. BGR runs write c' (from 15 pixels on, groups
  of 8 pixels from a 4-byte aligned pixel, after one 4-pixel table block when not 8-byte aligned,
  take MMX: c + ((t - c) a >> 8) in 16-bit words); one-colour runs fill c'; alpha runs blend c'
  with the pixel's own alpha (d + ((c' - d) alpha >> 8)).

### More opcodes and compositor modes (ScnVm, 2026-10-07)

- The compositor's remaining modes (path 0x4409E0), checked byte for byte against the
  executable's own code on the x86 interpreter (random sprite lists of every run method, clip
  rectangles, every mode; a test program, blendtest):
  - bit 28 set (0x10000000, 0x30000000, 0x50000000, 0x70000000; 0x442930) adds, saturated:
    BGR runs d + T1[c] (from 5 pixels on, 8-byte groups from an 8-byte aligned byte take MMX:
    (c a & 0xFFFF) >> 8), one-colour runs d + T1[c], alpha runs d + (T1[c] alpha >> 8).
    0x10000000 keeps alpha up to 0x1FF, the others stop at 0x100.
  - 0x60000000 (0x442070) paints the tint colour t (entry +0x1C) through the sprite's shape:
    alpha runs d + ((t - d) T1[alpha] >> 8); opaque runs (BGR, one colour) are only counted and
    painted later (0x4424C0: T2[d] + T1[t], dword blocks whose sums carry into the next byte, MMX
    groups d + ((t - d) a >> 8)) where the next run that is not of method 1-3 starts or at the
    end of the row. A method 1 run after them moves the painting on - at the end of a row past
    the row, even past the picture. Executable bug left out: a one-colour alpha run cut by the
    left edge indexes T1 with its whole dword; OpenShiina uses its alpha byte.
  - 0x08000000 (0x442E8B) copies the colours without alpha; one-colour alpha runs write blue,
    green, blue (sic). 0x04000000 (0x4431C0) draws the alpha as grey (colour runs white).
- `04D8 n, x, y, w, h, r, g, b` FillRect. `04FB` / `04FC dst, x, y, w, h, src, sx, sy, a` add /
  subtract src * a >> 8 a byte at a time, saturated (3 bytes a pixel, dst's pitch for both; the
  MMX subtraction's first (3 w mod 8) bytes of each row compute max(0, s a / 256 - d) instead).
  `0564 dst, x, y, w, h, src, sx, sy, size` mosaic (block colours sampled at size / 2 + k size
  counted from 0, not from the rectangle; size < 1 copies). `0566 dst, x, y, w, h, src, sx, sy,
  phase, step, height, flags` turns each row (bit 0: column) round by sin * height >> 16
  pixels with BitBlt (columns are w pixels high). `056C dst, src, phase, frequency, height`
  ripples (tables of distance and angle * 128 / pi per pixel of a quarter, made per size;
  sine tables * 256 of WinMain). `055F` copies a rectangle between pictures' frames (FUN_00410DC0:
  clipped to the destination frame's size only; 3 -> 4 bytes writes FF B G R for 3/4 of the
  row; rows forwards a dword at a time). `0574` rotates and zooms a 32-bit frame into another in
  32.32 fixed point (sin / cos * 2^32, divided by the zoom; outside the source rectangle the
  pixel keeps its colour with flags bit 0, else gets the colour argument). All checked against
  the x86 code where it runs without the FPU or GDI (04FB, 04FC, 055F); the rest read from it.
- `01A4 -, dll, function, arguments..., FF, v` calls a DLL function (FUN_0041DA80). The games
  call gdi32 CreateSolidBrush, CreatePen, SelectObject, Ellipse, DeleteObject (EFCLIB's circle
  wipe draws grey discs into a surface's device context, op_0529), user32 GetForegroundWindow,
  AdjustWindowRect and kernel32 GlobalMemoryStatusEx (the others a game needs are in ScnVm.Gdi.cs's
  DllCall, each with the game it was added for: shlwapi PathStripPathA and RIOSUB
  rsDialogViewText for Oni ga Kuru; kernel32 FindResourceA, SizeofResource, LoadResource and
  LockResource for Yoyogi Hitozuma Senmon Gakuin, whose START compares its executable's icon 2
  with icon.bin of its archives: the resource is read from the .exe file as data). The file
  kernel32 GetModuleFileNameA names, when the scripts read it, is the copy of the executable the
  game keeps in its archives under another name (X.WAV, OGV.OGV: a Windows executable of about
  the .exe's size, GameData.ExecutableCopy), not the file in the folder. Brushes and pens are kept by the VM;
  shapes go to IScnShapes: GDI itself on Windows (GdiShapes), elsewhere DibShapes. Worked out
  from Windows 10's pixels (`GdiEllipseCheck dump`): Ellipse(l, t, r, b) in GM_COMPATIBLE is the
  path StrokeAndFillPath would draw (the same pixels): four Béziers around the box (16l, 16t,
  16(r - 1), 16(b - 1)) in 28.4, from (right, middle) counterclockwise, control points
  ceil(k * w / 2) across and floor(k * h / 2) up and down from the middles (k = 4(√2 - 1)/3);
  flattened by GDI's hybrid forward differencing (the code is in WPF's bezier.cpp, with GDI's
  2/3-pixel error); filled at pixel centres (left and top edges in); and drawn over by the pen
  with GDI's cosmetic lines: a pixel is lit when the line meets its diamond |x| + |y| < 1/2, with
  the right and bottom corners, the pixel holding the line's end left out; a line at exactly 45
  degrees counts as moved a little (right and down for ++ and --, left and down for +- and -+).
  Checked: all 1401 circles to 2200 across but 2048, 25577 of 25600 ellipses to 160 x 160 (the
  rest a pixel off, at 45-degree ties), every flattened path (182), pen alone and two colours
  (182), moved and cut circles. Not worked out: with a null pen the brush fills
  CreateEllipticRgn(l, t, r, b) (symmetric, a pixel smaller), approximated; pens wider than a
  pixel, approximated. `dotnet run -c Release --project tools/GdiEllipseCheck` on Windows
  compares the two (gdi-ellipse-check.txt).
- **The 2023 build of v2.50** (Libra of the Vampire Princess on Steam, LIBRAeS.exe; its opcode
  table and its interpreter are Re: Rem Plus's) has its scripts do more themselves:
  - Memory: START reads RIO.INI's SGMemSize (default 480 MB) and takes all the address space
    GlobalMemoryStatusEx says is free but that much with kernel32 VirtualAlloc, in up to 32
    blocks (each the largest that will go, found by halving from 1 GB with VirtualAlloc and
    VirtualFree, steps of GetSystemInfo's page size), loads its tables into what is left, then
    frees them all: its tables lie low, out of the way of large pictures. Here VirtualAlloc is a
    block of the heap (0 when there is no room) and GlobalMemoryStatusEx's free address space is
    the heap's (ScnVm.HeapFree); VirtualQuery serves its map of the memory for RIO.INI's
    TestMMOut, which also opens files with the C library: `0BB8 name, mode, v` fopen,
    `0BB9` fclose, `0BC0 text, file` fputs and `0BC4 buffer, size, count, file, v` fwrite
    (0x428B70, 0x428ED0, 0x429120, 0x429210). They are only for that debug output, which is not
    written (fopen gives 0). `0108 section, key, buffer, size` is GetPrivateProfileStringA of
    the settings file (0x4080B0; RIO.INI's UserFont, a list of faces).
  - Fonts: START loads .ttf files from its archives and adds them with gdi32
    AddFontMemResourceEx (IScnFonts.AddMemoryFonts: GDI itself in ScnBoot, SkiaSharp typefaces
    found by family name in the players), and keeps only those in its list of faces unless
    RIO.INI's UserFont names others. Its text sets them with `_C0,6_F<face>/`: the control code
    `_Ccharset[,pitch]` (0x4390D0, in Re: Rem Plus's table too, unused there) gives CreateFontA
    its character set and pitch and family (else SHIFTJIS_CHARSET and 1). Without it GDI gave a
    Japanese face for "Noto Serif".
  - DLLs: its Steam wrapper and the HID_ONAHOLE.dll of the first edition are in the game's
    folder as LIBRAeS_S2.WAR and LIBRAES_D2.WAR (the archives skip them: they start with MZ);
    LoadLibraryA of a loose file works and their functions answer as without Steam and the
    device (steamInit 1, onahoDLLVer 1.0).
  - Saves go to data_libraes\ in the game's folder (CreateDirectoryA of a relative path): a
    folder the scripts make there is a save folder from then on, its files the host's.
  - RIO.INI's `Arc=` names the archive of scripts, mounted before the first script (GameData):
    this game has two, LIBRAES_S.WAR and the LIBRAES_S-B.WAR it names.
- **Sorcery Jokers (English, MangaGamer; v2.50, SJSe.EXE)** is the first game here at 1920 x
  1080. Its scripts use `030D a, b, v` (the 16-bit word at a + b = v, FUN_00422240), `0390 x, y`
  (x and y swapped, FUN_004222B0), `04B7 v` (v = the sprite list 04B8 was given, 0xD0AC14),
  `09EC window, l, t, r, b` (GetWindowRect, FUN_00426A60) and `0A06 on` (the window sized by its
  frame, RIO.INI's FreeWindow, FUN_00426F40), with user32 GetClientRect, ClientToScreen (its hook
  for a window being sized) and SetForegroundWindow: the host's window is the picture at (0, 0).
  Its START wants SSE2 ("CPU does not supported to SSE2"), so the cpuid routine tells it SSE2 and
  it takes the SSE2 build of scale32. Its x86 routine at START 2159B8 makes blank S25 pictures
  whose rows have no 16-bit length before their runs (0: one ABGR run of the whole width, its
  count in the dword after): the engine draws from the runs alone, so the compositor walks the
  runs of such a row for its length (ReadRow). It loads its large pictures into a pool of its
  own (one heap block of 472 MB) and copies them there with `02C6`, 82 MB at once for
  EVE21_01D.S25: memmove and memset (`02C7`) take any size (a cap of 64 MB here had spoiled the
  rest). Its movies are mv\*.wmv alone (no MPEG-1 beside them), now decoded here; `05B5` still
  takes a movie that is there but cannot be decoded as played to its end (state 1, the screen's
  size), where it stopped the scripts.
- `006F -, v` lists the fixed-pitch TrueType SHIFTJIS_CHARSET faces (no "@" faces) in 32-byte
  entries (IScnFonts.FixedPitchJapaneseFaces). `04E8 mode, a, b, c, v` picks the renderer (0
  GDI, 2 Direct3D, 3 OpenGL): only GDI is offered (v = 1; 0 for the others, the scripts then
  fall back). `04EE x, y, w, h` / `04F0 sx, sy` give where and how big the picture is shown
  (full screen scales it): (0, 0, width, height) and 1.0f, the host does the scaling.
- Composing only what changed (tried 2026-10-17, right but no faster, not kept): every write
  marked the 4 KB pages it wrote; for each surface 04C4 kept the rows before and after its last
  composition and drew again only the rows of entries that changed and of the surface that
  changed. The surfaces drawn into are written over before nearly every 04C4 (Bitch Nee-chan
  copies surface 3 into surface 0 with 04E2, then composes over it), so comparing and copying the
  kept rows cost as much as drawing them (Sorcery Jokers 9.6-10.0 -> 14.1-14.8 s). Only putting
  off such a copy for the rows the next composition draws over would pay. 04C4 takes 0.83 ms a
  frame on a PC and 3.1 on an Xperia 5 II in Chuuni Hime no Teikoku (2564 x 1441, 2026-12-14).
- The x86 interpreter does cmc / stc / clc.

### Movies (ScnVm, 2026-10-06)

- Every movie of the eleven games is an MPEG-1 system stream (`mv\*.mpg` or `a\*.mpg` in the game
  folder, 800 x 600 or 1280 x 720 at 30 frames a second; only a few carry MPEG-1 Layer II sound:
  Oreimo's sepa.mpg, the ending movies ed.mpg of Maki Fes! and Re: Rem Plus). OpenShiina decodes
  them itself (Formats/MpegVideo.cs: system stream, MPEG-1 video with the tables of ISO/IEC
  11172-2, BT.601 colours); all 125 files decode without an error.
- START picks the player from RIO.INI MovieMode (b[9]; 0 and 1 give 1). With 1 the executable
  uses DirectShow multimedia streams (16 records of 0x158 bytes at 0x4B7BB0): `05B5 n, file,
  loop, surface` opens the file and plays it into a DirectDraw surface (made by `0546 n |
  0x80000000`; -1 the screen) at (0, 0) in the movie's size, `05C0 n` (IStreamSample::Update)
  draws the next frame (at the end: starts again and counts when looping, else stops), `05B6`
  stop (count -1), `05B7` pause, `05B8` play, `05B9 n, v` status (0x20D stopped, 0x211 paused,
  0x20E playing), `05BC` loop count, `05BF n, w, h` size, `05C3 n, v` volume 0-100 (the table of
  the music streams). The script copies the surface with `0514 dst, x, y, w, h, src, sx, sy, rop`
  (BitBlt; showing it when dst is the shown surface) or into a picture with `055E slot, frame, x,
  y, w, h, surface, sx, sy` (FUN_00410BF0: the source rectangle clipped to the surface, the
  destination moving with its left and top edge; 3-byte frames take the bytes, 4-byte frames
  get FF, B, G, R).
- Azu Plus's START function 207 (a movie on its own: TOPMENU's `mv\STCODE_T.MPG`, not in the
  game, and the `MOVIE` command, which its scenario never uses) draws in a window without the
  display surface: an 800 x 600 movie with `05C1 n` (05C0, then the movie's DirectDraw surface
  Blt onto the primary surface at the record's rectangle +0x20, which is 0, 0, w, h), any other
  size with `05C0` and `0516 dst, l, t, r, b, src, sl, st, sr, sb, flags, fx` (FUN_0041DED0:
  IDirectDrawSurface::Blt of rectangles, stretched; dst -1 the window's client area, not scaled;
  surfaces from `0546 n | 0xC0000000`). Full screen it uses 05C0 and 0514 as Oreimo does. In
  OpenShiina both draw onto the window's picture (ScnVm.Paint `BltToWindow`), where the next
  WM_PAINT covers them only in its invalid rectangles.
- MovieMode 2 (and ERO-ON always) uses a DirectShow filter graph with a sample grabber (16
  records: 0x1B0 bytes at 0x4B9130 in v2.47, 0x220 at 0x4F14F0 in v2.49; states 0 closed, 1
  stopped, 2 paused, 3 running): `05C9 n, file, loop` open and play (v2.49: file 0 plays the one
  there; flags bit 0 loop, bit 31 frames into the surface of bits 16-23), `05D1 n, file, loop`
  open only (v2.49 ignores loop), `05CA` close (count -1), `05CB` pause, `05CC` play, `05CD n, v`
  status as 05B9, `05CE n, v` position in ms (-1 when not running or paused), `05CF n, s` go to s
  seconds, `05D0 n, v` loop count, `05D2 n, ..., -1` play each open one, `05D3 n, w, h` size,
  `05D4 n, surface, x, y` the latest frame into the surface at (x, y) (SetDIBitsToDevice, after
  waiting until it is due). At the end (EC_COMPLETE) a looping movie starts again and counts,
  any other is closed. v2.47: `05D5 n, v` / `05D6 n, v` get / set the volume. v2.49: `05D5 n,
  surface, x, y` only sets where the grabber draws every new frame from then on, `05D6 n` waits
  for the frame, `05D7` / `05D8` get / set the volume. In OpenShiina 05D4 / 05D6 end the host
  frame when no new frame is due (the executable sleeps there), and v2.49's grabber draws once a
  host frame. Oreimo with MovieMode=2 (ScnBoot SCNBOOT_INI) also plays sepa.mpg, which the other
  player skips.
- In OpenShiina frame n is due n / 30 s after the start and `05C0` draws the latest frame due.
- Movie sound: the MPEG-1 Layer II stream is decoded with NLayer (Formats/MpegAudio; the same
  samples as Windows' own decoder to 16-bit rounding) into a WAVE that plays through the music
  streams (IScnMusic), started, paused, stopped, looped and moved with the picture; the volume
  0-100 goes through the music streams' table. Only Maki Fes! and Re: Rem Plus have sound in
  their movies (ed.mpg, 104 s and 155 s); Oreimo's and Azu's sepa.mpg carry 0.5 s of silence.

### Windows Media movies (2026-10-15)

- v2.50 games name Windows Media movies (`mv\*.wmv`: ASF files) and DirectShow plays them with
  Windows' own decoders. Maki Fes!, both Libras and the three Bitch games ship each one also as
  MPEG-1 (`.mpg` of the same name), which OpenShiina has played all along and still prefers;
  Sorcery Jokers ships them alone. OpenShiina decodes them itself (C# ports of FFmpeg):
  Formats/AsfFile (the objects of the first video and audio stream), Formats/Vc1Video (WMV3:
  VC-1 Simple / Main profile; WVC1: Advanced profile, progressive pictures only),
  Formats/WmaAudio (WMA 1 / 2) and Formats/WmaProAudio (WMA Pro), the sound made a WAVE as for
  MPEG-1 (Formats/AsfAudio).
- What the games use: Sorcery Jokers' four WMV3 movies (1280 x 720, 30 frames a second, I and P
  pictures, loop filter, extended vectors, variable-size transforms; WMA 2, 44.1 kHz stereo) and
  its ending SJS_GrandED.wmv (WVC1: B pictures, skipped pictures, overlap smoothing, loop filter;
  WMA Pro, 24 bits). Libra_OP.wmv is WMV3, the Bitch games' WVC1; all of them with WMA Pro.
- Checked against Media Foundation (a test tool decoding the same files with Windows'
  decoders): every frame of seven of the movies the same to the byte (Sorcery Jokers' 1st OP,
  both insert endings and the 10286 frames of the ending; Libra_OP; the Bitch games' op.wmv and
  eye_ai.wmv), the WMA 2 sound to 16-bit rounding, the WMA Pro sound to 124 dB. Sorcery
  Jokers' 2nd OP differs from frame 140 on by 1 or 2 in a few hundred pixels (worst PSNR
  57.7 dB): Windows' WMV9 decoder chooses some P-picture loop filter edges otherwise than SMPTE
  421M (and FFmpeg). In most of its pictures the middle edge of a macroblock's bottom half is
  filtered by the coded parts of the top right block instead of the bottom left one, in a few
  every edge is; the rule that decides it was not found, and the decoder keeps the standard's.
- The decoder filters over the whole picture once it is decoded, where FFmpeg trails the
  decoding by a row and a column; the order is the same (overlap: vertical edges, then
  horizontal; loop filter: horizontal, then vertical; macroblocks in raster order). A 1280 x 720
  frame takes 8-13 ms on one core.

### The games of 2026-11-19 (ScnVm)

- A script error (a handler's 2) stops the game only while `078B v` has v non-zero (Oreimo Plus
  0x483058, read by its main loop 0x42D9F0): else the task yields and goes on at the next
  instruction the next frame. The players pass over it so; ScnBoot and the Switch player's log
  tell it ("[script error passed]").
- `03ED buffer` / `03EE buffer` (Oreimo Plus 0x4250F3 / 0x425126): DirectInput's GetDeviceState,
  256 bytes by scan code (0x80 held, all 0 with the window inactive); 03EE runs each key through
  `03EA`'s key repeat with its scan code as the caller.
- v2.20 (EDEN IV): `0579 file, loop` loops the movie when loop is 1; `0581 v` = how many times it
  came to its end (0x44CE3C: 0 when it opens, -1 once closed); `0580 seconds` puts it at that time
  (IMediaPosition::put_CurrentPosition; not done); `0654 v` keeps an engine setting (0x686A2C).

### The games of 2026-11-04 (ScnVm)

- v2.33 (Cleavage, ScnVm.Engine233.cs): `0029 ms` sleeps the task as `0028`; `0263` is a gosub
  by index (a switch table as `0259`'s: it pushes the return and goes to the target; an index out
  of the table is an error). `06DD` / `06DE stream, ms, d` are the old music fades (CLEAVAGE.EXE
  43F5B0): the volume moves by d (0 = 1) a step every (max(ms / 5, 1) + 1) * 5 ms, up to 100,
  where the fade ends, or below 0, where the stream stops; a paused stream does not count. The
  movies of MovieMode 0 and 1 are drawn onto the window: `0578` the rectangle, `0579` opens and
  plays, `057F` the position (0 until it plays), `057E` the state (0x20E playing, 0x20D stopped),
  `057A` stops; `07BE` waits for a message, `09CF` chooses MCI or DirectShow. `03B6` is read as
  v2.34's clock reads (a second read in one frame waits for the next frame).
- `04C8` / `04CB` up to 2.45 (aoj.EXE 0x411290, YODUMA.EXE 0x41F79A): a missing frame is no
  error; the handler stores a rectangle of its stack frame the lookup did not write. The
  interpreter (YODUMA.EXE 0x41CAF0) runs one instruction a call and the task loop calls other
  functions between them, so it is what they left there: the players give an empty rectangle
  (left and top 0x10000000, right and bottom -0x10000000), which draws and invalidates nothing
  and leaves a union as it was. The last rectangle found, given before, was wrong: Classmate no
  Okaa-san's message window asks for frames 141-143 that system.s25 lacks right after frame 0
  (the whole window) and redrew the window over its narration every frame; Yoyogi's frame 110
  took the name plate's and erased the name. Engage Links (v2.45) asks for frame 401 of a picture
  whose entry 401 is empty a few frames into many scenarios, which the shipped game plays.
- v2.37 (Tekoire Princess!, read in YODUMA.EXE): `000E slot` / `0011 slot` set the slot's flags
  to 0 (it stops where it is) / 1 (it goes on from there; an error for a slot no label was
  given); `0263` is v2.33's; `06DD` / `06DE s, ms, d` are `06EC` with d and the target 100 / with
  -d and the target 0; `FDF2`, `FE06` and `FE10` read their operand and do nothing (v2.47 has
  handlers of its own for them, not read yet: the player takes v2.37's below 2.40 only).
- The clock below 2.40: a task that reads `03BD` or `03B6` again where it read it last, in the
  same frame, waits for the next frame (Tekoire Princess!'s START waits 30 ms in a loop on
  `03BD` alone and its title polls `03B6` until it changes; Yoyogi's START reads `03BD` at two
  places in a row wanting the same value, which it gets).
- Ruby (Oreimo FUN_00432F00, cases `{` and `}`): `$` marks where the text it is over starts
  (0x5E3AA8 / 0x5E3AF4, the count of characters in RCountMark); `{` keeps the place reached
  (0x5E3AAC / 0x5E3AF8), swaps in the ruby record of `_u n, w, h` (as `_n` swaps) and goes back
  to the mark; its characters up to `}` are spread over the text's width W (characters since the
  mark times the pitch): one character (two bytes) centred with pitch 0; n bytes set apart by
  pitch W / (n / 2) / 2 (or w / 2 when n * w / 2 is as wide as W or wider), the first at
  (W - span) / 2, all raised by h. `}` swaps the records back and returns to the kept place
  (Hana to Otome ni Shukufuku o, v2.46, has ruby in its scenarios).
- `04EF x, y, w, h` / `04F1 sx, sy` (Oreimo 0x4254B9 / 0x42553D) set where and how large the
  picture is shown (w, h -1: to the window's edges), the counterparts of `04EE` / `04F0`; the
  host places and scales the picture itself, so they change nothing (Imouto Smile's START gives
  its saved zoom).

- `049D v` sets and `049C v` reads an engine flag (REMPLUS.EXE 0x423340 / 0x423320: 0xD0AD3C);
  the Guilty and Material games' START set it from RIO.INI's MouseLR_Change. `04E7 mode, a, b, c`
  (REMPLUS.EXE 0x42B335) gives the renderer `04E8` last set (-1 before: GDI by RIO.INI) and the
  filters `04E8` gave it, the engine's first ones until then (GDI 3, 3; Direct3D 2, 2; OpenGL
  GL_LINEAR 9729). `0105 section, key, v` writes a number into the settings file (the counterpart
  of `0107`); the player keeps it for the session, the game folder is not written.
- The Guilty and Material games' TOPMENU.SCN calls the title (a gosub to START's) and then starts
  the module its choice in b[43] names: "Play from here" (ScnVm.Warp.cs) makes the call a jump to
  the block that starts t\..._MAI.SCN (MainModuleBlock), as the title's first choice does.
- Tanetsuke Mura's add-ons (ADD\TANE_00A.WAR and on, which START looks for under the folder 0A28
  gives and mounts by that path) load a DLL of their own and call its ProtectCheck before they
  mount the rest: a copy protection the player does not answer for. The game plays without them
  (START finds none: the player opens the archives of the game folder alone).
- New routines (ScnVm.NativeRoutines.cs): Yoyogi Hitozuma Senmon Gakuin's rule wipe (v2.37, MMX:
  two pictures mixed by a mask, 16-bit words compared signed), Nukitashi's enlargements to
  1600 x 900 (x2, x3 and 3:2 of pictures 800 / 532 / 1066 wide: 1600 is not three times a whole
  number, so each row of three starts 16 bytes, and each pair of the picture's rows 2 bytes,
  before where the last ended), the frame of its thumbnail cleared and its first bytes scaled,
  Sorcery Jokers' (Japanese) count of the set pixels in three squares of 32 x 32, Miko Dashi's
  memcmp, the blank S25 of the Japanese Sorcery Jokers (nothing cleared first), and Miko Dashi's
  scaling down (START 646B8, ScnVm.ScaleArea.cs: area averaging with two tables of weights
  i * 256 / s in its work buffers; Pure Love!'s, Iyashinbo's and Gakushoku's builds make each
  pixel's first byte FF). The rest
  were builds of known ones with other numbers (thumbnails, masks, row copies, enlarge16 with
  its weight table i * 256 / sW and nothing made opaque).
- Nukige Mitai na Shima ni Sunderu 2's archives are named NUKITASHI2_*.WAR: without its .exe in
  GameMap the first game's scheme was taken (its name is in theirs). Its DecodeBin date is
  20190329 (`ScnTools datefind`).

### Hot embedded x86 in C# (ScnVm, 2026-10-06)

- Routines that run often get a C# version, found by the signature of the whole routine
  (Scripting/X86Routine: SHA-1 of every instruction reachable from the entry through jumps,
  branches and calls, with its offset from the entry; until 2026-10-07 it was the SHA-1 of the
  first 64 bytes, which a routine starting the same way but differing further on would match)
  (ScnVm.NativeKernels.cs). Written by hand: Oreimo START 79366 (blend of two 32-bit layers) and
  796E5 (the alpha of rule fades: the mask's top byte m, or 255 - m, against imin / imax; between
  them ((m - imin') * (0x8080 / (imax - imin + 1)) in signed 16 bits) * alpha >> 15).
- tools/X86Gen translates a routine mechanically into Scripting/Generated/*.g.cs (one C# method,
  registers as locals, jumps as gotos, flags and MMX through Scripting/X86Ops with the
  interpreter's semantics). It served as the first step and the reference for the hot routines
  below, which are now written out.
- **X86Jit** (2026-10-07) makes the same translation at run time for any routine of any game:
  the first call of a routine without a C# version starts its translation in the background
  (an expression tree compiled to IL: registers and flags as locals, branches as gotos, X86Ops
  for the operations; movs / stos through helpers, a block copy when a forward rep movs does not
  overlap itself); the interpreter runs the routine until it is ready. Routines with code it does
  not take stay on the interpreter: calls (Oreimo's CPUID routine), cpuid, SSE (79A20, never
  run), parity conditions, idiv, mul / div of bytes and words, cmps, segment overrides. Of
  Oreimo's 19 routines 17 are translated. Checked against the interpreter on 1,122 runs of 11
  of them with random pictures and arguments (subpixel, scale, enlarge 77108, blend, rule alpha,
  copy, negative, sepia, strnicmp, EFCLIB's two): the same bytes, 10 to 60 times faster (sepia of
  a full screen: 750 ms -> 12 ms). Only differences: pushfd stores parity and adjust as 0, and
  registers start at 0. Off where .NET cannot generate code at run time (iOS) and with
  OPENSHIINA_X86JIT=0 (ScnBoot: SCNBOOT_JIT=0, or =sync to translate before the first call);
  perf.log names translated routines "jit <offset>", interpreted ones "x86 <offset>".
- START 76388 (copies a rectangle of a 32-bit picture with positions in 1/16 pixels, no
  scaling: smooth scrolling) is written out in ScnVm.Subpixel32.cs: weights D0 = (b - a) mod 16
  and D4 = (a - b) mod 16 across (a / b the distances of the destination / source position to
  the next whole pixel), D8 / DC down; rows of six kinds (top / whole / bottom, from one source
  row when the fractions down line up, else two), each with a left edge pixel, the whole pixels
  and a right edge pixel whose alpha lane is scaled by the covered fraction. The formulas are the
  MMX ones in 16-bit lanes; quirks kept: on rows from two source rows the edge pixels whose
  source starts inside a pixel are stored as two unpacked 16-bit lanes, and the left one adds one
  of its products unshifted. The whole pixels use Vector128 (two pixels at a time) and rows run
  on all cores. Checked on 700 random rectangles against the x86 code and in the game.
- START 78380 (the scaling case of the same copy, only scaling down; 56 million instructions a
  call in the zoomed and panned pictures) is written out in ScnVm.Scale32.cs: tables per
  destination row and column (flags 0x80 / 0x40 for partly covered first / last source pixels,
  the whole pixels between, their weights x * 0x5ADC (rows) or 0x5ADD (columns) / source size by
  a rounded reciprocal), then per destination pixel the sum of byte * (pmaddwd(wy, wx) >>> 21)
  in 16 bits, >> 8, and byte 3 = FF when every source pixel has FF. Quirk: past the first pixel
  of a row the general loop takes the shared first column of partly covered source rows from a
  register and leaves it out of the FF test. Since the sums wrap at 16 bits, the whole source
  rows are added first (Vector<ushort>) and multiplied once; columns use prefix sums; rows run
  on all cores. Checked against the x86 code on 500 random rectangles (a test program, scaletest)
  and in the game.
- ScnBoot with SCNBOOT_VERIFY_NATIVE=1 runs the interpreter as well and compares the bytes written;
  SCNBOOT_PROFILE=1 also times each C# routine; SCNBOOT_PROFILE_FRAME=n gives the opcodes and
  routines of frame n alone.
- **The v2.49 builds of the hot routines** (2026-10-07): Homu, Yuru, Nyaru, Rikka, Sena and
  Kuroneko Plus carry the same four routines (Sena START 787CE scale32, 767D4 subpixel32, 797B4
  blend32, 79B33 rule alpha, at other offsets in the other games) with the same instructions
  as Oreimo's, but ending with `ret` instead of `ret 4` and with other padding between blocks, so
  their signatures differ and they ran translated: Sena's scale32 took ~110 ms a call (478 calls
  in its first 2,500 frames; 399 frames over 100 ms in 20,000). Their signatures are now
  registered for the same C# versions (checked with SCNBOOT_VERIFY_NATIVE=1 on 479 calls). Maki
  Fes! and Re: Rem Plus have the v2.49 blend32 and a third scale32 (Re: Rem START 87920, Maki
  86DB0): v2.47's blocks ending with `ret`. It ran translated, 200-260 ms a call, in their zoomed
  scenes (`$A_CHR` 40 / 41: a 1600 x 900 picture scaled to 1280 x 720 every frame); as C# about
  5 ms (checked on 218 calls), the frame about 15 ms. Can Fes! (v2.47, START 73A40) has a fourth:
  Re: Rem's with `ret 4` and without three `add dl,dl` of the general loop's first-column copy
  (0x20), whose test of the last source pixel then looks at 0x80: every row taking that loop
  adds the first column's last source pixel with the pair of weights at l[12] + 16, which the
  entry does not set without 0x40 (the work buffer's earlier bytes). Scale32(lastAlways) writes
  its tables into l[12] / l[13] as the x86 code does and reads that pair (s32test: 505 random
  cases, 117 of them with that entry, the same as the x86 code; without the quirk 94 differ).
- **Ero-On!'s own zoom routines** (2026-10-07): the first v2.49 build has other code for the
  zoom and pan of 0x14A3B (case 0 START 5DCCA, the same size; case 1 5DFA5 when both sides grow;
  case 2 5E2D6 otherwise). 5E2D6 scales down with weight tables counted in steps of 0x100 and
  16 arguments (four work buffers), written out as `scale16` (ScnVm.Scale16.cs: ~90 ms a call
  translated, 12 ms); 5DFA5 enlarges bilinearly with a table of (i * 257) / sW in l[12], written
  out as `enlarge16` (ScnVm.Enlarge16.cs: 2.5 ms for 800 x 600). Both compared byte for byte
  with the x86 code on the interpreter (scale16 about 900 random cases and 138 calls in the game;
  enlarge16 250 cases, its table included). Quirk kept by result: when a destination row of
  scale16 has only a partial last source row, the x86 code steps the source 2^32 times by the
  row stride (the same address again, seconds of work); scale16 does not step. 5E878 (blend) is
  other code giving the same bytes as Oreimo's 79366 (300 random cases, both on the interpreter)
  and runs as blend32; 5EB4A (a rectangle copy) stays translated.
- **Engine v2.50** (Re:Rem Plus, Maki Fes!; 2026-10-07). REMPLUS.EXE is not packed: it is read
  as it is (its interpreter FUN_004297D0, getVar 4164D0, setVar 415F80, the invalid opcode
  430382; `ScnTools opscan` gives tools/ScnTools/tables/ops_remplus.tsv = Data/ScnOps/ops_v250.tsv).
  - The opcode table: below 0C30 v2.49's numbers, but `0C30` takes 3 operands and `009C 00CD
    0113 02C2 02FD 02FE 0410 077A 0A05 0A06 0A07` are new; v2.49's block from 0C31 is numbered
    from 1069 on. The old survey read v2.50's scripts with Sena's table, so `077A` looked like
    data; with their own table they use four opcodes v2.49 lacks: `077A w, h` (a size kept,
    1280 x 720), `02FD` / `02FE` (zlib 1.2.7 blocks [total size, size, stream] for the saves),
    `009C index, text, w, h, pixels` (a character of the task's text record drawn from w x h
    bytes, 0-64, at (x, y) off the baseline; the text drawing looks this table up before the
    font, lowest index first; the layout keeps the font's widths).
  - v2.49 opcodes they use (ScnVm.Menus.cs, read from Sena's executable): `06CC` Direct3D 9
    there (1; without it they stop with "Direct3D Error"), `07E5` / `07E6` Background on / off,
    `0A00 w, h, flags` the screen's size (they ask for the one RIO.INI gives), `09DD`
    GetSystemMetrics, the window menu `0898 08AC 08C0 08E8 08F2 08FC` and `0014` (kept as
    handles nothing shows), `030C` a word, `0395` not, `0BCC` strchr, `012D` MoveFile of saves,
    `0294 base, count, width, slot` the engine's qsort (VC6's, the comparison a slot run to its
    end with l[0], l[1] the two elements: START sorts its 81,301-entry montage table with the
    16-byte compare START 8BBD0, written out as `compare16`; that slot's non-zero end is its
    answer, not the end of the game).
  - 1025 picture slots (0-0x400; 0-0x100 before).
  - The screen is shown with Direct3D: a copy into the display surface shows without
    InvalidateRect. Its movie loop copies frames there with `0514` / `051E` and nothing else, so
    those repaint their rectangle from v2.49 on (the GDI window picture of ScnVm.Paint stays for
    the rest: showing the surface every frame showed the backlog half drawn). In GDI mode too:
    Chou Saiminjutsu Gakuen's web trial (CHOSAIMIN_TKB.exe, v2.49) copies with `0514` (0x423040)
    through 0x422F30, which ends in 0x418780 - InvalidateRect in GDI mode, a Direct3D present
    otherwise - as do its other copies into the display surface (28 calls in all). Every v2.49
    executable that could be read (14: Bitch Gakuen, Gensou no Idea, Megane Choukyou, the Plus
    games, ...) has that helper with its 28 calls, the BitBlt copies among them, and v2.50's have
    it with 28-29; v2.47's (Gakuen Pets 3, Ryoumaden, ...) have none. The movies of the other v2.49
    games here are layers (`$L_MOVIE`), composed with the rest, so only the trial showed it.
  - Its backlog draws its lines again one `0083` after another every frame: `0083` starting
    text counts as text going on, so a frame does not end between the lines (it flickered).
  - Sounds in memory (`06B1`) are measured by the container, as the engine does: an Ogg stream
    ends at its last page (the size of the last file loaded is not theirs). A Windows Media
    movie (Maki Fes!'s `mv\ed.wmv`) plays the MPEG-1 of the same name beside it.
  - The Windows players open the window a game pixel to a screen pixel (1280 x 720 at any DPI
    scaling), smaller only where it does not fit.
- A routine with loops (a branch backwards) whose translation is not ready at its first call
  waits for it instead of running on the interpreter (Sena's 75FAF: 250 ms there).
- **Every embedded routine as C#** (2026-10-09, ScnVm.NativeRoutines.cs). The 0276 targets of
  the eleven games' SCN files (282 calls) are 230 routines, 74 builds (signatures) of about 35
  different ones; the last 25 that ran translated or interpreted have C# versions now, so no
  routine of the eleven games is translated in play. Offsets of Oreimo / Sena / Re: Rem Plus's START: the CPU check
  (75A84 / 75EE4 / 85384: 0x11 into l[0] and the dword before the routine, as the interpreter's
  CPU reports), the save thumbnail (75B51 / 75FAF: 8 x 8 averages of 800 x 600 BGR; Ero-On!
  5D7A0: 16 x 12 from 50 x 50), copies of rows and blocks (75E25, 75EC3, Kuroneko Plus 7637C,
  Ero-On! 5DB11, Re: Rem Plus 85674, the 32-bit rectangle 7963C / 79A8A / 88BDC), BGR to 32 bits
  and back (85774 / 857DC), sepia (76042 / 76490 / 85920: y = (151 b0 + 77 b1 + 29 b2) >> 8, then
  y * 145, 200, 240 >> 8), NOT of a block (75FEE), strnicmp (7633C), the first byte / word in a
  string (75FAB / 75F62, into f[2]), EFCLIB's XOR fill and inversion (1E9E / 54A0), Ero-On!'s
  same-size zoom (5DCCA: bilinear at 1/16 pixel, weights (16 - fx)(16 - fy) ... in 16 bits),
  and Re: Rem Plus's own: half- to full-width Shift-JIS by the table inside the routine (88FEC),
  a saturation change by the tables inside the routine (8911E), swap (8BB90), the montage table's
  names in capitals and its bisection (8BC00 / 8BC4C), add / subtract a constant (8BD18 /
  8BD38), a checksum (8BD58: dword added, rotated right by 3), a 28 x 28 mask (8BD9C) and the
  matching of 48-byte records (904F4). Where the x86 code's result depends on how it goes
  through memory (blocks that overlap other than in place) or its count would wrap round to 4
  billion, a C# version leaves the call to the x86 code (`RunX86`: translated when X86Jit takes
  the routine, else interpreted). Each build was compared with its x86 code on the interpreter on
  random cases, the whole test memory after each (a test program, nativetest: 54 builds and offsets, 3
  to 300 cases each, overlapping blocks among them), and in ScnBoot with SCNBOOT_VERIFY_NATIVE
  (which now checks every place a routine writes). Left to the x86 code: the SSE2 build of the
  zoom (Oreimo 79A20, Sena 79E70, Re: Rem Plus 8BDE0), which START takes only when the CPU
  check gives SSE2 (b[77]); the interpreter's CPU has none, so it never runs.
- 2026-11-23: Oshikake! Entremets' zoom routines (subpixel32 67478 and blend32 6A252, known code
  in other places; scale32 69420, Can Fes!'s without the loop for a first column of 0x80: its
  rows take that column's shared pixel from mm2 / mm4 as earlier rows left them, ScnVm.Scale32.cs);
  ADVLOVE's grid24 (07730 of START and its 18 other modules: a dissolve copying BGR pixels on a
  grid, l[5] pixels and l[6] rows apart); ID's palette8 2x (OPENING.SCN 00B80: its opening's
  400 x 300 frames of 8-bit indexes to 800 x 600 BGR, each pixel 2 x 2, the colours times l[2] /
  256; six shifted copies of the colours kept in its own module at +0xD70, which the C# version
  writes too). Each the same bytes as its x86 code (routinecheck; ID and ADVLOVE also in play
  with SCNBOOT_VERIFY_NATIVE, Entremets' subpixel32 in OA_001A.TXT).
- The SSE2 games (2026-10-11; Bitch Nee-chan and Bitch Gakuen: their START will not run
  without SSE2, so their zoom and blur run their SSE2 builds). Their scale32 (START C7C70 /
  CA1E0, one signature) took 700 ms a call translated, and the scripts call it every frame for
  the picture behind the menus (1 fps): it is C# now, `ScnVm.Scale32Sse.cs`, 2-5 ms for a
  1280 x 720 screen. The same plan as the MMX build but in single floats, so the order of the
  sums is kept (rows in order, columns in order; the two- and three-row loops go across the rows
  column by column), with the x86 code's slips kept: the three-row loop's partial last column
  swaps the first two rows' weights, and a first column that starts and ends in one source pixel
  sets 0x20 in the column table's loop counter (32 more entries; the trailing partial entry is
  not the one used). rcpps is the interpreter's (exact): a real CPU's 12-bit estimate can put a
  channel a step off. Their blur (`ScnVm.Blur32.cs`, 290 -> 6 ms): the rows on several cores, a
  pixel a vector; the columns all at once, a picture row a step, in bands of columns on several
  cores. Both the same bytes as the interpreter on random cases (scratch sse32test: 980 cases,
  the quirk among them; blurtest: 660, in place among them).
- Files of the archives are kept decoded (`ScnVm.ReadScriptFile`, 64 MB, the last read first):
  scripts read a character's picture sheet again at every change of expression (Bitch
  Nee-chan's 2.6 MB `st\hm10_m.s25` 28 times in a scene, 10-40 ms each to decrypt and unpack;
  164 -> 84 reads, 911 -> 289 ms in its first scene). The glyphs a font request made are kept
  across fonts (`00A1` deletes the record's font and makes it again every call).
  ScnBoot `SCNBOOT_FILES=1` lists every file read with its size and time.
- Aneiro's only embedded routine that ran translated, START 88717, is a lone `ret` (the next
  routine starts at 88718), called after each file its scripts load themselves (0154 / 0156): a
  C# no-op now. The Bitch games' small ones are C# too: their 24-bit block copies (Nee-chan
  C11C4: 128 rows of 684 bytes; Gakuen C3724: 681; 3840 apart, every frame of text), a Shift-JIS
  strrchr (Gakuen 2B8BC, Shimai 2B70C) and 25 x 25 samples of a picture, b * 64 / 255 (Nee-chan
  C7C2C, Gakuen CA19C, Shimai C9D6C); Gakuen's C3D28 is subpixel32 v2.50. All the same as their
  x86 code on random cases (scratch nativetest, filter Bitch). Every 0276 target of every SCN
  file of the five other games tried has a C# version now (scratch jitinvtool over their
  disassembly, 2026-10-11: Bitch Nee-chan, Gakuen and Shimai 29 each, Aneiro 18, Ao no Juuai 5):
  besides the above, Shimai's blur (the same code as Nee-chan's, its work buffers 4 bytes on; it
  calls to find itself, so it ran on the interpreter: 15 s a call), xor32 / not builds that
  differ in padding only (Gakuen and Shimai EFCLIB 285A, Ao no Juuai EFCLIB 1978, Aneiro 889E6),
  Ao no Juuai's thumbnail (188BE: f[0] src, f[1] dst) and wcsindex on l (7F562).
- Movies open faster and lighter (2026-10-11): the system stream's video is copied once, into
  an array with Mpeg1Video's padding that the decoder takes as it is (it was a MemoryStream,
  its ToArray, then the decoder's own copy: over 450 MB for Bitch Shimai's 159 MB opening
  movie), and the sound's first 3 s are decoded at once, the rest into the same WAVE on another
  thread (MpegAudio.StartWave; NLayer gives the sample count from the frame headers; the same
  bytes as before). Opening that movie: about 1,100 -> 210 ms; its frames are the same (400
  compared, scratch movietime). A sound started from the middle waits for the decoding.
- **Translations** (2026-10-11; Core `Scripting/ScnGaiji.cs`). A scenario `.TXT` that starts
  with a UTF-8 byte order mark is turned into Shift-JIS when the scripts read it
  (`ScnVm.ReadScriptFile`): what Shift-JIS has stays (but ASCII in message lines); Latin text
  and what Shift-JIS lacks (Vietnamese letters) get codes Shift-JIS leaves free (gaiji:
  F040-F9FC and the unused lead bytes 85, 86, EB, EC, EF, 2,820 codes): two-byte characters to
  START, so its half-width to full-width step leaves them alone. A code stands for two letters of
  a word, a letter, or a space; a message line ends with a code of nothing (End). Comment (`;`),
  command (`$`) lines keep their ASCII; a speaker's line (`【`) is turned as a message's, without
  End. The font engines (`IScnFonts.Gaiji`)
  draw a code as its text with a Latin face of the font's cell height (GDI: Segoe UI; Skia: Segoe
  UI, Arial, ... or a matched face), a pair as one composed glyph (`ScnGlyph.Compose`), and
  measure it by its own advances; the text system gives it that advance in place of the fixed
  width or pitch (`_p`) of the window. START breaks a message after 33 characters (`_r` it puts
  in; Bitch Nee-chan), not by width: a `_r` after a translation's letter or space (not after End,
  so a backlog's line breaks stay) is left out, START's count of characters a line is learned from
  the first one (the right edge: the left edge plus that many full-width cells), and a word that
  would cross that edge starts the next line. Files in the game folder's `translation\` come
  before the archives' of the same path (`translation\p\pro01_01.txt`). Checked in ScnBoot
  (GDI) on Bitch Nee-chan's first scene with English and Vietnamese lines (scratch tltest,
  `SCNBOOT_FILE`); text without gaiji takes the same paths as before.
  Texts in the scripts' own code: `translation\strings.txt` (UTF-8, `original<tab>translation`
  a line, `#` comments) is read on the first text drawn; a text passed to 0083, 0084 or 00A0
  whose bytes are those of an original (its Shift-JIS) is replaced by the translation turned
  like a message line (gaiji, End after it), copied into script memory once
  (`ScnVm.Translated`). A speaker line kept as the original (`【土筆】`) is drawn as its
  translation there (Bitch Nee-chan with `土筆	Tsukushi`: checked in ScnBoot against a run
  without the file), so a translation may keep the original names where voices or name plates
  are found by them.
  A translation's file may also be named as its entry alone (`translation\PRO01_01.TXT` for the
  scripts' `p\pro01_01.txt`), as the archives find entries by their name: the archives keep no
  folders, so a tool cannot know the path the scripts use.
- **OpenShiina Tools** (2026-10-11, `src/OpenShiina.Tools`; GrandCrossExtractor carried on, on
  Avalonia and Core): browse, preview, extract (S25 / MI4 -> PNG, layers composed as the scripts
  show them: Core `Formats/S25Composer.cs`, `S25ScriptIndex.cs`, `MontageTable.cs`,
  `MediaConverter.cs`) and repack (Core `Archives/WarcPacker.cs`, WARC 1.7 only: older versions
  range-code their index) a game's archives; the Translation tab translates a game (Core
  `Game/ScenarioText.cs`): the scenarios' message lines and speakers' names into tables in the
  game folder's translation\ (text.tsv, names.tsv, strings.tsv), edited in the tab and saved as
  they change, Check counting the gaiji codes the translation takes (`ScnGaiji.Used`,
  `Missing`), Play starting the player. **The player reads the tables as they are**
  (`ScnVm.Kept`: a scenario read from the archives gets the lines whose original is the game's,
  as a translated scenario; names and strings join strings.txt's in `ScnVm.Translated`): read
  once, on the first scenario (Bitch Nee-chan's 23,450 rows: 30-55 ms; applied to its 107
  scenarios: under 6 ms). The scenarios keep the original speakers' names (voices and name plates
  are found by them). Bitch Nee-chan: 23,450 message lines of 106 files and 73 names made into
  tables in 0.1 s; a few lines and two names translated in the tables and played in ScnBoot as
  the hand-made translation did.
- Two v2.50 opcodes only the Bitch games' START uses (2026-10-11, ScnVm.Engine250.cs, from
  REMPLUS.EXE, which has them too). `1072 dst, frame, x, y, w, h, src, frame, sx, sy, rx, ry`
  (0x42F79A, FUN_0041F440): a box blur of the source rectangle at (sx, sy) into the destination
  rectangle, clipped to the destination frame as FUN_0041C3A0 (= ClipRect) clips; rx along the
  rows into a buffer the size of the source frame, then ry down the columns into the
  destination (a radius of 1 copies), each window's sum of n bytes written as
  ((0xFFFFFFFF / n) * sum + 0x10000) >> 32; the edges repeat the rectangle's first pixel and
  the one 4 before its end, and after a line's first sum the pixels leaving and entering are
  read one rectangle's left (top) further on, as the executable reads them. Bitch Shimai's
  `$EX,PPBLUR` (depth of field) uses it. `0113 archive, file, v` (0x42ABE8): v = 1 when
  FUN_00405640 opens the file for reading from that archive (closed again), else 0: Bitch
  Gakuen asks its patch archives `BITCHES3_P?.WAR` (? a letter from a setting) for a picture's
  variant and keeps the plain one when that archive is missing (IScnHost.ArchiveFileSize with an
  archive, GameData.Size(archive, path)).
- Loose files (2026-10-11, GameData.LooseFile): every file the scripts read looks in the game
  folder's translation\ first, missing or not, and a missing folder was listed again each time;
  on a phone's shared storage a listing takes milliseconds, and Bitch Nee-chan's picture loads
  (00C9) and file sizes (0158) took 100-300 ms and 4 ms a call there. The game folder's folders
  are now listed once a session and looked up by name.
- Every opcode of every SCN of the 17 games tried (2026-10-12, `ScnTools opcheck`, section 7:
  ScnDisasm now has Core's layouts and the sysvar operands). What the disassembly leaves out is
  data: the embedded x86, zero-filled buffers, tables, file names and texts. Four opcodes had no
  handler, all in code nothing reaches:
  `0016 thread, slot, priority`, `0012 slot, v` and `000F slot` (Oreimo 0x423D15 / 0x423CA1 /
  FUN_00415460): a slot run on a thread of its own (FUN_0040D070: _beginthreadex of 0x40CFE0,
  which runs the slot's task record until its `end`, then SetThreadPriority), its flags read
  (1 while it runs), and the slot freed (its thread waited for, flags 0, its code let go). Here
  the thread is a task like the others. Chuuchuu Nurse's START has them in slot 191 (start slot
  192, wait for it, free it), which loads a PFR font from a variable nothing sets; with a START
  patched to gosub 191 and skip that load (SCNBOOT_FILE), the three run and the title follows.
  `0140 program, arguments` (Sena Plus 0x429D00, FUN_00406C60): CreateProcess, a script error
  when the program does not start; Aneiro's START has one for "krkrlt.exe", in code no label leads to.
  The player starts no programs and goes on. Of the DLL functions (01A4) the scripts name, only
  kernel32!GetDiskFreeSpaceExA was missing: Chuuchuu's screenshot (`zansho%02i.bmp` in the save
  folder, a 54-byte header and 360,000 bytes) checks for 360,054 free bytes first (checked the same way: written). The text
  codes the player does not draw (`_q-`, `_O`, `_n`, ruby `{...}`) are in no message of any TXT and
  in no string of the scripts that reaches text (Ao no Juuai looks for "_n" itself). Chuuchuu's
  eight embedded routines: three C#, five translated, none on the interpreter.
- Phones (2026-10-12; what is left: todo.md, "blur32 on arm64"). Vector128.Shuffle
  with indices from a static readonly field (the compositor's alpha pixels, MPEG-1's colour
  bytes) is one table lookup only where the compiler sees the indices as constants: CoreCLR's
  JIT does for an initialised field, a compiler that works ahead of time (Mono on Android) does
  not, and may go a byte at a time. The indices are written at the calls now. A lane read by a
  variable index (blur32's rows, scale32's SSE2 build's stores) goes through memory each where
  vectors are kept there: the lanes are stored at once. blur32 on a PC 11.2 -> 5.5 ms at 1280 x
  720 (300 random cases against the x86 code, none differ; scale32 490, none). The compositor
  times its alpha pixels both ways at its first picture (`ScnVm.AlphaVectors`: on the
  i7-10750H 1.12 ns a pixel with vectors, 1.97 without) and keeps the faster; perf.log gives
  the runtime, its vectors and that choice. Bitch Nee-chan's title, 6,000 frames: the same
  pictures, 04C4 4.6 -> 4.4 s.
- C++ engine measurements on an Xperia 5 II (Snapdragon 865: 1 Prime + 3 Big Cortex-A77, 4 Little
  Cortex-A55; 2026-12-14):
  - **Re:Rem Plus held kiss zoom** (`REM00_00.TXT:492`, 900 frames, 792 calls): `enlarge32` took
    56.4% of CPU cycles (plus part of 14.5% `__memcpy`). Working in place on contiguous script
    memory, dropping the 16-bit row buffer (vertical mix narrows cleanly to bytes; single-source
    rows skip it), gathering pixels in registers, reusing consecutive identical `WholeSingle` rows
    and packing adjacent middle-column weights on arm64 NEON brought `enlarge32` from 1.44 -> 0.47
    ms a call on a PC (SSE2 1.69 -> 0.55, 1 thread 3.85 -> 0.84; engine frame 2.34 -> 1.46 ms) and
    9.15 -> 5.31 ms on the phone (engine frame 12.9 -> 9.4 ms).
  - **`00C9` / `WarcOpener::OpenEntry` stage times** (`readbench`, ms per unpacked MB): on Chuuni
    Hime's 49 `_L.s25` backgrounds (501 MB, all `YPK` zlib), the phone spends 5.88 ms/MB unpacking
    (`tinfl_decompress` in `third_party/miniz`, against 5.03 on a PC), 2.72 ms/MB reading through
    `/sdcard` FUSE on the first pass (0.31 cached; 0.51 / 0.25 on a PC) and 0.005 ms/MB decrypting.
    Ero-On! (712 MB) and Re:Rem Plus (1,439 MB) show the same split (unpack 4.96-5.46, read
    0.87-2.02, decrypt <= 0.02 ms/MB); `KI_04`'s `op 00C9` (54 calls) is 1.71 s with `SCNBOOT_AHEAD=0`
    and 1.68 s with read-ahead on (1.17 / 1.25 s on a PC).
  - **`blur32` on arm64 and thread scaling** (Chuuni Hime `KI_04.TXT`, 46 calls of 2,564 x 1,441,
    `rx=ry=6`): before the arm64 NEON kernels, `blur32` took 30.9 ms a call at 1 thread (`wall` 22.0
    s), 90.9 at 2 threads (58.8 s), 68.7 at 4 threads (default, 50.4 s) and 53.4 at 8 threads (48.2
    s): 1 thread stays on the big Cortex-A77 core while worker threads land on the little Cortex-A55
    cores and hold up the barrier. The row/column split was 52.8% / 47.2% at 4 threads (41.2% /
    58.8% at 1 thread). Four-row ringless NEON rows (16-byte interior loads/stores) and 32-byte
    register-resident column strips with `uint16_t` `s2`/`s3` (for `r <= 255`) brought `blur32` from
    69.1 -> 53.9 ms a call at 4 threads and 30.8 -> 19.5 ms at 1 thread (PC unchanged: 6.13 -> 6.07).
  - **ParallelRows on big.LITTLE** (2026-12-16, Xperia 5 II: cpu0-3 Cortex-A55 1.80 GHz, cpu4-6 A77
    2.42, cpu7 A77 2.84; `KI_04.TXT:1` sweep 2400 frames, whole run / blur32 / `op 04C4`): 4 threads
    49.7 s / 2459 / 14604 ms, 2 threads 57.2 s, 1 thread 20.3 s / 907 / 4953. Held on the big cores
    with `taskset`: 4 threads on cpu4-7 26.9 s / 976 / 8052, 2 threads on cpu4-7 31.8 s, 3 threads on
    cpu4-6 21.7 s / 448 / 5067, 1 thread on cpu7 20.4 s. So the little cores are not the whole cause:
    a worker woken in a cluster other than the interpreter's finds it clocked down (each cluster
    shares one clock), and only threads in the interpreter's own cluster gain, and then on blur32
    alone. Re:Rem Plus: held zoom (`REM00_00.TXT:492`, 900 frames) 12.4 s at 4 threads against 4.4
    s at 1 (enlarge32 4086 / 1235 ms), sweep from `REM00_00.TXT:1` (3000 frames) 5.3 s against 2.4
    s. ParallelRows.MaxParts is now 1 on Android when the cores' `cpuinfo_max_freq` differ
    (OPENSHIINA_THREADS still wins); MPEG slices follow it. Pictures byte-identical (`KI_04`, 238).
  - **SCN interpreter share** (`simpleperf`, no `SCNBOOT_PROFILE`): decode, dispatch, operand
    reads/writes and named-variable lookup take 5.5-5.6% of samples on `KI_04.TXT` and 10.1-10.7% on
    `REM00_00.TXT:1` (at most 7.2% / 13.0% including `Bytes`, `CommitParts` and `SjisFind`);
    `ScnVm::m_handlers` is already a flat 65,536-entry array.
- CoreCLR on Android (2026-10-12, OpenShiina.Android.csproj): the app runs on CoreCLR
  (UseMonoRuntime false, arm64 and x64) instead of Mono ahead of time with LLVM
  (`-p:OpenShiinaMono=true`, which built 32-bit ARM too until 2026-10-13). A phone's perf.log on Mono gave its
  plain pixel code 2.2 times the PC's time and its vectors hardly anything over plain code
  (AdvSimd not supported there). The same skipping in Bitch Nee-chan on an Adreno 750 phone:
  Mono 26.9 frames a second, CoreCLR 40.2; the compositor 3.33 -> 1.74 ms a call, 00A1 2.01 ->
  1.17, subpixel32 3.9 -> 1.7 (now faster on the phone's CPU than on its GPU), the alpha pixels
  4.23 -> 2.02 ns; blur32 62 -> 93 ms. Compiling methods with loops optimised at once
  (TieredCompilationQuickJitForLoops false) changed nothing measurable: blur32 stayed at 87 ms
  (its code, not the JIT's first pass), and a game's first seconds go as what the run shows
  (00A1 takes about 4.5 ms a call while its first glyphs are made, then 1); not set. With the
  file cache by memory and the reads ahead by folder, 00C9 went 12.3 -> 3.4 s over the same
  skipping (59 reads of 30 ms or more -> 13), 36.7 -> 42.9 frames a second. perf.log's second
  line names the runtime. perf.log also lists the file reads that held the interpreter 30 ms or
  more (`ScnVm.SlowReads`: file, KB, ms, whether read ahead or by
  the background loader and whether waited for) and the files read ahead so far.
- Opening the app (2026-10-12): a phone (Red Magic 9 Pro+) took 6.5 s to the first frame of the
  library on CoreCLR, Mono 0.46 s. startup.log in the player folder (Game/StartupLog.cs) gives each
  step from the process's start: the runtime's own (on Android, until MainApplication.OnCreate),
  Avalonia's steps and each of its platform services (AppBuilder's initialisers wrapped in
  MainApplication.CustomizeAppBuilder), Avalonia's own log at the debug level (LogToTrace into a
  TraceListener), the library read, the first frame. CoreCLR was ready in 0.1 s; all 6 s were
  Avalonia's windowing (AndroidPlatform.Initialize), 6.05-6.06 s each time whichever renderer,
  with nothing in its log, the main thread in C# or native code (its Java frames at
  MainApplication.n_onCreate). Probes timed apart there (Skia, HarfBuzz, threads, a Java looper's
  thread, a Runnable, a C# idle handler, EglPlatformGraphics.TryCreate) took milliseconds. What
  waits there: the compositor's first frame (ServerCompositor joins the render loop, which sets
  the frame timer's Tick) waits on the main thread for the timer's "Choreographer Thread" to
  prepare a Java looper and take the NDK's choreographer (AChoreographer_getInstance, DllImport
  "android"). The cause, in logcat: "Timeout while waiting for shared library 'libandroid.so'
  to load", then the same for 'android', 3 s apart. CoreCLR's host on .NET 10 loads a library the
  app does not ship by sending System.loadLibrary to the main thread when the first P/Invoke into
  it comes from another thread, and gives up after 3 s for each name (then dlopen works): the main
  thread waiting for that thread waits out both (dotnet/android#12826, the same with libGLESv2 and
  GLSurfaceView; fixed for .NET 11 RC 2 by dotnet/android#12863, which dlopens such libraries
  directly; no .NET 10 fix found). MainApplication.OnCreate calls AChoreographer_getInstance once
  on the main thread before Avalonia starts (under 2 ms), so the library is loaded: the windowing
  11-157 ms, the first frame at 0.27-0.34 s on the Red Magic (Mono's 0.46 s), 1.4 s on a
  Galaxy S7 (LineageOS 14) where it was 7.6 s without the call. dotnet/android#10914 (Avalonia,
  CoreCLR 6 s, Mono 1 s) was most likely the same. Any other system library the app's threads
  P/Invoke first while the main thread waits for them would wait the same way. The library no
  longer makes the settings when it is made (they named the GPU, which started Vulkan with the
  app when the renderer was the GPU), and reads the games' .exe icons on a pool thread, the
  cards showing the name's first letter until then.
- Reading ahead (2026-10-12, ScnVm.ReadAhead.cs): each scenario the scripts read (by any opcode
  or by the background loader 00CE) is searched for the archives' pictures and sounds it names;
  when the scripts read one of them, the next six are read on pool threads (32 MB of the file
  cache's at most waiting), so a scene's loads find them ready. Only with LoadInBackground (the
  players; ScnBoot SCNBOOT_BGLOAD=1, SCNBOOT_AHEAD=0 without it). The background loader makes a
  run's pictures depend on time (two runs without reading ahead differ as much as one with it).
- A game whose .exe is not in GameMap (renamed, or a version GARbro-Mod does not list) is found
  by its keys (2026-10-11, Core `Game/SchemeDetector.cs`): every scheme with keys is tried on up
  to 6 files with a known start once decoded (S25, Ogg, RIFF), 3 an archive, the smallest
  archives first (their indexes decode quickest), and stops at the first file that comes out
  wrong. An archive opening proves little (its index does not use the ShiinaImage). On the 16
  games here (GameMap left out) every keyed one gave its own scheme alone, in 0.2-0.4 s; Ao no
  Juuai (WARC 1.5, files without the per-game key) gave 24 that all decode it. The Avalonia
  player's "Add games…" adds a game its .exe does not tell this way (one scheme: at once;
  several: the user picks under the cards); library.json keeps it (LibraryGame.Scheme) and
  both players open the game with it (GameLibrary.SchemeFor). Checked on hard links of Bitch
  Shimai's archives renamed ZZ_*.WAR with no .exe (scratch detecttest --library).
- `0158` (a file's size; START asks it before every `00CE`) reads the size from the archive's
  index instead of decoding the file (checked: the index's unpacked size is the decoded length
  for every entry of the eleven games). `00CE` itself is the engine's background loader (START
  polls `00CF` every 5 ms and goes on drawing): in the players (ScnVm.LoadInBackground,
  2026-10-11) a file not kept yet is read on another thread (the archives read under their lock;
  the extra crypts after it keep no state), `00CF` says 1 until it is read, and `00D0` / `00D1` /
  the next `00CE` take it into script memory; ScnBoot loads at once (its frames the same from
  run to run) unless SCNBOOT_BGLOAD=1, with which the verify runs end as before, a few lines
  apart in time.
- YH1 (Huffman) entries, some of the music, are decoded with a 12-bit look-up table instead of
  a bit at a time: Sena's BGM25 (4.3 MB) 80 ms -> about 15 ms; the same bytes as before for the
  50 YH1 entries of the eleven games.
- `0562` draws whole rows of 1684 x 1261 pictures in Sena (zoomed characters); its runs are
  read and written once a run and blended a pixel (dword) at a time: 40 ms -> 17 ms.
- The compositor (04C4) gathers the shown entries once and sorts them by (priority, index), and
  draws rows straight into script memory; it costs about 1-2 ns a pixel, under 1 ms a frame in
  the opening.
- A game closed leaves its managed part (the file cache, pictures and sounds read, a movie's
  streams: large objects) to a collection the home screen, allocating next to nothing, never
  brings on: Ao no Juuai played again and again in the Avalonia player grew by about 85 MB a
  time (nothing held it: a test that ran the dispatcher's jobs and collected found 3 MB left).
  Both players now collect everything, the large objects compacted, once a game has closed
  (2026-10-11, Core `Game/GameMemory.cs`): six plays of Ao no Juuai, the home screen 149-168 MB
  after each (it was 239, 392, 286, ...).
- **Flat memory** (2026-10-09, branch flat-memory; Scripting/ScnAddressSpace.cs). The scripts'
  memory was 64 KB pages made on first use, every read and write looking its page up and the C#
  routines copying row by row across pages. It is now the whole 32-bit address space as one block
  of virtual memory, a script address being base + address: `mmap` with `MAP_NORESERVE` (Linux,
  Android, macOS: every address there at once, physical memory only for the pages written); on
  Windows the 4 GB are reserved and each 1 MB part committed on its first use (commit counts
  against RAM + page file, so not all 4 GB at once; 16 MB parts committed about twice the RAM
  used): every access tests a table of 4096 flags, and a part is committed with the first page
  of the next, so an access of up to 8 bytes needs only its first byte's test. Memory freed reads as zero again: whole pages go back to the system
  (`mmap` over them / decommit and commit again), the rest is cleared. The pages are the system's
  (`Environment.SystemPageSize`): until 2026-10-18 they were taken as 4 KB, and where they are 16 KB
  (Apple's ARM Macs, Android devices built for 16 KB pages) `mmap` refused a freed block's pages
  that did not start on one ("Could not map script memory"), and of one that did, it cleared the
  whole last page, up to 12 KB of the block after it. `ScnVm.Bytes` gives a block
  as a span to work on in place: the compositor draws its rows into it and reads the sprites'
  runs from it (a frame row drawn over itself is copied first), BlendRows (`04F6` / `0500`) reads
  and writes rows in place with `Vector<T>` for the MMX blocks (600 random cases against the
  paged code, sources on the destination and a few rows off among them), copies are one memmove.
  The translated x86 code goes through the same reads and writes (now a pointer and, on Windows,
  the flag test). A 64-bit process only (2026-10-13): until then a 32-bit process mapped the
  address space as 256 parts of 16 MB, and no heap block crossed a 16 MB boundary (one over 16
  MB started on one), in 64-bit too; the gaps that left cut the heap into pieces (Bitch
  Gakuen's PRO02_02.TXT, line 1437: 194 MB free in 31 ranges, none of the 36 MB asked for). That
  code is on the branch legacy-32bit; blocks now go anywhere, 16 bytes aligned. Checked in ScnBoot: the pictures of
  Re: Rem Plus's zoomed prologue (105, every 25 frames to 2600) and Oreimo's park route (61,
  every 100 frames to 6000) are the same as with the paged memory, and SCNBOOT_VERIFY_NATIVE
  agrees; whole runs (best of 3, Windows, 6 cores): Re: Rem Plus 6.9 -> 6.6 s, Oreimo 7.8 -> 6.7
  s, the compositor about 13% less (Oreimo 04C4 1.79 -> 1.55 s), 04F6 0.54 -> 0.31 s. Memory,
  after the two fixes below (paged -> flat, ScnBoot, working set): Oreimo's park route to frame
  3500 peak 186 -> 175 MB, mean 155 -> 147 MB; Re: Rem Plus through its first route (風呂掃除,
  frames 7000-14000, then its route menu) peak 807 -> 422 MB, mean over the route 535 -> 359 MB.
  The scripts' memory in RAM is about the same (Re: Rem Plus 237-277 MB paged, 229-259 MB flat);
  the paged memory's pages were on the GC heap, which kept garbage beside them. Commit with 1 MB
  parts: Re: Rem Plus 514 MB at frame 12000 of that route (753 MB with 16 MB parts).
  Not yet run on Linux, macOS or Android (the `mmap` path).
- **The hot C# routines on script memory in place** (2026-10-10): scale32 reads its source rows
  and writes its destination rows in place; subpixel32, blend32 and rule alpha too, a source row
  being copied first when it shares bytes with the row written (as the x86 code reads a row
  before writing it) or is not one piece of memory (`ScnVm.ReadView`); 0562 draws a run in place
  (dwords read and written unaligned, so ARM 32-bit is safe); 0568 works in place where its
  inputs are the output or apart from it (in parts of 64 KB on all cores, as before). enlarge32
  keeps copying its rows (it works on them as dword arrays; one memcpy each now) in buffers its
  threads keep. The page-touching loops before rows are shared out between threads are gone
  (nothing to make first). Fewer allocations a frame: scale32 keeps its tables and work arrays
  from call to call, the scopes of named variables (`03CF`) are used again. Re: Rem Plus to frame
  15000 of its first route: about 1.7 -> 1.26 GB allocated by the engine. ScnBoot's pictures
  (Re: Rem Plus's zoom and first route, Oreimo's park route: 183) are the same as before, and
  SCNBOOT_VERIFY_NATIVE agrees on Oreimo's route (rule alpha, blend32, subpixel32) and Re: Rem
  Plus's zoom (scale32).
- **Garbage that made the players big** (2026-10-09, found measuring the flat memory). START
  asks whether the game's archives exist (`010E`; `0158` the same way): for a file that is not
  in the archives `ScriptFileSize` read the loose file to know its length, so every start read
  Re: Rem Plus's `REMPLUS_G.WAR` (678 MB) and `_V.WAR` (111 MB) into arrays; `IScnHost.LooseFileSize`
  now takes the length from the folder (both players and ScnBoot). And scale32 made its band
  buffers (rows, 16-bit sums, prefix sums) anew at every call, about 2 MB a call in zoomed
  scenes, tens of GB over a route; each thread keeps them now while the sizes stay. Re: Rem Plus
  through its first route allocated 69 GB before, 6.9 GB after (most of the rest is ScnBoot's own
  input lists); its working set had reached 1.7 GB with the flat memory (the GC ran a full
  collection four times in 30,000 frames) and 0.7 GB with the paged one.
- ScnBoot stall detection: frames over 1 s are logged ([slow]); a frame over 5 s counts the
  instructions per script address and reports the top ones every SCNBOOT_STALL_REPORT seconds
  ([stall]); over SCNBOOT_STALL seconds (default 60) the run stops with a picture.
