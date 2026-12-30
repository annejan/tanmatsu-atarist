// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The STE's fine scroll ($FF8265) and line offset ($FF820F) line by line: the
// engine's video.c (a copy with patches/esp32ste-video-line-registers.patch) gets
// writes at a line and a cycle, and each line of the picture has to come from the
// address and with the scroll that a real STE has there. The CPU, which would say
// at which cycle it writes, is this file.
#include "video.c"

#include <stdio.h>
#include <stdlib.h>

st_machine_t st;
static int   cycle;
static int   failed, checks;

int st_write_cycle_in_line(uint32_t a, bool need) {
    (void)a, (void)need;
    return cycle;
}
int st_access_cycle_in_line(void) {
    return cycle;
}
int st_bus_cycle_in_line(void) {
    return cycle;
}
void st_line_length(int cycles) {
    (void)cycles;
}
void st_set_monitor(st_monitor_t monitor) {
    (void)monitor;
}

enum { FIRST = 63, BASE = 0x10000, SCROLL = 0xFF8265, OFFSET = 0xFF820F };

typedef struct {
    int      line, cycle;
    uint32_t a;
    uint8_t  v;
} write_t;

static void write_at(int line, int at, uint32_t a, uint8_t v) {
    (void)line;
    cycle = at;
    video_write(a, v);
}

static void frame(const write_t* w, int n) {
    st.frames++;
    video_start_frame();
    for (st.line = 0; st.line < st.lines_per_frame; st.line++) {
        for (int i = 0; i < n; i++) {
            if (w[i].line == st.line) write_at(st.line, w[i].cycle, w[i].a, w[i].v);
        }
        video_hline_end();
    }
}

static void check(bool good, const char* name, int y, const char* what) {
    checks++;
    if (good) return;
    failed++;
    printf("FAIL %s: line %d: %s\n", name, y, what);
}

// The picture's line y, from the ST's memory
static void expect(const char* name, int y, uint32_t addr, int scroll) {
    uint16_t out[416];
    st_render_line_rgb565(y, out);
    bool good = true;
    for (int x = 0; x < 320; x++) {
        const int at = x + scroll;
        int       c  = 0;
        for (int p = 0; p < 4; p++) c |= (*(uint16_t*)(st.ram + addr + at / 16 * 8 + p * 2) >> (15 - at % 16) & 1) << p;
        good &= out[x] == ste_to_rgb565(vid.palette[c]);
    }
    check(good, name, y, "another address or scroll");
}

static void start(int model) {
    st.model   = model;
    st.monitor = ST_MONITOR_COLOR;
    cycle      = 0;
    video_reset();
    video_write(0xFF820A, 2);
    video_write(0xFF8201, BASE >> 16);
    video_write(0xFF8203, BASE >> 8 & 0xFF);
    for (int i = 0; i < 16; i++) video_palette_write16(0xFF8240 + i * 2, (uint16_t)(i * 0x111 & 0x777));
    frame(NULL, 0);
    frame(NULL, 0);
}

// What each line should be: writes in the order of lines, `late` those that are
// for the line after
static void run(const char* name, const write_t* w, int n, bool ste) {
    frame(w, n);
    uint32_t addr = BASE;
    int      scroll = 0, offset = 0, next = 0;
    int      line_scroll = 0, line_offset = 0;
    for (int line = 0; line < FIRST + 200; line++) {
        line_scroll = scroll;
        line_offset = offset;
        for (; next < n && w[next].line == line; next++) {
            int* const now   = w[next].a == SCROLL ? &line_scroll : &line_offset;
            int* const later = w[next].a == SCROLL ? &scroll : &offset;
            *later = w[next].v;
            // In time: until the display starts at 56, until it ends at 376
            if (w[next].cycle + 4 <= (w[next].a == SCROLL ? 56 : 376)) *now = w[next].v;
        }
        if (!ste) line_scroll = line_offset = 0;
        if (line < FIRST) continue;
        expect(name, line - FIRST, addr, line_scroll);
        addr += 160 + (line_scroll ? 8 : 0) + line_offset * 2;
    }
}

int main(void) {
    st.ram_size = 1024 * 1024;
    st.ram      = malloc(st.ram_size);
    srand(1);
    for (uint32_t i = 0; i < st.ram_size; i++) st.ram[i] = (uint8_t)(rand() >> 7);

    static write_t w[800];
    for (int ste = 1; ste >= 0; ste--) {
        start(ste ? ST_MODEL_STE : ST_MODEL_ST);
        int n = 0;
        run("nothing written", w, 0, ste);

        // As Save The Earth does: each line's end sets the next one's scroll
        for (int y = 0; y < 200; y++) w[n++] = (write_t){FIRST - 1 + y, 492, SCROLL, (uint8_t)(y * 5 % 16)};
        w[n++] = (write_t){FIRST + 201, 100, SCROLL, 0};
        run("a scroll for each line", w, n, ste);

        // On both sides of the limits, with values that change from line to line
        static const int at[] = {4, 48, 52, 56, 60, 200, 368, 372, 376, 380, 500};
        for (unsigned k = 0; k < sizeof(at) / sizeof(at[0]); k++) {
            char name[40];
            n = 0;
            for (int y = 0; y < 200; y++) w[n++] = (write_t){FIRST + y, at[k], SCROLL, (uint8_t)(y * 3 % 16)};
            w[n++] = (write_t){FIRST + 201, 100, SCROLL, 0};
            snprintf(name, sizeof(name), "scroll at cycle %d", at[k]);
            run(name, w, n, ste);
            n = 0;
            for (int y = 0; y < 200; y++) w[n++] = (write_t){FIRST + y, at[k], OFFSET, (uint8_t)(y % 7 * 4)};
            w[n++] = (write_t){FIRST + 201, 100, OFFSET, 0};
            snprintf(name, sizeof(name), "offset at cycle %d", at[k]);
            run(name, w, n, ste);
        }

        // In the vertical blank, for the frame that comes: not a frame late
        n      = 0;
        w[n++] = (write_t){3, 400, OFFSET, 80};
        w[n++] = (write_t){3, 420, SCROLL, 9};
        w[n++] = (write_t){300, 100, OFFSET, 0};
        w[n++] = (write_t){300, 120, SCROLL, 0};
        run("written before the display", w, n, ste);
    }

    // The counter after a line's end stands where the next line begins
    start(ST_MODEL_STE);
    video_start_frame();
    for (st.line = 0; st.line < FIRST; st.line++) video_hline_end();
    write_at(st.line, 40, SCROLL, 3);
    write_at(st.line, 100, OFFSET, 6);
    write_at(st.line, 400, OFFSET, 100);
    cycle = 420;
    check(video_counter() == BASE + 168 + 12, "the counter", 0, "not at the next line's start");
    video_hline_end();
    check(glue.addr == BASE + 168 + 12, "the counter", 1, "not at its start");

    // A line that an offset brought far away: a write to it is a new picture
    start(ST_MODEL_STE);
    int n = 0;
    for (int y = 0; y < 200; y++) w[n++] = (write_t){FIRST + y, 100, OFFSET, 200};
    w[n++] = (write_t){300, 100, OFFSET, 0};
    frame(w, n);
    frame(w, n);
    const uint32_t before = st_screen_signature();
    video_wrote(BASE + 199 * 560 + 20);
    check(st_screen_signature() != before, "a write to a far line", 199, "the picture counts as the same");

    printf("video: %d of %d checks passed\n", checks - failed, checks);
    return failed != 0;
}
