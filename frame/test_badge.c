// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The badge's own picture code (frame/badge.c) on the PC, with a display that
// checks what it is given: every line that the panel would read has to be the
// line that was drawn, and inside the buffer. host.c has its own plat_show() and
// plat_page_show(), so no picture of the PC build can show a fault of badge.c.

#include "badge.c"

#include <stdlib.h>

static struct {
    uint16_t* at;
    size_t    w, h;
} buffers[16];
static int         count, shown, failed;
static const char* what = "the start";

// Each buffer and each place in it has a value of its own
static uint16_t pixel(int buffer, size_t x, size_t y) {
    return (uint16_t)(x * 7 + y * 1031 + (size_t)buffer * 9973 + 1);
}

uint16_t* tpk_display_alloc_buffer(size_t w, size_t h) {
    if (count == 16) abort();
    uint16_t* at = malloc(w * h * 2);
    for (size_t i = 0; i < w * h; i++) at[i] = pixel(count, i % w, i / w);
    buffers[count].at  = at;
    buffers[count].w   = w;
    buffers[count++].h = h;
    return at;
}

esp_err_t tpk_display_init(size_t w, size_t h) {
    (void)w, (void)h;
    return ESP_OK;
}
void tpk_display_set_pixel_aspect(float aspect) {
    (void)aspect;
}
void tpk_display_set_max_scale(float scale) {
    (void)scale;
}

// As in the kit's tpk_display.c: NULL counts as busy while nothing waits or is read
static const uint16_t *pending, *reading;

bool tpk_display_picture_busy(const uint16_t* picture) {
    return picture == pending || picture == reading;
}

// badge.c waits for a free picture. Here nothing happens meanwhile, so that
// would be for ever.
static int waits;
void vTaskDelay(uint32_t ticks) {
    (void)ticks;
    if (++waits < 100) return;
    printf("FAIL %s: no picture ever gets free\n", what);
    exit(1);
}

static void fail(const char* why, size_t got, size_t want) {
    printf("FAIL %s: %s: %zu, not %zu\n", what, why, got, want);
    failed++;
}

esp_err_t tpk_display_present_async_sized(const uint16_t* from, size_t w, size_t h, size_t stride) {
    shown++;
    pending = from;
    if (stride == 0) stride = w;
    for (int b = 0; b < count; b++) {
        const size_t size = buffers[b].w * buffers[b].h;
        if (from < buffers[b].at || from >= buffers[b].at + size) continue;
        const size_t at = (size_t)(from - buffers[b].at), x0 = at % buffers[b].w, y0 = at / buffers[b].w;
        if (stride != buffers[b].w) fail("pixels from line to line", stride, buffers[b].w);
        if (x0 + w > buffers[b].w) fail("the right edge", x0 + w, buffers[b].w);
        if (at + (h - 1) * stride + w > size) {
            fail("pixels read of the buffer", at + (h - 1) * stride + w, size);
            return ESP_OK;
        }
        for (size_t y = 0; y < h; y++) {
            for (size_t x = 0; x < w; x++) {
                if (from[y * stride + x] == pixel(b, x0 + x, y0 + y)) continue;
                fail("the first wrong line", y, h);
                return ESP_OK;
            }
        }
        return ESP_OK;
    }
    fail("a picture outside all buffers", 0, 1);
    return ESP_OK;
}

// The panel is done with all it had
static void idle(void) {
    pending = reading = NULL;
}

static uint16_t* begin(const uint16_t* p, int w, int h) {
    for (int b = 0; b < count; b++) {
        if (p == buffers[b].at && buffers[b].w == (size_t)w && buffers[b].h == (size_t)h) return buffers[b].at;
    }
    fail("not the start of a buffer", 0, 1);
    return NULL;
}

int main(void) {
    if (!badge_screen()) fail("badge_screen()", 0, 1);
    for (int still = 0; still < 2; still++) {
        // still 0: the panel has not taken the picture before; 1: it is idle
        what = "the menu's page";
        if (still) idle();
        plat_page_show(begin(plat_page(), TPK_MENU_W, TPK_MENU_H));
        what = "the machine's whole picture";
        if (still) idle();
        plat_show(begin(plat_picture(), PLAT_PIC_W, PLAT_PIC_H), PLAT_PIC_W, PLAT_PIC_H, 1.0f, 0);
        what = "a part of the machine's picture";
        for (int i = 0; i < 6; i++) {
            if (still) idle();
            // One waits and one is read: the third is the one to draw into
            uint16_t* const pic = begin(plat_picture(), PLAT_PIC_W, PLAT_PIC_H);
            for (int side = 0; side < 2; side++) {
                const uint16_t* held = side ? pending : reading;
                if (held >= pic && held < pic + PLAT_PIC_W * PLAT_PIC_H) fail("drawn into while the panel has it", 1, 0);
            }
            // In turn with a page of the menu, that the panel is still reading
            if (i & 1) plat_page_show(begin(plat_page(), TPK_MENU_W, TPK_MENU_H));
            reading = pending;
            plat_show(pic + 24 * PLAT_PIC_W + 32, PLAT_PIC_W - 64, PLAT_PIC_H - 48, 1.2f, 2);
        }
    }
    what = "the test";
    if (shown != 23) fail("pictures shown", (size_t)shown, 23);
    printf("badge.c: %d pictures shown, %d faults\n", shown, failed);
    return failed != 0;
}
