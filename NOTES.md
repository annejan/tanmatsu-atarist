# Notes: an Atari ST for the Tanmatsu

## Scout (2026-12-30)

Three routes were read in their source.

| | Hatari 2.6.1 | Own machine around our Musashi | esp32ste (chosen) |
|---|---|---|---|
| Source | hatari/hatari 8f6d60f | tanmatsu-amiga-menu's core | rlucencic/esp32ste 7071242, esp32emu 5bd89db |
| CPU core | UAE's, 53,185 lines in `src/cpu/*.c` | Musashi | Musashi (evansm7's fork), 1.25 MB of handlers |
| Rest of the machine | complete, the reference | to be written | ST, Mega ST, STE, Mega STE: MFP, GLUE, shifter with borders, blitter, WD1772, YM2149, DMA sound, ACIAs, IKBD |
| Disks | .st .msa .dim .stx (.ipf with a library) | to be written | .st, .msa (both written back), .stx |
| Runs on a P4 already | no | the CPU does | yes: M5Stack Tab5 (P4 at 360 MHz) |
| Licence | GPL-2.0-or-later (`readme.txt`, `gpl.txt`, file headers) | MIT | MIT (`LICENSE` of both repositories, Musashi's `readme.txt`) |

**esp32ste.** It is by the author of esp32ami, the core of our Amiga app, and
uses the same Musashi. The machine is a plain C component with no board code
(`components/atari_st/include/st.h`): the caller gives the memory and runs a
frame at a time. It checks itself against Hatari. STE comes free.

Licences of what is linked: esp32ste and esp32emu's `musashi`, `emudbg`,
`diskspace`, `z8530` and `am7990` are MIT. Musashi's folder also holds
SoftFloat 2b, whose own licence asks for indemnity. A 68000 has no use for
it, and the linker leaves unused functions out; to check in the map file.

**Speed, by the author's figures, not measured by us:** on the Tab5 (P4,
360 MHz) TOS 2.06 at 4 MB, low resolution: 100% of real time with core 1 36%
busy (esp32ste `CLAUDE.md`, 2026-10-17), 40 to 42% on ESP-IDF 6
(2026-11-16). The 68000's prefetch came later and cost their ESP32-S3 board
about a fifth. Our estimate for the badge at 400 MHz: 40 to 50% of one core
at 8 MHz, so every frame drawn at 50 Hz.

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

## Decisions

- Upstream stays unmodified, as submodules in `external/`.
- Licence of the port: MIT.
