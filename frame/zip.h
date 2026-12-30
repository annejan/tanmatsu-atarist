// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Reads files out of a .zip: stored or deflated, no encryption, no Zip64.
// A zip inside a zip is looked into as well (one level): that is how some
// sites pack a game with two disks. The input is not trusted: every length
// is checked against what is there.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ZIP_NAME_LEN 128

typedef struct {
    char     name[ZIP_NAME_LEN];  // without folders
    int      outer;               // the entry in the outer zip, in its order
    int      inner;               // and in the zip that this entry is, or -1
    uint32_t size;                // unpacked
    uint32_t crc;
} zip_entry_t;

// Lists the files in `path` for which `wanted` says yes, at most `max`.
// Returns how many, or -1 when it is not a zip that can be read.
int zip_list(const char* path, bool (*wanted)(const char* name), zip_entry_t* entries, int max);

// Unpacks one of them: a block from malloc() with entry->size bytes, or NULL
// when it is damaged, packed in a way this does not know, or too large.
uint8_t* zip_read(const char* path, const zip_entry_t* entry);

// Raw deflate data. True when it gives exactly `out_size` bytes.
bool zip_inflate(const uint8_t* in, size_t in_size, uint8_t* out, size_t out_size);

uint32_t zip_crc32(uint32_t crc, const uint8_t* data, size_t size);
