// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "stmenu.h"

#include <stdio.h>
#include <string.h>

enum {
    OPT_VOLUME,
    OPT_PICTURE,
    OPT_ARROWS,
    OPT_MACHINE,
    OPT_SCREEN,
    OPT_TOS,
    OPT_DRIVE_B,
    OPT_KEYS,
    OPT_FORGET,
    OPT_RESTART
};
static stmenu_host_t* h;
static char           volume_text[8];  // the volume keys change it while the page stands

// ---- The keys -------------------------------------------------------------------

const tpk_key_row_t stmenu_keys[] = {
    {"Joystick", "Arrow keys", "D-pad or left stick"},
    {"Fire", "Left space bar", "Bottom or left button"},
    {"Mouse", "Fn+J, then the arrow keys", "Right stick"},
    {"Left button", "Left space bar", "Right shoulder"},
    {"Right button", "Right space bar", "Left shoulder"},
    {"Double click", "Fn+left space bar", "Left button, as a mouse"},
    {"Space, Return", "Middle bar, Enter", "Right button, top button"},
    {"F7 to F10", "Fn+F1 to F4", "Menu, Press a key"},
    {"Help, Undo, Home", "Fn+Tab, Fn+U, Fn+H", "Menu, Press a key"},
    {"Insert, Delete", "Fn+I, Fn+Backspace", "Menu, Press a key"},
    {"Keypad", "Fn+0 to 9", "Menu, Press a key"},
    {"Next disk", "Fn+N", "Menu, Disk A"},
    {"Menu", "Power, or Fn+Esc", "Home, or Select+Start"},
    {"USB keyboard", "F11 Help, F12 menu", ""},
};
const int stmenu_key_count = sizeof(stmenu_keys) / sizeof(stmenu_keys[0]);

// The list "Press a key": all of the ST's keyboard, for a player with only a
// gamepad. What games ask for first stands first.
static const gamemenu_key_t st_keys[] = {
    {"Space", 0x39}, {"Return", 0x1C}, {"Esc", 0x01},    {"F1", 0x3B},     {"F2", 0x3C},     {"F3", 0x3D},
    {"F4", 0x3E},    {"F5", 0x3F},     {"F6", 0x40},     {"F7", 0x41},     {"F8", 0x42},     {"F9", 0x43},
    {"F10", 0x44},   {"1", 0x02},      {"2", 0x03},      {"3", 0x04},      {"4", 0x05},      {"5", 0x06},
    {"6", 0x07},     {"7", 0x08},      {"8", 0x09},      {"9", 0x0A},      {"0", 0x0B},      {"A", 0x1E},
    {"B", 0x30},     {"C", 0x2E},      {"D", 0x20},      {"E", 0x12},      {"F", 0x21},      {"G", 0x22},
    {"H", 0x23},     {"I", 0x17},      {"J", 0x24},      {"K", 0x25},      {"L", 0x26},      {"M", 0x32},
    {"N", 0x31},     {"O", 0x18},      {"P", 0x19},      {"Q", 0x10},      {"R", 0x13},      {"S", 0x1F},
    {"T", 0x14},     {"U", 0x16},      {"V", 0x2F},      {"W", 0x11},      {"X", 0x2D},      {"Y", 0x15},
    {"Z", 0x2C},     {"Up", 0x48},     {"Down", 0x50},   {"Left", 0x4B},   {"Right", 0x4D},  {"Help", 0x62},
    {"Undo", 0x61},  {"Clr Home", 0x47}, {"Insert", 0x52}, {"Delete", 0x53}, {"Backspace", 0x0E}, {"Tab", 0x0F},
    {"-", 0x0C},     {"=", 0x0D},      {",", 0x33},      {".", 0x34},      {"/", 0x35},
};
#define ST_KEYS (int)(sizeof(st_keys) / sizeof(st_keys[0]))

// ---- Options --------------------------------------------------------------------

static void change_volume(int step) {
    int volume = h->all->volume + 5 * step;
    if (volume < 0) volume = 0;
    if (volume > 100) volume = 100;
    h->all->volume = volume;
    snprintf(volume_text, sizeof(volume_text), "%d", volume);
    h->changed(false);
}

void stmenu_volume_key(int step) {
    if (h != NULL) change_volume(step);
}

// Whether there is a TOS that this machine takes
static bool can_be(const int machine) {
    return machine_pick_tos(machine, h->tos, h->tos_count, "") >= 0;
}

static void change_machine(int step) {
    for (int i = 0; i < MACHINES; i++) {
        h->own->machine = (h->own->machine + MACHINES + step) % MACHINES;
        if (can_be(h->own->machine)) break;
    }
    h->changed(true);
}

// The choices are "by the machine" and the images that this machine takes
static void change_tos(int step) {
    int at = -1;
    for (int i = 0; i < h->tos_count; i++) {
        if (strcmp(machine_tos_name(&h->tos[i]), h->all->tos) == 0) at = i;
    }
    do {
        at += step;
        if (at < -1) at = h->tos_count - 1;
        if (at >= h->tos_count) at = -1;
    } while (at >= 0 && h->menu.running && !machine_takes(h->own->machine, &h->tos[at]));
    snprintf(h->all->tos, sizeof(h->all->tos), "%s", at < 0 ? "" : machine_tos_name(&h->tos[at]));
    h->changed(false);
}

static const char* tos_value(void) {
    for (int i = 0; i < h->tos_count; i++) {
        if (strcmp(machine_tos_name(&h->tos[i]), h->all->tos) == 0) return h->tos[i].label;
    }
    return "by the machine";
}

static gamemenu_did_t options(int* row) {
    static const char* const restarts = "Changes when the ST starts again";
    for (;;) {
        gamemenu_page_t p = {0};
        snprintf(volume_text, sizeof(volume_text), "%d", h->all->volume);
        gamemenu_add_value(&p, OPT_VOLUME, "Volume", volume_text, NULL);
        gamemenu_add_value(&p, OPT_PICTURE, "Picture", settings_picture_name(h->all->picture), NULL);
        if (h->menu.running) {
            gamemenu_add_value(&p, OPT_ARROWS, "Arrow keys", settings_arrows_name(h->own->arrows),
                      "Fn+J changes them while you play");
            gamemenu_add_value(&p, OPT_MACHINE, "Machine", machine_name(h->own->machine), restarts);
            gamemenu_add_value(&p, OPT_SCREEN, "Screen", h->own->mono ? "black and white" : "colour", restarts);
        }
        if (h->tos_count > 1) gamemenu_add_value(&p, OPT_TOS, "TOS", tos_value(), restarts);
        if (h->menu.running && h->drives.set.count > 1) {
            gamemenu_add_value(&p, OPT_DRIVE_B, "Disk 2 in drive B", h->own->drive_b ? "yes" : "no", restarts);
        }
        gamemenu_add(&p, OPT_KEYS, "Keys");
        if (h->menu.running) {
            if (h->drives.set.count > 0) gamemenu_add(&p, OPT_FORGET, "Original disks")->help = "Forget what was saved on them";
            gamemenu_add(&p, OPT_RESTART, "Restart");
        }
        const tpk_did_t did = tpk_menu_list("Options", p.rows, p.count, row);
        if (did == TPK_CLOSE) return GAMEMENU_BACK;
        if (did == TPK_BACK) return GAMEMENU_STAY;
        const int step = did == TPK_LEFT ? -1 : 1;  // Enter on a value is the next one
        switch (p.ids[*row]) {
            case OPT_VOLUME:
                change_volume(step);
                break;
            case OPT_PICTURE:
                h->all->picture = (h->all->picture + PICTURE_MODES + step) % PICTURE_MODES;
                h->changed(false);
                break;
            case OPT_ARROWS:
                h->own->arrows = (h->own->arrows + ARROWS_MODES + step) % ARROWS_MODES;
                h->changed(true);
                break;
            case OPT_MACHINE:
                change_machine(step);
                break;
            case OPT_SCREEN:
                h->own->mono = !h->own->mono;
                h->changed(true);
                break;
            case OPT_TOS:
                change_tos(step);
                break;
            case OPT_DRIVE_B:
                h->own->drive_b = !h->own->drive_b;
                h->changed(true);
                break;
            case OPT_KEYS:
                if (tpk_menu_keys() == TPK_CLOSE) return GAMEMENU_BACK;
                break;
            case OPT_FORGET:
            case OPT_RESTART: {
                const gamemenu_did_t answer = p.ids[*row] == OPT_FORGET ? gamemenu_ask_forget(&h->menu, "the ST")
                                                                        : gamemenu_ask_restart(&h->menu, "the ST");
                if (answer != GAMEMENU_STAY) return answer;
                break;
            }
            default:
                break;
        }
    }
}

void stmenu_init(stmenu_host_t* host) {
    h                 = host;
    h->menu.title     = "Atari ST";
    h->menu.back      = "Back to the ST";
    h->menu.without   = "Start without a disk";
    h->menu.row[0]    = "Disk A";
    h->menu.row[1]    = "Disk B";
    h->menu.keys      = st_keys;
    h->menu.key_count = ST_KEYS;
    h->menu.options   = options;
    h->menu.drives    = &h->drives;
}

// ---- Pages without a machine --------------------------------------------------------

void stmenu_no_tos(void) {
    tpk_menu_ask("Atari ST", "The ST's own software, TOS, is missing",
                        "Put a TOS image of your ST in the folder atarist on the SD card.\n"
                        "Any name is good: atarist/tos.img\n"
                        "A 520 or 1040 ST needs one of 192 KB, an STE one of 256 KB.",
                        NULL);
}

void stmenu_no_card(void) {
    tpk_menu_ask("Atari ST", "There is no SD card",
                 "Disks and TOS are read from the card:\n"
                 "atarist/  a TOS image\n"
                 "roms/atarist/  your disks: .st .msa .stx, or a .zip with them",
                 NULL);
}

void stmenu_error(const char* title, const char* what, const char* why) {
    tpk_menu_ask(title, what, why, NULL);
}
