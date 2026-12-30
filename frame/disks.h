// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The disks of a game: the files that appconf.h names, and a .zip with them
// inside.
//
// A set is what belongs together: all images in one zip, or the files in a
// folder whose names differ only in the number after "Disk", "Disc" or
// "Side". The player chooses one file and has the others at hand.
//
// The player's own files are never written. A disk goes into the drive as a
// copy in a folder of the app's, where what the machine saves on it stays.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "appconf.h"
#include "zip.h"

#define DISKS_PATH_LEN 256
#define DISKS_MAX      12
#define DISKS_TYPES    DISKS_ENDINGS " zip"

typedef struct {
    char        name[ZIP_NAME_LEN];      // the image's file name
    char        file[DISKS_PATH_LEN];    // the image, or the zip that it is in
    bool        zipped;
    zip_entry_t entry;
} disk_t;

typedef struct {
    char   title[64];  // the game: the name without the disk's number and the ending
    int    count;
    int    first;      // the one that was chosen
    disk_t disk[DISKS_MAX];
} disk_set_t;

// The set that the file at `path` belongs to. NULL when it worked, else why
// not: a text that stays.
const char* disks_find(disk_set_t* set, const char* path);

// Is there anything to choose in the app's own folder: a disk, a zip, or a
// folder that the app did not make itself (games, work)?
bool disks_any(const char* folder);

// Only this one of the set, with the title as it is: for files that do not
// belong together after all
void disks_only(disk_set_t* set, int index);

// The copy of disk `index` for the drive, in `folder`; made when it is not
// there yet. NULL when it worked, else why not.
const char* disks_copy(const disk_set_t* set, int index, const char* folder, char* path, size_t size);

// Removes the copies of the whole set: the next disks_copy() has the disks as
// the player's files have them.
void disks_forget(const disk_set_t* set, const char* folder);

// Unpacks an Atari ST's .msa image: a block from malloc() with *out_size bytes of
// sectors, or NULL when it is damaged.
uint8_t* disks_unpack_msa(const uint8_t* in, size_t size, size_t* out_size);
