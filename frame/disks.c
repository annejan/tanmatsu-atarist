// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// See disks.h.

#include "disks.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#define MAX_IMAGE (4u << 20)

static const char* base_of(const char* path) {
    const char* slash = strrchr(path, '/');
    return slash != NULL ? slash + 1 : path;
}

static bool has_ending(const char* name, const char* ending) {
    const char* dot = strrchr(name, '.');
    return dot != NULL && strcasecmp(dot + 1, ending) == 0;
}

static bool is_image(const char* name) {
    // (names with a dot in front: a Mac's own files, and the engine's)
    const char* dot = strrchr(name, '.');
    if (name[0] == '.' || dot == NULL || dot[1] == '\0') return false;
    const size_t n = strlen(dot + 1);
    for (const char* e = DISKS_ENDINGS; e != NULL; e = strchr(e, ' ')) {
        if (*e == ' ') e++;
        if (strncasecmp(e, dot + 1, n) == 0 && (e[n] == ' ' || e[n] == '\0')) return true;
    }
    return false;
}

bool disks_any(const char* folder) {
    DIR* dir = opendir(folder);
    if (dir == NULL) return false;
    bool                 any = false;
    const struct dirent* e;
    while (!any && (e = readdir(dir)) != NULL) {
        const char* name = e->d_name;
        if (name[0] == '.') continue;
        any = is_image(name) || has_ending(name, "zip") ||
              (e->d_type == DT_DIR && strcasecmp(name, "games") != 0 && strcasecmp(name, "work") != 0);
    }
    closedir(dir);
    return any;
}

// Finds "Disk 2" in a name: where the word begins, where the number ends, and
// the number (a letter counts from A). False: there is none.
static bool find_number(const char* name, size_t* from, size_t* to, int* number) {
    static const char* const words[] = {"disk", "disc", "side"};
    for (size_t i = 0; name[i] != '\0'; i++) {
        if (i > 0 && isalpha((unsigned char)name[i - 1])) continue;
        for (int w = 0; w < 3; w++) {
            if (strncasecmp(name + i, words[w], 4) != 0) continue;
            size_t k = i + 4;
            while (name[k] == ' ' || name[k] == '_' || name[k] == '-' || name[k] == '#') k++;
            if (isdigit((unsigned char)name[k])) {
                int n = 0;
                for (; isdigit((unsigned char)name[k]) && n < 100; k++) n = 10 * n + (name[k] - '0');
                *number = n;
            } else if (isalpha((unsigned char)name[k]) && !isalnum((unsigned char)name[k + 1]) &&
                       !(k == i + 4 && tolower((unsigned char)name[k]) == 's')) {  // ("Disks" is a word)
                *number = toupper((unsigned char)name[k++]) - 'A' + 1;
            } else {
                continue;
            }
            *from = i;
            *to   = k;
            return true;
        }
    }
    return false;
}

static int number_of(const char* name) {
    size_t from, to;
    int    n;
    return find_number(name, &from, &to, &n) ? n : 0;
}

static bool same_set(const char* a, const char* b) {
    size_t af, at, bf, bt;
    int    n;
    return find_number(a, &af, &at, &n) && find_number(b, &bf, &bt, &n) && af == bf && strncasecmp(a, b, af) == 0 &&
           strcasecmp(a + at, b + bt) == 0;
}

static int in_order(const void* a, const void* b) {
    const disk_t* p = a;
    const disk_t* q = b;
    const int     n = number_of(p->name) - number_of(q->name);
    return n != 0 ? n : strcasecmp(p->name, q->name);
}

// "Game (1991)(Disk 1 of 2).st" is "Game (1991)"
static void make_title(disk_set_t* set, const char* name) {
    char text[ZIP_NAME_LEN];
    snprintf(text, sizeof(text), "%s", name);
    char* dot = strrchr(text, '.');
    if (dot != NULL && dot != text) *dot = '\0';
    size_t from, to;
    int    n;
    if (find_number(text, &from, &to, &n) && from > 0) text[from] = '\0';
    size_t end = strlen(text);
    while (end > 1 && strchr(" _-([,", text[end - 1]) != NULL) text[--end] = '\0';
    snprintf(set->title, sizeof(set->title), "%.63s", text);
}

static const char* find_in_zip(disk_set_t* set, const char* path) {
    zip_entry_t* entries = malloc(DISKS_MAX * sizeof(*entries));
    if (entries == NULL) return "There is no memory for it";
    const int count = zip_list(path, is_image, entries, DISKS_MAX);
    for (int i = 0; i < count; i++) {
        disk_t* d = &set->disk[i];
        snprintf(d->name, sizeof(d->name), "%s", entries[i].name);
        snprintf(d->file, sizeof(d->file), "%s", path);
        d->zipped = true;
        d->entry  = entries[i];
    }
    free(entries);
    if (count < 0) return "This is not a zip file, or it is damaged";
    if (count == 0) return DISKS_NONE_IN_ZIP;
    set->count = count;
    qsort(set->disk, (size_t)count, sizeof(disk_t), in_order);
    return NULL;
}

const char* disks_find(disk_set_t* set, const char* path) {
    memset(set, 0, sizeof(*set));
    const char* name = base_of(path);
    struct stat st;
    if (stat(path, &st) != 0 || strlen(path) >= DISKS_PATH_LEN) return "The file is not there";
    make_title(set, name);
    if (has_ending(name, "zip")) return find_in_zip(set, path);
    if (!is_image(name)) return DISKS_NOT_ONE;

    char folder[DISKS_PATH_LEN];
    snprintf(folder, sizeof(folder), "%.*s", (int)(name - path), path);
    size_t from, to;
    int    n;
    DIR*   dir = find_number(name, &from, &to, &n) ? opendir(folder) : NULL;
    if (dir != NULL) {
        const struct dirent* e;
        while ((e = readdir(dir)) != NULL && set->count < DISKS_MAX) {
            if (!is_image(e->d_name) || !same_set(name, e->d_name) || strlen(e->d_name) >= ZIP_NAME_LEN) continue;
            disk_t* d = &set->disk[set->count];
            if (snprintf(d->file, sizeof(d->file), "%s%s", folder, e->d_name) >= (int)sizeof(d->file)) continue;
            snprintf(d->name, sizeof(d->name), "%.127s", e->d_name);
            set->count++;
        }
        closedir(dir);
        qsort(set->disk, (size_t)set->count, sizeof(disk_t), in_order);
    }
    for (int i = 0; i < set->count; i++) {
        if (strcasecmp(set->disk[i].name, name) == 0) {
            set->first = i;
            return NULL;
        }
    }
    // (alone, or the folder did not show it)
    set->count = 1;
    set->first = 0;
    snprintf(set->disk[0].name, sizeof(set->disk[0].name), "%s", name);
    snprintf(set->disk[0].file, sizeof(set->disk[0].file), "%s", path);
    return NULL;
}

void disks_only(disk_set_t* set, int index) {
    if (index != 0) set->disk[0] = set->disk[index];
    set->count   = 1;
    set->first   = 0;
}

// ---- The copy -----------------------------------------------------------------

uint8_t* disks_unpack_msa(const uint8_t* in, size_t size, size_t* out_size) {
    if (size < 10 || in[0] != 0x0E || in[1] != 0x0F) return NULL;
    const int spt = in[2] << 8 | in[3], sides = (in[4] << 8 | in[5]) + 1;
    const int first = in[6] << 8 | in[7], last = in[8] << 8 | in[9];
    if (spt < 1 || spt > 40 || sides > 2 || first > last || last > 90) return NULL;
    const size_t track = (size_t)spt * 512;
    *out_size          = track * (size_t)sides * (size_t)(last + 1);
    uint8_t* out       = calloc(1, *out_size);
    size_t   at        = 10;
    for (int t = first; out != NULL && t <= last; t++) {
        for (int s = 0; s < sides; s++) {
            uint8_t*     to   = out + (size_t)(t * sides + s) * track;
            const size_t left = size - at;
            const size_t n    = left >= 2 ? (size_t)(in[at] << 8 | in[at + 1]) : 0;
            if (n == 0 || n > track || n > left - 2) goto damaged;
            const uint8_t* p    = in + at + 2;
            at                 += 2 + n;
            if (n == track) {
                memcpy(to, p, n);
                continue;
            }
            // $E5, the byte, and how many of it in two bytes
            size_t o = 0;
            for (size_t i = 0; i < n;) {
                if (p[i] != 0xE5) {
                    if (o >= track) goto damaged;
                    to[o++] = p[i++];
                    continue;
                }
                if (n - i < 4) goto damaged;
                const size_t run = (size_t)(p[i + 2] << 8 | p[i + 3]);
                if (run > track - o) goto damaged;
                memset(to + o, p[i + 1], run);
                o += run;
                i += 4;
            }
            if (o != track) goto damaged;
        }
    }
    return out;
damaged:
    free(out);
    return NULL;
}

static uint8_t* read_file(const char* path, size_t* size) {
    FILE* f = fopen(path, "rb");
    if (f == NULL) return NULL;
    uint8_t* data = NULL;
    long     n    = -1;
    if (fseek(f, 0, SEEK_END) == 0) n = ftell(f);
    if (n > 0 && n <= (long)MAX_IMAGE && fseek(f, 0, SEEK_SET) == 0) {
        data = malloc((size_t)n);
        if (data != NULL && fread(data, 1, (size_t)n, f) != (size_t)n) {
            free(data);
            data = NULL;
        }
    }
    fclose(f);
    *size = n > 0 ? (size_t)n : 0;
    return data;
}

// The copy's name: the image's, short enough, and a number that is another
// for another version of the image
static bool copy_path(const disk_t* d, const char* folder, char* path, size_t size) {
    uint32_t id;
    if (d->zipped) {
        id = d->entry.crc ^ d->entry.size;
    } else {
        struct stat st;
        if (stat(d->file, &st) != 0) return false;
        const uint32_t what[2] = {(uint32_t)st.st_size, (uint32_t)st.st_mtime};
        id                     = zip_crc32(0, (const uint8_t*)d->name, strlen(d->name));
        id                     = zip_crc32(id, (const uint8_t*)what, sizeof(what));
    }
    char   name[41];
    size_t n = 0;
    // (the number in the name stays readable: "Disk 2" is often past the 40th letter)
    size_t from, to;
    int    number;
    char   tail[12] = "";
    if (find_number(d->name, &from, &to, &number)) snprintf(tail, sizeof(tail), "-disk%d", number % 100);
    const size_t room = sizeof(name) - 1 - strlen(tail);
    for (const char* p = d->name; *p != '\0' && *p != '.' && n < room; p++) {
        if (isalnum((unsigned char)*p)) {
            name[n++] = *p;
        } else if (n > 0 && name[n - 1] != '-') {
            name[n++] = '-';
        }
    }
    while (n > 0 && name[n - 1] == '-') n--;
    strcpy(name + n, tail);
    const char* dot = strrchr(d->name, '.');  // (is_image() found it)
    return snprintf(path, size, "%s/%s-%08lx.%s", folder, name, (unsigned long)id,
                    has_ending(d->name, "msa") ? "st" : dot + 1) < (int)size;
}

const char* disks_copy(const disk_set_t* set, int index, const char* folder, char* path, size_t size) {
    const disk_t* d = &set->disk[index];
    struct stat   st;
    if (!copy_path(d, folder, path, size)) return "The disk is not on the card any more";
    if (stat(path, &st) == 0 && st.st_size > 0) return NULL;

    size_t   n    = d->entry.size;
    uint8_t* data = d->zipped ? zip_read(d->file, &d->entry) : read_file(d->file, &n);
    if (data == NULL) return d->zipped ? "This disk in the zip is damaged" : "The disk cannot be read";
#ifdef DISKS_MSA
    if (n > 2 && data[0] == 0x0E && data[1] == 0x0F) {  // by what it is, not by its name
        size_t   sectors = 0;
        uint8_t* raw     = disks_unpack_msa(data, n, &sectors);
        free(data);
        if (raw == NULL) return "This .msa disk is damaged";
        data = raw;
        n    = sectors;
    }
#endif
    char part[DISKS_PATH_LEN + 8];
    snprintf(part, sizeof(part), "%s.new", path);
    FILE* f  = fopen(part, "wb");
    bool  ok = f != NULL && fwrite(data, 1, n, f) == n;
    if (f != NULL) ok = fclose(f) == 0 && ok;
    free(data);
    if (ok) {
        remove(path);  // (an empty file)
        ok = rename(part, path) == 0;
    }
    if (!ok) {
        remove(part);
        return "The card is full, or it cannot be written";
    }
    return NULL;
}

void disks_forget(const disk_set_t* set, const char* folder) {
    for (int i = 0; i < set->count; i++) {
        char path[DISKS_PATH_LEN], side[DISKS_PATH_LEN + 8];
        if (!copy_path(&set->disk[i], folder, path, sizeof(path))) continue;
        remove(path);
        // The engine's file with the sectors that were written on an .stx
        snprintf(side, sizeof(side), "%s/.%s.st", folder, base_of(path));
        remove(side);
    }
}
