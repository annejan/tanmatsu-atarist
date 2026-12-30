// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// See machine.h.

#include "machine.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "plat.h"
#include "st.h"

static const struct {
    const char* name;
    st_model_t  model;
    uint32_t    ram;
} machines[MACHINES] = {
    [MACHINE_520]     = {"520 ST", ST_MODEL_ST, 512 * 1024},
    [MACHINE_1040]    = {"1040 ST", ST_MODEL_ST, 1024 * 1024},
    [MACHINE_ST_4MB]  = {"ST, 4 MB", ST_MODEL_ST, 4 * 1024 * 1024},
    [MACHINE_STE]     = {"STE, 1 MB", ST_MODEL_STE, 1024 * 1024},
    [MACHINE_STE_4MB] = {"STE, 4 MB", ST_MODEL_STE, 4 * 1024 * 1024},
};

const char* machine_name(int machine) {
    return machines[machine].name;
}

bool machine_is_ste(int machine) {
    return machines[machine].model == ST_MODEL_STE;
}

// ---- TOS ----------------------------------------------------------------------

// The header of a TOS image: a branch, the version, the reset address, the
// ROM's own address, ..., the date at $18, the country and PAL at $1C, and
// EmuTOS's name at $2C
static bool read_header(const char* path, tos_t* tos) {
    struct stat st;
    if (stat(path, &st) != 0 || (st.st_size != 192 * 1024 && st.st_size != 256 * 1024)) return false;
    uint8_t h[48];
    FILE*   f  = fopen(path, "rb");
    bool    ok = f != NULL && fread(h, 1, sizeof(h), f) == sizeof(h);
    if (f != NULL) fclose(f);
    const uint32_t base = ok ? (uint32_t)h[8] << 24 | (uint32_t)h[9] << 16 | (uint32_t)h[10] << 8 | h[11] : 0;
    if (!ok || h[0] != 0x60 || base != (st.st_size == 192 * 1024 ? 0xFC0000u : 0xE00000u)) return false;
    tos->size    = (uint32_t)st.st_size;
    tos->version = (uint16_t)(h[2] << 8 | h[3]);
    tos->emutos  = memcmp(h + 0x2C, "ETOS", 4) == 0;
    static const char* const countries[] = {"US", "German", "French", "UK", "Spanish", "Italian", "Swedish", "Swiss", "Swiss"};
    const unsigned           country     = (unsigned)(h[0x1C] << 8 | h[0x1D]) >> 1;
    const char* where = country < sizeof(countries) / sizeof(countries[0]) ? countries[country] : "";
    if (tos->emutos) {
        snprintf(tos->label, sizeof(tos->label), "EmuTOS, %u KB", (unsigned)(tos->size / 1024));
    } else {
        snprintf(tos->label, sizeof(tos->label), "%u.%02x %s", h[2], h[3], where);
    }
    return true;
}

int machine_find_tos(const char* folder, tos_t* list, int count) {
    DIR* dir = opendir(folder);
    if (dir == NULL) return count;
    const struct dirent* e;
    while ((e = readdir(dir)) != NULL && count < TOS_MAX) {
        tos_t* t = &list[count];
        if (e->d_name[0] == '.' ||
            snprintf(t->path, sizeof(t->path), "%s/%s", folder, e->d_name) >= (int)sizeof(t->path)) {
            continue;
        }
        if (read_header(t->path, t)) count++;
    }
    closedir(dir);
    return count;
}

bool machine_takes(int machine, const tos_t* tos) {
    if (machine_is_ste(machine)) return tos->size == 256 * 1024 && (tos->emutos || tos->version >= 0x0106);
    // 1.06 and 1.62 are the STE's own
    return tos->emutos || tos->version < 0x0106 || tos->version >= 0x0200;
}

// Higher is better: Atari's own before EmuTOS, and the version most games of
// that machine were made for
static int liking(int machine, const tos_t* tos) {
    if (tos->emutos) return tos->size == 192 * 1024 ? 2 : 1;
    if (machine_is_ste(machine)) return tos->version == 0x0162 ? 9 : tos->version >= 0x0200 ? 8 : 7;
    return tos->version == 0x0104 ? 9 : tos->version == 0x0102 ? 8 : tos->version < 0x0102 ? 7 : 6;
}

const char* machine_tos_name(const tos_t* tos) {
    const char* slash = strrchr(tos->path, '/');
    return slash != NULL ? slash + 1 : tos->path;
}

int machine_pick_tos(int machine, const tos_t* list, int count, const char* wanted) {
    int best = -1;
    for (int i = 0; i < count; i++) {
        if (!machine_takes(machine, &list[i])) continue;
        if (strcmp(machine_tos_name(&list[i]), wanted) == 0) return i;
        if (best < 0 || liking(machine, &list[i]) > liking(machine, &list[best])) best = i;
    }
    return best;
}

bool machine_can_all(const tos_t* list, int count) {
    return machine_pick_tos(MACHINE_1040, list, count, "") >= 0 && machine_pick_tos(MACHINE_STE, list, count, "") >= 0;
}

// ---- Starting -----------------------------------------------------------------

// Joystick 1: port 0 is the mouse's
static struct {
    uint8_t state;
    bool    again;  // a stick that is held has to be reported once more
} joystick;

const char* machine_start(int machine, bool mono, const tos_t* tos) {
    static uint8_t *ram, *image, *rom;
    static void*    tables;
    static uint32_t ram_size;
    const char*     no_memory = "There is not enough memory";
    if (ram_size != machines[machine].ram) {
        free(ram);
        ram_size = machines[machine].ram;
        ram      = malloc(ram_size);
    }
    if (image == NULL) image = malloc(256 * 1024);
    if (rom == NULL) rom = malloc(256 * 1024);
    if (tables == NULL) tables = malloc(ST_OPCODE_TABLES_SIZE);
    if (ram == NULL || image == NULL || rom == NULL || tables == NULL) {
        if (ram == NULL) ram_size = 0;
        return no_memory;
    }
    FILE*      f  = fopen(tos->path, "rb");
    const bool ok = f != NULL && fread(image, 1, tos->size, f) == tos->size;
    if (f != NULL) fclose(f);
    if (!ok) return "The TOS file cannot be read";

    // 50 Hz whatever the image says: most of the ST's games are European
    const st_config_t config = {
        .ram              = ram,
        .ram_size         = ram_size,
        .tos              = image,
        .tos_size         = tos->size,
        .rom              = rom,
        .monitor          = mono ? ST_MONITOR_MONO : ST_MONITOR_COLOR,
        .opcode_tables    = tables,
        .start_resolution = -1,
        .start_hz         = ST_START_50HZ,
        .model            = machines[machine].model,
    };
    st_audio_enable(true);
    joystick.again = true;
    if (!st_init(&config)) return "The ST does not start with this TOS";
    plat_log("%s, %s, TOS %s, %s", machines[machine].name, mono ? "mono" : "colour", tos->label, tos->path);
    return NULL;
}

bool machine_mouse_wanted(void) {
    st_ikbd_status_t ikbd;
    st_get_ikbd_status(&ikbd);
    // The program switched the mouse off, or asks for the joysticks itself
    if (ikbd.mouse_mode == 3 || ikbd.joystick_mode == 1) return false;
    // The keyboard's interrupt ($118) is still TOS's own: a program of the
    // desktop, which has the mouse from there
    const uint32_t handler = (uint32_t)st_peek16(0x118) << 16 | st_peek16(0x11A);
    return (handler & 0xFFFFFF) >= 0xE00000;
}

// ---- The keyboard processor -------------------------------------------------------

// The engine sends a packet for each call, and a program that reads the
// keyboard by itself takes the packet for a key. The real processor is silent
// until the stick moves.
void machine_joystick(uint8_t state) {
    const bool again = joystick.again && state != 0;
    joystick.again   = false;
    if (state == joystick.state && !again) return;
    joystick.state = state;
    st_ikbd_joystick(1, state);
}

// The linker puts this before the engine's acia_write() (--wrap,
// CMakeLists.txt), for two rules of the real processor that the engine lacks:
// - After "pause output" ($13) any command starts the output again, not only
//   "resume" ($11). The first byte after the pause is always a new command.
// - "Report joystick events" ($14) and a reset ($80 $01) forget the stick's
//   state, so one that is held is reported again. (A $14 can also be a number in
//   some other command. Then the stick's true state is sent once too often.)
void __real_acia_write(uint32_t address, uint8_t value);
void __wrap_acia_write(uint32_t address, uint8_t value);
void __wrap_acia_write(uint32_t address, uint8_t value) {
    static uint8_t before;
    if ((address & 7) == 2) {  // the keyboard's data register
        st_ikbd_status_t ikbd;
        st_get_ikbd_status(&ikbd);
        if (ikbd.paused) __real_acia_write(address, 0x11);
        if (value == 0x14 || (before == 0x80 && value == 0x01)) joystick.again = true;
        before = value;
    }
    __real_acia_write(address, value);
}

// The engine asks this for the free space of a folder as a hard disk: there
// is none here
bool st_host_disk_free(const char* path, uint64_t* total, uint64_t* free_bytes) {
    (void)path;
    (void)total;
    (void)free_bytes;
    return false;
}

// Musashi has the 68040's floating point unit, which works with SoftFloat, a
// library with a licence of its own. An ST has a 68000: the core never calls
// these two, but it names them, and SoftFloat would be in the app for them.
// The linker takes these in their place (--wrap, CMakeLists.txt).
void __wrap_m68040_fpu_op0(void);
void __wrap_m68040_fpu_op1(void);
void __wrap_m68040_fpu_op0(void) {
}
void __wrap_m68040_fpu_op1(void) {
}
