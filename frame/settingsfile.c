// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "settingsfile.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "safefile.h"

static void take(const setting_t* s, const char* value) {
    if (s->number != NULL) {
        char*      end;
        const long n = strtol(value, &end, 10);
        if (end != value && n >= s->low && n <= s->high) *s->number = (int)n;
    } else if (strlen(value) < s->size) {
        strcpy(s->text, value);
    }
}

void settingsfile_load(const setting_t* table, int count, const char* path) {
    char       text[1024];
    const long got = safefile_read(path, text, sizeof(text) - 1);
    if (got < 0) return;
    text[got]  = '\0';
    char* rest = text;
    for (char* line = strsep(&rest, "\r\n"); line != NULL; line = strsep(&rest, "\r\n")) {
        char* value = strchr(line, '=');
        if (value == NULL) continue;
        *value++ = '\0';
        for (int i = 0; i < count; i++) {
            if (strcmp(line, table[i].name) == 0) take(&table[i], value);
        }
    }
}

bool settingsfile_save(const setting_t* table, int count, const char* path) {
    char   text[1024];
    size_t at = 0;
    for (int i = 0; i < count; i++) {
        const setting_t* s = &table[i];
        const int        n = s->number != NULL ? snprintf(text + at, sizeof(text) - at, "%s=%d\n", s->name, *s->number)
                                               : snprintf(text + at, sizeof(text) - at, "%s=%s\n", s->name, s->text);
        if (n < 0 || (size_t)n >= sizeof(text) - at) return false;
        at += (size_t)n;
    }
    return safefile_write(path, text, at);
}
