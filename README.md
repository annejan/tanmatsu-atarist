# Atari ST for the Tanmatsu

An Atari 520 ST, 1040 ST or 1040 STE on the [Tanmatsu](https://nicolaielectronics.nl/tanmatsu)
badge, with a colour or a black and white screen. The machine is
[esp32ste](https://github.com/rlucencic/esp32ste) by Robert Lucencic with
changes of ours (`patches/`), and the Musashi 68000 of [esp32emu](https://github.com/rlucencic/esp32emu).

| State | |
|---|---|
| Version | 0.1.1: 0.1.0 with a repair of a Stadia controller's triggers and the launcher's volume, not played by hand |
| Speed on the badge | full speed: see "Speed" |
| Played on the badge by hand | Their Finest Hour was started, and three demos were watched (FirST Love, Darwins Dilemma, SaboTagE), changing from one to the next in the menu, with test builds; then a build of 0.1.0: "works great"; 30 December 2026 |
| Run on the badge by a script | Their Finest Hour from its disks to a flight, FirST Love, SaboTagE, the menu, with test builds |
| Run on a PC by scripts | 43 ST demos and 23 STE demos, Their Finest Hour by the keys alone and by a gamepad alone, the menu by the keys, by a gamepad and by a mouse |
| Not tested | see "What is not tested" |

## What you need

- An SD card. The app comes with [EmuTOS](https://emutos.sourceforge.io) 1.4, a free TOS, so it starts with an empty card.
- Your disks as `.st`, `.msa` or `.stx` files, or zip files with those inside, in the folder `atarist` on the card or
  anywhere else on it. All disks in one zip belong together, and so do files whose names differ only
  in the number of the disk (`Game Disk 1.st`, `Game Disk 2.st`).

No game comes with the app, and no TOS of Atari.

What the ST saves on a disk goes to a copy in `atarist/work`. Your own files are never written.
*Options, Original disks* throws the copies away.

### Atari's own TOS

If you have the TOS of your own ST, put the image in the folder `atarist`. Any name will do, `atarist/tos.img` for one:
the app reads the version in the file, and takes it before EmuTOS.

| Machine | Image | Versions |
|---|---|---|
| 520 ST, 1040 ST, ST with 4 MB | 192 KB | 1.00, 1.02, 1.04 |
| STE | 256 KB | 1.62, 2.06 |

With files for both, each machine gets its own. An STE cannot start with an image of 192 KB, nor an ST with 1.62. Tested were 1.02 and
1.62, both British, and 2.06 on a PC. With EmuTOS only its desktop and Their Finest Hour were tested, on a PC: a game
or a demo that does not start with it may want Atari's TOS.

## Keys

| | Badge | Gamepad |
|---|---|---|
| Joystick | arrow keys | D-pad or left stick |
| Fire | left space bar | bottom or left button |
| Mouse | arrow keys | right stick; D-pad too, for a program with a mouse |
| Left, right mouse button | left, right space bar | right, left shoulder |
| Double click | Fn + left space bar | left button, as a mouse |
| Space, Return | middle space bar, Enter | right button, top button |
| Menu | power button, or Fn + Esc | Home, or Select + Start |
| Next disk in drive A | Fn + N | menu, *Disk A* |

The arrow keys are the mouse or the joystick, whichever the program asks for. Fn + J changes it, and so does
*Options, Arrow keys*. Fn also has the keys that the badge lacks: F1 to F4 for F7 to F10, Tab for Help, U for Undo,
I for Insert, H for Clr Home, Backspace for Delete, and the digits of the keypad. *Press a key* in the menu
presses any key of the ST, with the gamepad too.

A USB mouse is the ST's mouse. A USB keyboard is the ST's keyboard: F11 is Help, F12 the menu, Page Up and Page Down
are Help and Undo.

## The menu

The power button opens the menu and closes it. The badge's keys alone or a gamepad alone can do all of it:

| | Badge or USB keyboard | Gamepad | Mouse |
|---|---|---|---|
| Open, close | power button, Fn + Esc, F12 | Home, or Select + Start | (power button) |
| Move | arrow keys | D-pad or left stick | move, wheel |
| Choose | Enter | bottom button | left button |
| Change a value | left, right | left, right | left button |
| Back | Esc | right button | right button |

At the start there is a list of files, and *Start without a disk* behind it (Esc). With no disk on the card yet that menu
comes first. *Other game* changes to another game at any time. *Options* has the volume, the picture, the arrow keys, the machine and its
screen, the TOS, and this list of keys. The machine, its screen and the arrow keys are kept for each game.

## A game with two disks

The first disk goes into drive A and the second into drive B. When a game wants disk 2 in drive A, press
Fn + N, or choose *Disk A* in the menu and press right.

## Speed

Measured on the badge by a script on 30 December 2026, with a test build of commit 4cd053e. The time is what the ST needs for one frame, its picture and its
sound data included. A frame lasts 20 ms at 50 Hz and 16.7 ms at 60 Hz.

| | Machine | Mean | Longest | Frames that took too long | Gaps in the sound |
|---|---|---|---|---|---|
| Their Finest Hour, in the air | ST, 50 Hz | 9.2 ms | 13.6 ms | 0 of 330 | none |
| FirST Love, 12 s of it | ST, 50 Hz | 10.5 ms | 15.1 ms | 0 of 598 | none |
| SaboTagE, colours in every line | STE, 60 Hz | 11.0 ms | 18.1 ms | 1 of 778 | none |

There can be a gap in the sound when a game starts. FirST Love has a heavier part later (76 to 92 s) that was not measured on the
badge. When a program is too heavy, the app leaves out pictures and then slows the sound a little.

## What does not work

- No save states, no hard disk, no Mega ST or Mega STE, no MIDI and no printer.
- **Demos that still fail**, on the PC with the same code: Circus back2STage (garbled), Appendix (its last scene is garbled), C++ is Forbidden
  (one scene), 20 Years Atari STE Megademo (one scene), Dark Side of the Spoon (its full screen fails),
  warptYMe (crashes after two minutes), Outline 2007 invite (black), Froggies over the fence (the pointer of its menu does
  not move). STreet Art works from the desktop only.
- Mindbomb and The B.I.G. Demo want the cursor keys: set *Options, Arrow keys*.

## What is not tested

- The file from GitHub Actions was not started on a badge before the release. A build from the same sources was played there.
- Nobody noted these on the badge: EmuTOS, a USB gamepad, a USB mouse and a USB keyboard, the black and white screen, medium resolution, saving on a
  disk. All of these work on the PC.
- `.stx` files, anywhere.

## When something goes wrong

After a crash the badge goes back to the launcher, also when the app stands still. The next start only writes what is known to
`atarist/crash.txt` on the card and goes back too; the one after it is as usual. Please send that file with a report, and say which disk it was and what you did.

## Building

```
git submodule update --init
make build DEVICE=tanmatsu RELEASE=1    # needs ESP-IDF 6.0.2
make badgelink                          # once: the tool that talks to the badge
make install DEVICE=tanmatsu RELEASE=1
tools/get-emutos.sh                     # EmuTOS, into dist/emutos: copy the two .img files to atarist on the card
```

`make -C host` builds the same app for a PC, without a window: a script presses the keys and keeps
pictures. It needs the headers that a badge build fetches. `host/scripts` has examples; `frame/script.h` has the words.
`make -C host test` tests the zip and disk code, the picture code, the keyboard processor and the STE's registers;
`make -C host emutos` the first start with an empty card. `NOTES.md` has the decisions and what was measured.

## Licence

MIT, as are the machine and its 68000. EmuTOS is a program of its own under the GNU GPL, version 2 or later; its source is in the
release, as `emutos-src-1.4.tar.gz`. [LICENSE](LICENSE) names all parts.

Atari and ST are names of their owners. This app is not made, endorsed or supported by them.
