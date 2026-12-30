// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "stmenu.h"

#include <stdio.h>
#include <string.h>

enum { ROW_BACK, ROW_DISK_A, ROW_DISK_B, ROW_KEY, ROW_OPTIONS, ROW_OTHER, ROW_DESKTOP, ROW_LEAVE };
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
enum { GO_ON, CLOSED, RESTART, FORGET };

#define MAX_ROWS 12
typedef struct {
    tpk_row_t rows[MAX_ROWS];
    int       ids[MAX_ROWS];
    int       count;
} page_t;

static stmenu_host_t* shown;           // the host of the menu that shows now
static char           volume_text[8];  // the volume keys change it while the page stands

static tpk_row_t* add(page_t* p, int id, const char* label) {
    tpk_row_t* row = &p->rows[p->count];
    memset(row, 0, sizeof(*row));
    row->label         = label;
    p->ids[p->count++] = id;
    return row;
}

static tpk_row_t* add_value(page_t* p, int id, const char* label, const char* value, const char* help) {
    tpk_row_t* row = add(p, id, label);
    row->value     = value;
    row->change    = true;
    row->help      = help;
    return row;
}

static const char* title_of(const stmenu_host_t* h) {
    return h->running && h->set->count > 0 ? h->set->title : "Atari ST";
}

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
static const struct {
    const char* name;
    uint8_t     code;
} st_keys[] = {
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

static tpk_did_t press_a_key(uint8_t* code) {
    static int row;  // the key of the last time: often it is wanted again
    tpk_row_t  rows[ST_KEYS];
    memset(rows, 0, sizeof(rows));
    for (int i = 0; i < ST_KEYS; i++) rows[i].label = st_keys[i].name;
    const tpk_did_t did = tpk_menu_list("Press a key", rows, ST_KEYS, &row);
    *code               = st_keys[row].code;
    return did;
}

// ---- Options --------------------------------------------------------------------

static void change_volume(stmenu_host_t* h, int step) {
    int volume = h->all->volume + 5 * step;
    if (volume < 0) volume = 0;
    if (volume > 100) volume = 100;
    h->all->volume = volume;
    snprintf(volume_text, sizeof(volume_text), "%d", volume);
    h->changed(false);
}

void stmenu_volume_key(int step) {
    if (shown != NULL) change_volume(shown, step);
}

// Whether there is a TOS that this machine takes
static bool can_be(const stmenu_host_t* h, int machine) {
    return machine_pick_tos(machine, h->tos, h->tos_count, "") >= 0;
}

static void change_machine(stmenu_host_t* h, int step) {
    for (int i = 0; i < MACHINES; i++) {
        h->own->machine = (h->own->machine + MACHINES + step) % MACHINES;
        if (can_be(h, h->own->machine)) break;
    }
    h->changed(true);
}

// The choices are "by the machine" and the images that this machine takes
static void change_tos(stmenu_host_t* h, int step) {
    int at = -1;
    for (int i = 0; i < h->tos_count; i++) {
        if (strcmp(machine_tos_name(&h->tos[i]), h->all->tos) == 0) at = i;
    }
    do {
        at += step;
        if (at < -1) at = h->tos_count - 1;
        if (at >= h->tos_count) at = -1;
    } while (at >= 0 && h->running && !machine_takes(h->own->machine, &h->tos[at]));
    snprintf(h->all->tos, sizeof(h->all->tos), "%s", at < 0 ? "" : machine_tos_name(&h->tos[at]));
    h->changed(false);
}

static const char* tos_value(const stmenu_host_t* h) {
    for (int i = 0; i < h->tos_count; i++) {
        if (strcmp(machine_tos_name(&h->tos[i]), h->all->tos) == 0) return h->tos[i].label;
    }
    return "by the machine";
}

static int options(stmenu_host_t* h, int* row) {
    static const char* const restarts = "Changes when the ST starts again";
    for (;;) {
        page_t p = {0};
        snprintf(volume_text, sizeof(volume_text), "%d", h->all->volume);
        add_value(&p, OPT_VOLUME, "Volume", volume_text, NULL);
        add_value(&p, OPT_PICTURE, "Picture", settings_picture_name(h->all->picture), NULL);
        if (h->running) {
            add_value(&p, OPT_ARROWS, "Arrow keys", settings_arrows_name(h->own->arrows),
                      "Fn+J changes them while you play");
            add_value(&p, OPT_MACHINE, "Machine", machine_name(h->own->machine), restarts);
            add_value(&p, OPT_SCREEN, "Screen", h->own->mono ? "black and white" : "colour", restarts);
        }
        if (h->tos_count > 1) add_value(&p, OPT_TOS, "TOS", tos_value(h), restarts);
        if (h->running && h->set->count > 1) {
            add_value(&p, OPT_DRIVE_B, "Disk 2 in drive B", h->own->drive_b ? "yes" : "no", restarts);
        }
        add(&p, OPT_KEYS, "Keys");
        if (h->running) {
            if (h->set->count > 0) add(&p, OPT_FORGET, "Original disks")->help = "Forget what was saved on them";
            add(&p, OPT_RESTART, "Restart");
        }
        const tpk_did_t did = tpk_menu_list("Options", p.rows, p.count, row);
        if (did == TPK_CLOSE) return CLOSED;
        if (did == TPK_BACK) return GO_ON;
        const int step = did == TPK_LEFT ? -1 : 1;  // Enter on a value is the next one
        switch (p.ids[*row]) {
            case OPT_VOLUME:
                change_volume(h, step);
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
                change_machine(h, step);
                break;
            case OPT_SCREEN:
                h->own->mono = !h->own->mono;
                h->changed(true);
                break;
            case OPT_TOS:
                change_tos(h, step);
                break;
            case OPT_DRIVE_B:
                h->own->drive_b = !h->own->drive_b;
                h->changed(true);
                break;
            case OPT_KEYS:
                if (tpk_menu_keys() == TPK_CLOSE) return CLOSED;
                break;
            case OPT_FORGET: {
                const tpk_did_t answer = tpk_menu_ask(title_of(h), "Take the original disks?",
                                                      "What the ST saved on this game's disks is lost.\n"
                                                      "Your own files stay as they are. The ST starts again.",
                                                      "Original disks");
                if (answer == TPK_CHOOSE) return FORGET;
                if (answer == TPK_CLOSE) return CLOSED;
                break;
            }
            case OPT_RESTART: {
                const tpk_did_t answer =
                    tpk_menu_ask(title_of(h), "Restart the ST?",
                                 "As its power switch does.\nWhat was not saved on a disk is lost.", "Restart");
                if (answer == TPK_CHOOSE) return RESTART;
                if (answer == TPK_CLOSE) return CLOSED;
                break;
            }
            default:
                break;
        }
    }
}

// ---- The menu ---------------------------------------------------------------------

// What stands on a drive's row: "2 of 3", or the name of a disk that is alone
static const char* drive_value(const stmenu_host_t* h, int drive, char* text, size_t size) {
    const int index = h->drive[drive];
    if (index < 0) {
        snprintf(text, size, "empty");
    } else if (h->set->count > 1) {
        snprintf(text, size, "disk %d of %d", index + 1, h->set->count);
    } else {
        snprintf(text, size, "%.24s", h->set->disk[index].name);
    }
    return text;
}

static void menu_page(const stmenu_host_t* h, page_t* p, char values[2][40]) {
    p->count = 0;
    if (!h->running) {
        add(p, ROW_BACK, "Back to the list");
        add(p, ROW_DESKTOP, "Start without a disk");
        add(p, ROW_OPTIONS, "Options");
        add(p, ROW_LEAVE, "Leave");
        return;
    }
    add(p, ROW_BACK, "Back to the ST");
    tpk_row_t* a = add_value(p, ROW_DISK_A, "Disk A", drive_value(h, 0, values[0], sizeof(values[0])),
                             h->set->count > 1 ? "Left, Right: the next disk    Enter: another file" : "Enter: another file");
    a->change    = h->set->count > 1;
    a->quiet     = h->drive[0] < 0;
    if (h->set->count > 1) {
        tpk_row_t* b = add_value(p, ROW_DISK_B, "Disk B", drive_value(h, 1, values[1], sizeof(values[1])), NULL);
        b->quiet     = h->drive[1] < 0;
    }
    add(p, ROW_KEY, "Press a key");
    add(p, ROW_OPTIONS, "Options");
    add(p, ROW_OTHER, "Other game");
    add(p, ROW_LEAVE, "Leave");
}

// The next disk of the set for a drive: A always has one, B can be empty.
// The one that the other drive has changes places with this one's.
static const char* turn_disk(stmenu_host_t* h, int drive, int step) {
    const int count = h->set->count;
    int       next  = h->drive[drive];
    if (drive == 0) {
        next = next < 0 ? 0 : (next + count + step) % count;
    } else {
        next += step;
        if (next < -1) next = count - 1;
        if (next >= count) next = -1;
    }
    return h->insert(drive, next);
}

stmenu_did_t stmenu_run(stmenu_host_t* h) {
    int          row = 0, option_row = 0;
    stmenu_did_t result = STMENU_BACK;
    shown               = h;
    for (;;) {
        page_t p;
        char   values[2][40];
        menu_page(h, &p, values);
        if (row >= p.count) row = 0;
        const tpk_did_t did = tpk_menu_list(title_of(h), p.rows, p.count, &row);
        if (did == TPK_CLOSE || did == TPK_BACK) break;
        const int id = p.ids[row];
        if ((id == ROW_DISK_A && did != TPK_CHOOSE) || id == ROW_DISK_B) {
            const char* why = turn_disk(h, id == ROW_DISK_A ? 0 : 1, did == TPK_LEFT ? -1 : 1);
            tpk_menu_note(why, why != NULL);
            continue;
        }
        if (did != TPK_CHOOSE) continue;
        if (id == ROW_BACK) break;
        if (id == ROW_LEAVE || id == ROW_DESKTOP) {
            result = id == ROW_LEAVE ? STMENU_LEAVE : STMENU_DESKTOP;
            break;
        }
        if (id == ROW_OPTIONS) {
            const int went = options(h, &option_row);
            if (went == CLOSED) break;
            if (went == RESTART || went == FORGET) {
                result = went == RESTART ? STMENU_RESTART : STMENU_FORGET;
                break;
            }
        }
        if (id == ROW_KEY) {
            const tpk_did_t picked = press_a_key(&h->key);
            if (picked == TPK_CLOSE) break;
            if (picked == TPK_CHOOSE) {
                result = STMENU_KEY;
                break;
            }
        }
        if (id == ROW_DISK_A) {
            char path[DISKS_PATH_LEN];
            snprintf(path, sizeof(path), "%s", h->drive[0] >= 0 ? h->set->disk[h->drive[0]].file : h->path);
            const tpk_did_t picked = tpk_menu_pick(path, sizeof(path), DISKS_TYPES);
            if (picked == TPK_CLOSE) break;
            if (picked == TPK_CHOOSE) {
                const char* why = h->insert_file(path);
                if (why == NULL) break;  // the disk is in: on with the ST
                tpk_menu_note(why, true);
            }
        }
        if (id == ROW_OTHER) {
            const tpk_did_t picked = tpk_menu_pick(h->path, h->path_size, DISKS_TYPES);
            if (picked == TPK_CLOSE) break;
            if (picked == TPK_CHOOSE) {
                result = STMENU_OTHER;
                break;
            }
        }
    }
    shown = NULL;
    return result;
}

stmenu_did_t stmenu_start(stmenu_host_t* h) {
    for (;;) {
        if (tpk_menu_pick(h->path, h->path_size, DISKS_TYPES) == TPK_CHOOSE) return STMENU_OTHER;
        // Back, or the power button: the menu behind the list
        const stmenu_did_t did = stmenu_run(h);
        if (did != STMENU_BACK) return did;
    }
}

// ---- Pages without a machine --------------------------------------------------------

bool stmenu_no_tos(void) {
    // "Look again" for a card that was changed meanwhile
    return tpk_menu_ask("Atari ST", "The ST's own software, TOS, is missing",
                        "Put a TOS image of your ST in the folder atarist on the SD card.\n"
                        "Any name is good: atarist/tos.img\n"
                        "A 520 or 1040 ST needs one of 192 KB, an STE one of 256 KB.",
                        "Look again") == TPK_CHOOSE;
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
