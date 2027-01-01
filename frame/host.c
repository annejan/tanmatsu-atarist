// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The app on the PC: the same files as on the badge, with this one in the
// place of badge.c and the port kit's tpk_menu_badge.c. There is no
// window: a script says what the player does and when, and which pictures to
// keep. The clock is the script's, so a run is the same every time and
// takes as long as the PC needs.
//
//   <app>-host <folder that is the card> <script> [folder for pictures] [sound.wav]
//
// The words of the script are in script.h.

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "plat.h"
#include "script.h"
#include "tpk_menu.h"
#include "tpk_menu_port.h"

static double   clock_ms;
static char     card[400];
static char     shots[400];
static FILE*    wav;
static uint32_t wav_frames;
static long     wav_sum;

static uint16_t pictures[3][PLAT_PIC_W * PLAT_PIC_H];
static uint16_t pages[2][TPK_MENU_W * TPK_MENU_H];
static uint16_t panel[TPK_MENU_W * TPK_MENU_H];
static int      next_picture, next_page;

// HOST_SLOW=1: the times when the badge does not look at its input, as measured on
// 2026-12-30: 2.2 s from the script's start to the first look, 1.2 s for a picture that
// is kept. The script then goes on where the app looks at its keys, as in badge.c. A
// script has to do the same with all that.
static bool slow;

static void finish(void);

// ---- The script -------------------------------------------------------------------

void script_shot(const char* name) {
    char path[600];
    snprintf(path, sizeof(path), "%s/%s.ppm", shots, name);
    if (slow) clock_ms += 1200;
    FILE* f = shots[0] != '\0' ? fopen(path, "wb") : NULL;
    if (f == NULL) return;
    fprintf(f, "P6 %d %d 255\n", TPK_MENU_W, TPK_MENU_H);
    for (int i = 0; i < TPK_MENU_W * TPK_MENU_H; i++) {
        const int r = panel[i] >> 11, g = panel[i] >> 5 & 63, b = panel[i] & 31;
        fputc(r << 3 | r >> 2, f);
        fputc(g << 2 | g >> 4, f);
        fputc(b << 3 | b >> 2, f);
    }
    fclose(f);
}

void script_log(const char* line) {
    printf("%s\n", line);
}

void script_mark(const char* name) {
    app_status_t s;
    app_status(&s);
    printf("%7d ms  mark %s: %u frames, %u drawn\n", (int)clock_ms, name, s.frames, s.drawn);
}

void script_end(bool passed) {
    finish();
    exit(passed ? 0 : 1);
}

// The clock goes on, and the script with it
static void later(double ms) {
    clock_ms += ms;
    if (!slow) script_due((uint32_t)clock_ms);
    if (!script_running()) {
        printf("FAILED: the script has no \"end\"\n");
        exit(1);
    }
}

// ---- tpk_menu_port.h ----------------------------------------------------------------

bool tpk_menu_port_event(bsp_input_event_t* e) {
    if (slow) script_due((uint32_t)clock_ms);
    return script_event(e);
}

void tpk_menu_port_usb(tpk_menu_usb_t* out) {
    memset(out, 0, sizeof(*out));
    script_usb(out);
}

uint32_t tpk_menu_port_ms(void) {
    return 1000 + (uint32_t)clock_ms;
}

void tpk_menu_port_wait(void) {
    later(10);
}

// ---- plat.h ---------------------------------------------------------------------------

const char* plat_card(void) {
    return card;
}

const char* plat_app_folder(int index) {
    static char folder[440];
    snprintf(folder, sizeof(folder), "%s/apps/" APP_SLUG, card);
    return index == 0 ? folder : NULL;
}

uint16_t* plat_picture(void) {
    return pictures[next_picture++ % 3];
}

// The scale as tpk_display works it out: steps of a sixteenth, no filter
void plat_show(const uint16_t* from, int w, int h, float aspect, float max_scale) {
    float s = 800.0f / (float)w;
    if ((float)h * s * aspect > 480.0f) s = 480.0f / ((float)h * aspect);
    if (max_scale > 0 && s > max_scale) s = max_scale;
    const float sx = (float)(int)(s * 16.0f + 0.01f) / 16.0f, sy = (float)(int)(s * aspect * 16.0f + 0.01f) / 16.0f;
    const int   pw = (int)((float)w * sx), ph = (int)((float)h * sy);
    const int   x0 = (800 - pw) / 2, y0 = (480 - ph) / 2;
    memset(panel, 0, sizeof(panel));
    for (int y = 0; y < ph; y++) {
        const uint16_t* line = from + (int)((float)y / sy) * PLAT_PIC_W;
        for (int x = 0; x < pw; x++) panel[(y0 + y) * 800 + x0 + x] = line[(int)((float)x / sx)];
    }
}

uint16_t* plat_page(void) {
    return pages[next_page++ % 2];
}

void plat_page_show(const uint16_t* page) {
    memcpy(panel, page, sizeof(panel));
}

void plat_sound(bool on) {
    (void)on;
}
void plat_volume(int percent) {
    (void)percent;
}
int plat_launcher_volume(void) {
    return 100;
}
bool plat_late(void) {
    return false;
}

void plat_forget_pad(void) {
}

void plat_frame(int hz, bool drawn) {
    (void)drawn;
    static int16_t sound[2 * 1024];
    int            n;
    while ((n = app_sound_render(sound, 1024)) > 0) {
        for (int i = 0; i < 2 * n; i++) wav_sum += sound[i] < 0 ? -sound[i] : sound[i];
        wav_frames += (uint32_t)n;
        if (wav != NULL) fwrite(sound, 4, (size_t)n, wav);
    }
    later(1000.0 / hz);
}

void plat_log(const char* format, ...) {
    va_list args;
    va_start(args, format);
    printf("%7d ms  ", (int)clock_ms);
    vprintf(format, args);
    printf("\n");
    va_end(args);
}

static void put32(uint32_t v, FILE* f) {
    for (int i = 0; i < 4; i++) fputc((int)(v >> (8 * i) & 0xFF), f);
}

static void finish(void) {
    printf("%7d ms  sound: %u frames, mean level %ld\n", (int)clock_ms, wav_frames,
           wav_frames > 0 ? wav_sum / (2 * (long)wav_frames) : 0);
    if (wav == NULL) return;
    rewind(wav);
    fwrite("RIFF", 1, 4, wav);
    put32(36 + 4 * wav_frames, wav);
    fwrite("WAVEfmt \x10\0\0\0\x01\0\x02\0", 1, 16, wav);
    put32(APP_SOUND_HZ, wav);
    put32(4 * APP_SOUND_HZ, wav);
    fwrite("\x04\0\x10\0data", 1, 8, wav);
    put32(4 * wav_frames, wav);
    fclose(wav);
}

int main(int argc, char** argv) {
    if (argc < 3) {
        printf(APP_FOLDER "-host <card folder> <script> [picture folder] [sound.wav]\n");
        return 2;
    }
    snprintf(card, sizeof(card), "%s", argv[1]);
    if (!script_load(argv[2])) {
        printf("cannot read %s\n", argv[2]);
        return 2;
    }
    if (argc > 3) snprintf(shots, sizeof(shots), "%s", argv[3]);
    if (argc > 4 && (wav = fopen(argv[4], "wb+")) != NULL) {
        for (int i = 0; i < 44; i++) fputc(0, wav);
    }
    slow = getenv("HOST_SLOW") != NULL;
    if (slow) clock_ms = 2200;
    app_run(true);
    printf("%7d ms  the player left\n", (int)clock_ms);
    finish();
    return 0;
}
