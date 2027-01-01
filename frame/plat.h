// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// What the app needs of the badge, next to the four functions of the port
// kit's tpk_menu_port.h (keys, gamepad and mouse, a clock, a short wait).
// badge.c has them for the Tanmatsu, host/host.c for the PC. All other files
// of the app are the same in both.
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "appconf.h"  // PLAT_PIC_W, PLAT_PIC_H

// The card's folder: "/sd"
const char* plat_card(void);

// The folders where the launcher keeps the files that came with the app, NULL
// after the last one
const char* plat_app_folder(int index);

// A picture to draw the machine's screen into, that the panel does not hold now
uint16_t* plat_picture(void);
// Puts w x h pixels from `from` on (anywhere in such a picture) on the panel,
// scaled. aspect: a
// pixel's height over its width. max_scale: 0, or the largest factor.
void      plat_show(const uint16_t* from, int w, int h, float aspect, float max_scale);

// The menu's pictures (tpk_menu_config_t)
uint16_t* plat_page(void);
void      plat_page_show(const uint16_t* page);

// The machine's sound plays, or it is quiet. After plat_sound(false) nothing calls
// the machine any more, until plat_sound(true).
void plat_sound(bool on);
void plat_volume(int percent);
// What the player set in the launcher. Not from a task with its stack in PSRAM
int  plat_launcher_volume(void);
// After each of the machine's frames: waits until the next one is due
void plat_frame(int hz, bool drawn);
// The sound runs short of frames: better not draw this one
bool plat_late(void);

// What the gamepad did since the last look is nobody's (padqueue.h)
void plat_forget_pad(void);

void plat_log(const char* format, ...) __attribute__((format(printf, 1, 2)));

// Back to the launcher
void plat_leave(void) __attribute__((noreturn));
