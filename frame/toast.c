// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "toast.h"

#include <stdio.h>
#include <string.h>

#include "font8x8.h"
#include "tpk_menu_port.h"

static char     text[48];
static uint32_t until;  // tpk_menu_port_ms()

void toast_say(const char* what) {
    snprintf(text, sizeof(text), "%s", what);
    until = tpk_menu_port_ms() + 2000;
}

bool toast_changes(void) {
    if (text[0] == '\0') return false;
    if ((int32_t)(tpk_menu_port_ms() - until) >= 0) text[0] = '\0';
    return true;
}

void toast_draw(uint16_t* picture, size_t stride, int width, int across, int down) {
    const int n = (int)strlen(text), box_w = (n + 2) * 8 * across, x0 = (width - box_w) / 2;
    if (n == 0 || x0 < 0) return;
    for (int y = 0; y < 12 * down; y++) {
        uint16_t* line = picture + (size_t)(4 * down + y) * stride + x0;
        const int row  = y / down - 2;
        for (int x = 0; x < box_w; x++) {
            const int at = x / across - 8;
            bool      on = false;
            if (at >= 0 && at < n * 8 && row >= 0 && row < 8) {
                const unsigned char ch = (unsigned char)text[at / 8];
                on                     = ch >= 0x20 && ch < 0x7F && (font8x8[ch - 0x20][row] >> (at % 8) & 1);
            }
            line[x] = on ? 0xFFFF : 0x0A73;
        }
    }
}
