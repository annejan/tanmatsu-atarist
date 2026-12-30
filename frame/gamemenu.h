// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The menu that every home computer and console here has. The pages, the look
// and the input are the port kit's (tpk_menu); the page "Options" and the work
// are the app's. After tanmatsu-picodrive's gamemenu.h.
//
// The menu:     Back to the ST, Disk A, Disk B, Press a key, Options, Other
//               game, Leave.
// At the start: the list of files, and behind it Back to the list, Start
//               without a disk, Options, Leave.
//
// A console has cartridges in place of disks: drives is NULL, and the rows of
// the drives are not there. It can have rows of its own in their place, and
// its machine may not start without a file.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "drives.h"
#include "tpk_menu.h"

typedef enum {
    GAMEMENU_STAY,     // (the page Options only: back to the menu)
    GAMEMENU_BACK,     // to the machine
    GAMEMENU_OTHER,    // another file is chosen: it is in path
    GAMEMENU_WITHOUT,  // start without a disk
    GAMEMENU_RESTART,  // switch the machine off and on
    GAMEMENU_FORGET,   // the same, with the disks as they were
    GAMEMENU_KEY,      // press `key` for the player
    GAMEMENU_LEAVE,    // to the launcher
    GAMEMENU_APP,      // from here on: the app's own, from its rows or its page "Options"
} gamemenu_did_t;

typedef struct {
    const char* name;
    uint8_t     code;  // the machine's
} gamemenu_key_t;

typedef struct {
    // What stands on the pages
    const char*           title;    // of the menu when no game runs: "Atari ST"
    const char*           back;     // "Back to the ST"
    const char*           without;  // "Start without a disk", NULL: the machine needs a file
    const char*           row[2];   // the drives' rows: "Disk A", "Disk B"
    const gamemenu_key_t* keys;     // the list "Press a key": all keys, the most wanted first
    int                   key_count;  // 0: no such row
    // The page "Options" until the player leaves it. row: the chosen row, to
    // keep for the next time.
    gamemenu_did_t (*options)(int* row);

    bool      running;  // the machine is on
    // The list has nothing to choose yet: the start shows the menu first, with
    // this line, "Your disks go in ...". NULL: the list comes first.
    const char* no_files;
    drives_t*   drives;  // NULL: a console, without drives
    const char* name;    // then: the game that runs
    // Rows of the app's own under the first one, while the machine is on:
    // "Save", "Load". app_row does the work; GAMEMENU_STAY: back to the menu.
    const char* const* app_rows;
    int                app_row_count;
    gamemenu_did_t (*app_row)(int which);
    char*   path;  // the game's file, or where the list begins; the chosen file comes back in it
    size_t  path_size;
    uint8_t key;  // out: the key to press
} gamemenu_t;

// The menu while the machine stands still. Returns what to do next.
gamemenu_did_t gamemenu_run(gamemenu_t* m);
// The start: the list of files, with the menu behind it. GAMEMENU_OTHER,
// GAMEMENU_WITHOUT or GAMEMENU_LEAVE.
gamemenu_did_t gamemenu_start(gamemenu_t* m);

// The title of the menu's pages now: the game, or the machine
const char* gamemenu_title(const gamemenu_t* m);

// ---- For the page "Options" ---------------------------------------------------------

#define GAMEMENU_ROWS 14
typedef struct {
    tpk_row_t rows[GAMEMENU_ROWS];
    int       ids[GAMEMENU_ROWS];
    int       count;
} gamemenu_page_t;

tpk_row_t* gamemenu_add(gamemenu_page_t* p, int id, const char* label);
// A row whose value Left and Right change
tpk_row_t* gamemenu_add_value(gamemenu_page_t* p, int id, const char* label, const char* value, const char* help);

// Asks first. what: "the ST". GAMEMENU_STAY when the player does not want it.
gamemenu_did_t gamemenu_ask_restart(const gamemenu_t* m, const char* what);
gamemenu_did_t gamemenu_ask_forget(const gamemenu_t* m, const char* what);
