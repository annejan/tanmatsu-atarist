// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "drives.h"

#include <stdio.h>
#include <string.h>

#include "plat.h"
#include "toast.h"

static const char* put(drives_t* d, int drive, int index) {
    if (index < 0) {
        d->load(drive, NULL);
        d->in[drive] = -1;
        return NULL;
    }
    char        copy[DISKS_PATH_LEN];
    const char* why = disks_copy(&d->set, index, d->folder, copy, sizeof(copy));
    if (why == NULL) why = d->load(drive, copy);
    if (why != NULL) {
        plat_log("Disk %d (%s): %s", index + 1, d->set.disk[index].name, why);
        return why;
    }
    d->in[drive] = index;
    return NULL;
}

const char* drives_insert(drives_t* d, int drive, int index) {
    const int other = 1 - drive, was = d->in[drive];
    if (index >= 0 && d->in[other] == index) {
        // One disk is never in two drives
        put(d, other, -1);
        const char* why = put(d, drive, index);
        put(d, other, was);
        return why;
    }
    return put(d, drive, index);
}

const char* drives_insert_file(drives_t* d, const char* file) {
    static disk_set_t next;
    const char*       why = disks_find(&next, file);
    if (why != NULL) return why;
    if (strcmp(next.title, d->set.title) == 0 && next.count == d->set.count) return drives_insert(d, 0, next.first);
    put(d, 1, -1);
    d->set = next;
    why    = put(d, 0, d->set.first);
    if (why == NULL) {
        char text[40];
        snprintf(text, sizeof(text), "The disk is in %s", d->name[0]);
        toast_say(text);
    }
    return why;
}

void drives_next(drives_t* d) {
    if (d->set.count < 2) {
        toast_say("There is only one disk");
        return;
    }
    const char* why = drives_insert(d, 0, d->in[0] < 0 ? 0 : (d->in[0] + 1) % d->set.count);
    char        text[48];
    snprintf(text, sizeof(text), "Disk %d of %d in %s", d->in[0] + 1, d->set.count, d->name[0]);
    toast_say(why != NULL ? why : text);
}

void drives_empty(drives_t* d) {
    put(d, 0, -1);
    put(d, 1, -1);
}

const char* drives_start(drives_t* d, bool second) {
    drives_empty(d);
    if (d->set.count == 0) return NULL;
    const char* why = put(d, 0, d->set.first);
    if (why == NULL && second && d->set.count > 1) put(d, 1, (d->set.first + 1) % d->set.count);
    return why;
}
