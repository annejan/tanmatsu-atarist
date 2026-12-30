// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Settings in a text file on the card, "name=value" a line, by a table that
// says where each value lives. A value out of its range is not taken.
#pragma once

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    const char* name;
    int*        number;    // a number, low to high,
    int         low, high;
    char*       text;      // or a text of at most size - 1 characters
    size_t      size;
} setting_t;

#define SETTING_NUMBER(key, where, least, most) {.name = (key), .number = (where), .low = (least), .high = (most)}
#define SETTING_TEXT(key, array)                {.name = (key), .text = (array), .size = sizeof(array)}
#define SETTINGS(table)                         (table), (int)(sizeof(table) / sizeof((table)[0]))

// Changes only what the file says: set the defaults first
void settingsfile_load(const setting_t* table, int count, const char* path);
bool settingsfile_save(const setting_t* table, int count, const char* path);
