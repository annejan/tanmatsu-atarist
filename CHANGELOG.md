# Changelog

## 0.1.1

- With a Stadia controller the two triggers had changed places as the buttons of
  the mouse. Now the right trigger is the left button and the left trigger the
  right one, as the shoulder buttons are. Other controllers did not have this
  fault.
- The app starts at the volume that you set in the launcher, for the speaker or
  for headphones. 0.1.0 always started at 60. A volume that you set in the app
  is kept, also the one from 0.1.0 if it is not 60.
- tanmatsu-port-kit 0.4.3.

Tested on a PC with the reports of a real Stadia controller, in the port kit's
own test. Not played by hand.

## 0.1.0

The first version.

- 520 ST, 1040 ST, ST with 4 MB, and STE with 1 or 4 MB, with a colour or a
  black and white screen.
- Starts with EmuTOS 1.4, which comes with the app, or with your own TOS.
- Disks from `.st`, `.msa` and `.stx` files, also inside a `.zip`. What the ST
  saves goes to a copy. The next disk of a game is one key away.
- The keys of the badge, a USB gamepad, a USB mouse and a USB keyboard. The
  arrow keys are the mouse or the joystick, as the program asks.
- The STE's fine scroll and line offset count line by line, and the blitter
  takes its time on the bus: full-screen demos need both.
