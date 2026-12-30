// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The app's menu: its rows and what they do. The pages, the look and the
// input are the port kit's (tpk_menu); the work is the app's (app.c). After
// tanmatsu-picodrive's gamemenu.h.
//
// The menu:  Back to the ST, Disk A, Disk B, Press a key, Options, Other
//            game, Leave.
// Options:   Volume, Picture, Arrow keys, Machine, Screen, TOS, Drive B,
//            Keys, Original disks, Restart.
// At the start: the list of files, and behind it Back to the list, Start
// without a disk, Options (Volume, Picture, TOS, Keys), Leave.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "disks.h"
#include "machine.h"
#include "settings.h"
#include "tpk_menu.h"

typedef enum {
    STMENU_BACK,     // to the ST
    STMENU_OTHER,    // another file is chosen: it is in host->path
    STMENU_DESKTOP,  // start without a disk
    STMENU_RESTART,  // switch the ST off and on
    STMENU_FORGET,   // the same, with the disks as they were
    STMENU_KEY,      // press host->key for the player
    STMENU_LEAVE,    // to the launcher
} stmenu_did_t;

typedef struct {
    bool             running;  // the ST is on
    settings_t*      all;
    game_settings_t* own;
    const tos_t*     tos;  // the TOS images that were found
    int              tos_count;
    disk_set_t*      set;       // the disks at hand
    int              drive[2];  // the number in the set of what is in A and B, -1: nothing
    char*            path;      // the game's file, or where the list begins; the chosen file comes back in it
    size_t           path_size;
    uint8_t          key;  // out: the ST's scancode

    // Puts another disk of the set (-1: none) into a drive. NULL when it
    // worked, else why not: a text that stays.
    const char* (*insert)(int drive, int index);
    // A file for drive A while the ST goes on: its set is then the set at hand
    const char* (*insert_file)(const char* path);
    // An option changed: do it. own: one of the game's own.
    void (*changed)(bool own);
} stmenu_host_t;

// The menu while the ST stands still. Returns what to do next.
stmenu_did_t stmenu_run(stmenu_host_t* host);
// The start: the list of files, with the menu behind it. STMENU_OTHER,
// STMENU_DESKTOP or STMENU_LEAVE.
stmenu_did_t stmenu_start(stmenu_host_t* host);

// The page with the keys, for tpk_menu_config_t
extern const tpk_key_row_t stmenu_keys[];
extern const int           stmenu_key_count;
// For tpk_menu_config_t.volume: the volume keys while the menu shows
void                       stmenu_volume_key(int step);

// The page that says which file goes where, when there is no TOS. It ends
// with a look for the file again (true) or with leaving (false).
bool stmenu_no_tos(void);
void stmenu_no_card(void);
void stmenu_error(const char* title, const char* what, const char* why);
