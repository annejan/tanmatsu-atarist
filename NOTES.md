# Notes: an Atari ST for the Tanmatsu

## Scout (2026-12-30)

Three routes were read in their source.

| | Hatari 2.6.1 | Own machine around our Musashi | esp32ste (chosen) |
|---|---|---|---|
| Source | hatari/hatari 8f6d60f | tanmatsu-amiga-menu's core | rlucencic/esp32ste 7071242, esp32emu 5bd89db |
| CPU core | UAE's, 53,185 lines in `src/cpu/*.c` | Musashi | Musashi (evansm7's fork), 1.25 MB of handlers |
| Rest of the machine | complete, the reference | to be written | ST, Mega ST, STE, Mega STE: MFP, GLUE, shifter with borders, blitter, WD1772, YM2149, DMA sound, ACIAs, IKBD |
| Disks | .st .msa .dim .stx (.ipf with a library) | to be written | .st, .msa (both written back), .stx |
| Runs on a P4 already | no | the CPU does | yes: M5Stack Tab5 (P4 at 360 MHz, as the badge) |
| Licence | GPL-2.0-or-later (`readme.txt`, `gpl.txt`, file headers) | MIT | MIT (`LICENSE` of both repositories, Musashi's `readme.txt`) |

**esp32ste.** It is by the author of esp32ami, the core of our Amiga app, and
uses the same Musashi. The machine is a plain C component with no board code
(`components/atari_st/include/st.h`): the caller gives the memory and runs a
frame at a time. It checks itself against Hatari. STE comes free.

Licences of what is linked: esp32ste and esp32emu's `musashi`, `emudbg`,
`diskspace`, `z8530` and `am7990` are MIT. Musashi's folder also holds
SoftFloat 2b, whose own licence asks for indemnity. A 68000 has no use for
it, but Musashi's table of instructions names the 68040's FPU handlers, so
the linker takes it in (the scout first said it would not). See "SoftFloat",
below.

**Speed, by the author's figures, not measured by us:** on the Tab5 (P4,
360 MHz) TOS 2.06 at 4 MB, low resolution: 100% of real time with core 1 36%
busy (esp32ste `CLAUDE.md`, 2026-10-17), 40 to 42% on ESP-IDF 6
(2026-11-16). The 68000's prefetch came later and cost their ESP32-S3 board
about a fifth. The badge's P4 runs at 360 MHz too (its chip is older than
revision 3). One thing differs: the Tab5 copies its code to PSRAM
(`CONFIG_SPIRAM_XIP_FROM_PSRAM`), which an AppFS app cannot do, so here the
68000's instructions are read from flash. Our estimate for the badge: 45 to
65% of one core at 8 MHz, so every frame at 50 Hz.

**Memory, estimate:** ST RAM 1 MB (4 MB at most), ROM copy 256 KB, opcode
tables 320 KB, pictures about 3 MB. Far below the 32 MB.

**Size, estimate:** the 68000's handlers are 1.25 MB on x86-64 at -O2. On the
P4 the app would be 1.5 to 2 MB.

**Save states:** the engine has none. State is in statics of about 15 files
and in Musashi. Not in the first version.

**TOS:** the owner's `tos.img` is TOS 1.02, UK, 50 Hz (header: version 0x0102,
date 0x04221987, os_conf 7). The engine knows 1.00, 1.02, 1.04, 1.62, 2.05
and 2.06. EmuTOS 1.4 (GPL-2.0-or-later, `doc/license.txt` in its package) has
a 192 KB image that an ST can take. As a program for the emulated machine it
is apart from the app, which stays MIT; the app must name it and its source.

### Their Finest Hour

Two plain 720 KB `.st` images, FAT12, no boot program and no AUTO folder. The
game is `BOB.PRG` on disk 1, started from the desktop: it needs a mouse, or a
way to start a program without one. `MB.PRG` is the mission builder. Files
named `SIDE2` (disk 1), `SIDE3` and `SIDE4` (disk 2) mark the sides.

## What the owner said

- 2026-12-30: "we don't have an ST emu yet . . should be doable . . also other
  older Atari machines". The first game: Their Finest Hour.
- 2026-12-30, "yes" to starting two ROM images of the official EmuTOS 1.4
  package in this emulator on the PC, with four screenshots.
- By way of the coordinator: the mouse by the badge's keys and by a gamepad
  matters most; save states stay out of the first version; without a TOS a
  page says which file goes where, with a clean place for a built-in ROM.
- For all emulators: "keep it simple, clean and lean", "useability above all".

## Decisions

- Upstream stays unmodified, as submodules in `external/`. Of esp32emu only
  `musashi`, `emudbg`, `diskspace`, `z8530` and `am7990` are built.
- Licence of the port: MIT.
- One app for badge and PC. `main/` is the ST. `frame/` is what any emulator on
  the badge needs: start-up with its marks and crash report, card, picture,
  sound, keys and USB (`badge.c`, `main.c`, `start.c`, `entry.c`), the same for the PC
  (`host.c`), the script player, zip files, disk sets, safe files. It knows an app by its
  `main/appconf.h` and `frame/app.h`. tanmatsu-atari8 uses it unchanged, by a submodule.
  It should go to the port kit.
- Data folder `/sd/atarist`: TOS images, `settings.txt`, `games/` (settings
  per game), `work/` (copies of the disks that the ST may write).
- Machines: 520 ST, 1040 ST (default), ST with 4 MB, STE with 1 and 4 MB. A
  colour machine starts at 50 Hz. The TOS is found by its header, not by its name.
- Mouse or joystick by the arrow keys: "by the program" reads what the ST's
  keyboard processor was told (mouse off, or the joystick asked for).
- The clock is the codec: the ST runs until its sound is one frame and a
  half ahead, the sound task takes 25,033 Hz to the codec's measured rate.
- What runs for every instruction or line of the picture is in internal RAM
  (`main/linker.lf`), 41 KB; the effect is not measured.
- Core 0: the ST. Core 1: sound (priority 6), picture, USB. The keyboard
  task goes to priority 7, above them.
- The picture is drawn only when the ST's screen changed
  (`st_screen_signature()`).

## SoftFloat

`m68040_fpu_op0` and `m68040_fpu_op1` in Musashi's table lead to SoftFloat.
The linker flag `--wrap` for both, with empty functions in `main/machine.c`,
cuts that: a 68000 never runs them. `tools/check-softfloat.sh` looks for
SoftFloat's functions in the ELF and in the map file; `make build` runs it.

## Save states: what they would cost

Not in the first version. The state is the ST's memory (0.5 to 4 MB), about
20 KB in statics of the machine's files (measured on the PC: 6 KB in
Musashi's `m68kcpu.o`, 13 KB in the machine without `gemdos.o` and the hard
disks), and the disks in the drives. The engine has no function to write or
read it. It would need one pair of functions in each of about 12 files, or
one change to the linker script that puts all of the machine's data in one
piece, with the pointers in it corrected after loading. Estimate: one to two
days with the tests, about 10 KB of code, 1 to 2 s to write 1 MB to the card.
Either way breaks with every update of the engine, so the best place is
upstream.

## EmuTOS as the ROM that comes with the app

Agreed with the coordinator for 0.1.0. Tried on the PC: EmuTOS 1.4 `etos192us.img` as an ST and
`etos256us.img` as an STE, colour and black and white, all four reach the desktop. Their
Finest Hour starts and flies with `etos192us.img`. Not tried on the badge.

- **As a file beside the app, not in the binary.** The app repository's
  `assets` puts files in `/sd/apps/com.annejan.atarist` or
  `/int/apps/com.annejan.atarist`. `find_tos()` in `main/app.c` looks there after the
  player's own folder, and only when a machine has no TOS yet.
- **Size:** 196,608 and 262,144 bytes on the card or in `/int`; nothing in
  the app itself. In the binary they would be 115,399 and 150,693 bytes
  deflated.
- **Which language:** `us`. The badge's keys have American letters. The `us` images are
  made for 60 Hz, but the engine sets the machine to 50 Hz: 251 frames in 5 s with the `us` and with the `uk`
  images, for the ST and the STE.
- **Licence:** GPL-2.0-or-later, its own program for the emulated machine; the
  port stays MIT. GPL-2 section 3 wants the source with it. Its last
  paragraph accepts the source at the same place as the binary. So `emutos-src-1.4.tar.gz` is an asset of the
  release, and lies in the app's folder in the app repository (without an `assets` entry: the badge does not fetch
  it). `EMUTOS-LICENSE.txt` goes with the images, and `LICENSE` names EmuTOS, its version and its source.
- **The source archive** is the project's own (SourceForge, 1,299,705 bytes). Its 519 files are the same as
  those of the tag `VERSION_1_4` (978e375, 2025-06-07) of `github.com/emutos/emutos`, byte for byte: sources, `Makefile`,
  `release.mk`, the tools and `doc/license.txt`. Not proven: that the official images were built from it. They were
  not built again to compare; the package's readme names GCC 4.6.4.
- `tools/get-emutos.sh` gets the three official packages, checks their SHA-256 sums and takes the four files out.
  The images are not in git. CI runs it in every run, so that a download that fails shows before a tag.
- **An empty card.** The list of files had only `games/` and `work/` in it, the app's own folders, and the way to the desktop was behind
  Esc. Now the menu comes first when there is nothing to choose, with *Start without a disk* chosen and a line that says where disks go
  (`disks_any()`, `gamemenu_t.no_files`). `make -C host emutos` does this start by the keys, by a gamepad and by a mouse.
- **Open:** the owner's word on shipping EmuTOS, which goes with their word on the release, and whether the app repository's maintainers want
  the source archive there.

## Checked on the PC

With TOS 1.02 (UK) and the scripts in `host/scripts`:

- Their Finest Hour from the list of files to a flying Spitfire, by the
  badge's keys alone (`tfh-keys.txt`) and by a gamepad alone (`tfh-pad.txt`).
- All pages of the menu, disks changed over in both drives, a restart in black
  and white (640x400, 71 Hz) and Fn + N (`menus.txt`).
- Medium resolution by the desktop's own dialog, with a USB mouse
  (`medium.txt`).
- A new folder on disk A is there after a restart of the app; "Original
  disks" throws it away (`save.txt`).
- `make -C host test`: 72 checks of the zip and disk code, the badge's picture
  code, 8 checks of the keyboard processor and 10,003 of the STE's picture registers
  (below).

Not checked: `.stx` files, sound by ear.

## The keyboard processor

A test of 71 demo sets on the PC (2026-12-30) found two faults. Both were
checked against the engine's `acia.c` and against Hatari's `src/ikbd.c`:

1. The app told the engine the stick's state in every frame, and the engine sends
   a packet ($FF, state) for each call. The real processor speaks only when the stick
   changes. A program that reads the keyboard by itself took the packets for keys.
   Now `machine_joystick()` passes on changes only. A stick that is held is said
   again after "report joystick events" ($14) and after a reset ($80 $01), as in
   Hatari, after the menu, and when the machine starts. For $16 the engine keeps
   the state itself.
2. After "pause output" ($13) the engine waits for "resume" ($11). In the real one
   any command starts the output again. `__wrap_acia_write()` in `main/machine.c`
   does that; the engine is unchanged.

`host/test_keyboard.py` starts the ST with a small ROM of its own, so it needs no
TOS, and compares each byte that the ST gets. Without repair 1 all 8 checks fail,
without repair 2 the check "pause" fails. Sending changes only, without the rules
for a held stick, fails three. Cuddly Demos, The Union Demo, Glokzilla, Suretrip II
and JAPAN react to keys now on the PC; Their Finest Hour still flies by keys and
by gamepad.

**For the engine's author** (not sent): fault 2; "joystick monitoring" ($17), "fire
button monitoring" ($18) and "joystick as cursor keys" ($19) are ignored; a reset
and $14 do not report a stick that is held.

**Demos that still fail** (the list is the test's, the causes are guesses; nothing
was repaired):

- Picture timing: Dark Side of the Spoon (ULM, 1991), two of three frames are
  noise, its full-screen sync fails.
- Crash or black: warptYMe (YM Rockerz, 2006), bombs after two minutes; Outline
  2007 invite (tSCc), black at 60 Hz; STreet Art, black after 60 s from the AUTO
  folder, but it works from the desktop.
- Menu without a reaction: Froggies over the fence (Overlanders, 1993), its
  pointer does not move although the mouse's packets are sent.
- "By the program" chooses the joystick for programs with a keyboard handler of
  their own. Mindbomb and The B.I.G. Demo want the cursor keys, Froggies the mouse.
- 23 demos need an STE, and there is no TOS for one here.

## The STE's picture registers

From test build 5 on. The STE has two registers that a
demo rewrites from line to line: the fine scroll (`$FF8265`) and the line offset
(`$FF820F`, words added after a line). The engine copied both once a frame.

When a write counts:

| Register | For this line | Later |
|---|---|---|
| `$FF8265` | up to cycle 56, where the display starts | from the next line on |
| `$FF820F` | up to the end of the line's display (376; 464 with the right border open) | from the next line on |

Outside the display's lines both count at once. The limits are those of Hatari
(`src/video.c`, `Video_HorScroll_Write()` and `Video_LineWidth_WriteByte()`), read, not
copied. Atari's own text for the STE gives no cycle for the change. It says that a program
has about 144 cycles after a line's data to reload the registers, before the next line
uses them (<https://mikrosk.github.io/doitarchive/doit_st/0309.htm>), which agrees. The
engine counts 4 cycles less than Hatari for a write, so its limits are 52 and 372.

- Each line now keeps its own fine scroll for the picture. That was the fault of the trial
  patch with Save The Earth: the demo writes the scroll of the NEXT line at cycle 492 of
  nearly every line, and the trial drew the whole picture with the frame's last value.
- The engine stays unmodified. `patches/esp32ste-video.patch` goes on a
  copy of its `video.c`, in `main/CMakeLists.txt` and `host/Makefile`. A patch that no
  longer fits stops the build. The copy is also called `video.c`, so `main/linker.lf`
  keeps it in internal RAM.
- `host/test_video.c` runs that `video.c` alone, with writes at set lines and cycles, on
  both sides of both limits: 10,003 checks. The engine's own file fails 4,758 of them,
  the trial patch 2,949. On an ST the registers do nothing, before and after.
- ST unchanged: 43 demos, 120 s each, 1,290 pictures, and the six scripts (50 pictures
  and their sound) are the same byte for byte.
- STE with TOS 1.62, 23 demos: More Or Less Zero, The Art of Profanity, He'e nalu Uhane
  and We Were @ get back scenes that were garbled; in Save The Earth,
  Pacemaker and Talk Talk 2 some pictures now stand up to 15 pixels to the left (a title
  in Talk Talk 2 is in the middle only now).
- Cost for one frame on the PC (user time, best of 5): ST +0.4% (460 to 462 us, 569 to
  571 us, within the spread), STE +0.2% and +0.3%, Save The Earth +4.9% (317 to 332 us).
  On the badge: "test build 6", below.
- Not done: `$FF8264` (fine scroll without the extra fetch); the engine ignores it. The
  two demos traced that write it (Pacemaker, The Art of Profanity) write 0. A line of 230 bytes with fine scroll reads 8 bytes
  more here and 2 more in Hatari.

### The blitter takes the bus for 8 cycles

From test build 6 on (`patches/esp32ste-blitter.patch`). STrange roboTS and Circus
back2STage open the borders with a blit in every line. That line took 504 cycles here and
has to take 512, so the writes for the borders drifted by 8 cycles a line. Hatari's
`Blitter_BusArbitration()` charges 4 cycles when the blitter takes the bus and 4 when it
gives it back; the engine's `turn()` charged neither. With them STrange roboTS and more
scenes of We Were @ and He'e nalu Uhane are right. Circus back2STage has both borders open,
but is still garbled.

20 Years Atari STE Megademo looked worse at first, its title smaller. It is right: the demo
opens the bottom border with a write at the end of line 262. That write came on line 259
before, and the border stayed shut. Now it opens, and the app shows the picture with its
borders. An ST has no blitter.

## Where the time goes: SaboTagE

On the badge (revision 4, 2026-12-30) this STE demo at 60 Hz needed 15.0 to 17.7 ms for a
frame of 16.7 between 24 and 50 s after its start, and the sound had gaps. The PC has the
same shape: 215 us a frame there, 108 in the light parts. So it is work, not the cache.
callgrind on 60 frames of it:

- The demo writes the palette all along each line, about 10,000 colours a frame. One write
  went through nine functions, and they were 65% of the machine's work. The largest were
  the place of the write in the line (14%), the note of the colour (13%) and
  `m68k_get_reg()` (11%), which put the whole status register together for one bit, twice
  for each access.
- The repairs change nothing for the program: `mem.c` (a short way to the palette, the
  supervisor bit by itself), `buspos.c` (the place worked out once for an instruction, not
  for each word) and `st.c` (Timer B's check).

| PC, us a frame | before | after |
|---|---|---|
| the start: TOS 1.62 looks for a hard disk | 216 | 182 |
| SaboTagE, colours in every line | 209 to 220 | 129 to 140 |
| its light parts | 107 | 106 |

- The black screen before the demo costs so much because TOS 1.62 waits ten seconds for a
  hard disk, in a loop of five instructions that reads the MFP and the 200 Hz counter: the
  dearest kind of access here. It does no harm.
- The long single frames, 38 to 138 ms, were the test's own: each of them falls in a 5 s
  window with a `say` or a `shot` of the script, which wrote to the card in the machine's
  task. The lines have a task of their own now. The frames of 20 to 37 ms while a demo
  loads were reads of the card: an `.st` image is now read into PSRAM when it goes into
  the drive (`floppy.c`). What the ST writes still goes to the card at once, so a save can
  still be a long frame. `.stx` images are read from the card as before.
- When the machine is still too slow, the sound gets slower and lower in place of gaps
  (`frame/soundpace.h`): only below the ring's low mark (700 frames), where pictures are
  left out already, by a quarter at most. The delay stays as it was. On the PC with a
  model of the badge: 6% too slow for 5 s gave 86 gaps, now none.
- Unchanged byte for byte: 43 ST demos (1,290 pictures), the six scripts with their sound,
  and with the speed patches alone 23 STE demos (575 pictures).
- FirST Love's costliest part (76 to 92 s) is 187 us a frame on the PC. By the numbers
  above that is an estimated 14 to 16 ms of its 20 on the badge.

`host/scripts/speed.txt` measures SaboTagE, FirST Love and Their Finest Hour on the badge
in under three minutes: the `mark` lines in `record.txt`.

## Badge protocol

The worker that wrote this did not touch the badge. A test build plays
`/sd/atarist/autorun.txt` once (the words are in `frame/script.h`), keeps
pictures and `record.txt` in `/sd/atarist` and goes back to the launcher.

## On the badge: 2026-12-30, the test build of 334e961

The coordinator ran it three times (launcher v0.4.3, TOS 1.02 UK, a script
with the keys alone, 97 to 103 s each).

| What | Measured |
|---|---|
| Speed | 250 ST frames in 5 s: full speed at 50 Hz |
| One ST frame with its picture, mean over 5 s | 8.4 to 11.4 ms; 12.5 ms in one stretch that drew 193 of 239 frames |
| Longest single frame | 22.2 ms (a frame lasts 20) |
| "ran dry" of the sound ring | 0, but 15 to 62 in the 5 s around a screenshot, 151 at the start |
| Internal RAM free | 188,963 bytes (least 185,739) |
| PSRAM free | 26.2 MB |
| Stack left | main 29,800 bytes, sound 3,288 bytes |

So the ST takes about half of core 0: no work on speed is needed.

Seen to work: the start, the list of files, TOS and the desktop, the zip with
its two disks, the pointer by the arrow keys, starting the game from the
desktop, the game's main menu, Leave.

**Two faults of `frame/badge.c`** that the PC could not show, because `host.c` has
its own picture code. The coordinator found and mended both, and saw both work
on the badge with the third test build (1d13c9b): the menu, the list of files and
the start of a game.

1. The menu's page came out as stripes: it has lines of 800 pixels and was handed
   over with the machine's 832 (90be436).
2. The first picture of a game could wait for ever, until the stall detector ended
   the app after 30 s: `offered[]` is NULL until a buffer was offered, and
   `tpk_display_picture_busy(NULL)` is true while nothing waits (1d13c9b). It came
   in after the build of the three runs above.

`frame/test_badge.c` (in `make -C host test`) now compiles the real `badge.c`
against a display with the kit's rules. It fails on cb8c03e (both faults) and on
90be436 (the second), and passes on 1d13c9b.

**Not seen yet:** a flight, the gamepad, the options pages of the menu, saving on a
disk, black and white, medium resolution, sound by ear. The script lost its
way for two reasons, and its lines "in the cockpit" in the log are only the
script's own words:

1. Two presses of the left space bar 200 ms apart did not open the disk.
   Fn + left space bar did.
2. The pointer went about 10 ST pixels too far after 1075 ms of the right
   arrow key; 1030 ms hit the program's icon. In the game's menu 253 ms ended
   just above "Fly Training Flight".

A script has to move the pointer by ST frames, or to a place, and not by
milliseconds. That is still to do. The owner plays by hand first.

## On the badge: 2026-12-30, test build 6 (4cd053e)

The coordinator ran `host/scripts/speed.txt`, in 175 s: TOS 1.02 for the ST, 1.62 for the STE. The time is that of one
frame with its picture and its sound data. "Dry" counts blocks for which the sound had no data.

| Part | Frames | Drawn | Mean | Longest | Longer than a frame lasts | Dry | Slowest sound |
|---|---|---|---|---|---|---|---|
| SaboTagE: TOS looks for a hard disk | 499 | 5 | 12.2 ms | 15.0 ms | 0 | 151, at the start | 100% |
| SaboTagE: loads | 984 | 2 | 7.5 ms | 14.0 ms | 0 | 0 | 100% |
| SaboTagE: first part | 1258 | 166 | 8.0 ms | 15.7 ms | 0 | 0 | 100% |
| SaboTagE: colours in every line | 778 | 224 | 11.0 ms | 18.1 ms | 1 | 0 | 100% |
| FirST Love: loads | 406 | 31 | 7.3 ms | 18.4 ms | 2 | 54 | 95% |
| FirST Love | 598 | 337 | 10.5 ms | 15.1 ms | 0 | 0 | 100% |
| Their Finest Hour: menus, loading | 3861 | 818 | 9.3 ms | 17.2 ms | 0 | 95 | 100% |
| Their Finest Hour: the flight | 330 | 72 | 9.2 ms | 13.6 ms | 0 | 0 | 100% |

- The colours in every line took 15.0 to 17.7 ms with revision 4; the estimate for this build was 10.5 to 11.5.
- The only gaps are at the start of a part and after a picture that the script keeps.
- Free at the start: 196,187 bytes of internal RAM, 28,416,116 bytes of PSRAM.
- The owner said of revision 4 that FirST Love, Darwins Dilemma and SaboTagE look and sound nice, SaboTagE "a bit crunchy", and
  that changing demos in the menu "is super". Nobody has heard SaboTagE with this build yet.

## Short presses of the gamepad

On 2026-12-30 the script `pad.txt` of tanmatsu-atari8 failed on the badge with the same `frame/` as here: the list stayed on its
first row. Two faults, neither in the menu's wrap upwards:

1. **The test player.** Its clock began before the app read the ROMs and the folder. All steps of those 2 s then ran in one
   call. Keys wait in a queue, but the gamepad is a state, so its presses and releases cancelled each other. `HOST_SLOW=1`
   gives the PC build the badge's waits: it then failed in the same way, picture for picture. Now the script's clock counts
   at most 50 ms between two looks of the app.
2. **The app itself.** The menu asks for the gamepad's state when it looks. A press that began and ended while a page
   was drawn, a folder read or a disk unpacked was lost, and one that was held at the first look after more than 250 ms was
   taken for held from before. With the keys nothing was lost. Now a timer samples the gamepad every 5 ms and each change
   waits for a look (`frame/padqueue.h`). `frame/test_padqueue.c` plays taps into such a gap: without the queue none of
   three arrives, with it all three. A game's start throws away what waits.

Builds up to 6665cee have both. The first fault is in test builds only.

A short click of the mouse in such a gap over 250 ms is still lost: the kit's menu forgets it at its first look.

## Release 0.1.0

The code is that of test build 6 and two changes: the menu comes first when the card has nothing to choose ("EmuTOS", above),
and short presses of the gamepad are kept ("Short presses of the gamepad", above).
The six scripts give the same 50 pictures as test build 6 on the PC. Not on a badge before the release: this build,
EmuTOS, a gamepad, a mouse, a USB keyboard, black and white, medium resolution, saving on a disk. `.stx` files were not tried
anywhere.

What must be public before the tag: nothing but this repository. Its submodules are (port kit v0.2.1, esp32ste 7071242, esp32emu
5bd89db). tanmatsu-atari8 needs this repository public first, with the commit that it names.

## Builds

| Build | Size | 64 KB pages of 128 in AppFS | State |
|---|---|---|---|
| release (`RELEASE=1`), 2026-12-30 | 1,461,136 bytes | 23 | 334e961, never on a badge |
| test (`TEST=1`), 2026-12-30 | 1,475,376 bytes | 23 | 334e961, three runs on the badge |

`frame/` was split off after these two builds. Builds with it:

| Build | Size | State |
|---|---|---|
| test, 2026-12-30 | 1,476,144 bytes | 1d13c9b, on the badge: menu, list of files and the start of a game work |
| release, 2026-12-30 | 1,461,856 bytes | e11447b (the same app code), never on a badge |
| test 4, 2026-12-30 | 1,476,304 bytes | c1a5931, never on a badge |
| release 4, 2026-12-30 | 1,462,016 bytes | c1a5931, never on a badge |
| test 5, 2026-12-30 | 1,476,656 bytes | 3d4753b (branch `ste-line-registers`), never on a badge |
| test 6, 2026-12-30 | 1,478,192 bytes | 4cd053e (the same branch), on the badge: "On the badge", test build 6 |
| release 0.1.0, 2026-12-30 | 1,463,280 bytes, 23 pages | 9f0a2d8, built in a new clone with its submodules from GitHub, never on a badge; replaced by the next |
| release 0.1.0, second build, 2026-12-30 | 1,465,248 bytes, 23 pages | a90e8a3 (short presses of the gamepad), built in the same way, never on a badge |

All pass `tools/check-page-tail.py` and `tools/check-softfloat.sh`. Of the
size, the 68000's instructions are 886 KB. Internal RAM: 123 KB of code (41 KB of it
the machine's), 88 KB of data. The ELF has none of SoftFloat's functions, where
the library `libmusashi.a` has 108; the map file lists `softfloat.c.obj` with
discarded sections only (0 bytes placed).

## Lessons for the skill

- For an ST, STE, Mac, CPC, C64, MSX or 800XL: rlucencic's esp32* emulators are MIT, plain C components for the ESP32-P4 without board code, with a host harness; the caller gives memory and runs frames. Source: external/esp32ste/components/atari_st/include/st.h (7071242). Badge: no. Belongs: choosing.md.
- Musashi links SoftFloat (its own licence, indemnity) also for a 68000: the instruction table names m68040_fpu_op0 and m68040_fpu_op1. `-Wl,--wrap` with empty functions cuts it without touching upstream. Source: main/machine.c, main/CMakeLists.txt. Badge: no. Belongs: scaffold/patching.md.
- One script player in the app's shared code gives the PC and the badge the same unattended test, with the same file. Source: frame/script.c, host/scripts/. Badge: no. Belongs: playtest.md.
- A game that starts from the ST's desktop needs a double click, and two presses by hand or by pad are often too slow for it: give the double click a key and a button of its own. Source: main/control.c. Badge: no. Belongs: input.md.
- Whether an ST program wants the mouse or the joystick can be read from what it told the keyboard processor, so the arrow keys can follow it. Source: main/machine.c machine_mouse_wanted(). Badge: no. Belongs: input.md.
- A free ROM (EmuTOS, AltirraOS) can come as an `assets` file beside the app: no AppFS room, and its licence stays apart. Look in /sd/apps/<slug> and /int/apps/<slug>, after the player's own folder. For GPL files the project's own source archive goes beside them; compare it with the tag. Source: main/app.c find_tos(), tools/get-emutos.sh. Badge: no. Belongs: release.md.
- Start the app once with an empty card before the first release: the list of files had only the app's own folders in it, and the way on was behind Esc. Show the menu first when there is nothing to choose, with a line that says where the files go. Source: frame/disks.c disks_any(), host/scripts/emutos-keys.txt. Badge: no. Belongs: release.md.
- Emulated floppies: write to a copy on the card, never to the player's file, and give the menu one row that throws the copies away. Source: frame/disks.c. Badge: no. Belongs: storage-memory.md.
- An emulator's input call may send a message to the machine each time. Call it on a change only, and look up when the real chip repeats a state (after a reset, after a mode command). Source: main/machine.c machine_joystick(), host/test_keyboard.py. Badge: no. Belongs: input.md.
- A ROM of 100 bytes made by the test shows what a chip sends, without any file of the owner's. Source: host/test_keyboard.py. Badge: no. Belongs: playtest.md.
- Many demos in a row are a cheap test of an emulator: 71 sets found two faults that one game did not show. Source: NOTES.md "The keyboard processor". Badge: no. Belongs: playtest.md.
- A PC build with its own display code cannot show a fault of the badge's display code. Compile the badge's file on the PC too, with stub headers and a display that knows the line length of each buffer and keeps the kit's rule for "busy"; `--gc-sections` drops what the test does not call. Source: frame/test_badge.c (90be436, 1d13c9b). Badge: yes. Belongs: playtest.md.
- `tpk_display_picture_busy(NULL)` is true while the panel is idle: a list of offered buffers that starts with NULL waits for ever. Ask for NULL first. Source: frame/badge.c plat_picture() (1d13c9b). Badge: yes. Belongs: performance.md.
- A test script that moves an emulated pointer by holding a key for so many milliseconds hits its icon on the PC and misses on the badge (10 of 320 pixels after 1 s). Count the machine's frames, or move to a place. Source: host/scripts/tfh-keys.txt, NOTES.md "On the badge". Badge: yes. Belongs: playtest.md.
- A script's line "in the cockpit" is its own word, not a proof: only the picture shows where the game is. Source: NOTES.md "On the badge". Badge: yes. Belongs: playtest.md.
- A whole Atari ST at 8 MHz (Musashi, esp32ste) takes 8.4 to 12.5 ms of a 20 ms frame on the P4 at 360 MHz with 41 KB of it in internal RAM. Source: NOTES.md "On the badge". Badge: yes. Belongs: performance.md.
- "Disks" is a word: a search for "disk" and a letter took "Two Disks (Disk 1 of 2)" for disk S. Source: frame/disks.c find_number(). Badge: no. Belongs: storage-memory.md.
- A register that the engine takes once a frame may count line by line on the machine. Log each write with its line and cycle before the repair: the log shows for which line a value is meant. Source: patches/esp32ste-video.patch, NOTES.md "The STE's picture registers". Badge: no. Belongs: playtest.md.
- To test one file of an emulator cycle by cycle, `#include` it in a test that supplies the CPU's clock itself, and run the same test on the unpatched file: it must fail there. Source: host/test_video.c. Badge: no. Belongs: playtest.md.
- Before the search for slow frames in a game, look at which windows of the record have a line of the test itself in them: a note or a picture written by the game's task is a frame of 38 to 138 ms. Write them in a task of their own. Source: frame/badge.c note(), NOTES.md "Where the time goes". Badge: yes: with a task for the notes 1 of 778 frames was too long. Belongs: playtest.md.
- When the PC's time per frame has the same shape as the badge's, callgrind on 60 of those frames names the cause: here nine small functions for each palette write. valgrind's `--toggle-collect` on a wrapper of the frame function takes only those frames. The PC's gain foretold the badge's: 10.5 to 11.5 ms estimated, 11.0 measured, from 15.0 to 17.7. Source: NOTES.md "Where the time goes", "test build 6". Badge: yes. Belongs: performance.md.
- A demo that writes the palette all along each line makes about 10,000 writes to one chip a frame. Such a write needs a way of its own through the memory code: work out its place in the line once for an instruction, not for each word, and test one flag, not nine functions. Source: patches/esp32ste-mem.patch, patches/esp32ste-buspos.patch (a11ea17). Badge: yes. Belongs: performance.md.
- An accessor that builds a whole register for one flag is a hot spot in Musashi: read `FLAG_S`, not `m68k_get_reg(M68K_REG_SR)`. Source: patches/esp32ste-mem.patch. Badge: yes. Belongs: performance.md.
- Sound of a machine that is too slow: stretch it by the ring's level below the low mark, with a largest step, in place of gaps; end the range above one block of the codec. A small model on the PC finds the wrong constants. Source: frame/soundpace.h, frame/test_soundpace.c. Badge: yes, it ran; the badge was fast enough to need it once (95%, while a demo loads). Belongs: audio.md.
- Move an emulated pointer by a way (`mouse 0 10`), not by a key's time, where a script has to hit a line of text. Source: host/scripts/speed.txt. Badge: yes. Belongs: playtest.md.
- A chip that takes the bus costs time for the change over too, not only for its own accesses: 4 cycles when the ST's blitter takes it and 4 when it gives it back. Without them a full-screen demo drifts by 8 cycles in every line and its picture is noise. Garbled pictures that begin with a blit in every line point here. Source: patches/esp32ste-blitter.patch, NOTES.md "The blitter takes the bus for 8 cycles". Badge: no. Belongs: playtest.md.
- A change of one file of a component that is a submodule: patch a copy at configure time, take the original out of the target's SOURCES and put the copy in. With the same file name the linker fragments still match. Source: main/CMakeLists.txt. Badge: yes. Belongs: scaffold/patching.md.
- A gamepad that is read as a state loses each press that ends before the next look; keys come as events and are safe. Sample the pad beside the app and queue its changes, one for each look. Source: frame/padqueue.h, NOTES.md "Short presses of the gamepad". Badge: the fault yes (tanmatsu-atari8's pad.txt, 2026-12-30), the repair not yet. Belongs: scaffold input, playtest.md.
- A test script's clock must go with the app's looks at its input, not with the wall clock, else a slow start runs many steps in one call and presses cancel each other. Give the PC build the badge's waits, then it fails there too. Source: frame/script.c script_due(), frame/host.c HOST_SLOW. Badge: the fault yes. Belongs: playtest.md.

## For the port kit

`frame/` is used by two apps now, and nothing in it is about one machine:

- first `badge.c` with `plat.h`, `main.c`, `start.c`, `entry.c` (start marks,
  crash report, card, picture, keys, sound that paces the machine) and
  `host.c` (the same app on the PC);
- `script.c`: one test player for both;
- `zip.c`, `disks.c`, `drives.c`: games in zips, sets of disks, work copies;
- `gamemenu.c`: the menu rows that every home computer has;
- `safefile.c`, `settingsfile.c`, `toast.c`, `padmouse.c`.

Wish for the kit: `tpk_display_picture_busy(NULL)` should be false.

An app gives an `appconf.h` and the functions of `app.h`. Until the kit has
it, tanmatsu-atari8 takes this repository as a submodule, so both have to be
published together, or `frame/` has to move first.

Another wish: the queue of `padqueue.h` belongs in `tpk_badge_hid`, or in `tpk_menu`, whose `next_act()` compares two states
of the gamepad. `gamepad_pressed` of `badge_hid_take_state()` has the latch, but with the pad's own button numbers, without
names and directions. All apps with `tpk_menu` lose short presses of a gamepad while the menu does not look.

## The other Ataris: a plan

| Machine | Engine | Licence, read in the source | Lines | ROM |
|---|---|---|---|---|
| 400, 800, XL, XE | rlucencic/esp32xl cf372ff, `components/atari_xl` | MIT (`LICENSE`) | 4,328 | AltirraOS may be passed on (below) |
| 5200, and 400/800 in depth | atari800, by way of libretro-atari800 976efff | GPL-2.0-or-later (file headers) | 65,980 with its front ends | AltirraOS 800, XL, 5200 and BASIC are built in |
| 7800 | ProSystem, libretro 8a88014 | GPL-2.0-or-later (file headers) | 7,355 | not needed for most games (to check) |
| Lynx | Handy, libretro bc55d46 | zlib (file headers) | 7,767, C++ | wants the Lynx boot ROM from the player (to check) |
| 2600 | Stella 2014, libretro | GPL-2.0 (GitHub shows none for this copy; to read before use) | not counted | none |

- **AltirraOS and Altirra BASIC** (Avery Lee) allow copying "with or without
  modification ... in any medium without royalty" with the notice kept
  (`atari800/src/roms/altirraos_xl.c`): an 800XL that starts without any file.
- **One app or several?** Two. (1) **Atari 8-bit computers**, 400 to 130XE:
  keyboard, disks, cassettes, the same shape as this app, and MIT as it is if
  esp32xl is the engine. Its menu, disk sets, input and settings come from here.
  (2) **Atari consoles**, 2600, 5200, 7800 and Lynx: cartridges and a gamepad,
  the shape of tanmatsu-picodrive, GPL-2.0-or-later as a whole.
- **Order:** the 800XL first (smallest step, same author's engine, free ROM),
  then the consoles with the 7800 and the 2600, then Lynx and 5200.
- **5200:** the only reason for atari800; esp32xl refuses 5200 cartridges
  (its README). Its sizes speak for leaving it to the last.
- **Sizes, estimate:** 800XL 0.8 to 1 MB, consoles 1.5 to 2.5 MB, each with the
  badge support and menu, which are most of a small app.
- **Speed, estimate:** a 1.8 MHz 6502 with ANTIC is less work than this ST's
  68000. The Lynx (4 MHz 65C02 and a blitter) and the 2600 by Stella (exact to
  the colour clock) are the ones to measure first.
