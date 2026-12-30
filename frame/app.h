// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// What an emulator's app gives to frame/, next to its appconf.h
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "appconf.h"

// The app from its first page to the player's "Leave". The picture, the sound
// and USB are up already (plat.h). It returns when the player leaves.
void app_run(bool card);

typedef struct {
    unsigned    frames, drawn;  // since the start
    const char* machine;        // its name, "none": none runs
    int         w, h, hz;
    const char* arrows;    // what the arrow keys are now
    int         drive[2];  // the disk in it, -1: none
} app_status_t;
void app_status(app_status_t* status);

// For the tests (script.h): the next thing that the app does is to start this file, a
// path on the card. False: it is not there.
bool app_open(const char* file);

// The machine's sound: stereo frames at APP_SOUND_HZ. The sound task calls
// this beside the machine, between plat_sound(true) and plat_sound(false).
// Returns how many there were.
int app_sound_render(int16_t* to, int frames);
// How many wait to be rendered: the machine is that far ahead
int app_sound_pending(void);
