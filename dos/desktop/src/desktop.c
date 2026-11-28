/*
 * FreeCAS Desktop 1.0 - Windows 3.1 style desktop for FreeDOS
 * Copyright (c) 2026 Canyon Lake Labs.
 * SPDX-License-Identifier: LicenseRef-CLL-2.0
 */

#include <conio.h>
#include <direct.h>
#include <dos.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "gfx.h"

#define MAX_WIN     16
#define TITLE_H     18
#define CLX(w)      ((w)->x + 4)
#define CLY(w)      ((w)->y + TITLE_H + 3)
#define CLW(w)      ((w)->w - 8)
#define CLH(w)      ((w)->h - TITLE_H - 7)

enum {
    APP_PM = 1,
    APP_NOTEPAD,
    APP_CALC,
    APP_CLOCK,
    APP_FILES,
    APP_MINE,
    APP_ABOUT
};

typedef struct Window Window;
struct Window {
    int used;
    int x, y, w, h;
    int min;
    int id;
    char title[40];
    void (*draw)(Window *);
    void (*click)(Window *, int, int, int);
    void (*key)(Window *, int);
    void (*tick)(Window *);
    void (*close)(Window *);
    void *data;
};

static Window wins[MAX_WIN];
static int nwin = 0;
static int active = -1;
static int running = 1;
static int menu_open = 0;
static int minimize_on_use = 0;
static int drag_idx = -1;
static int drag_dx = 0;
static int drag_dy = 0;

static void pm_draw_menu(void);

/* ------------------------------------------------------------------ */
/* window helpers                                                     */
/* ------------------------------------------------------------------ */

static void win_focus(int idx)
{
    Window t;
    int i;

    if (idx < 0 || idx >= nwin || idx == nwin - 1)
        return;
    t = wins[idx];
    for (i = idx; i < nwin - 1; i++)
        wins[i] = wins[i + 1];
    wins[nwin - 1] = t;
    active = nwin - 1;
}

static Window *win_new(int id, const char *title, int x, int y, int w, int h)
{
    Window *wp;

    if (nwin >= MAX_WIN)
        return (Window *)0;
    wp = &wins[nwin];
    memset(wp, 0, sizeof *wp);
    wp->used = 1;
    wp->id = id;
    wp->x = x;
    wp->y = y;
    wp->w = w;
    wp->h = h;
    strncpy(wp->title, title, sizeof wp->title - 1);
    wp->title[sizeof wp->title - 1] = '\0';
    nwin++;
    active = nwin - 1;
    return wp;
}

static int win_index_by_id(int id)
{
    int i;

    for (i = 0; i < nwin; i++)
        if (wins[i].id == id && wins[i].used)
            return i;
    return -1;
}

static void win_close(int idx)
{
    int i;

    if (idx < 0 || idx >= nwin)
        return;
    if (wins[idx].close)
        wins[idx].close(&wins[idx]);
    for (i = idx; i < nwin - 1; i++)
        wins[i] = wins[i + 1];
    nwin--;
    active = nwin - 1;
}

static void bevel(int x, int y, int w, int h, int raise)
{
    gfx_fill(x, y, w, h, C_LGRAY);
    gfx_hline(x, y, w, raise ? C_WHITE : C_DGRAY);
    gfx_vline(x, y, h, raise ? C_WHITE : C_DGRAY);
    gfx_hline(x, y + h - 1, w, raise ? C_DGRAY : C_WHITE);
    gfx_vline(x + w - 1, y, h, raise ? C_DGRAY : C_WHITE);
}

static void button(int x, int y, int w, int h, const char *label, int pressed)
{
    bevel(x, y, w, h, !pressed);
    gfx_text_center(x, y + (h - 8) / 2, w, label, C_BLACK, C_LGRAY);
}

/* ------------------------------------------------------------------ */
/* drawing                                                            */
/* ------------------------------------------------------------------ */

static void draw_icon(int x, int y, int kind)
{
    int i;

    switch (kind) {
    case APP_FILES:
        gfx_fill(x + 2, y + 8, 28, 20, C_YELLOW);
        gfx_fill(x + 4, y + 5, 12, 5, C_YELLOW);
        gfx_rect(x + 2, y + 8, 28, 20, C_BLACK);
        for (i = 0; i < 3; i++)
            gfx_hline(x + 6, y + 14 + i * 4, 18, C_BROWN);
        break;
    case APP_NOTEPAD:
        gfx_fill(x + 6, y + 3, 20, 26, C_WHITE);
        gfx_rect(x + 6, y + 3, 20, 26, C_BLACK);
        for (i = 0; i < 4; i++)
            gfx_hline(x + 9, y + 9 + i * 5, 14, C_BLUE);
        break;
    case APP_CALC:
        gfx_fill(x + 5, y + 4, 22, 24, C_LGRAY);
        gfx_rect(x + 5, y + 4, 22, 24, C_BLACK);
        gfx_fill(x + 8, y + 7, 16, 5, C_LGREEN);
        for (i = 0; i < 6; i++)
            gfx_fill(x + 8 + (i % 3) * 6, y + 15 + (i / 3) * 6, 4, 4, C_DGRAY);
        break;
    case APP_CLOCK:
        gfx_circle(x + 16, y + 16, 12, C_BLACK);
        gfx_circle(x + 16, y + 16, 11, C_BLACK);
        gfx_vline(x + 16, y + 8, 8, C_BLACK);
        gfx_hline(x + 16, y + 16, 7, C_BLACK);
        break;
    case APP_MINE:
        gfx_fill(x + 4, y + 4, 24, 24, C_DGRAY);
        gfx_rect(x + 4, y + 4, 24, 24, C_BLACK);
        gfx_circle(x + 16, y + 16, 6, C_RED);
        gfx_vline(x + 16, y + 6, 4, C_BLACK);
        break;
    case APP_ABOUT:
        gfx_circle(x + 16, y + 16, 13, C_BLUE);
        gfx_text_center(x, y + 12, 32, "i", C_WHITE, C_BLUE);
        break;
    default:
        gfx_fill(x + 2, y + 8, 28, 20, C_YELLOW);
        gfx_rect(x + 2, y + 8, 28, 20, C_BLACK);
        break;
    }
}

static void draw_window(Window *w)
{
    int idx = (int)(w - wins);
    int client;

    if (w->min)
        return;

    gfx_fill(w->x + 3, w->y + 3, w->w, w->h, C_DGRAY);
    gfx_fill(w->x, w->y, w->w, w->h, C_LGRAY);
    gfx_rect(w->x, w->y, w->w, w->h, C_BLACK);
    gfx_hline(w->x + 1, w->y + 1, w->w - 2, C_WHITE);
    gfx_vline(w->x + 1, w->y + 1, w->h - 2, C_WHITE);

    client = (idx == active) ? C_BLUE : C_DGRAY;
    gfx_fill(w->x + 2, w->y + 2, w->w - 4, TITLE_H - 2, client);
    gfx_text(w->x + 6, w->y + 5, w->title, C_WHITE, client);

    /* minimize and close boxes */
    bevel(w->x + w->w - 20, w->y + 4, 15, 13, 1);
    gfx_text_center(w->x + w->w - 20, w->y + 6, 15, "X", C_BLACK, C_LGRAY);
    bevel(w->x + w->w - 40, w->y + 4, 15, 13, 1);
    gfx_text_center(w->x + w->w - 40, w->y + 9, 15, "_", C_BLACK, C_LGRAY);

    gfx_fill(w->x + 3, w->y + TITLE_H + 1, w->w - 6, w->h - TITLE_H - 4, C_LGRAY);
    if (w->draw)
        w->draw(w);
}

static void draw_min_icons(void)
{
    int i, x = 8, y = 430;

    for (i = 0; i < nwin; i++) {
        if (!wins[i].min)
            continue;
        draw_icon(x, y, wins[i].id);
        gfx_text(x, y + 36, wins[i].title, C_WHITE, C_CYAN);
        x += 96;
    }
}

static void draw_desktop(void)
{
    gfx_clear(C_CYAN);
    gfx_hline(0, 16, SCREEN_W, C_LCYAN);
    gfx_text(8, 4, "FreeCAS Desktop 1.0", C_WHITE, C_CYAN);
    gfx_text(SCREEN_W - 152, 4, "640x480x16  VGA", C_WHITE, C_CYAN);
}

static void redraw(void)
{
    int i;

    mouse_show(0);
    draw_desktop();
    for (i = 0; i < nwin; i++)
        draw_window(&wins[i]);
    draw_min_icons();
    if (menu_open)
        pm_draw_menu();
    gfx_flush();
    mouse_show(1);
}

/* ------------------------------------------------------------------ */
/* Program Manager                                                    */
/* ------------------------------------------------------------------ */

typedef struct {
    const char far *label;
    int app;
} Item;

typedef struct {
    const char far *name;
    const Item far *items;
    int count;
} Group;

static const Item main_items[] = {
    { "File Manager", APP_FILES },
    { "Notepad",      APP_NOTEPAD },
    { "Calculator",   APP_CALC },
    { "Clock",        APP_CLOCK },
    { "Minesweeper",  APP_MINE },
    { "About FreeCAS", APP_ABOUT }
};
static const Item acc_items[] = {
    { "Notepad",    APP_NOTEPAD },
    { "Calculator", APP_CALC },
    { "Clock",      APP_CLOCK }
};
static const Item game_items[] = {
    { "Minesweeper", APP_MINE }
};

static const Group groups[] = {
    { "Main",        main_items, 6 },
    { "Accessories", acc_items,  3 },
    { "Games",       game_items, 1 }
};
#define NGROUPS 3

static int group_sel = 0;
static int item_sel = 0;
static clock_t last_click = 0;
static int last_item = -1;

static void open_app(int app);

static int pm_group_x(Window *w, int i)
{
    return CLX(w) + 20 + i * 96;
}
static int pm_group_y(Window *w)
{
    return CLY(w) + 26;
}
static int pm_item_x(Window *w, int i)
{
    return CLX(w) + 24 + (i % 4) * 140;
}
static int pm_item_y(Window *w, int i)
{
    return CLY(w) + 104 + (i / 4) * 76;
}

static void pm_draw(Window *w)
{
    int i, x, y;
    char buf[80];
    const Group *g = &groups[group_sel];

    gfx_fill(CLX(w), CLY(w), CLW(w), 18, C_LGRAY);
    gfx_hline(CLX(w), CLY(w) + 18, CLW(w), C_DGRAY);
    gfx_text(CLX(w) + 6, CLY(w) + 5, "File", C_BLACK, C_LGRAY);
    gfx_text(CLX(w) + 56, CLY(w) + 5, "Options", C_BLACK, C_LGRAY);
    gfx_text(CLX(w) + 124, CLY(w) + 5, "Window", C_BLACK, C_LGRAY);
    gfx_text(CLX(w) + 190, CLY(w) + 5, "Help", C_BLACK, C_LGRAY);

    for (i = 0; i < NGROUPS; i++) {
        x = pm_group_x(w, i);
        y = pm_group_y(w);
        if (i == group_sel) {
            gfx_fill(x - 6, y - 6, 44, 64, C_LGRAY);
            gfx_rect(x - 6, y - 6, 44, 64, C_BLACK);
        }
        draw_icon(x, y, APP_FILES);
        gfx_text(x, y + 36, groups[i].name, C_BLACK, C_LGRAY);
    }

    gfx_hline(CLX(w) + 8, CLY(w) + 84, CLW(w) - 16, C_DGRAY);
    for (i = 0; i < g->count; i++) {
        x = pm_item_x(w, i);
        y = pm_item_y(w, i);
        if (i == item_sel) {
            gfx_fill(x - 6, y - 4, 44, 62, C_WHITE);
            gfx_rect(x - 6, y - 4, 44, 62, C_BLACK);
        }
        draw_icon(x, y, g->items[i].app);
        gfx_text(x, y + 36, g->items[i].label, C_BLACK, C_LGRAY);
    }

    gfx_fill(CLX(w), w->y + w->h - 20, CLW(w), 16, C_LGRAY);
    gfx_hline(CLX(w), w->y + w->h - 20, CLW(w), C_WHITE);
    sprintf(buf, "FreeCAS Desktop 1.0  |  %d window(s)", nwin);
    gfx_text(CLX(w) + 4, w->y + w->h - 16, buf, C_BLACK, C_LGRAY);
}

static void pm_click(Window *w, int mx, int my, int btn)
{
    int i, lx, ly;
    const Group *g = &groups[group_sel];

    lx = mx - CLX(w);
    ly = my - CLY(w);

    if (ly < 18) {
        if (lx < 48) menu_open = (menu_open == 1) ? 0 : 1;
        else if (lx < 116) menu_open = (menu_open == 2) ? 0 : 2;
        else if (lx < 182) menu_open = (menu_open == 3) ? 0 : 3;
        else if (lx < 238) menu_open = (menu_open == 4) ? 0 : 4;
        else menu_open = 0;
        return;
    }
    if (ly < 26)
        return;

    for (i = 0; i < NGROUPS; i++) {
        if (mx >= pm_group_x(w, i) - 6 && mx <= pm_group_x(w, i) + 38 &&
            my >= pm_group_y(w) - 6 && my <= pm_group_y(w) + 58) {
            group_sel = i;
            item_sel = 0;
            return;
        }
    }
    for (i = 0; i < g->count; i++) {
        if (mx >= pm_item_x(w, i) - 6 && mx <= pm_item_x(w, i) + 38 &&
            my >= pm_item_y(w, i) - 4 && my <= pm_item_y(w, i) + 58) {
            if (item_sel == i && clock() - last_click < CLOCKS_PER_SEC / 2) {
                open_app(g->items[i].app);
                last_item = -1;
            } else {
                item_sel = i;
                last_item = i;
                last_click = clock();
            }
            return;
        }
    }
}

static void pm_key(Window *w, int k)
{
    const Group *g = &groups[group_sel];

    if (k == 0x1C0D || k == 13) {
        if (item_sel >= 0 && item_sel < g->count)
            open_app(g->items[item_sel].app);
    } else if (k == 0x148) {
        if (item_sel >= 4) item_sel -= 4;
    } else if (k == 0x150) {
        if (item_sel + 4 < g->count) item_sel += 4;
    } else if (k == 0x14B) {
        if (item_sel > 0) item_sel--;
    } else if (k == 0x14D) {
        if (item_sel + 1 < g->count) item_sel++;
    } else if (k == 0x13B) {
        if (group_sel > 0) { group_sel--; item_sel = 0; }
    } else if (k == 0x13D) {
        if (group_sel + 1 < NGROUPS) { group_sel++; item_sel = 0; }
    }
}

/* menu ------------------------------------------------------------- */

static const char *menu_titles[] = { "", "File", "Options", "Window", "Help" };
static const char *menu_file[] = { "Exit Windows...", (const char *)0 };
static const char *menu_opts[] = { "Minimize on Use", "Save Settings", (const char *)0 };
static const char *menu_win[] = { "Cascade", "Tile", "Arrange Icons", (const char *)0 };
static const char *menu_help[] = { "About Program Manager...", (const char *)0 };

static const char **menu_items(int m)
{
    switch (m) {
    case 1: return menu_file;
    case 2: return menu_opts;
    case 3: return menu_win;
    case 4: return menu_help;
    }
    return (const char **)0;
}

static int menu_x(int m)
{
    Window *w = &wins[0];
    if (m == 1) return CLX(w) + 4;
    if (m == 2) return CLX(w) + 54;
    if (m == 3) return CLX(w) + 122;
    return CLX(w) + 188;
}

static int menu_y(void)
{
    return CLY(&wins[0]) + 18;
}

static void pm_draw_menu(void)
{
    const char **items;
    int m, i, n, x, y, maxw, ww = 0;

    if (!menu_open || nwin == 0)
        return;
    items = menu_items(menu_open);
    if (!items)
        return;
    for (n = 0; items[n]; n++) {
        int tw = gfx_text_width(items[n]) + 24;
        if (tw > ww) ww = tw;
    }
    x = menu_x(menu_open);
    y = menu_y();
    maxw = ww;

    gfx_fill(x + 2, y + 2, maxw, n * 16 + 4, C_DGRAY);
    bevel(x, y, maxw, n * 16 + 4, 1);
    for (i = 0; i < n; i++) {
        gfx_text(x + 10, y + 4 + i * 16, items[i], C_BLACK, C_LGRAY);
    }
    m = menu_open;
    (void)m;
}

static void menu_click(int mx, int my)
{
    const char **items;
    int i, n, x, y, ww = 0;

    items = menu_items(menu_open);
    if (!items) { menu_open = 0; return; }
    for (n = 0; items[n]; n++) {
        int tw = gfx_text_width(items[n]) + 24;
        if (tw > ww) ww = tw;
    }
    x = menu_x(menu_open);
    y = menu_y();

    if (mx < x || mx > x + ww || my < y || my > y + n * 16 + 4) {
        menu_open = 0;
        return;
    }
    i = (my - y - 2) / 16;
    if (i < 0 || i >= n) { menu_open = 0; return; }

    if (menu_open == 1 && i == 0) {
        running = 0;
    } else if (menu_open == 2 && i == 0) {
        minimize_on_use = !minimize_on_use;
    } else if (menu_open == 3 && i == 0) {
        int k;
        for (k = 0; k < nwin; k++) {
            wins[k].x = 20 + k * 24;
            wins[k].y = 50 + k * 24;
        }
    } else if (menu_open == 3 && i == 1) {
        int k;
        for (k = 0; k < nwin; k++) {
            wins[k].x = 10 + (k % 2) * 316;
            wins[k].y = 30 + (k / 2) * 210;
            wins[k].w = 308;
            wins[k].h = 200;
        }
    } else if (menu_open == 3 && i == 2) {
        /* arrange icons: nothing extra */
    } else if (menu_open == 4 && i == 0) {
        open_app(APP_ABOUT);
    }
    menu_open = 0;
}

/* ------------------------------------------------------------------ */
/* Notepad                                                            */
/* ------------------------------------------------------------------ */

typedef struct {
    char line[20][72];
    int cx, cy;
    int saved;
} Notepad;

static Notepad *np_new(void)
{
    Notepad *n = (Notepad *)malloc(sizeof(Notepad));
    FILE *f;
    int i;

    if (!n) return (Notepad *)0;
    memset(n, 0, sizeof *n);
    n->saved = 1;
    f = fopen("C:\\NOTEPAD.TXT", "r");
    if (f) {
        i = 0;
        while (i < 20 && fgets(n->line[i], 72, f)) {
            int len = (int)strlen(n->line[i]);
            while (len > 0 && (n->line[i][len - 1] == '\n' || n->line[i][len - 1] == '\r'))
                n->line[i][--len] = '\0';
            i++;
        }
        fclose(f);
    }
    return n;
}

static void np_draw(Window *w)
{
    Notepad *n = (Notepad *)w->data;
    int i, x, y;

    gfx_fill(CLX(w), CLY(w), CLW(w), CLH(w), C_WHITE);
    gfx_rect(CLX(w), CLY(w), CLW(w), CLH(w), C_DGRAY);
    x = CLX(w) + 4;
    y = CLY(w) + 4;
    for (i = 0; i < 20; i++)
        gfx_text(x, y + i * 10, n->line[i], C_BLACK, C_WHITE);
    gfx_fill(x + n->cx * 8, y + n->cy * 10 + 8, 6, 1, C_BLACK);
    if (!n->saved)
        gfx_text(CLX(w) + 4, w->y + w->h - 14, "Modified - F2 to save", C_RED, C_LGRAY);
}

static void np_click(Window *w, int mx, int my, int btn)
{
    Notepad *n = (Notepad *)w->data;
    int lx = (mx - CLX(w) - 4) / 8;
    int ly = (my - CLY(w) - 4) / 10;

    (void)btn;
    if (lx < 0) lx = 0;
    if (lx > 71) lx = 71;
    if (ly < 0) ly = 0;
    if (ly > 19) ly = 19;
    n->cx = lx;
    n->cy = ly;
}

static void np_key(Window *w, int k)
{
    Notepad *n = (Notepad *)w->data;
    int len;

    if (k == 0x13C) {           /* F2 */
        FILE *f = fopen("C:\\NOTEPAD.TXT", "w");
        int i;
        if (f) {
            for (i = 0; i < 20; i++) {
                if (n->line[i][0])
                    fprintf(f, "%s\n", n->line[i]);
            }
            fclose(f);
            n->saved = 1;
        }
        return;
    }
    if (k == 0x14B) { if (n->cx > 0) n->cx--; return; }
    if (k == 0x14D) { if (n->cx < 71) n->cx++; return; }
    if (k == 0x148) { if (n->cy > 0) n->cy--; return; }
    if (k == 0x150) { if (n->cy < 19) n->cy++; return; }
    if (k == 8) {
        if (n->cx > 0) {
            len = (int)strlen(n->line[n->cy]);
            if (n->cx <= len) {
                memmove(&n->line[n->cy][n->cx - 1], &n->line[n->cy][n->cx],
                        len - n->cx + 1);
                n->cx--;
                n->saved = 0;
            }
        }
        return;
    }
    if (k == 13) {
        if (n->cy < 19) { n->cy++; n->cx = 0; }
        return;
    }
    if (k >= 32 && k < 127) {
        len = (int)strlen(n->line[n->cy]);
        if (len < 71 && n->cx <= len) {
            memmove(&n->line[n->cy][n->cx + 1], &n->line[n->cy][n->cx],
                    len - n->cx + 1);
            n->line[n->cy][n->cx] = (char)k;
            if (n->cx < 71) n->cx++;
            n->saved = 0;
        }
    }
}

static void np_close(Window *w)
{
    free(w->data);
}

/* ------------------------------------------------------------------ */
/* Calculator                                                         */
/* ------------------------------------------------------------------ */

typedef struct {
    char disp[20];
    long acc;
    char op;
    int fresh;
    int error;
} Calc;

static void calc_setdisp(Calc *c, long v)
{
    sprintf(c->disp, "%ld", v);
}

static void calc_draw(Window *w)
{
    Calc *c = (Calc *)w->data;
    int i, x, y;
    static const char *keys[20] = {
        "7","8","9","/", "4","5","6","*", "1","2","3","-",
        "0",".","=","+", "C","C","C","C"
    };

    gfx_fill(CLX(w), CLY(w), CLW(w), CLH(w), C_LGRAY);
    gfx_fill(CLX(w) + 10, CLY(w) + 8, CLW(w) - 20, 22, C_LGREEN);
    gfx_rect(CLX(w) + 10, CLY(w) + 8, CLW(w) - 20, 22, C_DGRAY);
    gfx_text(CLX(w) + 14, CLY(w) + 15, c->disp, C_BLACK, C_LGREEN);

    for (i = 0; i < 20; i++) {
        x = CLX(w) + 10 + (i % 4) * 42;
        y = CLY(w) + 40 + (i / 4) * 30;
        button(x, y, 38, 26, keys[i], 0);
    }
}

static void calc_press(Calc *c, const char *k)
{
    long v;

    if (!strcmp(k, "C")) {
        c->acc = 0; c->op = 0; c->fresh = 1; c->error = 0;
        strcpy(c->disp, "0");
        return;
    }
    if (c->error) return;
    if (!strcmp(k, "+") || !strcmp(k, "-") || !strcmp(k, "*") || !strcmp(k, "/")) {
        c->acc = atol(c->disp);
        c->op = k[0];
        c->fresh = 1;
        return;
    }
    if (!strcmp(k, "=")) {
        v = atol(c->disp);
        switch (c->op) {
        case '+': c->acc += v; break;
        case '-': c->acc -= v; break;
        case '*': c->acc *= v; break;
        case '/':
            if (v == 0) { strcpy(c->disp, "Error"); c->error = 1; return; }
            c->acc /= v;
            break;
        default: c->acc = v; break;
        }
        calc_setdisp(c, c->acc);
        c->op = 0;
        c->fresh = 1;
        return;
    }
    if (!strcmp(k, ".")) {
        if (c->fresh) { strcpy(c->disp, "0."); c->fresh = 0; }
        else if (!strchr(c->disp, '.') && strlen(c->disp) < 15)
            strcat(c->disp, ".");
        return;
    }
    if (k[0] >= '0' && k[0] <= '9') {
        if (c->fresh || !strcmp(c->disp, "0")) {
            c->disp[0] = k[0]; c->disp[1] = '\0';
            c->fresh = 0;
        } else if (strlen(c->disp) < 15) {
            strcat(c->disp, k);
        }
    }
}

static void calc_click(Window *w, int mx, int my, int btn)
{
    Calc *c = (Calc *)w->data;
    int i, x, y;
    static const char *keys[20] = {
        "7","8","9","/", "4","5","6","*", "1","2","3","-",
        "0",".","=","+", "C","C","C","C"
    };

    (void)btn;
    for (i = 0; i < 20; i++) {
        x = CLX(w) + 10 + (i % 4) * 42;
        y = CLY(w) + 40 + (i / 4) * 30;
        if (mx >= x && mx < x + 38 && my >= y && my < y + 26) {
            calc_press(c, keys[i]);
            return;
        }
    }
}

static void calc_key(Window *w, int k)
{
    Calc *c = (Calc *)w->data;
    char s[2];

    if (k == 13) { calc_press(c, "="); return; }
    if (k == 8) { calc_press(c, "C"); return; }
    if (k == '+' || k == '-' || k == '*' || k == '/') {
        s[0] = (char)k; s[1] = '\0';
        calc_press(c, s);
        return;
    }
    if (k >= '0' && k <= '9') { s[0] = (char)k; s[1] = '\0'; calc_press(c, s); return; }
    if (k == '.') calc_press(c, ".");
}

static void calc_close(Window *w)
{
    free(w->data);
}

/* ------------------------------------------------------------------ */
/* Clock                                                              */
/* ------------------------------------------------------------------ */

typedef struct {
    int last_sec;
} Clock;

static const signed char sin60[60] = {
       0,   10,   21,   31,   41,   50,   59,   67,   74,   81,
      87,   91,   95,   98,   99,  100,   99,   98,   95,   91,
      87,   81,   74,   67,   59,   50,   41,   31,   21,   10,
       0,  -10,  -21,  -31,  -41,  -50,  -59,  -67,  -74,  -81,
     -87,  -91,  -95,  -98,  -99, -100,  -99,  -98,  -95,  -91,
     -87,  -81,  -74,  -67,  -59,  -50,  -41,  -31,  -21,  -10,
};
static const signed char cos60[60] = {
     100,   99,   98,   95,   91,   87,   81,   74,   67,   59,
      50,   41,   31,   21,   10,    0,  -10,  -21,  -31,  -41,
     -50,  -59,  -67,  -74,  -81,  -87,  -91,  -95,  -98,  -99,
    -100,  -99,  -98,  -95,  -91,  -87,  -81,  -74,  -67,  -59,
     -50,  -41,  -31,  -21,  -10,    0,   10,   21,   31,   41,
      50,   59,   67,   74,   81,   87,   91,   95,   98,   99,
};

static void clock_draw(Window *w)
{
    struct dostime_t t;
    int cx, cy, i, x, y, idx;
    char buf[20];

    (void)w;
    _dos_gettime(&t);
    cx = CLX(w) + CLW(w) / 2;
    cy = CLY(w) + 70;
    gfx_fill(CLX(w), CLY(w), CLW(w), CLH(w), C_WHITE);
    gfx_circle(cx, cy, 58, C_BLACK);
    gfx_circle(cx, cy, 57, C_BLACK);
    for (i = 0; i < 12; i++) {
        idx = i * 5;
        x = cx + 52 * sin60[idx] / 100;
        y = cy - 52 * cos60[idx] / 100;
        gfx_pixel(x, y, C_BLACK);
        gfx_pixel(x + 1, y, C_BLACK);
    }
    idx = ((t.hour % 12) * 5 + t.minute / 12) % 60;
    gfx_line(cx, cy, cx + 28 * sin60[idx] / 100, cy - 28 * cos60[idx] / 100, C_BLUE);
    idx = t.minute % 60;
    gfx_line(cx, cy, cx + 44 * sin60[idx] / 100, cy - 44 * cos60[idx] / 100, C_BLACK);
    idx = t.second % 60;
    gfx_line(cx, cy, cx + 48 * sin60[idx] / 100, cy - 48 * cos60[idx] / 100, C_RED);
    sprintf(buf, "%02u:%02u:%02u", (unsigned)t.hour, (unsigned)t.minute, (unsigned)t.second);
    gfx_text_center(CLX(w), CLY(w) + 140, CLW(w), buf, C_BLACK, C_WHITE);
}

static void clock_tick(Window *w)
{
    Clock *c = (Clock *)w->data;
    struct dostime_t t;

    _dos_gettime(&t);
    if (t.second != c->last_sec) {
        c->last_sec = t.second;
        mouse_show(0);
        clock_draw(w);
        gfx_flush();
        mouse_show(1);
    }
}

static void clock_close(Window *w)
{
    free(w->data);
}

/* ------------------------------------------------------------------ */
/* File Manager                                                       */
/* ------------------------------------------------------------------ */

typedef struct {
    char path[128];
    char name[64][13];
    unsigned long size[64];
    unsigned char attr[64];
    int count;
    int sel;
    int top;
} Files;

static void files_load(Files *f)
{
    struct find_t ff;
    char pattern[160];
    int rc;
    unsigned long n;

    f->count = 0;
    f->sel = 0;
    f->top = 0;
    sprintf(pattern, "%s\\*.*", f->path);
    rc = _dos_findfirst(pattern, _A_NORMAL | _A_SUBDIR, &ff);
    while (rc == 0 && f->count < 64) {
        strncpy(f->name[f->count], ff.name, 12);
        f->name[f->count][12] = '\0';
        f->attr[f->count] = ff.attrib;
        n = ff.size;
        f->size[f->count] = n;
        f->count++;
        rc = _dos_findnext(&ff);
    }
}

static void files_draw(Window *w)
{
    Files *f = (Files *)w->data;
    int i, y;
    char buf[80];

    gfx_fill(CLX(w), CLY(w), CLW(w), CLH(w), C_WHITE);
    gfx_fill(CLX(w) + 4, CLY(w) + 4, CLW(w) - 8, 16, C_LGRAY);
    gfx_rect(CLX(w) + 4, CLY(w) + 4, CLW(w) - 8, 16, C_DGRAY);
    gfx_text(CLX(w) + 8, CLY(w) + 8, f->path, C_BLACK, C_LGRAY);

    gfx_text(CLX(w) + 8, CLY(w) + 24, "Name", C_BLACK, C_WHITE);
    gfx_text(CLX(w) + 168, CLY(w) + 24, "Size", C_BLACK, C_WHITE);
    gfx_hline(CLX(w) + 4, CLY(w) + 34, CLW(w) - 8, C_DGRAY);

    for (i = f->top; i < f->count && i < f->top + 16; i++) {
        y = CLY(w) + 38 + (i - f->top) * 12;
        if (i == f->sel) {
            gfx_fill(CLX(w) + 4, y - 2, CLW(w) - 8, 12, C_BLUE);
            gfx_text(CLX(w) + 8, y, f->name[i], C_WHITE, C_BLUE);
            if (f->attr[i] & _A_SUBDIR)
                gfx_text(CLX(w) + 168, y, "<DIR>", C_WHITE, C_BLUE);
            else {
                sprintf(buf, "%lu", f->size[i]);
                gfx_text(CLX(w) + 168, y, buf, C_WHITE, C_BLUE);
            }
        } else {
            gfx_text(CLX(w) + 8, y, f->name[i], C_BLACK, C_WHITE);
            if (f->attr[i] & _A_SUBDIR)
                gfx_text(CLX(w) + 168, y, "<DIR>", C_BLACK, C_WHITE);
            else {
                sprintf(buf, "%lu", f->size[i]);
                gfx_text(CLX(w) + 168, y, buf, C_BLACK, C_WHITE);
            }
        }
    }
}

static void files_enter(Window *w)
{
    Files *f = (Files *)w->data;
    char next[160];

    if (f->sel < 0 || f->sel >= f->count)
        return;
    if (!strcmp(f->name[f->sel], "."))
        return;
    if (f->attr[f->sel] & _A_SUBDIR) {
        if (!strcmp(f->name[f->sel], "..")) {
            char *p = strrchr(f->path, '\\');
            if (p && p != f->path) *p = '\0';
            else strcpy(f->path, "C:\\");
        } else {
            sprintf(next, "%s\\%s", f->path, f->name[f->sel]);
            strncpy(f->path, next, sizeof f->path - 1);
            f->path[sizeof f->path - 1] = '\0';
        }
        files_load(f);
    }
}

static void files_click(Window *w, int mx, int my, int btn)
{
    Files *f = (Files *)w->data;
    int i, y;

    (void)btn;
    for (i = f->top; i < f->count && i < f->top + 16; i++) {
        y = CLY(w) + 38 + (i - f->top) * 12;
        if (my >= y - 2 && my < y + 10) {
            f->sel = i;
            if (clock() - last_click < CLOCKS_PER_SEC / 2)
                files_enter(w);
            last_click = clock();
            return;
        }
    }
}

static void files_key(Window *w, int k)
{
    Files *f = (Files *)w->data;

    if (k == 0x148) { if (f->sel > 0) f->sel--; }
    else if (k == 0x150) { if (f->sel + 1 < f->count) f->sel++; }
    else if (k == 13) files_enter(w);
    else if (k == 8) {
        char *p = strrchr(f->path, '\\');
        if (p && p != f->path) *p = '\0';
        else strcpy(f->path, "C:\\");
        files_load(f);
    }
    if (f->sel < f->top) f->top = f->sel;
    if (f->sel >= f->top + 16) f->top = f->sel - 15;
}

static void files_close(Window *w)
{
    free(w->data);
}

/* ------------------------------------------------------------------ */
/* Minesweeper                                                        */
/* ------------------------------------------------------------------ */

#define MW 9
#define MH 9
#define MINES 10

typedef struct {
    int mine[MW][MH];
    int open[MW][MH];
    int flag[MW][MH];
    int state;          /* 0 play, 1 win, 2 lose */
    int flags;
    int revealed;
} Mine;

static void mine_reset(Mine *m)
{
    int i, j, n;

    memset(m, 0, sizeof *m);
    for (n = 0; n < MINES; ) {
        i = rand() % MW;
        j = rand() % MH;
        if (!m->mine[i][j]) { m->mine[i][j] = 1; n++; }
    }
}

static int mine_count(Mine *m, int x, int y)
{
    int i, j, n = 0;

    for (i = x - 1; i <= x + 1; i++)
        for (j = y - 1; j <= y + 1; j++)
            if (i >= 0 && i < MW && j >= 0 && j < MH && m->mine[i][j])
                n++;
    return n;
}

static void mine_reveal(Mine *m, int x, int y)
{
    int i, j;

    if (x < 0 || x >= MW || y < 0 || y >= MH)
        return;
    if (m->open[x][y] || m->flag[x][y])
        return;
    m->open[x][y] = 1;
    m->revealed++;
    if (m->mine[x][y]) { m->state = 2; return; }
    if (mine_count(m, x, y) == 0) {
        for (i = x - 1; i <= x + 1; i++)
            for (j = y - 1; j <= y + 1; j++)
                if (i != x || j != y)
                    mine_reveal(m, i, j);
    }
}

static void mine_draw(Window *w)
{
    Mine *m = (Mine *)w->data;
    int i, j, x, y;
    char buf[16];

    gfx_fill(CLX(w), CLY(w), CLW(w), CLH(w), C_LGRAY);
    gfx_fill(CLX(w) + 8, CLY(w) + 8, CLW(w) - 16, 24, C_WHITE);
    gfx_rect(CLX(w) + 8, CLY(w) + 8, CLW(w) - 16, 24, C_DGRAY);
    sprintf(buf, "Mines: %d", MINES - m->flags);
    gfx_text(CLX(w) + 12, CLY(w) + 16, buf, C_BLACK, C_WHITE);

    button(CLX(w) + CLW(w) - 40, CLY(w) + 10, 24, 20, m->state == 2 ? "X" : ":)",
           m->state == 2);

    for (i = 0; i < MW; i++) {
        for (j = 0; j < MH; j++) {
            x = CLX(w) + 18 + i * 18;
            y = CLY(w) + 44 + j * 18;
            if (m->open[i][j]) {
                gfx_fill(x, y, 16, 16, C_WHITE);
                gfx_rect(x, y, 16, 16, C_DGRAY);
                if (m->mine[i][j]) {
                    gfx_circle(x + 8, y + 8, 4, C_RED);
                } else {
                    int n = mine_count(m, i, j);
                    if (n) {
                        sprintf(buf, "%d", n);
                        gfx_text(x + 4, y + 4, buf, n == 1 ? C_BLUE : (n == 2 ? C_GREEN : C_RED), C_WHITE);
                    }
                }
            } else {
                bevel(x, y, 16, 16, 1);
                if (m->flag[i][j]) {
                    gfx_fill(x + 6, y + 4, 4, 8, C_RED);
                    gfx_vline(x + 5, y + 4, 7, C_BLACK);
                    gfx_hline(x + 4, y + 12, 8, C_BLACK);
                }
            }
        }
    }
    if (m->state == 1)
        gfx_text(CLX(w) + 12, CLY(w) + CLH(w) - 16, "You win!", C_BLUE, C_LGRAY);
    else if (m->state == 2)
        gfx_text(CLX(w) + 12, CLY(w) + CLH(w) - 16, "Boom. Click :)", C_RED, C_LGRAY);
}

static void mine_click(Window *w, int mx, int my, int btn)
{
    Mine *m = (Mine *)w->data;
    int i, j, x, y;

    if (mx >= CLX(w) + CLW(w) - 40 && mx < CLX(w) + CLW(w) - 16 &&
        my >= CLY(w) + 10 && my < CLY(w) + 30) {
        mine_reset(m);
        return;
    }
    if (m->state)
        return;
    for (i = 0; i < MW; i++) {
        for (j = 0; j < MH; j++) {
            x = CLX(w) + 18 + i * 18;
            y = CLY(w) + 44 + j * 18;
            if (mx >= x && mx < x + 16 && my >= y && my < y + 16) {
                if (btn & 2) {
                    if (!m->open[i][j]) {
                        m->flag[i][j] = !m->flag[i][j];
                        m->flags += m->flag[i][j] ? 1 : -1;
                    }
                } else if (!m->flag[i][j]) {
                    mine_reveal(m, i, j);
                    if (m->state == 0 && m->revealed == MW * MH - MINES)
                        m->state = 1;
                }
                return;
            }
        }
    }
}

static void mine_close(Window *w)
{
    free(w->data);
}

/* ------------------------------------------------------------------ */
/* About                                                              */
/* ------------------------------------------------------------------ */

static void about_draw(Window *w)
{
    gfx_fill(CLX(w), CLY(w), CLW(w), CLH(w), C_WHITE);
    gfx_circle(CLX(w) + 40, CLY(w) + 40, 24, C_BLUE);
    gfx_text_center(CLX(w) + 16, CLY(w) + 36, 48, "FC", C_WHITE, C_BLUE);
    gfx_text(CLX(w) + 80, CLY(w) + 16, "FreeCAS Desktop 1.0", C_BLUE, C_WHITE);
    gfx_text(CLX(w) + 80, CLY(w) + 32, "Free Compute Architectural System", C_BLACK, C_WHITE);
    gfx_text(CLX(w) + 80, CLY(w) + 48, "Running on FreeDOS", C_BLACK, C_WHITE);
    gfx_hline(CLX(w) + 12, CLY(w) + 80, CLW(w) - 24, C_DGRAY);
    gfx_text(CLX(w) + 12, CLY(w) + 90, "Canyon Lake Labs, 2026", C_BLACK, C_WHITE);
    gfx_text(CLX(w) + 12, CLY(w) + 106, "CLL-2.0. Not open source.", C_BLACK, C_WHITE);
    gfx_text(CLX(w) + 12, CLY(w) + 130, "VGA mode 12h, 640x480, 16 colours.", C_DGRAY, C_WHITE);
}

/* ------------------------------------------------------------------ */
/* app launcher                                                       */
/* ------------------------------------------------------------------ */

static void open_app(int app)
{
    int idx = win_index_by_id(app);
    Window *w;

    if (idx >= 0) {
        if (wins[idx].min) wins[idx].min = 0;
        win_focus(idx);
        return;
    }

    switch (app) {
    case APP_NOTEPAD:
        w = win_new(app, "Untitled - Notepad", 90, 70, 460, 300);
        if (!w) return;
        w->data = np_new();
        w->draw = np_draw;
        w->click = np_click;
        w->key = np_key;
        w->close = np_close;
        break;
    case APP_CALC:
        w = win_new(app, "Calculator", 180, 100, 196, 210);
        if (!w) return;
        w->data = malloc(sizeof(Calc));
        memset(w->data, 0, sizeof(Calc));
        ((Calc *)w->data)->fresh = 1;
        strcpy(((Calc *)w->data)->disp, "0");
        w->draw = calc_draw;
        w->click = calc_click;
        w->key = calc_key;
        w->close = calc_close;
        break;
    case APP_CLOCK:
        w = win_new(app, "Clock", 220, 90, 170, 180);
        if (!w) return;
        w->data = malloc(sizeof(Clock));
        memset(w->data, 0, sizeof(Clock));
        w->draw = clock_draw;
        w->tick = clock_tick;
        w->close = clock_close;
        break;
    case APP_FILES:
        w = win_new(app, "File Manager", 40, 50, 460, 310);
        if (!w) return;
        w->data = malloc(sizeof(Files));
        memset(w->data, 0, sizeof(Files));
        strcpy(((Files *)w->data)->path, "C:\\");
        files_load((Files *)w->data);
        w->draw = files_draw;
        w->click = files_click;
        w->key = files_key;
        w->close = files_close;
        break;
    case APP_MINE:
        w = win_new(app, "Minesweeper", 120, 80, 196, 240);
        if (!w) return;
        w->data = malloc(sizeof(Mine));
        mine_reset((Mine *)w->data);
        w->draw = mine_draw;
        w->click = mine_click;
        w->close = mine_close;
        break;
    case APP_ABOUT:
        w = win_new(app, "About FreeCAS", 180, 120, 360, 220);
        if (!w) return;
        w->draw = about_draw;
        break;
    }
}

/* ------------------------------------------------------------------ */
/* input                                                              */
/* ------------------------------------------------------------------ */

static void handle_click(int mx, int my, int btn)
{
    int i, idx = -1;
    Window *w;

    if (menu_open) {
        menu_click(mx, my);
        return;
    }

    for (i = nwin - 1; i >= 0; i--) {
        if (wins[i].min)
            continue;
        w = &wins[i];
        if (mx >= w->x && mx < w->x + w->w && my >= w->y && my < w->y + w->h) {
            idx = i;
            break;
        }
    }

    if (idx < 0) {
        /* minimized icons */
        int x = 8;
        for (i = 0; i < nwin; i++) {
            if (!wins[i].min) continue;
            if (mx >= x && mx < x + 64 && my >= 430 && my < 480) {
                wins[i].min = 0;
                win_focus(i);
                return;
            }
            x += 96;
        }
        return;
    }

    w = &wins[idx];
    if (my < w->y + TITLE_H && my >= w->y) {
        if (btn & 1) {
            if (mx >= w->x + w->w - 20 && mx < w->x + w->w - 5) {
                drag_idx = -1;
                win_close(idx);
                return;
            }
            if (mx >= w->x + w->w - 40 && mx < w->x + w->w - 25) {
                drag_idx = -1;
                w->min = 1;
                win_focus(idx);
                return;
            }
            win_focus(idx);
            drag_idx = active;
            drag_dx = mx - wins[active].x;
            drag_dy = my - wins[active].y;
            return;
        }
        win_focus(idx);
        return;
    }

    drag_idx = -1;
    win_focus(idx);
    w = &wins[nwin - 1];
    if (w->click)
        w->click(w, mx, my, btn);
}

static void handle_key(int k)
{
    Window *w;

    if (menu_open && k == 27) { menu_open = 0; return; }
    if (nwin == 0) return;
    w = &wins[nwin - 1];
    if (w->key)
        w->key(w, k);
}

static void tick_all(void)
{
    int i;

    for (i = 0; i < nwin; i++)
        if (wins[i].tick && !wins[i].min)
            wins[i].tick(&wins[i]);
}

int main(void)
{
    int mx, my, btn, lastbtn = 0;
    Window *pm;

    srand((unsigned)time((time_t *)0));
    gfx_init();
    mouse_init();
    mouse_show(1);

    pm = win_new(APP_PM, "Program Manager", 10, 26, 620, 420);
    if (pm) {
        pm->draw = pm_draw;
        pm->click = pm_click;
        pm->key = pm_key;
    }

    redraw();

    while (running) {
        mouse_get(&mx, &my, &btn);

        if (key_pressed()) {
            int k = key_read();
            handle_key(k);
            redraw();
        }
        if ((btn & 1) && !(lastbtn & 1)) {
            handle_click(mx, my, 1);
            redraw();
        }
        if ((btn & 2) && !(lastbtn & 2)) {
            handle_click(mx, my, 2);
            redraw();
        }
        if (drag_idx >= 0 && (btn & 1) && drag_idx < nwin) {
            int nx = mx - drag_dx;
            int ny = my - drag_dy;
            if (nx < 0) nx = 0;
            if (ny < 0) ny = 0;
            if (nx + wins[drag_idx].w > SCREEN_W) nx = SCREEN_W - wins[drag_idx].w;
            if (ny + wins[drag_idx].h > SCREEN_H) ny = SCREEN_H - wins[drag_idx].h;
            if (nx != wins[drag_idx].x || ny != wins[drag_idx].y) {
                wins[drag_idx].x = nx;
                wins[drag_idx].y = ny;
                redraw();
            }
        }
        if (!(btn & 1))
            drag_idx = -1;

        tick_all();
        delay(10);
        lastbtn = btn;
    }

    gfx_shutdown();
    return 0;
}
