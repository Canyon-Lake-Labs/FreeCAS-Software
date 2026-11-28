/*
 * FreeCAS Desktop - VGA mode 12h graphics layer
 * Copyright (c) 2026 Canyon Lake Labs.
 * SPDX-License-Identifier: LicenseRef-CLL-2.0
 */

#ifndef GFX_H
#define GFX_H

#define SCREEN_W 640
#define SCREEN_H 480

#define C_BLACK      0
#define C_BLUE       1
#define C_GREEN      2
#define C_CYAN       3
#define C_RED        4
#define C_MAGENTA    5
#define C_BROWN      6
#define C_LGRAY      7
#define C_DGRAY      8
#define C_LBLUE      9
#define C_LGREEN    10
#define C_LCYAN     11
#define C_LRED      12
#define C_LMAGENTA  13
#define C_YELLOW    14
#define C_WHITE     15

void gfx_init(void);
void gfx_shutdown(void);
void gfx_flush(void);
void gfx_clear(int color);
void gfx_fill(int x, int y, int w, int h, int color);
void gfx_pixel(int x, int y, int color);
void gfx_hline(int x, int y, int w, int color);
void gfx_vline(int x, int y, int h, int color);
void gfx_rect(int x, int y, int w, int h, int color);
void gfx_line(int x0, int y0, int x1, int y1, int color);
void gfx_circle(int cx, int cy, int r, int color);
void gfx_text(int x, int y, const char *s, int fg, int bg);
void gfx_textn(int x, int y, const char *s, int n, int fg, int bg);
void gfx_text_center(int x, int y, int w, const char *s, int fg, int bg);
int  gfx_text_width(const char *s);

int  mouse_init(void);
void mouse_get(int *x, int *y, int *buttons);
void mouse_show(int on);

int  key_pressed(void);
int  key_read(void);

#endif
