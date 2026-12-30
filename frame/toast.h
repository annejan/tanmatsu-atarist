// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// A line of text over the top of the machine's picture for two seconds.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void toast_say(const char* text);
// Whether the picture has to be drawn for its sake; the last time without it
bool toast_changes(void);
// Draws it. across, down: how many pixels make one of the font's, which is 8
// high.
void toast_draw(uint16_t* picture, size_t stride, int width, int across, int down);
