// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "settings.h"

#include <string.h>

#include "machine.h"
#include "settingsfile.h"

#define ALL_TABLE(s)                                                \
    {                                                               \
        SETTING_NUMBER("picture", &(s)->picture, 0, PICTURE_MODES - 1), \
        SETTING_NUMBER("volume", &(s)->volume, 0, 100),             \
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

void settings_load(settings_t* s, const char* path) {
    memset(s, 0, sizeof(*s));
    s->picture              = PICTURE_FILL;
    s->volume               = 60;
    const setting_t table[] = ALL_TABLE(s);
    settingsfile_load(SETTINGS(table), path);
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
