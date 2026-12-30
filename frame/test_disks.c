// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Tests of frame/zip.c and frame/disks.c with files that test_disks.py made:
//   test_disks list <zip>             name size crc of each disk in it
//   test_disks set <file>             the set that it belongs to
//   test_disks copy <file> <folder>   the copies for the drive
//   test_disks harm <file> <seed>     reads damaged versions of the file; it
//                                     must not crash (built with -fsanitize)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "disks.h"

static bool all_names(const char* name) {
    return name[0] != '\0';
}

int main(int argc, char** argv) {
    if (argc < 3) return 2;
    const char* path = argv[2];
    if (strcmp(argv[1], "list") == 0) {
        zip_entry_t e[64];
        const int   n = zip_list(path, all_names, e, 64);
        printf("%d\n", n);
        for (int i = 0; i < n; i++) {
            uint8_t* data = zip_read(path, &e[i]);
            printf("%s %u %08x %s\n", e[i].name, e[i].size, e[i].crc, data != NULL ? "ok" : "damaged");
            free(data);
        }
        return 0;
    }
    if (strcmp(argv[1], "harm") == 0) {
        srand((unsigned)atoi(argv[3]));
        FILE* f = fopen(path, "rb");
        if (f == NULL) return 2;
        static uint8_t whole[1 << 20], bad[1 << 20];
        const size_t   size = fread(whole, 1, sizeof(whole), f);
        fclose(f);
        char other[300];
        snprintf(other, sizeof(other), "%s.bad.zip", path);
        int read = 0;
        for (int round = 0; round < 3000; round++) {
            memcpy(bad, whole, size);
            const int changes = 1 + rand() % 8;
            for (int i = 0; i < changes; i++) {
                // half of them near the end, where the list is
                const size_t near = size < 300 ? size : 300;
                const size_t at   = rand() & 1 ? size - 1 - (size_t)rand() % near : (size_t)rand() % size;
                bad[at]           = (uint8_t)rand();
            }
            const size_t cut = rand() % 4 == 0 ? (size_t)rand() % size : size;
            size_t       n   = 0;
            free(disks_unpack_msa(bad, cut, &n));
            f = fopen(other, "wb");
            fwrite(bad, 1, cut, f);
            fclose(f);
            zip_entry_t e[16];
            const int   count = zip_list(other, all_names, e, 16);
            for (int i = 0; i < count; i++) {
                uint8_t* data = zip_read(other, &e[i]);
                read         += data != NULL;
                free(data);
            }
        }
        remove(other);
        printf("3000 rounds, %d files still read\n", read);
        return 0;
    }
    static disk_set_t set;
    const char*       why = disks_find(&set, path);
    if (why != NULL) {
        printf("no: %s\n", why);
        return 0;
    }
    printf("%s|%d|%d\n", set.title, set.count, set.first);
    for (int i = 0; i < set.count; i++) {
        char copy[DISKS_PATH_LEN] = "";
        if (strcmp(argv[1], "copy") == 0) why = disks_copy(&set, i, argv[3], copy, sizeof(copy));
        printf("%s|%s|%s\n", set.disk[i].name, copy, why != NULL ? why : "ok");
    }
    return 0;
}
