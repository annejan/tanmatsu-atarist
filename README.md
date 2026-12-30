# Atari ST for the Tanmatsu

An Atari 520 ST, 1040 ST or 1040 STE on the [Tanmatsu](https://nicolaielectronics.nl/tanmatsu)
badge, with a colour or a black and white screen. The machine is
[esp32ste](https://github.com/rlucencic/esp32ste) by Robert Lucencic with one
change of ours (`patches/`), and the Musashi 68000 of [esp32emu](https://github.com/rlucencic/esp32emu).

## What you need

- A TOS image of your ST, the ST's own software: put it in the folder `atarist` on the SD card.
  Any name will do, `atarist/tos.img` for one. A 520 or 1040 ST needs an image of 192 KB (TOS 1.00 to
  1.04), an STE one of 256 KB (TOS 1.62 or 2.06).
- Your disks as `.st`, `.msa` or `.stx` files, or zip files with those inside, in the same folder or
  anywhere on the card. All disks in one zip belong together, and so do files whose names differ only
  in the number of the disk (`Game Disk 1.st`, `Game Disk 2.st`).

No TOS and no game comes with the app.

What the ST saves on a disk goes to a copy in `atarist/work`. Your own files are never written.
*Options, Original disks* throws the copies away.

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

A USB mouse and a USB keyboard work as they are. F11 is Help, F12 the menu, Page Up and Page Down are Help
and Undo.

## A game with two disks

The first disk goes into drive A and the second into drive B. When a game wants disk 2 in drive A, press
Fn + N, or choose *Disk A* in the menu and press right.

## Building

```
git submodule update --init
make build DEVICE=tanmatsu RELEASE=1
make install DEVICE=tanmatsu RELEASE=1
```

`make -C host` builds the same app for a PC, without a window: a script presses the keys and keeps
pictures. `host/scripts` has examples; `frame/script.h` has the words. `make -C host test` tests the zip
and disk code. `NOTES.md` has the decisions and what was measured.

## Licence

MIT, as are the machine and its 68000. `LICENSE` names the smaller parts.
