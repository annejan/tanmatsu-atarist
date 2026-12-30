// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// What the ST adds to the menu (frame/gamemenu.h): the page Options (Volume,
// Picture, Arrow keys, Machine, Screen, TOS, Drive B, Keys, Original disks,
// Restart), the page with the keys, and the pages that say what is missing.
#pragma once

#include <stdbool.h>
#include "gamemenu.h"
#include "machine.h"
#include "settings.h"

typedef struct {
    gamemenu_t       menu;
    drives_t         drives;
    settings_t*      all;
    game_settings_t* own;
    const tos_t*     tos;  // the TOS images that were found
    int              tos_count;
    // An option changed: do it. own: one of the game's own.
    void (*changed)(bool own);
} stmenu_host_t;

// Fills in the texts and the pages of host->menu
void stmenu_init(stmenu_host_t* host);

// The page with the keys, for tpk_menu_config_t
extern const tpk_key_row_t stmenu_keys[];
extern const int           stmenu_key_count;
// For tpk_menu_config_t.volume: the volume keys while the menu shows
void                       stmenu_volume_key(int step);

// Pages before the app goes back to the launcher: which file goes where when
// there is no TOS, and that there is no card
void stmenu_no_tos(void);
void stmenu_no_card(void);
void stmenu_error(const char* title, const char* what, const char* why);
