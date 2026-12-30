// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// A test with nobody at the keys: a text file says what the player does and
// when. The PC build has nothing else; on the badge a test build plays
// atarist/autorun.txt, with the same words.
//
// A line is a time in milliseconds, or +N after the line before, and what
// happens then ("#" begins a remark):
//   key <name> [ms]       a key of the badge pressed and let go (60 ms)
//   down <name>, up <name>
//   type <text>           the keys for it, 120 ms each (no "#")
//   power                 the power button
//   pad [buttons]         the gamepad with these buttons held: u d l r a b x y
//                         L R (shoulders) s(elect) S(tart) h(ome); "-": none
//   lstick x y, rstick x y   0 to 255, 128 is the middle
//   padout                the gamepad is pulled out
//   mouse dx dy           the USB mouse moves
//   button l|r down|up    and its buttons
//   shot <name>           keeps the picture on the panel
//   say <text>            a line in the log, with what the app is doing
//   open <file>           starts this game, as "Other game" does. The file is a path
//                         on the card; the player's own last game stays noted. At time 0,
//                         before the list of files, or while a game runs
//   mark <name>           a line with the frames since the mark before: their time,
//                         how many were too long, the sound's gaps and slowest speed
//   frames <n>            holds the script until the machine has run n frames since the
//                         start or the last "open", 60 s at most: unpacking the disks
//                         takes longer on the badge
//   arrows <what>         the run fails when the arrow keys are something else
//   screen <w>            or when the machine's screen has another width
//   end                   the run is over
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "bsp/input.h"
#include "tpk_menu_port.h"

bool script_load(const char* path);
bool script_running(void);
// Does what is due. Call it often, with a clock that began at the start.
void script_due(uint32_t ms);
// The next event of the script's keys. False: there is none.
bool script_event(bsp_input_event_t* event);
// Adds the script's gamepad and mouse to what is really plugged in
void script_usb(tpk_menu_usb_t* usb);

// The platform's part (host/host.c, badge.c)
void script_shot(const char* name);
void script_log(const char* line);
void script_mark(const char* name);
void script_end(bool passed);  // may return: the script does nothing more
