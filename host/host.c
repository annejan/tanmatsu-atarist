// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The app on the PC: the same files as on the badge, with this one in the
// place of main/badge.c and the port kit's tpk_menu_badge.c. There is no
// window: a script says what the player does and when, and which pictures to
// keep. The clock is the script's, so a run is the same every time and
// takes as long as the PC needs.
//
//   atarist-host <folder that is the card> <script> [folder for pictures] [sound.wav]
//
// A line of the script is a time in milliseconds, or +N after the line
// before, and what happens then:
//   key <name> [ms]       a key of the badge pressed and let go (60 ms)
//   down <name>, up <name>
//   power                 the power button
//   pad [buttons]         the gamepad with these buttons held: u d l r a b x y
//                         L R (shoulders) s(elect) S(tart) h(ome); "-": none
//   lstick x y, rstick x y   0 to 255, 128 is the middle
//   padout                the gamepad is pulled out
//   mouse dx dy           the USB mouse moves
//   button l|r down|up    and its buttons
//   shot <name>           the picture on the panel, as <name>.ppm
//   say <text>            a line in the output, with what the app is doing
//   arrows joystick|mouse the run fails when the arrow keys are something else
//   screen <w>            or when the ST's screen has another width
//   end                   the run is over (exit code 0)

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "bsp/input.h"
#include "plat.h"
#include "settings.h"
#include "st.h"
#include "tpk_menu.h"
#include "tpk_menu_port.h"

typedef struct {
    int  at;
    char what[120];
} step_t;

static step_t*  steps;
static int      step_count, step_at;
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

static bsp_input_event_t events[64];
static unsigned          event_in, event_out;
static tpk_menu_usb_t    usb;

static void fail(const char* format, ...) {
    va_list args;
    va_start(args, format);
    printf("FAILED at %d ms: ", (int)clock_ms);
    vprintf(format, args);
    printf("\n");
    va_end(args);
    exit(1);
}

// ---- The script -------------------------------------------------------------------

static void read_script(const char* path) {
    FILE* f = fopen(path, "r");
    if (f == NULL) {
        printf("cannot read %s\n", path);
        exit(2);
    }
    char line[200];
    int  at = 0;
    while (fgets(line, sizeof(line), f) != NULL) {
        char* hash = strchr(line, '#');
        if (hash != NULL) *hash = '\0';
        line[strcspn(line, "\r\n")] = '\0';
        int n = 0, t;
        if (sscanf(line, " +%d %n", &t, &n) == 1) {
            at += t;
        } else if (sscanf(line, " %d %n", &t, &n) == 1) {
            at = t;
        } else {
            continue;
        }
        steps               = realloc(steps, (size_t)(step_count + 1) * sizeof(*steps));
        steps[step_count].at = at;
        snprintf(steps[step_count].what, sizeof(steps[0].what), "%s", line + n);
        step_count++;
    }
    fclose(f);
}

static void event(const bsp_input_event_t* e) {
    events[event_in++ % 64] = *e;
}

static const struct {
    const char*                name;
    uint32_t                   code;
    bsp_input_navigation_key_t nav;
} names[] = {
    {"esc", 0x01, BSP_INPUT_NAVIGATION_KEY_ESC},          {"enter", 0x1C, BSP_INPUT_NAVIGATION_KEY_RETURN},
    {"backspace", 0x0E, BSP_INPUT_NAVIGATION_KEY_BACKSPACE}, {"tab", 0x0F, BSP_INPUT_NAVIGATION_KEY_TAB},
    {"up", 0xE048, BSP_INPUT_NAVIGATION_KEY_UP},          {"down", 0xE050, BSP_INPUT_NAVIGATION_KEY_DOWN},
    {"left", 0xE04B, BSP_INPUT_NAVIGATION_KEY_LEFT},      {"right", 0xE04D, BSP_INPUT_NAVIGATION_KEY_RIGHT},
    {"spacel", 0x39, BSP_INPUT_NAVIGATION_KEY_SPACE_L},   {"spacem", 0x39, BSP_INPUT_NAVIGATION_KEY_SPACE_M},
    {"spacer", 0x39, BSP_INPUT_NAVIGATION_KEY_SPACE_R},   {"fn", 0x55, BSP_INPUT_NAVIGATION_KEY_NONE},
    {"logo", 0xE05B, BSP_INPUT_NAVIGATION_KEY_SUPER},     {"shift", 0x2A, BSP_INPUT_NAVIGATION_KEY_NONE},
    {"f1", 0x3B, BSP_INPUT_NAVIGATION_KEY_F1},            {"f2", 0x3C, BSP_INPUT_NAVIGATION_KEY_F2},
    {"f12", 0x58, BSP_INPUT_NAVIGATION_KEY_F12},          {"volup", 0, BSP_INPUT_NAVIGATION_KEY_VOLUME_UP},
    {"voldown", 0, BSP_INPUT_NAVIGATION_KEY_VOLUME_DOWN},
};

// As the BSP sends a key: a scancode and a navigation event, and the letter
static void key(const char* name, bool down) {
    static const char rows[] = "..1234567890-=..qwertyuiop[]..asdfghjkl;'`.\\zxcvbnm,./";
    uint32_t          code   = 0;
    bsp_input_navigation_key_t nav = BSP_INPUT_NAVIGATION_KEY_NONE;
    if (strlen(name) == 1 && name[0] != '.' && strchr(rows, name[0]) != NULL) {
        code = (uint32_t)(strchr(rows, name[0]) - rows);
    }
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        if (strcmp(name, names[i].name) == 0) code = names[i].code, nav = names[i].nav;
    }
    if (code == 0 && nav == BSP_INPUT_NAVIGATION_KEY_NONE) fail("no key is called %s", name);
    static bool fn;
    if (strcmp(name, "fn") == 0) fn = down;
    if (code != 0) {
        bsp_input_event_t e      = {.type = INPUT_EVENT_TYPE_SCANCODE};
        e.args_scancode.scancode = (bsp_input_scancode_t)(code | (down ? 0 : BSP_INPUT_SCANCODE_RELEASE_MODIFIER));
        event(&e);
    }
    if (nav != BSP_INPUT_NAVIGATION_KEY_NONE) {
        bsp_input_event_t e         = {.type = INPUT_EVENT_TYPE_NAVIGATION};
        e.args_navigation.key       = nav;
        e.args_navigation.state     = down;
        e.args_navigation.modifiers = fn ? BSP_INPUT_MODIFIER_FUNCTION : 0;
        event(&e);
    } else if (down && strlen(name) == 1) {
        bsp_input_event_t e   = {.type = INPUT_EVENT_TYPE_KEYBOARD};
        e.args_keyboard.ascii = name[0];
        event(&e);
    }
}

static void add_step(int at, const char* what) {
    int i = step_at;
    while (i < step_count && steps[i].at <= at) i++;
    steps = realloc(steps, (size_t)(step_count + 1) * sizeof(*steps));
    memmove(steps + i + 1, steps + i, (size_t)(step_count - i) * sizeof(*steps));
    steps[i].at = at;
    snprintf(steps[i].what, sizeof(steps[i].what), "%s", what);
    step_count++;
}

static void pad(const char* buttons) {
    gamepad_report_t* r = &usb.report;
    if (!usb.pad) {
        memset(r, 0, sizeof(*r));
        r->lx = r->ly = r->rx = r->ry = 128;
    }
    usb.pad        = true;
    r->valid       = true;
    r->buttons.val = 0;
    r->dpad_up = r->dpad_down = r->dpad_left = r->dpad_right = false;
    for (const char* b = buttons; *b != '\0'; b++) {
        switch (*b) {
            case 'u': r->dpad_up = true, r->buttons.up = 1; break;
            case 'd': r->dpad_down = true, r->buttons.down = 1; break;
            case 'l': r->dpad_left = true, r->buttons.left = 1; break;
            case 'r': r->dpad_right = true, r->buttons.right = 1; break;
            case 'a': r->buttons.a = 1; break;
            case 'b': r->buttons.b = 1; break;
            case 'x': r->buttons.x = 1; break;
            case 'y': r->buttons.y = 1; break;
            case 'L': r->buttons.l1 = 1; break;
            case 'R': r->buttons.r1 = 1; break;
            case 's': r->buttons.select = 1; break;
            case 'S': r->buttons.start = 1; break;
            case 'h': r->buttons.home = 1; break;
            default: break;
        }
    }
}

static void shot(const char* name) {
    char path[600];
    snprintf(path, sizeof(path), "%s/%s.ppm", shots, name);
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

static void finish(void);

static void tell(const char* text) {
    app_status_t s;
    app_status(&s);
    printf("%7d ms  %s: machine %d, %dx%d %d Hz, arrows %s, drives %d %d, %u frames, %u drawn\n", (int)clock_ms, text,
           s.machine, s.w, s.h, s.hz, settings_arrows_name(s.arrows), s.drive[0], s.drive[1], s.frames, s.drawn);
}

static void run_steps(void) {
    while (step_at < step_count && steps[step_at].at <= clock_ms) {
        const step_t step = steps[step_at++];
        char         a[80] = "", b[80] = "";
        int          x = 0, y = 0;
        const char*  w = step.what;
        if (sscanf(w, "key %79s %d", a, &x) >= 1) {
            char up[100];
            snprintf(up, sizeof(up), "up %s", a);
            key(a, true);
            add_step(step.at + (x > 0 ? x : 60), up);
        } else if (sscanf(w, "down %79s", a) == 1) {
            key(a, true);
        } else if (sscanf(w, "up %79s", a) == 1) {
            key(a, false);
        } else if (strncmp(w, "power", 5) == 0) {
            bsp_input_event_t e  = {.type = INPUT_EVENT_TYPE_ACTION};
            e.args_action.type   = BSP_INPUT_ACTION_TYPE_POWER_BUTTON;
            e.args_action.state  = true;
            event(&e);
            e.args_action.state = false;
            event(&e);
        } else if (strncmp(w, "padout", 6) == 0) {
            memset(&usb.report, 0, sizeof(usb.report));
            usb.pad = false;
        } else if (sscanf(w, "pad %79s", a) == 1) {
            pad(a);
        } else if (sscanf(w, "lstick %d %d", &x, &y) == 2) {
            usb.report.lx = (uint8_t)x, usb.report.ly = (uint8_t)y;
        } else if (sscanf(w, "rstick %d %d", &x, &y) == 2) {
            usb.report.rx = (uint8_t)x, usb.report.ry = (uint8_t)y;
        } else if (sscanf(w, "mouse %d %d", &x, &y) == 2) {
            usb.dx += x, usb.dy += y;
        } else if (sscanf(w, "button %79s %79s", a, b) == 2) {
            const uint8_t bit = a[0] == 'l' ? 1 : 2;
            if (strcmp(b, "down") == 0) {
                usb.buttons |= bit, usb.pressed |= bit;
            } else {
                usb.buttons &= (uint8_t)~bit;
            }
        } else if (sscanf(w, "shot %79s", a) == 1) {
            shot(a);
        } else if (strncmp(w, "say ", 4) == 0) {
            tell(w + 4);
        } else if (sscanf(w, "arrows %79s", a) == 1) {
            app_status_t s;
            app_status(&s);
            if (strcmp(settings_arrows_name(s.arrows), a) != 0) fail("arrow keys: %s, not %s", settings_arrows_name(s.arrows), a);
        } else if (sscanf(w, "screen %d", &x) == 1) {
            app_status_t s;
            app_status(&s);
            if (s.w != x) fail("the screen is %d wide, not %d", s.w, x);
        } else if (strncmp(w, "end", 3) == 0) {
            finish();
            exit(0);
        } else {
            fail("the script says \"%s\"", w);
        }
    }
    if (step_at >= step_count) fail("the script has no \"end\"");
}

// ---- tpk_menu_port.h ----------------------------------------------------------------

bool tpk_menu_port_event(bsp_input_event_t* e) {
    if (event_out == event_in) return false;
    *e = events[event_out++ % 64];
    return true;
}

void tpk_menu_port_usb(tpk_menu_usb_t* out) {
    *out   = usb;
    usb.dx = usb.dy = usb.wheel = 0;
    usb.pressed                 = 0;
}

uint32_t tpk_menu_port_ms(void) {
    return 1000 + (uint32_t)clock_ms;
}

void tpk_menu_port_wait(void) {
    clock_ms += 10;
    run_steps();
}

// ---- plat.h ---------------------------------------------------------------------------

const char* plat_card(void) {
    return card;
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
bool plat_late(void) {
    return false;
}

void plat_frame(int hz, bool drawn) {
    (void)drawn;
    static int16_t sound[2 * 1024];
    int            n;
    while ((n = st_audio_render(sound, 1024)) > 0) {
        for (int i = 0; i < 2 * n; i++) wav_sum += sound[i] < 0 ? -sound[i] : sound[i];
        wav_frames += (uint32_t)n;
        if (wav != NULL) fwrite(sound, 4, (size_t)n, wav);
    }
    clock_ms += 1000.0 / hz;
    run_steps();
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
    put32(ST_AUDIO_HZ, wav);
    put32(4 * ST_AUDIO_HZ, wav);
    fwrite("\x04\0\x10\0data", 1, 8, wav);
    put32(4 * wav_frames, wav);
    fclose(wav);
}

int main(int argc, char** argv) {
    if (argc < 3) {
        printf("atarist-host <card folder> <script> [picture folder] [sound.wav]\n");
        return 2;
    }
    snprintf(card, sizeof(card), "%s", argv[1]);
    read_script(argv[2]);
    if (argc > 3) snprintf(shots, sizeof(shots), "%s", argv[3]);
    if (argc > 4 && (wav = fopen(argv[4], "wb+")) != NULL) {
        for (int i = 0; i < 44; i++) fputc(0, wav);
    }
    app_run(true);
    tell("the player left");
    finish();
    return 0;
}
