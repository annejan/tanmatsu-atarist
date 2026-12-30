// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The ST itself: which machine, which TOS, and starting it. The emulation is
// external/esp32ste (components/atari_st/include/st.h).
#pragma once

#include <stdbool.h>
#include <stdint.h>

// The numbers are in the settings files: new ones go at the end
enum { MACHINE_520, MACHINE_1040, MACHINE_ST_4MB, MACHINE_STE, MACHINE_STE_4MB, MACHINES };

const char* machine_name(int machine);
bool        machine_is_ste(int machine);

// A ROM image that an ST can start with
typedef struct {
    char     path[200];
    char     label[24];  // "1.02 UK", "EmuTOS"
    uint16_t version;    // 0x0102
    bool     emutos;
    uint32_t size;       // 192 or 256 KB
} tos_t;

#define TOS_MAX 12

// Looks into a folder for images (by what is in them, whatever their name),
// and adds them to the list. Returns the new count.
int  machine_find_tos(const char* folder, tos_t* list, int count);
// Whether there is one for an ST and one for an STE
bool machine_can_all(const tos_t* list, int count);
// Whether this machine can start with it
bool machine_takes(int machine, const tos_t* tos);
// The file name of an image: how the settings remember it
const char* machine_tos_name(const tos_t* tos);
// The best of the list for this machine; `wanted`, the file name of one, when
// the machine takes that. -1: none.
int  machine_pick_tos(int machine, const tos_t* list, int count, const char* wanted);

// Switches the machine on. NULL when it runs, else why not. The disks that
// are in its drives stay there. Not while the sound plays (plat_sound()).
const char* machine_start(int machine, bool mono, const tos_t* tos);

// Whether the program that runs now has use for the mouse. False: it reads
// the joystick, as far as the ST's state tells.
bool machine_mouse_wanted(void);

// The joystick, once a frame (st_ikbd_joystick()'s bits). The ST hears of it only
// when it changed, or when its program asked the keyboard processor to begin
// anew.
void machine_joystick(uint8_t state);
