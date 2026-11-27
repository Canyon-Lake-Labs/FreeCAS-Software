/*
 * FreeCAS Software - line editor, prompt, and screen control
 * Copyright (c) 2026 Canyon Lake Labs.
 * SPDX-License-Identifier: LicenseRef-CLL-2.0
 *
 * OpenWatcom's conio.h has no colours or cursor positioning, so the screen is
 * cleared through BIOS INT 10h and the line is redrawn with CR + backspaces.
 */

#include <conio.h>
#include <direct.h>
#include <dos.h>
#include <stdio.h>
#include <string.h>
#include "freecas.h"

static char hist[FC_HISTORY][FC_MAXLINE];
static int  hist_count = 0;
static char prompt[FC_MAXLINE];

void fc_clrscr(void)
{
    union REGS r;

    r.h.ah = 0x00;          /* set video mode */
    r.h.al = 0x03;          /* 80x25 16-colour text */
    int86(0x10, &r, &r);
}

void fc_drivepath(char *out, int max)
{
    char cwd[FC_MAXLINE];

    if (_getcwd(cwd, sizeof cwd) == (char *)0)
        strcpy(cwd, "\\");

    if (cwd[0] != '\0' && cwd[1] == ':') {
        strncpy(out, cwd, max - 1);
        out[max - 1] = '\0';
    } else {
        sprintf(out, "%c:%s", (char)('A' + _getdrive() - 1), cwd);
    }
}

void fc_prompt(void)
{
    char path[FC_MAXLINE];

    fc_drivepath(path, sizeof path);
    sprintf(prompt, "%s>", path);
    cputs(prompt);
}

static void add_history(const char *s)
{
    int i;

    if (hist_count > 0 && strcmp(hist[hist_count - 1], s) == 0)
        return;

    if (hist_count == FC_HISTORY) {
        for (i = 1; i < FC_HISTORY; i++)
            strcpy(hist[i - 1], hist[i]);
        hist_count--;
    }

    strncpy(hist[hist_count], s, FC_MAXLINE - 1);
    hist[hist_count][FC_MAXLINE - 1] = '\0';
    hist_count++;
}

/* Repaint the prompt and line, erase any tail from the previous line, and
 * leave the cursor at the end of the new line. */
static void refresh(const char *s, int oldlen)
{
    int i, n;

    n = (int)strlen(s);
    putch('\r');
    cputs(prompt);
    cputs(s);

    for (i = n; i < oldlen; i++)
        putch(' ');
    for (i = n; i < oldlen; i++)
        putch('\b');
}

int fc_readline(char *buf, int max)
{
    int len = 0;
    int oldlen = 0;
    int c, k, hpos;

    hpos = hist_count;
    buf[0] = '\0';

    for (;;) {
        c = getch();

        if (c == 0 || c == 0xE0) {
            k = getch();
            if (k == 0x48) {                 /* up */
                if (hpos > 0) {
                    hpos--;
                    strncpy(buf, hist[hpos], max - 1);
                    buf[max - 1] = '\0';
                    refresh(buf, oldlen);
                    oldlen = len = (int)strlen(buf);
                }
            } else if (k == 0x50) {          /* down */
                if (hpos < hist_count) {
                    hpos++;
                    if (hpos == hist_count)
                        buf[0] = '\0';
                    else {
                        strncpy(buf, hist[hpos], max - 1);
                        buf[max - 1] = '\0';
                    }
                    refresh(buf, oldlen);
                    oldlen = len = (int)strlen(buf);
                }
            }
            continue;
        }

        if (c == 13) {                       /* enter */
            putch('\r');
            putch('\n');
            buf[len] = '\0';
            break;
        }

        if (c == 8) {                        /* backspace */
            if (len > 0) {
                len--;
                putch('\b');
                putch(' ');
                putch('\b');
            }
            continue;
        }

        if (c == 27) {                       /* esc: clear line */
            while (len > 0) {
                putch('\b');
                putch(' ');
                putch('\b');
                len--;
            }
            buf[0] = '\0';
            oldlen = 0;
            continue;
        }

        if (c == 3) {                        /* ctrl-c */
            cputs("^C\r\n");
            buf[0] = '\0';
            return 0;
        }

        if (c >= 32 && c < 127 && len < max - 1) {
            buf[len++] = (char)c;
            putch(c);
        }
    }

    buf[len] = '\0';
    if (len > 0)
        add_history(buf);
    return len;
}
