// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "gamemenu.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { ROW_BACK, ROW_DRIVE_1, ROW_DRIVE_2, ROW_KEY, ROW_OPTIONS, ROW_OTHER, ROW_WITHOUT, ROW_LEAVE, ROW_APP };

tpk_row_t* gamemenu_add(gamemenu_page_t* p, int id, const char* label) {
    tpk_row_t* row = &p->rows[p->count];
    memset(row, 0, sizeof(*row));
    row->label         = label;
    p->ids[p->count++] = id;
    return row;
}

tpk_row_t* gamemenu_add_value(gamemenu_page_t* p, int id, const char* label, const char* value, const char* help) {
    tpk_row_t* row = gamemenu_add(p, id, label);
    row->value     = value;
    row->change    = true;
    row->help      = help;
    return row;
}

const char* gamemenu_title(const gamemenu_t* m) {
    if (!m->running) return m->title;
    if (m->drives == NULL) return m->name != NULL ? m->name : m->title;
    return m->drives->set.count > 0 ? m->drives->set.title : m->title;
}

static gamemenu_did_t ask(const gamemenu_t* m, const char* head, const char* text, const char* yes,
                          gamemenu_did_t then) {
    switch (tpk_menu_ask(gamemenu_title(m), head, text, yes)) {
        case TPK_CHOOSE: return then;
        case TPK_CLOSE: return GAMEMENU_BACK;
        default: return GAMEMENU_STAY;
    }
}

gamemenu_did_t gamemenu_ask_restart(const gamemenu_t* m, const char* what) {
    char head[48];
    snprintf(head, sizeof(head), "Restart %s?", what);
    return ask(m, head,
               m->drives == NULL ? "As its power switch does."
                                 : "As its power switch does.\nWhat was not saved on a disk is lost.",
               "Restart", GAMEMENU_RESTART);
}

gamemenu_did_t gamemenu_ask_forget(const gamemenu_t* m, const char* what) {
    char text[200];
    snprintf(text, sizeof(text),
             "What %s saved on this game's disks is lost.\nYour own files stay as they are, and %s starts again.", what,
             what);
    return ask(m, "Take the original disks?", text, "Original disks", GAMEMENU_FORGET);
}

static tpk_did_t press_a_key(gamemenu_t* m) {
    static int row;  // the key of the last time: often it is wanted again
    tpk_row_t* rows = calloc((size_t)m->key_count, sizeof(*rows));
    if (rows == NULL) return TPK_BACK;
    for (int i = 0; i < m->key_count; i++) rows[i].label = m->keys[i].name;
    const tpk_did_t did = tpk_menu_list("Press a key", rows, m->key_count, &row);
    free(rows);
    m->key = m->keys[row].code;
    return did;
}

// What stands on a drive's row: "2 of 3", or the name of a disk that is alone
static const char* drive_value(const drives_t* d, int drive, char* text, size_t size) {
    const int index = d->in[drive];
    if (index < 0) {
        snprintf(text, size, "empty");
    } else if (d->set.count > 1) {
        snprintf(text, size, "disk %d of %d", index + 1, d->set.count);
    } else {
        snprintf(text, size, "%.24s", d->set.disk[index].name);
    }
    return text;
}

static void drive_rows(const gamemenu_t* m, gamemenu_page_t* p, char values[2][40]) {
    const drives_t* d     = m->drives;
    tpk_row_t*      first = gamemenu_add_value(
        p, ROW_DRIVE_1, m->row[0], drive_value(d, 0, values[0], sizeof(values[0])),
        d->set.count > 1 ? "Left, Right: the next disk    Enter: another file" : "Enter: another file");
    first->change = d->set.count > 1;
    first->quiet  = d->in[0] < 0;
    if (d->set.count > 1) {
        gamemenu_add_value(p, ROW_DRIVE_2, m->row[1], drive_value(d, 1, values[1], sizeof(values[1])), NULL)->quiet =
            d->in[1] < 0;
    }
}

static void menu_page(const gamemenu_t* m, gamemenu_page_t* p, char values[2][40]) {
    p->count = 0;
    if (!m->running) {
        tpk_row_t* note = gamemenu_add(p, ROW_BACK, "Back to the list");
        if (m->without != NULL) note = gamemenu_add(p, ROW_WITHOUT, m->without);
        note->help = m->no_files;
        gamemenu_add(p, ROW_OPTIONS, "Options");
        gamemenu_add(p, ROW_LEAVE, "Leave");
        return;
    }
    gamemenu_add(p, ROW_BACK, m->back);
    for (int i = 0; i < m->app_row_count; i++) gamemenu_add(p, ROW_APP + i, m->app_rows[i]);
    if (m->drives != NULL) drive_rows(m, p, values);
    if (m->key_count > 0) gamemenu_add(p, ROW_KEY, "Press a key");
    gamemenu_add(p, ROW_OPTIONS, "Options");
    gamemenu_add(p, ROW_OTHER, "Other game");
    gamemenu_add(p, ROW_LEAVE, "Leave");
}

// The next disk of the set for a drive: the first drive always has one, the
// second can be empty
static const char* turn_disk(drives_t* d, int drive, int step) {
    const int count = d->set.count;
    int       next  = d->in[drive];
    if (drive == 0) {
        next = next < 0 ? 0 : (next + count + step) % count;
    } else {
        next += step;
        if (next < -1) next = count - 1;
        if (next >= count) next = -1;
    }
    return drives_insert(d, drive, next);
}

gamemenu_did_t gamemenu_run(gamemenu_t* m) {
    drives_t* d   = m->drives;
    // (1: "Start without a disk")
    int       row = !m->running && m->no_files != NULL && m->without != NULL ? 1 : 0, option_row = 0;
    for (;;) {
        gamemenu_page_t p;
        char            values[2][40];
        menu_page(m, &p, values);
        if (row >= p.count) row = 0;
        const tpk_did_t did = tpk_menu_list(gamemenu_title(m), p.rows, p.count, &row);
        if (did == TPK_CLOSE || did == TPK_BACK) return GAMEMENU_BACK;
        const int id = p.ids[row];
        if ((id == ROW_DRIVE_1 && did != TPK_CHOOSE) || id == ROW_DRIVE_2) {
            const char* why = turn_disk(d, id == ROW_DRIVE_1 ? 0 : 1, did == TPK_LEFT ? -1 : 1);
            tpk_menu_note(why, why != NULL);
            continue;
        }
        if (did != TPK_CHOOSE) continue;
        if (id >= ROW_APP) {
            const gamemenu_did_t went = m->app_row(id - ROW_APP);
            if (went != GAMEMENU_STAY) return went;
            continue;
        }
        switch (id) {
            case ROW_BACK: return GAMEMENU_BACK;
            case ROW_LEAVE: return GAMEMENU_LEAVE;
            case ROW_WITHOUT: return GAMEMENU_WITHOUT;
            case ROW_OPTIONS: {
                const gamemenu_did_t went = m->options(&option_row);
                if (went != GAMEMENU_STAY) return went;
                break;
            }
            case ROW_KEY: {
                const tpk_did_t picked = press_a_key(m);
                if (picked == TPK_CLOSE) return GAMEMENU_BACK;
                if (picked == TPK_CHOOSE) return GAMEMENU_KEY;
                break;
            }
            case ROW_DRIVE_1: {
                char path[DISKS_PATH_LEN];
                snprintf(path, sizeof(path), "%s", d->in[0] >= 0 ? d->set.disk[d->in[0]].file : m->path);
                const tpk_did_t picked = tpk_menu_pick(path, sizeof(path), d->types);
                if (picked == TPK_CLOSE) return GAMEMENU_BACK;
                if (picked == TPK_CHOOSE) {
                    const char* why = drives_insert_file(d, path);
                    if (why == NULL) return GAMEMENU_BACK;  // the disk is in: on with the machine
                    tpk_menu_note(why, true);
                }
                break;
            }
            case ROW_OTHER: {
                const tpk_did_t picked = tpk_menu_pick(m->path, m->path_size, DISKS_TYPES);
                if (picked == TPK_CLOSE) return GAMEMENU_BACK;
                if (picked == TPK_CHOOSE) return GAMEMENU_OTHER;
                break;
            }
            default: break;
        }
    }
}

gamemenu_did_t gamemenu_start(gamemenu_t* m) {
    for (bool list = m->no_files == NULL;; list = true) {
        if (list && tpk_menu_pick(m->path, m->path_size, DISKS_TYPES) == TPK_CHOOSE) return GAMEMENU_OTHER;
        // Back, or the power button: the menu behind the list
        const gamemenu_did_t did = gamemenu_run(m);
        if (did != GAMEMENU_BACK) return did;
    }
}
