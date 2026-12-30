// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The ST's keyboard, mouse and joystick from the badge's keys, a USB
// keyboard, a USB mouse and a USB gamepad. The table of the keys is
// stmenu.c's page "Keys".
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "bsp/input.h"
#include "tpk_menu_port.h"

// What a key or a button asks of the app: bits
enum {
    CMD_MENU      = 1,
    CMD_MENU_PAD  = 2,   // the menu, asked by the gamepad
    CMD_ARROWS    = 4,   // the arrow keys: the other of joystick and mouse
    CMD_NEXT_DISK = 8,
    CMD_VOL_UP    = 16,
    CMD_VOL_DOWN  = 32,
};

// Where the ST's keys go: its scancode, down or up
typedef void (*control_key_t)(uint8_t scancode, bool down);
void control_init(control_key_t key);

// An event of the BSP's queue. Returns CMD_* bits.
uint32_t control_event(const bsp_input_event_t* event);
// The gamepad and the mouse. Returns CMD_* bits.
uint32_t control_usb(const tpk_menu_usb_t* usb);

// What the arrow keys and the gamepad's directions are now: ARROWS_JOYSTICK,
// ARROWS_MOUSE or ARROWS_CURSOR (settings.h). A gamepad stays a joystick with
// ARROWS_CURSOR.
void control_arrows(int arrows);

typedef struct {
    uint8_t joystick;  // the ST's bits: 0 up, 1 down, 2 left, 3 right, 7 fire
    int     dx, dy;
    bool    left, right;
} control_t;

// Once a frame, `us` after the last one. wide: the ST's screen is 640 pixels.
void control_frame(control_t* out, int us, bool wide);

// The menu opens: every key that is down goes up for the ST
void control_release(void);
// The menu has closed: what the player holds from choosing in it is not the
// ST's until it was let go
void control_back(void);
