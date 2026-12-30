// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The app: finds a TOS, lets the player choose a disk, and runs the ST a
// frame at a time. It is the same on the badge and on the PC (plat.h).

#include "app.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "control.h"
#include "disks.h"
#include "font8x8.h"
#include "machine.h"
#include "plat.h"
#include "settings.h"
#include "st.h"
#include "stmenu.h"
#include "tpk_menu.h"
#include "tpk_menu_port.h"

_Static_assert(APP_SOUND_HZ == ST_AUDIO_HZ, "appconf.h");

static settings_t      all;
static game_settings_t own;
static bool            all_dirty, own_dirty;
static char            all_path[180], own_path[180], work_folder[180];
static disk_set_t      set;
static tos_t           tos[TOS_MAX];
static int             tos_count;
static char            path[SETTINGS_PATH_LEN];
static app_status_t    status = {.machine = "none", .arrows = "joystick", .drive = {-1, -1}};
static stmenu_host_t   menu;

static struct {
    char     text[48];
    uint32_t until;  // tpk_menu_port_ms()
} toast;

static void say(const char* text) {
    snprintf(toast.text, sizeof(toast.text), "%s", text);
    toast.until = tpk_menu_port_ms() + 2000;
}

// ---- Settings -------------------------------------------------------------------

static void save_settings(void) {
    if (all_dirty) all_dirty = !settings_save(&all, all_path);
    if (own_dirty) own_dirty = !game_settings_save(&own, own_path);
}

static void load_own(void) {
    save_settings();
    const uint32_t id = zip_crc32(0, (const uint8_t*)set.title, strlen(set.title));
    snprintf(own_path, sizeof(own_path), "%s/" APP_FOLDER "/games/%08lx.txt", plat_card(), (unsigned long)id);
    game_settings_load(&own, own_path);
}

static void changed(bool own_one) {
    if (own_one) {
        own_dirty = true;
    } else {
        all_dirty = true;
        plat_volume(all.volume);
    }
}

// ---- Disks ----------------------------------------------------------------------

static const char* put(int drive, int index) {
    if (index < 0) {
        st_floppy_eject(drive);
        menu.drive[drive] = -1;
        return NULL;
    }
    char        copy[DISKS_PATH_LEN];
    const char* why = disks_copy(&set, index, work_folder, copy, sizeof(copy));
    if (why == NULL && !st_floppy_insert(drive, copy)) why = "The ST cannot read this disk";
    if (why != NULL) {
        plat_log("Disk %d (%s): %s", index + 1, set.disk[index].name, why);
        return why;
    }
    menu.drive[drive] = index;
    return NULL;
}

static const char* insert(int drive, int index) {
    const int other = 1 - drive, was = menu.drive[drive];
    if (index >= 0 && menu.drive[other] == index) {
        // One disk is never in two drives: they change places
        st_floppy_eject(other);
        menu.drive[other] = -1;
        const char* why   = put(drive, index);
        put(other, was);
        return why;
    }
    return put(drive, index);
}

static const char* insert_file(const char* file) {
    static disk_set_t next;
    const char*       why = disks_find(&next, file);
    if (why != NULL) return why;
    if (strcmp(next.title, set.title) == 0 && next.count == set.count) return insert(0, next.first);
    put(1, -1);
    set = next;
    why = put(0, set.first);
    if (why == NULL) say("The disk is in drive A");
    return why;
}

static void next_disk(void) {
    if (set.count < 2) {
        say("There is only one disk");
        return;
    }
    const char* why = insert(0, menu.drive[0] < 0 ? 0 : (menu.drive[0] + 1) % set.count);
    if (why != NULL) {
        say(why);
        return;
    }
    char text[40];
    snprintf(text, sizeof(text), "Disk %d of %d in drive A", menu.drive[0] + 1, set.count);
    say(text);
}

// ---- The picture ------------------------------------------------------------------

// A line of text over the top of the ST's picture. A character is 8 lines
// high there; its pixels are as wide as they must be to look square.
static void draw_toast(uint16_t* pic, int w, int h) {
    const int across = w >= 640 ? 2 : 1, down = h >= 400 ? 2 : 1;
    const int n = (int)strlen(toast.text), box_w = (n + 2) * 8 * across, x0 = (w - box_w) / 2;
    if (x0 < 0) return;
    for (int y = 0; y < 12 * down; y++) {
        uint16_t* line = pic + (4 * down + y) * PLAT_PIC_W + x0;
        const int row  = y / down - 2;
        for (int x = 0; x < box_w; x++) {
            const int at = x / across - 8;
            bool      on = false;
            if (at >= 0 && at < n * 8 && row >= 0 && row < 8) {
                const unsigned char ch = (unsigned char)toast.text[at / 8];
                on                     = ch >= 0x20 && ch < 0x7F && (font8x8[ch - 0x20][row] >> (at % 8) & 1);
            }
            line[x] = on ? 0xFFFF : 0x0A73;
        }
    }
}

static void show(const st_screen_mode_t* mode) {
    uint16_t* pic = plat_picture();
    st_render_rgb565(pic, PLAT_PIC_W);
    if (toast.text[0] != '\0') draw_toast(pic, mode->width, mode->height);
    // Medium resolution with its borders is wider than the panel: its outer
    // columns are border and nothing else
    int w = mode->width;
    if (w > 800) {
        pic += (w - 800) / 2;
        w    = 800;
    }
    const int   h      = mode->height;
    const bool  borders = h == 276;
    const float square = w > 416 && h < 400 ? 2.0f : 1.0f;  // medium resolution: pixels twice as high as wide
    float       aspect = (480.0f / (float)h) / (800.0f / (float)w);  // the whole panel
    float       most   = 0;
    if (all.picture == PICTURE_MONITOR) {
        aspect = h == 400 ? 1.0f : 1.2f * square;
    } else if (all.picture == PICTURE_WHOLE && !borders) {
        aspect = square;
        most   = w == 320 ? 2.0f : 1.0f;
    }
    plat_show(pic, w, h, aspect, most);
}

// ---- The ST runs --------------------------------------------------------------------

static void st_key(uint8_t code, bool down) {
    st_ikbd_key(code, down);
}

static const char* start_machine(void) {
    if (machine_pick_tos(own.machine, tos, tos_count, "") < 0) {
        // (a settings file from a card with another TOS on it)
        for (own.machine = 0; machine_pick_tos(own.machine, tos, tos_count, "") < 0;) {
            if (++own.machine == MACHINES) {
                own.machine = MACHINE_1040;
                return "There is no TOS for it";
            }
        }
    }
    const char* why = machine_start(own.machine, own.mono, &tos[machine_pick_tos(own.machine, tos, tos_count, all.tos)]);
    status.machine  = why == NULL ? machine_name(own.machine) : "none";
    return why;
}

static int arrows_now(void) {
    if (own.arrows != ARROWS_AUTO) return own.arrows;
    return machine_mouse_wanted() ? ARROWS_MOUSE : ARROWS_JOYSTICK;
}

static void other_arrows(void) {
    own.arrows = arrows_now() == ARROWS_MOUSE ? ARROWS_JOYSTICK : ARROWS_MOUSE;
    own_dirty  = true;
    say(own.arrows == ARROWS_MOUSE ? "Arrow keys: mouse" : "Arrow keys: joystick");
}

static uint32_t read_input(void) {
    uint32_t          commands = 0;
    bsp_input_event_t event;
    while (tpk_menu_port_event(&event)) commands |= control_event(&event);
    tpk_menu_usb_t usb;
    tpk_menu_port_usb(&usb);
    return commands | control_usb(&usb);
}

// The menu took the presses, their other events (a key's scancode) may still
// come: they are read here and are nobody's
static void drop_input(void) {
    for (int i = 0; i < 3; i++) {
        tpk_menu_port_wait();
        read_input();
    }
    control_back();
}

// Runs until the player asks for something that needs the ST off
static stmenu_did_t run(void) {
    uint32_t seen = 0;       // st_screen_signature() of the picture on the panel
    bool     draw = true;    // whatever the signature says
    int      late = 0;       // frames not drawn in a row
    int      key_frames = 0;
    int      hz         = 50;
    drop_input();
    plat_sound(true);
    for (;;) {
        const uint32_t commands = read_input();
        if (commands & (CMD_MENU | CMD_MENU_PAD)) {
            plat_sound(false);
            control_release();
            st_ikbd_joystick(1, 0);
            st_ikbd_mouse(0, 0, false, false);
            tpk_menu_device(commands & CMD_MENU_PAD ? TPK_PAD : TPK_KEYS);
            const stmenu_did_t did = stmenu_run(&menu);
            save_settings();
            if (did != STMENU_BACK && did != STMENU_KEY) return did;
            drop_input();
            if (did == STMENU_KEY) {
                st_key(menu.key, true);
                key_frames = 6;
            }
            plat_sound(true);
            draw = true;
        }
        if (commands & CMD_NEXT_DISK) {
            plat_sound(false);
            next_disk();
            plat_sound(true);
        }
        if (commands & CMD_ARROWS) other_arrows();
        if (commands & (CMD_VOL_UP | CMD_VOL_DOWN)) {
            all.volume += commands & CMD_VOL_UP ? 5 : -5;
            if (all.volume < 0) all.volume = 0;
            if (all.volume > 100) all.volume = 100;
            changed(false);
            char text[24];
            snprintf(text, sizeof(text), "Volume %d", all.volume);
            say(text);
        }
        if (key_frames > 0 && --key_frames == 0) st_key(menu.key, false);

        const int arrows = arrows_now();
        status.arrows    = settings_arrows_name(arrows);
        control_arrows(arrows);
        control_t in;
        control_frame(&in, 1000000 / hz, status.w >= 640);
        // Joystick 1: port 0 is the mouse's
        st_ikbd_joystick(1, in.joystick);
        st_ikbd_mouse(in.dx, in.dy, in.left, in.right);

        st_run_frame();

        st_screen_mode_t mode;
        st_get_screen_mode(&mode);
        hz = mode.hz > 0 ? mode.hz : 50;
        if (toast.text[0] != '\0') {
            draw = true;
            if ((int32_t)(tpk_menu_port_ms() - toast.until) >= 0) toast.text[0] = '\0';
        }
        const uint32_t now   = st_screen_signature();
        const bool     other = mode.width != status.w || mode.height != status.h;
        bool           drawn = false;
        if (draw || other || now != seen) {
            if (plat_late() && late < 3) {
                late++;
            } else {
                show(&mode);
                seen  = now;
                draw  = false;
                drawn = true;
                late  = 0;
                status.drawn++;
            }
        }
        if (drawn || !other) {
            status.w = mode.width;
            status.h = mode.height;
        }
        status.hz = hz;
        status.frames++;
        plat_frame(hz, drawn);
    }
}

// ---- From the start -------------------------------------------------------------------

int app_sound_render(int16_t* to, int frames) {
    return st_audio_render(to, frames);
}

int app_sound_pending(void) {
    return st_audio_pending();
}

void app_status(app_status_t* out) {
    status.drive[0] = menu.drive[0];
    status.drive[1] = menu.drive[1];
    *out            = status;
}

static void find_tos(void) {
    char folder[160];
    snprintf(folder, sizeof(folder), "%s/" APP_FOLDER, plat_card());
    tos_count = machine_find_tos(folder, tos, 0);
    // A free TOS that comes with the app, when the player has none of their own
    for (int i = 0; plat_app_folder(i) != NULL; i++) {
        if (!machine_can_all(tos, tos_count)) tos_count = machine_find_tos(plat_app_folder(i), tos, tos_count);
    }
    plat_log("%d TOS images", tos_count);
    for (int i = 0; i < tos_count; i++) plat_log("TOS %s: %s", tos[i].label, tos[i].path);
}

// Takes the file at `path` as the game: its disks, its settings
static const char* take_game(void) {
    static disk_set_t next;
    const char*       why = disks_find(&next, path);
    if (why != NULL) return why;
    set = next;
    load_own();
    if (strcmp(all.game, path) != 0) {
        snprintf(all.game, sizeof(all.game), "%s", path);  // the list begins here the next time
        all_dirty = true;
    }
    return NULL;
}

static void no_disks(void) {
    put(0, -1);
    put(1, -1);
}

// The disks of the set into the drives as they are at the start of a game
static const char* put_disks(void) {
    no_disks();
    if (set.count == 0) return NULL;
    const char* why = put(0, set.first);
    if (why == NULL && own.drive_b && set.count > 1) put(1, (set.first + 1) % set.count);
    return why;
}

static void first_path(void) {
    struct stat st;
    if (all.game[0] != '\0' && stat(all.game, &st) == 0) {
        snprintf(path, sizeof(path), "%s", all.game);
        return;
    }
    static const char* const folders[] = {"/roms/atarist", "/" APP_FOLDER};
    for (int i = 0; i < 2; i++) {
        snprintf(path, sizeof(path), "%s%s", plat_card(), folders[i]);
        if (stat(path, &st) == 0 && S_ISDIR(st.st_mode)) return;
    }
    snprintf(path, sizeof(path), "%s", plat_card());
}

void app_run(bool card) {
    static tpk_menu_config_t config = {
        .machine = APP_NAME,
        .picture = plat_page,
        .show    = plat_page_show,
        .volume  = stmenu_volume_key,
        .keys    = stmenu_keys,
    };
    config.key_count = stmenu_key_count;
    config.root      = plat_card();
    tpk_menu_init(&config);
    control_init(st_key);
    if (!card) {
        stmenu_no_card();
        return;
    }
    char folder[160];
    snprintf(folder, sizeof(folder), "%s/" APP_FOLDER, plat_card());
    mkdir(folder, 0777);
    snprintf(all_path, sizeof(all_path), "%s/settings.txt", folder);
    snprintf(work_folder, sizeof(work_folder), "%s/work", folder);
    mkdir(work_folder, 0777);
    snprintf(folder, sizeof(folder), "%s/" APP_FOLDER "/games", plat_card());
    mkdir(folder, 0777);
    settings_load(&all, all_path);
    plat_volume(all.volume);

    find_tos();
    if (tos_count == 0) {
        stmenu_no_tos();
        return;
    }
    menu = (stmenu_host_t){
        .all         = &all,
        .own         = &own,
        .tos         = tos,
        .tos_count   = tos_count,
        .set         = &set,
        .drive       = {-1, -1},
        .path        = path,
        .path_size   = sizeof(path),
        .insert      = insert,
        .insert_file = insert_file,
        .changed     = changed,
    };
    first_path();
    load_own();

    stmenu_did_t did = STMENU_BACK;  // (nothing runs yet)
    for (;;) {
        if (did == STMENU_BACK) {
            menu.running = false;
            did          = stmenu_start(&menu);
            save_settings();
        }
        if (did == STMENU_LEAVE) break;
        const char* why = NULL;
        if (did == STMENU_OTHER) why = take_game();
        if (did == STMENU_DESKTOP) {
            memset(&set, 0, sizeof(set));
            load_own();
        }
        if (did == STMENU_FORGET) {
            no_disks();  // (the files are open)
            disks_forget(&set, work_folder);
        }
        if (why == NULL) why = put_disks();
        if (why == NULL) why = start_machine();
        if (why != NULL) {
            const char* slash = strrchr(path, '/');
            stmenu_error(slash != NULL ? slash + 1 : path, "This does not start", why);
            did = STMENU_BACK;
            continue;
        }
        save_settings();
        menu.running = true;
        did          = run();
    }
    no_disks();
    save_settings();
}
