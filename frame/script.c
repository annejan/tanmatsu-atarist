// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// See script.h.

#include "script.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"

typedef struct {
    uint32_t at;
    char     what[110];
} step_t;

static step_t*           steps;
static int               step_count, step_at;
static uint32_t          now, held;
static unsigned          opened;  // the machine's frames at the last "open"
static bsp_input_event_t events[64];
static unsigned          event_in, event_out;
static tpk_menu_usb_t    usb;

static void add_step(uint32_t at, const char* what) {
    int i = step_at;
    while (i < step_count && steps[i].at <= at) i++;
    step_t* more = realloc(steps, (size_t)(step_count + 1) * sizeof(*steps));
    if (more == NULL) return;
    steps = more;
    memmove(steps + i + 1, steps + i, (size_t)(step_count - i) * sizeof(*steps));
    steps[i].at = at;
    snprintf(steps[i].what, sizeof(steps[i].what), "%s", what);
    step_count++;
}

bool script_load(const char* path) {
    FILE* f = fopen(path, "r");
    if (f == NULL) return false;
    char     line[200];
    unsigned at = 0, t;
    while (fgets(line, sizeof(line), f) != NULL) {
        line[strcspn(line, "#\r\n")] = '\0';
        int n = 0;
        if (sscanf(line, " +%u %n", &t, &n) == 1) {
            at += t;
        } else if (sscanf(line, " %u %n", &t, &n) == 1) {
            at = t;
        } else {
            continue;
        }
        add_step(at, line + n);
    }
    fclose(f);
    return step_count > 0;
}

bool script_running(void) {
    return step_count > 0 && step_at < step_count;
}

static void over(bool passed) {
    step_at = step_count;
    memset(&usb, 0, sizeof(usb));
    script_end(passed);
}

static void fail(const char* format, ...) __attribute__((format(printf, 1, 2)));
static void fail(const char* format, ...) {
    char    line[160];
    int     n = snprintf(line, sizeof(line), "%7u ms  FAILED: ", (unsigned)now);
    va_list args;
    va_start(args, format);
    vsnprintf(line + n, sizeof(line) - (size_t)n, format, args);
    va_end(args);
    script_log(line);
    over(false);
}

static void tell(const char* text) {
    app_status_t s;
    app_status(&s);
    char line[200];
    snprintf(line, sizeof(line), "%7u ms  %s: %s, %dx%d %d Hz, arrows %s, drives %d %d, %u frames, %u drawn",
             (unsigned)now, text, s.machine, s.w, s.h, s.hz, s.arrows, s.drive[0], s.drive[1],
             s.frames, s.drawn);
    script_log(line);
}

static void event(const bsp_input_event_t* e) {
    events[event_in++ % 64] = *e;
}

static const struct {
    const char*                name;
    uint32_t                   code;
    bsp_input_navigation_key_t nav;
} names[] = {
    {"esc", 0x01, BSP_INPUT_NAVIGATION_KEY_ESC},
    {"enter", 0x1C, BSP_INPUT_NAVIGATION_KEY_RETURN},
    {"backspace", 0x0E, BSP_INPUT_NAVIGATION_KEY_BACKSPACE},
    {"tab", 0x0F, BSP_INPUT_NAVIGATION_KEY_TAB},
    {"up", 0xE048, BSP_INPUT_NAVIGATION_KEY_UP},
    {"down", 0xE050, BSP_INPUT_NAVIGATION_KEY_DOWN},
    {"left", 0xE04B, BSP_INPUT_NAVIGATION_KEY_LEFT},
    {"right", 0xE04D, BSP_INPUT_NAVIGATION_KEY_RIGHT},
    {"spacel", 0x39, BSP_INPUT_NAVIGATION_KEY_SPACE_L},
    {"spacem", 0x39, BSP_INPUT_NAVIGATION_KEY_SPACE_M},
    {"spacer", 0x39, BSP_INPUT_NAVIGATION_KEY_SPACE_R},
    {"fn", 0x55, BSP_INPUT_NAVIGATION_KEY_NONE},
    {"logo", 0xE05B, BSP_INPUT_NAVIGATION_KEY_SUPER},
    {"shift", 0x2A, BSP_INPUT_NAVIGATION_KEY_NONE},
    {"ctrl", 0x1D, BSP_INPUT_NAVIGATION_KEY_NONE},
    {"f1", 0x3B, BSP_INPUT_NAVIGATION_KEY_F1},
    {"f2", 0x3C, BSP_INPUT_NAVIGATION_KEY_F2},
    {"f3", 0x3D, BSP_INPUT_NAVIGATION_KEY_F3},
    {"f4", 0x3E, BSP_INPUT_NAVIGATION_KEY_F4},
    {"f5", 0x3F, BSP_INPUT_NAVIGATION_KEY_F5},
    {"f6", 0x40, BSP_INPUT_NAVIGATION_KEY_F6},
    {"f12", 0x58, BSP_INPUT_NAVIGATION_KEY_F12},
    {"volup", 0, BSP_INPUT_NAVIGATION_KEY_VOLUME_UP},
    {"voldown", 0, BSP_INPUT_NAVIGATION_KEY_VOLUME_DOWN},
};

// As the BSP sends a key: a scancode and a navigation event, or the letter
static void key(const char* name, bool down) {
    static const char          rows[] = "..1234567890-=..qwertyuiop[]..asdfghjkl;'`.\\zxcvbnm,./";
    static bool                fn;
    uint32_t                   code = 0;
    bsp_input_navigation_key_t nav  = BSP_INPUT_NAVIGATION_KEY_NONE;
    if (strlen(name) == 1 && name[0] != '.' && strchr(rows, name[0]) != NULL) {
        code = (uint32_t)(strchr(rows, name[0]) - rows);
    }
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        if (strcmp(name, names[i].name) == 0) code = names[i].code, nav = names[i].nav;
    }
    if (code == 0 && nav == BSP_INPUT_NAVIGATION_KEY_NONE) {
        fail("no key is called %s", name);
        return;
    }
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

// The keys for a text, eight a second
static void type(uint32_t at, const char* text) {
    static const char with_shift[] = "!@#$%^&*()_+{}:\"~|<>?", without[] = "1234567890-=[];'`\\,./";
    for (; *text != '\0'; text++, at += 120) {
        char        what[24];
        char        ch    = *text;
        const char* sign  = strchr(with_shift, ch);
        const bool  shift = sign != NULL || (ch >= 'A' && ch <= 'Z');
        if (sign != NULL) {
            ch = without[sign - with_shift];
        } else if (shift) {
            ch = (char)(ch - 'A' + 'a');
        }
        snprintf(what, sizeof(what), ch == ' ' ? "key spacem 50" : "key %c 50", ch);
        if (shift) add_step(at, "down shift");
        add_step(at + 20, what);
        if (shift) add_step(at + 80, "up shift");
    }
}

// The script's clock goes with the app's looks at its input. It stands still while a
// picture is kept, and while the app does not look for longer than LOOK ms: at its start,
// for seconds on the badge, or in a folder on the card. Else a button would come and
// go between two looks, and all presses of that time with it.
#define LOOK 50
static bool stands;

static void step(const step_t* s) {
    const char* w     = s->what;
    char        a[60] = "", b[60] = "";
    int         x = 0, y = 0;
    if (sscanf(w, "key %59s %d", a, &x) >= 1) {
        char up[70];
        snprintf(up, sizeof(up), "up %s", a);
        add_step(s->at + (uint32_t)(x > 0 ? x : 60), up);
        key(a, true);
    } else if (sscanf(w, "down %59s", a) == 1) {
        key(a, true);
    } else if (sscanf(w, "up %59s", a) == 1) {
        key(a, false);
    } else if (strncmp(w, "type ", 5) == 0) {
        type(s->at, w + 5);
    } else if (strncmp(w, "power", 5) == 0) {
        bsp_input_event_t e = {.type = INPUT_EVENT_TYPE_ACTION};
        e.args_action.type  = BSP_INPUT_ACTION_TYPE_POWER_BUTTON;
        e.args_action.state = true;
        event(&e);
        e.args_action.state = false;
        event(&e);
    } else if (strncmp(w, "padout", 6) == 0) {
        memset(&usb.report, 0, sizeof(usb.report));
        usb.pad = false;
    } else if (sscanf(w, "pad %59s", a) == 1) {
        pad(a);
    } else if (sscanf(w, "lstick %d %d", &x, &y) == 2) {
        usb.report.lx = (uint8_t)x, usb.report.ly = (uint8_t)y;
    } else if (sscanf(w, "rstick %d %d", &x, &y) == 2) {
        usb.report.rx = (uint8_t)x, usb.report.ry = (uint8_t)y;
    } else if (sscanf(w, "mouse %d %d", &x, &y) == 2) {
        usb.dx += x, usb.dy += y;
    } else if (sscanf(w, "button %59s %59s", a, b) == 2) {
        const uint8_t bit = a[0] == 'l' ? 1 : 2;
        if (strcmp(b, "down") == 0) {
            usb.buttons |= bit, usb.pressed |= bit;
        } else {
            usb.buttons &= (uint8_t)~bit;
        }
    } else if (sscanf(w, "shot %59s", a) == 1) {
        script_shot(a);
        stands = true;
    } else if (strncmp(w, "open ", 5) == 0) {
        app_status_t st;
        app_status(&st);
        opened = st.frames;
        if (!app_open(w + 5)) fail("there is no %s", w + 5);
    } else if (strncmp(w, "mark ", 5) == 0) {
        script_mark(w + 5);
    } else if (strncmp(w, "say ", 4) == 0) {
        tell(w + 4);
    } else if (sscanf(w, "arrows %59s", a) == 1) {
        app_status_t st;
        app_status(&st);
        if (strcmp(st.arrows, a) != 0) {
            fail("the arrow keys are %s, not %s", st.arrows, a);
        }
    } else if (sscanf(w, "screen %d", &x) == 1) {
        app_status_t st;
        app_status(&st);
        if (st.w != x) fail("the screen is %d wide, not %d", st.w, x);
    } else if (strncmp(w, "end", 3) == 0) {
        tell("the end");
        over(true);
    } else {
        fail("what is \"%s\"?", w);
    }
}

// Whether the next step is "frames" and the machine is not that far. The script's
// clock stands still for as long.
static bool holding(uint32_t ms) {
    static uint32_t from;
    unsigned        n;
    app_status_t    s;
    if (sscanf(steps[step_at].what, "frames %u", &n) != 1) return false;
    app_status(&s);
    if (s.frames - opened >= n) {
        step_at++;
        from = 0;
        return false;
    }
    if (from == 0) from = ms;
    if (ms - from > 60000) fail("the machine has run %u frames, not %u", s.frames - opened, n);
    held = ms - steps[step_at].at;
    return true;
}

void script_due(uint32_t ms) {
    static uint32_t last;
    if (!script_running()) return;
    if (stands) {
        held += ms - last;
    } else if (ms - last > LOOK) {
        held += ms - last - LOOK;
    }
    stands = false;
    last   = ms;
    now = ms - held;
    while (script_running() && steps[step_at].at <= now) {
        if (holding(ms)) return;
        if (!script_running() || steps[step_at].at > now) return;
        const step_t s = steps[step_at++];  // (a copy: add_step() moves them)
        step(&s);
        if (step_at == step_count) return;
    }
}

bool script_event(bsp_input_event_t* e) {
    if (event_out == event_in) return false;
    *e = events[event_out++ % 64];
    return true;
}

void script_usb(tpk_menu_usb_t* out) {
    if (usb.pad) {
        out->pad    = true;
        out->report = usb.report;
    }
    out->dx      += usb.dx;
    out->dy      += usb.dy;
    out->wheel   += usb.wheel;
    out->buttons |= usb.buttons;
    out->pressed |= usb.pressed;
    usb.dx = usb.dy = usb.wheel = 0;
    usb.pressed                 = 0;
}
