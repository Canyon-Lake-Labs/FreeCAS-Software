/*
 * FreeCAS Desktop - VGA mode 12h graphics layer
 * Copyright (c) 2026 Canyon Lake Labs.
 * SPDX-License-Identifier: LicenseRef-CLL-2.0
 *
 * Mode 12h is 640x480, 16 colours, four bit planes. All drawing goes to a
 * planar RAM back buffer; gfx_flush() copies each plane to the VGA window.
 * This avoids read-modify-write games with the VGA latches.
 */

#include <malloc.h>
#include <conio.h>
#include <dos.h>
#include <stdlib.h>
#include <string.h>
#include "gfx.h"

#define PLANE_BYTES 38400L

static unsigned char far *planes[4];
static unsigned char far *vram = (unsigned char far *)MK_FP(0xA000, 0x0000);
static unsigned char far *romfont = (unsigned char far *)MK_FP(0xF000, 0xFA6E);

#define VGA_GC      0x3CE
#define VGA_SEQ     0x3C4

static void wr_gc(int index, int value)
{
    outpw(VGA_GC, (unsigned)((value << 8) | index));
}

void gfx_init(void)
{
    union REGS r;
    int p;

    r.h.ah = 0x00;
    r.h.al = 0x12;                   /* 640x480x16 */
    int86(0x10, &r, &r);

    for (p = 0; p < 4; p++) {
        planes[p] = (unsigned char far *)malloc((size_t)PLANE_BYTES);
        if (planes[p] == (unsigned char far *)0) {
            r.h.ah = 0x00;
            r.h.al = 0x03;
            int86(0x10, &r, &r);
            cputs("FreeCAS: not enough memory for the desktop.\r\n");
            exit(1);
        }
        memset(planes[p], 0, (size_t)PLANE_BYTES);
    }

    /* CPU data goes straight to the planes during the blit. */
    wr_gc(0x00, 0x00);               /* Set/Reset = 0 */
    wr_gc(0x01, 0x00);               /* Set/Reset disabled */
    wr_gc(0x03, 0x00);               /* no rotate */
    wr_gc(0x05, 0x00);               /* write mode 0 */
    wr_gc(0x08, 0xFF);               /* bit mask all */
    outpw(VGA_SEQ, 0x0F02);          /* map mask: all planes */
}

void gfx_shutdown(void)
{
    union REGS r;
    int p;

    for (p = 0; p < 4; p++) {
        if (planes[p])
            free(planes[p]);
        planes[p] = (unsigned char far *)0;
    }
    r.h.ah = 0x00;
    r.h.al = 0x03;
    int86(0x10, &r, &r);
}

void gfx_flush(void)
{
    int p;

    for (p = 0; p < 4; p++) {
        outpw(VGA_SEQ, (unsigned)(((1 << p) << 8) | 0x02));
        memcpy(vram, planes[p], (size_t)PLANE_BYTES);
    }
    outpw(VGA_SEQ, 0x0F02);
}

void gfx_clear(int color)
{
    gfx_fill(0, 0, SCREEN_W, SCREEN_H, color);
}

void gfx_fill(int x, int y, int w, int h, int color)
{
    int x2, y2, b, b0, b1, p;
    unsigned char m, m0, m1;

    if (w <= 0 || h <= 0)
        return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCREEN_W) w = SCREEN_W - x;
    if (y + h > SCREEN_H) h = SCREEN_H - y;
    if (w <= 0 || h <= 0)
        return;

    x2 = x + w - 1;
    y2 = y + h - 1;
    b0 = x >> 3;
    b1 = x2 >> 3;
    m0 = (unsigned char)(0xFF >> (x & 7));
    m1 = (unsigned char)(0xFF << (7 - (x2 & 7)));

    for (; y <= y2; y++) {
        for (b = b0; b <= b1; b++) {
            int off = y * 80 + b;
            m = 0xFF;
            if (b == b0) m &= m0;
            if (b == b1) m &= m1;
            for (p = 0; p < 4; p++) {
                if (color & (1 << p))
                    planes[p][off] |= m;
                else
                    planes[p][off] &= (unsigned char)~m;
            }
        }
    }
}

void gfx_pixel(int x, int y, int color)
{
    int off, p;
    unsigned char bit;

    if (x < 0 || y < 0 || x >= SCREEN_W || y >= SCREEN_H)
        return;
    off = y * 80 + (x >> 3);
    bit = (unsigned char)(0x80 >> (x & 7));
    for (p = 0; p < 4; p++) {
        if (color & (1 << p))
            planes[p][off] |= bit;
        else
            planes[p][off] &= (unsigned char)~bit;
    }
}

void gfx_hline(int x, int y, int w, int color)
{
    gfx_fill(x, y, w, 1, color);
}

void gfx_vline(int x, int y, int h, int color)
{
    gfx_fill(x, y, 1, h, color);
}

void gfx_rect(int x, int y, int w, int h, int color)
{
    gfx_hline(x, y, w, color);
    gfx_hline(x, y + h - 1, w, color);
    gfx_vline(x, y, h, color);
    gfx_vline(x + w - 1, y, h, color);
}

void gfx_line(int x0, int y0, int x1, int y1, int color)
{
    int dx = abs(x1 - x0);
    int sx = (x0 < x1) ? 1 : -1;
    int dy = -abs(y1 - y0);
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx + dy;
    int e2;

    for (;;) {
        gfx_pixel(x0, y0, color);
        if (x0 == x1 && y0 == y1)
            break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void gfx_circle(int cx, int cy, int r, int color)
{
    int x = 0;
    int y = r;
    int d = 3 - 2 * r;

    while (x <= y) {
        gfx_pixel(cx + x, cy + y, color);
        gfx_pixel(cx - x, cy + y, color);
        gfx_pixel(cx + x, cy - y, color);
        gfx_pixel(cx - x, cy - y, color);
        gfx_pixel(cx + y, cy + x, color);
        gfx_pixel(cx - y, cy + x, color);
        gfx_pixel(cx + y, cy - x, color);
        gfx_pixel(cx - y, cy - x, color);
        if (d < 0)
            d += 4 * x + 6;
        else {
            d += 4 * (x - y) + 10;
            y--;
        }
        x++;
    }
}

static void gfx_char(int x, int y, unsigned char ch, int fg, int bg)
{
    unsigned char bits;
    int row, col, start, len;

    (void)bg;
    if (x < 0 || y < 0 || x > SCREEN_W - 8 || y > SCREEN_H - 8)
        return;
    if (ch >= 128)
        ch = '?';

    for (row = 0; row < 8; row++) {
        bits = romfont[(unsigned)ch * 8 + row];
        col = 0;
        while (col < 8) {
            if (bits & (0x80 >> col)) {
                start = col;
                while (col < 8 && (bits & (0x80 >> col)))
                    col++;
                len = col - start;
                gfx_fill(x + start, y + row, len, 1, fg);
            } else {
                col++;
            }
        }
    }
}
void gfx_textn(int x, int y, const char *s, int n, int fg, int bg)
{
    int i;


    for (i = 0; i < n && s[i] != '\0'; i++) {
        if (s[i] == '\n') {
            x = 0;
            y += 8;
            continue;
        }
        gfx_char(x, y, (unsigned char)s[i], fg, bg);
        x += 8;
    }
}

void gfx_text(int x, int y, const char *s, int fg, int bg)
{
    gfx_textn(x, y, s, (int)strlen(s), fg, bg);
}

int gfx_text_width(const char *s)
{
    return (int)strlen(s) * 8;
}

void gfx_text_center(int x, int y, int w, const char *s, int fg, int bg)
{
    int tw = gfx_text_width(s);
    gfx_text(x + (w - tw) / 2, y, s, fg, bg);
}

int mouse_init(void)
{
    union REGS r;

    r.x.ax = 0x0000;
    int86(0x33, &r, &r);
    return r.x.ax != 0;
}

void mouse_get(int *x, int *y, int *buttons)
{
    union REGS r;

    r.x.ax = 0x0003;
    int86(0x33, &r, &r);
    if (buttons)
        *buttons = r.x.bx;
    if (x)
        *x = r.x.cx;
    if (y)
        *y = r.x.dx;
}

void mouse_show(int on)
{
    union REGS r;

    r.x.ax = on ? 0x0001 : 0x0002;
    int86(0x33, &r, &r);
}

int key_pressed(void)
{
    return kbhit();
}

int key_read(void)
{
    int c = getch();
    if (c == 0)
        return 0x100 | getch();
    return c;
}
