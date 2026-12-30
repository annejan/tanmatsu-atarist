// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// See control.h. The ST's scancodes are the PC's (set 1) up to F10; what lies
// beyond, and the PC's extra keys, are in the tables.

#include "control.h"

#include <string.h>

#include "padmouse.h"
#include "settings.h"

#define ST_SPACE  0x39
#define ST_RETURN 0x1C
#define ST_UP     0x48
#define ST_LEFT   0x4B
#define ST_RIGHT  0x4D
#define ST_DOWN   0x50

enum { UP = 1, DOWN = 2, LEFT = 4, RIGHT = 8 };  // the ST's joystick bits
#define FIRE 0x80

// A double click made for the player: down, up and down again, 3 frames each.
// GEM wants the second press about a fifth of a second after the first,
// which is quick for a thumb on a gamepad or on a space bar.
#define DOUBLE_CLICK 9

#define RELEASE BSP_INPUT_SCANCODE_RELEASE_MODIFIER
#define LOGO    BSP_INPUT_SCANCODE_ESCAPED_LEFTMETA

static struct {
    control_key_t key;
    uint8_t       held[16];     // the ST's keys that are down, a bit each
    bool          fn, logo;     // the Fn key and the logo key are the same layer
    uint8_t       fn_made[128];  // for a key that went down with Fn: what it became (+1), or 0xFF for a command
    uint8_t       arrows;       // the arrow keys that are down
    bool          space[3];     // the space bars that are down
    bool          space_typed[3];
    int           mode;         // ARROWS_*
    int           hold_ms;      // how long the arrow keys have moved the mouse
    float         part[2];
    int           twice;        // frames that a double click still takes

    bool       pad_in;
    uint32_t   pad;       // its buttons (gamepad_report_t) without those of pad_wait
    uint32_t   pad_wait;  // buttons that were down when the menu closed
    uint32_t   pad_typed;  // buttons that hold a key of the ST: 1 Space, 2 Return
    uint8_t    dpad;
    uint8_t    lx, ly, rx, ry;
    bool       pad_menu, pad_left;
    padmouse_t lstick, rstick;

    int     mouse_dx, mouse_dy;
    uint8_t mouse, mouse_tap;
    bool    mouse_wait;
} c;

void control_init(control_key_t key) {
    memset(&c, 0, sizeof(c));
    c.key  = key;
    c.mode = ARROWS_JOYSTICK;
    c.lx = c.ly = c.rx = c.ry = 128;
}

static void st_key(uint8_t code, bool down) {
    if (code == 0 || code >= 0x80) return;
    const uint8_t bit = (uint8_t)(1u << (code & 7));
    const bool    was = (c.held[code >> 3] & bit) != 0;
    if (was == down) return;
    c.held[code >> 3] ^= bit;
    c.key(code, down);
}

// ---- Keys ---------------------------------------------------------------------

static uint8_t plain_key(uint32_t code) {
    if (code >= 0x01 && code <= 0x44) {
        return code == 0x37 ? 0x66 : (uint8_t)code;  // (0x37: the keypad's *)
    }
    switch (code) {
        case 0x47: return 0x67;  // the keypad: 7 8 9
        case 0x48: return 0x68;
        case 0x49: return 0x69;
        case 0x4A: return 0x4A;  // -
        case 0x4B: return 0x6A;  // 4 5 6
        case 0x4C: return 0x6B;
        case 0x4D: return 0x6C;
        case 0x4E: return 0x4E;  // +
        case 0x4F: return 0x6D;  // 1 2 3
        case 0x50: return 0x6E;
        case 0x51: return 0x6F;
        case 0x52: return 0x70;  // 0 .
        case 0x53: return 0x71;
        case 0x56: return 0x60;  // the key beside the left Shift
        case 0x57: return 0x62;  // F11: Help
        case BSP_INPUT_SCANCODE_ESCAPED_KPENTER: return 0x72;
        case BSP_INPUT_SCANCODE_ESCAPED_RCTRL: return 0x1D;
        case BSP_INPUT_SCANCODE_ESCAPED_KPMINUS: return 0x65;  // (0xE035 is the keypad's /)
        case BSP_INPUT_SCANCODE_ESCAPED_RALT: return 0x38;
        case BSP_INPUT_SCANCODE_ESCAPED_GREY_HOME: return 0x47;
        case BSP_INPUT_SCANCODE_ESCAPED_GREY_INSERT: return 0x52;
        case BSP_INPUT_SCANCODE_ESCAPED_GREY_DEL: return 0x53;
        case BSP_INPUT_SCANCODE_ESCAPED_GREY_PGUP: return 0x62;  // Help
        case BSP_INPUT_SCANCODE_ESCAPED_GREY_PGDN: return 0x61;  // Undo
        default: return 0;
    }
}

// The keys that the badge's keyboard does not have, with Fn or the logo key
static uint8_t fn_key(uint32_t code, uint32_t* command) {
    static const uint8_t keypad[10] = {0x6D, 0x6E, 0x6F, 0x6A, 0x6B, 0x6C, 0x67, 0x68, 0x69, 0x70};
    if (code >= 0x02 && code <= 0x0B) return keypad[code - 2];              // 1 to 0: the keypad's
    if (code >= 0x3B && code <= 0x3E) return (uint8_t)(code - 0x3B + 0x41);  // F1 to F4: F7 to F10
    switch (code) {
        case 0x0E: return 0x53;       // Backspace: Delete
        case 0x0F: return 0x62;       // Tab: Help
        case ST_RETURN: return 0x72;  // Enter: the keypad's
        case 0x16: return 0x61;       // U: Undo
        case 0x17: return 0x52;       // I: Insert
        case 0x23: return 0x47;       // H: Clr Home
        case 0x01:                    // Esc
        case 0x32: *command = CMD_MENU; return 0xFF;       // M
        case 0x24: *command = CMD_ARROWS; return 0xFF;     // J
        case 0x31: *command = CMD_NEXT_DISK; return 0xFF;  // N
        default: return 0;
    }
}

static uint8_t arrow_bit(uint32_t code) {
    switch (code) {
        case BSP_INPUT_SCANCODE_ESCAPED_GREY_UP: return UP;
        case BSP_INPUT_SCANCODE_ESCAPED_GREY_DOWN: return DOWN;
        case BSP_INPUT_SCANCODE_ESCAPED_GREY_LEFT: return LEFT;
        case BSP_INPUT_SCANCODE_ESCAPED_GREY_RIGHT: return RIGHT;
        default: return 0;
    }
}

static void cursor_keys(void) {
    const uint8_t on = c.mode == ARROWS_CURSOR ? c.arrows : 0;
    st_key(ST_UP, (on & UP) != 0);
    st_key(ST_DOWN, (on & DOWN) != 0);
    st_key(ST_LEFT, (on & LEFT) != 0);
    st_key(ST_RIGHT, (on & RIGHT) != 0);
}

static uint32_t scancode(uint32_t scancode) {
    const bool     down = (scancode & RELEASE) == 0;
    const uint32_t code = scancode & ~(uint32_t)RELEASE;
    if (code == BSP_INPUT_SCANCODE_FN) {
        c.fn = down;
        return 0;
    }
    if (code == LOGO) {
        c.logo = down;
        return 0;
    }
    if (code == ST_SPACE) return 0;  // (the space bars come as navigation events, which tell them apart)
    if (code == BSP_INPUT_SCANCODE_F12) return down ? CMD_MENU : 0;
    const uint8_t arrow = arrow_bit(code);
    if (arrow != 0) {
        c.arrows = down ? c.arrows | arrow : c.arrows & (uint8_t)~arrow;
        cursor_keys();
        return 0;
    }
    if (code < 0x80) {
        // A key that went down with Fn comes up as what it became
        if (!down && c.fn_made[code] != 0) {
            const uint8_t made = c.fn_made[code];
            c.fn_made[code]    = 0;
            if (made != 0xFF) st_key(made, false);
            return 0;
        }
        if (down && (c.fn || c.logo)) {
            uint32_t      command = 0;
            const uint8_t made    = fn_key(code, &command);
            if (made != 0) {
                c.fn_made[code] = made;
                if (made != 0xFF) st_key(made, true);
                return command;
            }
        }
    }
    st_key(plain_key(code), down);
    return 0;
}

uint32_t control_event(const bsp_input_event_t* event) {
    if (event->type == INPUT_EVENT_TYPE_SCANCODE) return scancode((uint32_t)event->args_scancode.scancode);
    if (event->type == INPUT_EVENT_TYPE_ACTION) {
        return event->args_action.type == BSP_INPUT_ACTION_TYPE_POWER_BUTTON && event->args_action.state ? CMD_MENU : 0;
    }
    if (event->type != INPUT_EVENT_TYPE_NAVIGATION) return 0;
    const bool down = event->args_navigation.state;
    int        bar  = 0;
    switch (event->args_navigation.key) {
        case BSP_INPUT_NAVIGATION_KEY_VOLUME_UP: return down ? CMD_VOL_UP : 0;
        case BSP_INPUT_NAVIGATION_KEY_VOLUME_DOWN: return down ? CMD_VOL_DOWN : 0;
        case BSP_INPUT_NAVIGATION_KEY_SPACE_L: bar = 0; break;
        case BSP_INPUT_NAVIGATION_KEY_SPACE_M: bar = 1; break;
        case BSP_INPUT_NAVIGATION_KEY_SPACE_R: bar = 2; break;
        default: return 0;
    }
    // The left bar is fire or the left mouse button, the right one the right
    // mouse button; what is neither types a space
    const bool button = (bar == 0 && c.mode != ARROWS_CURSOR) || (bar == 2 && c.mode == ARROWS_MOUSE);
    if (down && bar == 0 && c.mode == ARROWS_MOUSE && (c.fn || c.logo)) {
        c.twice = DOUBLE_CLICK;
        return 0;
    }
    if (down) c.space_typed[bar] = !button;
    c.space[bar] = down && button;
    st_key(ST_SPACE, (c.space_typed[bar] && down) || (c.pad_typed & 1));
    return 0;
}

// ---- Gamepad and mouse ----------------------------------------------------------

// The bits of gamepad_report_t.buttons, by its own names
static uint32_t pad_button(const char* name) {
    gamepad_report_t r;
    memset(&r, 0, sizeof(r));
    switch (name[0]) {
        case 'a': r.buttons.a = 1; break;
        case 'b': r.buttons.b = 1; break;
        case 'x': r.buttons.x = 1; break;
        case 'y': r.buttons.y = 1; break;
        case 'L': r.buttons.l1 = r.buttons.l2 = r.buttons.l3 = 1; break;
        case 'R': r.buttons.r1 = r.buttons.r2 = r.buttons.r3 = 1; break;
        default: break;
    }
    return r.buttons.val;
}

uint32_t control_usb(const tpk_menu_usb_t* usb) {
    uint32_t command = 0;
    if (usb->pad && usb->report.valid) {
        const gamepad_report_t* r = &usb->report;
        if (!c.pad_in) {
            c.pad_in = true;
            padmouse_plug(&c.lstick, r->lx, r->ly);
            padmouse_plug(&c.rstick, r->rx, r->ry);
        }
        c.pad_wait &= r->buttons.val;
        c.pad       = r->buttons.val & ~c.pad_wait;
        c.dpad = (uint8_t)((r->dpad_up ? UP : 0) | (r->dpad_down ? DOWN : 0) | (r->dpad_left ? LEFT : 0) |
                           (r->dpad_right ? RIGHT : 0));
        c.lx = r->lx, c.ly = r->ly, c.rx = r->rx, c.ry = r->ry;
        const bool menu = r->buttons.home || (r->buttons.select && r->buttons.start);
        if (menu && !c.pad_menu) command |= CMD_MENU_PAD;
        c.pad_menu = menu;
    } else if (c.pad_in && !usb->pad) {
        c.pad_in = c.pad_menu = false;
        c.pad = c.pad_wait = 0;
        c.dpad             = 0;
        c.lx = c.ly = c.rx = c.ry = 128;
    }
    // The bottom and the left button are fire, the right one Space, the top
    // one Return. As a mouse: the left button, a double click, the right
    // button and Return.
    const bool     mouse = c.mode == ARROWS_MOUSE;
    const bool     left  = (c.pad & pad_button("x")) != 0;
    const uint32_t typed = (!mouse && (c.pad & pad_button("b")) ? 1u : 0u) | (c.pad & pad_button("y") ? 2u : 0u);
    if (mouse && left && !c.pad_left) c.twice = DOUBLE_CLICK;
    c.pad_left = left;
    if ((typed ^ c.pad_typed) & 1) st_key(ST_SPACE, (typed & 1) != 0);
    if ((typed ^ c.pad_typed) & 2) st_key(ST_RETURN, (typed & 2) != 0);
    c.pad_typed = typed;

    c.mouse_dx += usb->dx;
    c.mouse_dy += usb->dy;
    c.mouse     = usb->buttons;
    // (a click that was over before this look still shows for a frame)
    c.mouse_tap |= usb->pressed;
    if (c.mouse_wait) {
        c.mouse_tap = 0;
        if (c.mouse == 0) c.mouse_wait = false;
        c.mouse = 0;
    }
    return command;
}

// ---- A frame ------------------------------------------------------------------

void control_arrows(int arrows) {
    if (arrows == c.mode) return;
    c.mode    = arrows;
    c.hold_ms = 0;
    cursor_keys();
}

// The arrow keys as a mouse. A tap is one pixel, for exact pointing; held
// down it starts slowly and is fast after half a second.
static void keys_as_mouse(uint8_t dirs, int us, bool wide, int* dx, int* dy) {
    if (dirs == 0) {
        c.hold_ms = 0;
        c.part[0] = c.part[1] = 0;
        return;
    }
    const int x = ((dirs & RIGHT) != 0) - ((dirs & LEFT) != 0), y = ((dirs & DOWN) != 0) - ((dirs & UP) != 0);
    if (c.hold_ms == 0) {
        *dx += x;
        *dy += y;
    }
    c.hold_ms   += us / 1000;
    float speed  = 0;  // pixels a second
    if (c.hold_ms > 120) speed = c.hold_ms < 700 ? 60.0f + 260.0f * (float)(c.hold_ms - 120) / 580.0f : 320.0f;
    if (wide) speed *= 1.6f;
    c.part[0]        += speed * (float)us / 1e6f * (float)x;
    c.part[1]        += speed * (float)us / 1e6f * (float)y;
    const int whole_x = (int)c.part[0], whole_y = (int)c.part[1];
    c.part[0] -= (float)whole_x;
    c.part[1] -= (float)whole_y;
    *dx       += whole_x;
    *dy       += whole_y;
}

void control_frame(control_t* out, int us, bool wide) {
    memset(out, 0, sizeof(*out));
    const bool mouse = c.mode == ARROWS_MOUSE;
    uint8_t    dirs  = c.mode == ARROWS_CURSOR ? 0 : c.arrows;
    if (c.space[0]) {
        if (mouse) {
            out->left = true;
        } else {
            out->joystick |= FIRE;
        }
    }
    if (c.space[2] && mouse) out->right = true;

    if (c.pad_in) {
        dirs |= c.dpad;
        int dx, dy;
        if (mouse) {
            padmouse_step(&c.lstick, c.lx, c.ly, us, &dx, &dy);
            out->dx += dx;
            out->dy += dy;
        } else {
            dirs |= (uint8_t)((c.ly < 64 ? UP : 0) | (c.ly > 192 ? DOWN : 0) | (c.lx < 64 ? LEFT : 0) |
                              (c.lx > 192 ? RIGHT : 0));
        }
        padmouse_step(&c.rstick, c.rx, c.ry, us, &dx, &dy);  // always the mouse
        out->dx += dx;
        out->dy += dy;
        if (c.pad & pad_button("R")) out->left = true;
        if (c.pad & pad_button("L")) out->right = true;
        if (mouse) {
            if (c.pad & pad_button("a")) out->left = true;
            if (c.pad & pad_button("b")) out->right = true;
        } else if (c.pad & (pad_button("a") | pad_button("x"))) {
            out->joystick |= FIRE;
        }
    }
    if (mouse) {
        keys_as_mouse(dirs, us, wide, &out->dx, &out->dy);
    } else {
        out->joystick |= dirs;
    }

    if (c.twice > 0) {
        c.twice--;
        out->left = c.twice / 3 != 1;
    }

    out->dx += c.mouse_dx;
    out->dy += c.mouse_dy;
    if ((c.mouse | c.mouse_tap) & 1) out->left = true;
    if ((c.mouse | c.mouse_tap) & 2) out->right = true;
    c.mouse_dx = c.mouse_dy = 0;
    c.mouse_tap             = 0;
}

void control_release(void) {
    for (int code = 1; code < 0x80; code++) st_key((uint8_t)code, false);
    memset(c.fn_made, 0, sizeof(c.fn_made));
    memset(c.space, 0, sizeof(c.space));
    memset(c.space_typed, 0, sizeof(c.space_typed));
    c.fn = c.logo = false;
    c.arrows      = 0;
    c.hold_ms     = 0;
    c.twice       = 0;
    c.pad = c.pad_typed = 0;
    c.mouse = c.mouse_tap = 0;
    c.mouse_dx = c.mouse_dy = 0;
    padmouse_stop(&c.lstick);
    padmouse_stop(&c.rstick);
}

void control_back(void) {
    control_release();
    c.pad_wait   = ~0u;
    c.mouse_wait = true;
    c.pad_menu   = true;  // (still down from closing the menu: not a new press)
}
