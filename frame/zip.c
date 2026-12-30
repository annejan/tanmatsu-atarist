// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// See zip.h. The formats: PKWARE's APPNOTE.TXT and RFC 1951.

#include "zip.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define MAX_UNPACKED (4u << 20)  // a disk image is 3 MB at most
#define MAX_PACKED   (8u << 20)  // a zip in the zip
#define MAX_FILES    2000        // entries looked at in one zip

// ---- Inflate ------------------------------------------------------------------

typedef struct {
    const uint8_t* in;
    size_t         in_size, in_at;
    uint8_t*       out;
    size_t         out_size, out_at;
    uint32_t       bits;
    int            bit_count;
    bool           bad;
} inflate_t;

static uint32_t take(inflate_t* s, int n) {
    while (s->bit_count < n) {
        if (s->in_at >= s->in_size) {
            s->bad = true;
            return 0;
        }
        s->bits      |= (uint32_t)s->in[s->in_at++] << s->bit_count;
        s->bit_count += 8;
    }
    const uint32_t v  = s->bits & ((1u << n) - 1);
    s->bits         >>= n;
    s->bit_count     -= n;
    return v;
}

#define MAX_BITS 15
typedef struct {
    uint16_t count[MAX_BITS + 1];  // codes of each length
    uint16_t symbol[288];          // symbols in the order of their codes
} codes_t;

// False: more codes than the lengths have room for
static bool make_codes(codes_t* c, const uint8_t* lengths, int n) {
    memset(c->count, 0, sizeof(c->count));
    for (int i = 0; i < n; i++) c->count[lengths[i]]++;
    c->count[0] = 0;
    int left    = 1;
    for (int len = 1; len <= MAX_BITS; len++) {
        left = 2 * left - c->count[len];
        if (left < 0) return false;
    }
    uint16_t at[MAX_BITS + 2] = {0};
    for (int len = 1; len <= MAX_BITS; len++) at[len + 1] = at[len] + c->count[len];
    for (int i = 0; i < n; i++) {
        if (lengths[i] != 0) c->symbol[at[lengths[i]]++] = (uint16_t)i;
    }
    return true;
}

static int decode(inflate_t* s, const codes_t* c) {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len <= MAX_BITS; len++) {
        code            |= (int)take(s, 1);
        const int count  = c->count[len];
        if (s->bad) return -1;
        if (code - count < first) return c->symbol[index + (code - first)];
        index += count;
        first  = (first + count) << 1;
        code <<= 1;
    }
    s->bad = true;
    return -1;
}

static void copy_block(inflate_t* s, const codes_t* literals, const codes_t* distances) {
    static const uint16_t length_base[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                             31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    static const uint8_t  length_more[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                             2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static const uint16_t far_base[30]    = {1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
                                             193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    static const uint8_t  far_more[30]    = {0, 0, 0, 0, 1, 1, 2, 2,  3,  3,  4,  4,  5,  5,  6,
                                             6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
    while (!s->bad) {
        int symbol = decode(s, literals);
        if (symbol < 0 || symbol == 256) return;
        if (symbol < 256) {
            if (s->out_at >= s->out_size) break;
            s->out[s->out_at++] = (uint8_t)symbol;
            continue;
        }
        symbol -= 257;
        if (symbol >= 29) break;
        const size_t length = length_base[symbol] + take(s, length_more[symbol]);
        symbol              = decode(s, distances);
        if (symbol < 0 || symbol >= 30) break;
        const size_t far = far_base[symbol] + take(s, far_more[symbol]);
        if (s->bad || far > s->out_at || length > s->out_size - s->out_at) break;
        for (size_t i = 0; i < length; i++, s->out_at++) s->out[s->out_at] = s->out[s->out_at - far];
    }
    s->bad = true;
}

static void stored_block(inflate_t* s) {
    s->bits      = 0;  // the rest of the byte is not used
    s->bit_count = 0;
    if (s->in_size - s->in_at < 4) {
        s->bad = true;
        return;
    }
    const uint8_t* p = s->in + s->in_at;
    const size_t   n = p[0] | p[1] << 8;
    s->in_at        += 4;
    if (n != (size_t)((p[2] | p[3] << 8) ^ 0xFFFF) || n > s->in_size - s->in_at || n > s->out_size - s->out_at) {
        s->bad = true;
        return;
    }
    memcpy(s->out + s->out_at, s->in + s->in_at, n);
    s->in_at  += n;
    s->out_at += n;
}

static void dynamic_codes(inflate_t* s, codes_t* literals, codes_t* distances) {
    static const uint8_t order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    uint8_t              lengths[320] = {0};
    const int            nl = (int)take(s, 5) + 257, nd = (int)take(s, 5) + 1, nc = (int)take(s, 4) + 4;
    if (s->bad || nl > 286 || nd > 30) {
        s->bad = true;
        return;
    }
    for (int i = 0; i < nc; i++) lengths[order[i]] = (uint8_t)take(s, 3);
    if (s->bad || !make_codes(literals, lengths, 19)) {
        s->bad = true;
        return;
    }
    memset(lengths, 0, sizeof(lengths));
    for (int i = 0; i < nl + nd;) {
        const int symbol = decode(s, literals);
        if (symbol < 0) return;
        if (symbol < 16) {
            lengths[i++] = (uint8_t)symbol;
            continue;
        }
        uint8_t value = 0;
        int     n;
        if (symbol == 16) {
            if (i == 0) {
                s->bad = true;
                return;
            }
            value = lengths[i - 1];
            n     = 3 + (int)take(s, 2);
        } else {
            n = symbol == 17 ? 3 + (int)take(s, 3) : 11 + (int)take(s, 7);
        }
        if (s->bad || i + n > nl + nd) {
            s->bad = true;
            return;
        }
        while (n-- > 0) lengths[i++] = value;
    }
    s->bad = !make_codes(literals, lengths, nl) || !make_codes(distances, lengths + nl, nd);
}

bool zip_inflate(const uint8_t* in, size_t in_size, uint8_t* out, size_t out_size) {
    inflate_t s = {.in = in, .in_size = in_size, .out = out, .out_size = out_size};
    codes_t   literals, distances;
    for (bool last = false; !last && !s.bad;) {
        last           = take(&s, 1) != 0;
        const int type = (int)take(&s, 2);
        if (s.bad) break;
        if (type == 0) {
            stored_block(&s);
        } else if (type == 1) {
            uint8_t lengths[288];
            memset(lengths, 8, 144);
            memset(lengths + 144, 9, 112);
            memset(lengths + 256, 7, 24);
            memset(lengths + 280, 8, 8);
            make_codes(&literals, lengths, 288);
            memset(lengths, 5, 30);
            make_codes(&distances, lengths, 30);
            copy_block(&s, &literals, &distances);
        } else if (type == 2) {
            dynamic_codes(&s, &literals, &distances);
            if (!s.bad) copy_block(&s, &literals, &distances);
        } else {
            s.bad = true;
        }
    }
    return !s.bad && s.out_at == out_size;
}

uint32_t zip_crc32(uint32_t crc, const uint8_t* data, size_t size) {
    static uint32_t table[256];
    if (table[1] == 0) {
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
    }
    crc = ~crc;
    while (size-- > 0) crc = table[(crc ^ *data++) & 0xFF] ^ (crc >> 8);
    return ~crc;
}

// ---- The zip ------------------------------------------------------------------

// A zip in a file, or in memory (then `data` is set)
typedef struct {
    FILE*          file;
    const uint8_t* data;
    uint32_t       size;
} source_t;

typedef struct {
    char     name[ZIP_NAME_LEN];
    bool     folder, encrypted;
    uint16_t method;
    uint32_t crc, packed, size, header;
} item_t;

static bool get(const source_t* z, uint32_t at, void* to, uint32_t n) {
    if (at > z->size || n > z->size - at) return false;
    if (z->data != NULL) {
        memcpy(to, z->data + at, n);
        return true;
    }
    return fseek(z->file, (long)at, SEEK_SET) == 0 && fread(to, 1, n, z->file) == n;
}

static uint32_t le16(const uint8_t* p) {
    return p[0] | (uint32_t)p[1] << 8;
}
static uint32_t le32(const uint8_t* p) {
    return le16(p) | le16(p + 2) << 16;
}

static bool open_file(source_t* z, const char* path) {
    memset(z, 0, sizeof(*z));
    z->file = fopen(path, "rb");
    if (z->file == NULL) return false;
    long size = -1;
    if (fseek(z->file, 0, SEEK_END) == 0) size = ftell(z->file);
    if (size < 22) {
        fclose(z->file);
        return false;
    }
    z->size = (uint32_t)size;
    return true;
}

// Where the list of files is, from the record at the end. Returns how many
// files, or -1.
static int find_list(const source_t* z, uint32_t* at) {
    uint8_t        end[22];
    const uint32_t longest = z->size < 22 + 0xFFFF ? z->size : 22 + 0xFFFF;
    // Most zips have no comment: the record is the last 22 bytes. Else it is
    // looked for from the end, with the tail read once.
    if (get(z, z->size - 22, end, 22) && le32(end) == 0x06054B50) {
        *at = le32(end + 16);
        return (int)le16(end + 10);
    }
    uint8_t* tail  = malloc(longest);
    int      files = -1;
    if (tail != NULL && get(z, z->size - longest, tail, longest)) {
        for (uint32_t i = longest - 22; i-- > 0;) {
            if (le32(tail + i) == 0x06054B50) {
                *at   = le32(tail + i + 16);
                files = (int)le16(tail + i + 10);
                break;
            }
        }
    }
    free(tail);
    return files;
}

// The file whose line in the list begins at *at, which then goes to the next
static bool next_item(const source_t* z, uint32_t* at, item_t* item) {
    uint8_t h[46];
    if (!get(z, *at, h, sizeof(h)) || le32(h) != 0x02014B50) return false;
    const uint32_t name_len = le16(h + 28);
    char           name[512];
    const uint32_t keep = name_len < sizeof(name) - 1 ? name_len : sizeof(name) - 1;
    // (of a name that is too long its end counts: it has the ending)
    if (!get(z, *at + 46 + (name_len - keep), name, keep)) return false;
    name[keep]       = '\0';
    const char* base = name;
    for (const char* p = name; *p != '\0'; p++) {
        if (*p == '/' || *p == '\\') base = p + 1;
    }
    const size_t len = strlen(base);
    if (len >= sizeof(item->name)) base += len - sizeof(item->name) + 1;
    memcpy(item->name, base, strlen(base) + 1);
    item->folder     = len == 0;
    item->encrypted  = (le16(h + 8) & 1) != 0;
    item->method     = (uint16_t)le16(h + 10);
    item->crc        = le32(h + 16);
    item->packed     = le32(h + 20);
    item->size       = le32(h + 24);
    item->header     = le32(h + 42);
    *at             += 46 + name_len + le16(h + 30) + le16(h + 32);
    return true;
}

static uint8_t* unpack(const source_t* z, const item_t* item) {
    uint8_t h[30];
    if (item->encrypted || (item->method != 0 && item->method != 8) || item->size == 0 || item->size > MAX_PACKED ||
        item->packed == 0 || item->packed > MAX_PACKED || !get(z, item->header, h, sizeof(h)) ||
        le32(h) != 0x04034B50) {
        return NULL;
    }
    const uint32_t from   = item->header + 30 + le16(h + 26) + le16(h + 28);
    uint8_t*       packed = malloc(item->packed);
    if (packed == NULL || !get(z, from, packed, item->packed)) {
        free(packed);
        return NULL;
    }
    uint8_t* out = packed;
    bool     ok  = item->method != 0 || item->packed == item->size;
    if (item->method == 8) {
        out = malloc(item->size);
        ok  = out != NULL && zip_inflate(packed, item->packed, out, item->size);
        free(packed);
    }
    if (!ok || zip_crc32(0, out, item->size) != item->crc) {
        free(out);
        return NULL;
    }
    return out;
}

static bool is_zip(const char* name) {
    const size_t n = strlen(name);
    return n > 4 && strcasecmp(name + n - 4, ".zip") == 0;
}

static int list(const source_t* z, bool (*wanted)(const char*), zip_entry_t* entries, int max, int outer) {
    uint32_t  at    = 0;
    const int files = find_list(z, &at);
    if (files < 0) return -1;
    int count = 0;
    for (int i = 0; i < files && i < MAX_FILES && count < max; i++) {
        item_t item;
        if (!next_item(z, &at, &item)) break;
        if (item.folder) continue;
        if (outer < 0 && is_zip(item.name)) {
            uint8_t* data = unpack(z, &item);
            if (data != NULL) {
                const source_t in  = {.data = data, .size = item.size};
                const int      got = item.size >= 22 ? list(&in, wanted, entries + count, max - count, i) : -1;
                if (got > 0) count += got;
                free(data);
            }
            continue;
        }
        if (!wanted(item.name) || item.size == 0 || item.size > MAX_UNPACKED) continue;
        zip_entry_t* e = &entries[count++];
        snprintf(e->name, sizeof(e->name), "%s", item.name);
        e->outer = outer < 0 ? i : outer;
        e->inner = outer < 0 ? -1 : i;
        e->size  = item.size;
        e->crc   = item.crc;
    }
    return count;
}

int zip_list(const char* path, bool (*wanted)(const char* name), zip_entry_t* entries, int max) {
    source_t z;
    if (!open_file(&z, path)) return -1;
    const int count = list(&z, wanted, entries, max, -1);
    fclose(z.file);
    return count;
}

static bool item_at(const source_t* z, int index, item_t* item) {
    uint32_t at = 0;
    if (index >= find_list(z, &at)) return false;
    for (int i = 0; i <= index; i++) {
        if (!next_item(z, &at, item)) return false;
    }
    return true;
}

uint8_t* zip_read(const char* path, const zip_entry_t* entry) {
    source_t z;
    if (!open_file(&z, path)) return NULL;
    item_t   item;
    uint8_t* out = item_at(&z, entry->outer, &item) ? unpack(&z, &item) : NULL;
    fclose(z.file);
    if (out != NULL && entry->inner >= 0) {
        const source_t in    = {.data = out, .size = item.size};
        uint8_t*       outer = out;
        out                  = item.size >= 22 && item_at(&in, entry->inner, &item) ? unpack(&in, &item) : NULL;
        free(outer);
    }
    if (out != NULL && (item.size != entry->size || item.crc != entry->crc)) {
        free(out);
        out = NULL;
    }
    return out;
}
