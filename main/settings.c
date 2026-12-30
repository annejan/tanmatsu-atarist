// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "machine.h"
#include "safefile.h"

static int in_range(int value, int low, int high, int otherwise) {
    return value >= low && value <= high ? value : otherwise;
}

// Splits "name=value" off the text. NULL: there is no more.
static char* next_line(char** text, char** value) {
    for (char* line = strsep(text, "\r\n"); line != NULL; line = strsep(text, "\r\n")) {
        char* eq = strchr(line, '=');
        if (eq == NULL) continue;
        *eq    = '\0';
        *value = eq + 1;
        return line;
    }
    return NULL;
}

void settings_load(settings_t* s, const char* path) {
    memset(s, 0, sizeof(*s));
    s->picture = PICTURE_FILL;
    s->volume  = 60;
    char       text[512 + SETTINGS_PATH_LEN];
    const long got = safefile_read(path, text, sizeof(text) - 1);
    if (got < 0) return;
    text[got]   = '\0';
    char *rest = text, *value;
    for (const char* name = next_line(&rest, &value); name != NULL; name = next_line(&rest, &value)) {
        if (strcmp(name, "picture") == 0) {
            s->picture = in_range(atoi(value), 0, PICTURE_MODES - 1, s->picture);
        } else if (strcmp(name, "volume") == 0) {
            s->volume = in_range(atoi(value), 0, 100, s->volume);
        } else if (strcmp(name, "tos") == 0 && strlen(value) < sizeof(s->tos)) {
            strcpy(s->tos, value);
        } else if (strcmp(name, "game") == 0 && strlen(value) < sizeof(s->game)) {
            strcpy(s->game, value);
        }
    }
}

bool settings_save(const settings_t* s, const char* path) {
    char      text[256 + SETTINGS_PATH_LEN];
    const int n = snprintf(text, sizeof(text), "picture=%d\nvolume=%d\ntos=%s\ngame=%s\n", s->picture, s->volume,
                           s->tos, s->game);
    return n > 0 && (size_t)n < sizeof(text) && safefile_write(path, text, (size_t)n);
}

void game_settings_load(game_settings_t* g, const char* path) {
    g->machine = MACHINE_1040;
    g->mono    = false;
    g->arrows  = ARROWS_AUTO;
    g->drive_b = true;
    char       text[256];
    const long got = safefile_read(path, text, sizeof(text) - 1);
    if (got < 0) return;
    text[got]   = '\0';
    char *rest = text, *value;
    for (const char* name = next_line(&rest, &value); name != NULL; name = next_line(&rest, &value)) {
        if (strcmp(name, "machine") == 0) {
            g->machine = in_range(atoi(value), 0, MACHINES - 1, g->machine);
        } else if (strcmp(name, "mono") == 0) {
            g->mono = atoi(value) != 0;
        } else if (strcmp(name, "arrows") == 0) {
            g->arrows = in_range(atoi(value), 0, ARROWS_MODES - 1, g->arrows);
        } else if (strcmp(name, "drive_b") == 0) {
            g->drive_b = atoi(value) != 0;
        }
    }
}

bool game_settings_save(const game_settings_t* g, const char* path) {
    char      text[128];
    const int n = snprintf(text, sizeof(text), "machine=%d\nmono=%d\narrows=%d\ndrive_b=%d\n", g->machine,
                           g->mono ? 1 : 0, g->arrows, g->drive_b ? 1 : 0);
    return n > 0 && safefile_write(path, text, (size_t)n);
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
