// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "settings.h"

#include <string.h>

#include "machine.h"
#include "settingsfile.h"

#define ALL_TABLE(s)                                                \
    {                                                               \
        SETTING_NUMBER("picture", &(s)->picture, 0, PICTURE_MODES - 1), \
        SETTING_NUMBER("own_volume", &(s)->own_volume, -1, 100),    \
        SETTING_TEXT("tos", (s)->tos),                              \
        SETTING_TEXT("game", (s)->game),                            \
    }
#define OWN_TABLE(g)                                               \
    {                                                              \
        SETTING_NUMBER("machine", &(g)->machine, 0, MACHINES - 1), \
        SETTING_NUMBER("mono", &(g)->mono, 0, 1),                  \
        SETTING_NUMBER("arrows", &(g)->arrows, 0, ARROWS_MODES - 1), \
        SETTING_NUMBER("drive_b", &(g)->drive_b, 0, 1),            \
    }

// 0.1.0 started at this volume and wrote it with every other setting, as "volume"
#define OLD_START_VOLUME 60

void settings_load(settings_t* s, const char* path, int volume) {
    memset(s, 0, sizeof(*s));
    s->picture              = PICTURE_FILL;
    s->own_volume           = -1;
    const setting_t table[] = ALL_TABLE(s);
    settingsfile_load(SETTINGS(table), path);
    if (s->own_volume < 0) {
        // Another number than the start's in the file of 0.1.0 is the player's choice
        int             old    = OLD_START_VOLUME;
        const setting_t from[] = {SETTING_NUMBER("volume", &old, 0, 100)};
        settingsfile_load(SETTINGS(from), path);
        if (old != OLD_START_VOLUME) s->own_volume = old;
    }
    s->volume = s->own_volume >= 0 ? s->own_volume : volume;
}

void settings_volume_step(settings_t* s, int step) {
    s->volume += step;
    if (s->volume < 0) s->volume = 0;
    if (s->volume > 100) s->volume = 100;
    s->own_volume = s->volume;
}

bool settings_save(settings_t* s, const char* path) {
    const setting_t table[] = ALL_TABLE(s);
    return settingsfile_save(SETTINGS(table), path);
}

void game_settings_load(game_settings_t* g, const char* path) {
    g->machine              = MACHINE_1040;
    g->mono                 = false;
    g->arrows               = ARROWS_AUTO;
    g->drive_b              = true;
    const setting_t table[] = OWN_TABLE(g);
    settingsfile_load(SETTINGS(table), path);
}

bool game_settings_save(game_settings_t* g, const char* path) {
    const setting_t table[] = OWN_TABLE(g);
    return settingsfile_save(SETTINGS(table), path);
}

const char* settings_picture_name(int picture) {
    switch (picture) {
        case PICTURE_MONITOR: return "monitor shape";
        case PICTURE_WHOLE: return "whole pixels";
        default: return "fill the panel";
    }
}

const char* settings_arrows_name(int arrows) {
    switch (arrows) {
        case ARROWS_JOYSTICK: return "joystick";
        case ARROWS_MOUSE: return "mouse";
        case ARROWS_CURSOR: return "cursor keys";
        default: return "by the program";
    }
}
