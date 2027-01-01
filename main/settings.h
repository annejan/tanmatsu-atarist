// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// What the player chose, in text files on the card ("name=value" a line).
// After tanmatsu-picodrive's settings.h.
#pragma once

#include <stdbool.h>

enum { PICTURE_FILL, PICTURE_MONITOR, PICTURE_WHOLE, PICTURE_MODES };
enum { ARROWS_AUTO, ARROWS_JOYSTICK, ARROWS_MOUSE, ARROWS_CURSOR, ARROWS_MODES };

#define SETTINGS_PATH_LEN 256

typedef struct {
    int  picture;                  // PICTURE_*
    int  volume;                   // 0-100: the player's own, or else the launcher's
    int  own_volume;               // the one that the player set here, -1 for none: this one is saved
    char tos[64];                  // the name of the TOS file that was chosen, "" for the one that fits best
    char game[SETTINGS_PATH_LEN];  // the file that was chosen last, "" for none
} settings_t;

// One game's own choices
typedef struct {
    int  machine;  // MACHINE_* (machine.h)
    int  mono;     // the high resolution monitor
    int  arrows;   // ARROWS_*
    int  drive_b;  // the second disk goes into drive B by itself
} game_settings_t;

// Defaults for what the file does not say. `volume` is for a player who set none
void settings_load(settings_t* s, const char* path, int volume);
bool settings_save(settings_t* s, const char* path);
// The player makes it louder or softer: from here on it is their own
void settings_volume_step(settings_t* s, int step);
void game_settings_load(game_settings_t* g, const char* path);
bool game_settings_save(game_settings_t* g, const char* path);

const char* settings_picture_name(int picture);
const char* settings_arrows_name(int arrows);
