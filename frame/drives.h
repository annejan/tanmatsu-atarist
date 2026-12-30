// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Two disk drives and the set of disks at hand (disks.h): what is in which
// drive, and changing it while the machine goes on.
#pragma once

#include <stdbool.h>
#include "disks.h"

typedef struct {
    disk_set_t  set;
    int         in[2];    // the number in the set of what is in each drive, -1: nothing
    const char* name[2];  // the drives as the machine calls them: "drive A"
    const char* types;    // the files that go into a drive, for tpk_menu_pick()
    const char* folder;   // where the copies are
    // The machine's part: puts the file into the drive, or takes out what is
    // in it (NULL). NULL when it worked, else why not.
    const char* (*load)(int drive, const char* file);
} drives_t;

// Another disk of the set (-1: none) into a drive. The one that the other
// drive has changes places with this one's. NULL when it worked, else why
// not: a text that stays.
const char* drives_insert(drives_t* d, int drive, int index);
// A file for the first drive while the machine goes on. Its set is then the
// set at hand.
const char* drives_insert_file(drives_t* d, const char* file);
// The next disk of the set into the first drive; says so over the picture
void        drives_next(drives_t* d);
// The disks as they are at the start of a game. second: the second disk goes
// into the second drive.
const char* drives_start(drives_t* d, bool second);
void        drives_empty(drives_t* d);
