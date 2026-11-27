/*
 * FreeCAS Software - DOS commands
 * Copyright (c) 2026 Canyon Lake Labs.
 * SPDX-License-Identifier: LicenseRef-CLL-2.0
 */

#include <conio.h>
#include <ctype.h>
#include <direct.h>
#include <dos.h>
#include <stdio.h>
#include <string.h>
#include "freecas.h"

static void err(const char *msg)
{
    cprintf("%s\r\n", msg);
}

static void cmd_help(void)
{
    cprintf("FreeCAS Software " FC_VERSION " commands\r\n");
    cprintf("  HELP            this list\r\n");
    cprintf("  VER             shell and DOS version\r\n");
    cprintf("  CLS             clear the screen\r\n");
    cprintf("  ECHO text       print text\r\n");
    cprintf("  DIR [pattern]   list files and directories\r\n");
    cprintf("  CD [path]       show or change the current directory\r\n");
    cprintf("  TYPE file       print a text file\r\n");
    cprintf("  DATE            show the date\r\n");
    cprintf("  TIME            show the time\r\n");
    cprintf("  ABOUT           license and credits\r\n");
    cprintf("  EXIT            return to FreeCOM\r\n");
}

static void cmd_ver(void)
{
    union REGS r;

    r.h.ah = 0x30;
    intdos(&r, &r);

    cprintf("FreeCAS Software [Version " FC_VERSION "]\r\n");
    cprintf("DOS version %u.%02u\r\n", (unsigned)r.h.al, (unsigned)r.h.ah);
}

static void cmd_date(void)
{
    struct dosdate_t d;

    _dos_getdate(&d);
    cprintf("Current date is %02u-%02u-%04u\r\n",
            (unsigned)d.month, (unsigned)d.day, (unsigned)d.year);
}

static void cmd_time(void)
{
    struct dostime_t t;

    _dos_gettime(&t);
    cprintf("Current time is %02u:%02u:%02u\r\n",
            (unsigned)t.hour, (unsigned)t.minute, (unsigned)t.second);
}

static void cmd_about(void)
{
    cprintf("FreeCAS Software " FC_VERSION "\r\n");
    cprintf("(C) 2026 Canyon Lake Labs.\r\n");
    cprintf("Licensed under the Canyon Lake Labs License 2.0.\r\n");
    cprintf("Not open source. See LICENSE in the source repository.\r\n");
    cprintf("\r\n");
    cprintf("Runs on FreeDOS. FreeDOS is GPLv2, by the FreeDOS project.\r\n");
    cprintf("This program contains no FreeDOS code.\r\n");
}

static void cmd_cd(const char *arg)
{
    char cwd[FC_MAXLINE];

    if (*arg == '\0') {
        fc_drivepath(cwd, sizeof cwd);
        cprintf("%s\r\n", cwd);
        return;
    }

    /* "C:" switches drive without changing directory. */
    if (arg[1] == ':' && arg[2] == '\0') {
        if (_chdrive(toupper((unsigned char)arg[0]) - 'A' + 1) != 0)
            err("Invalid drive");
        return;
    }

    if (chdir(arg) != 0) {
        err("Invalid directory");
        return;
    }

    /* "D:\DIR" changes D:'s directory; also switch to D:. */
    if (arg[1] == ':')
        _chdrive(toupper((unsigned char)arg[0]) - 'A' + 1);
}

static void fmt_date(unsigned d, char *out)
{
    unsigned y = 1980 + ((d >> 9) & 0x7F);
    unsigned m = (d >> 5) & 0x0F;
    unsigned day = d & 0x1F;

    sprintf(out, "%04u-%02u-%02u", y, m, day);
}

static void fmt_time(unsigned t, char *out)
{
    unsigned h = (t >> 11) & 0x1F;
    unsigned m = (t >> 5) & 0x3F;
    unsigned s = (t & 0x1F) * 2;

    sprintf(out, "%02u:%02u:%02u", h, m, s);
}

static void cmd_dir(const char *arg)
{
    char pattern[FC_MAXLINE];
    char cwd[FC_MAXLINE];
    char dstr[16], tstr[16];
    struct find_t ff;
    unsigned rc;
    unsigned files = 0, dirs = 0;
    unsigned long bytes = 0;
    int n;

    if (*arg == '\0') {
        strcpy(pattern, "*.*");
    } else {
        strncpy(pattern, arg, FC_MAXLINE - 1);
        pattern[FC_MAXLINE - 1] = '\0';

        if (strchr(pattern, '*') == (char *)0 &&
            strchr(pattern, '?') == (char *)0) {
            if (_dos_findfirst(pattern, _A_SUBDIR, &ff) == 0) {
                n = (int)strlen(pattern);
                if (n > 0 && pattern[n - 1] != '\\')
                    strcat(pattern, "\\");
                strcat(pattern, "*.*");
            }
        }
    }

    fc_drivepath(cwd, sizeof cwd);

    cprintf("\r\n Directory of %s\r\n\r\n", cwd);

    rc = _dos_findfirst(pattern, _A_NORMAL | _A_SUBDIR, &ff);
    while (rc == 0) {
        fmt_date(ff.wr_date, dstr);
        fmt_time(ff.wr_time, tstr);

        if (ff.attrib & _A_SUBDIR) {
            dirs++;
            cprintf("%-12s %10s  %s %s\r\n", ff.name, "<DIR>", dstr, tstr);
        } else {
            files++;
            bytes += ff.size;
            cprintf("%-12s %10lu  %s %s\r\n",
                    ff.name, ff.size, dstr, tstr);
        }

        rc = _dos_findnext(&ff);
    }

    cprintf("\r\n     %u file(s)   %lu bytes\r\n", files, bytes);
    cprintf("     %u dir(s)\r\n", dirs);
}

static void cmd_type(const char *arg)
{
    FILE *f;
    int c, prev;

    if (*arg == '\0') {
        err("Syntax: TYPE file");
        return;
    }

    f = fopen(arg, "rb");
    if (f == (FILE *)0) {
        err("File not found");
        return;
    }

    prev = '\n';
    while ((c = fgetc(f)) != EOF) {
        if (c == '\n' && prev != '\r')
            putch('\r');
        putch(c);
        prev = c;
    }
    fclose(f);

    if (prev != '\n') {
        putch('\r');
        putch('\n');
    }
}

int fc_execute(char *line)
{
    char up[FC_MAXLINE];
    char *p, *cmd, *arg;
    int i;

    p = line;
    while (*p == ' ' || *p == '\t')
        p++;
    if (*p == '\0')
        return 1;

    cmd = p;
    while (*p != '\0' && *p != ' ' && *p != '\t')
        p++;
    if (*p != '\0') {
        *p = '\0';
        arg = p + 1;
        while (*arg == ' ' || *arg == '\t')
            arg++;
    } else {
        arg = p;
    }

    for (i = 0; cmd[i] != '\0' && i < FC_MAXLINE - 1; i++)
        up[i] = (char)toupper((unsigned char)cmd[i]);
    up[i] = '\0';

    if (strcmp(up, "EXIT") == 0 || strcmp(up, "QUIT") == 0)
        return 0;
    else if (strcmp(up, "HELP") == 0 || strcmp(up, "?") == 0)
        cmd_help();
    else if (strcmp(up, "VER") == 0)
        cmd_ver();
    else if (strcmp(up, "CLS") == 0)
        fc_clrscr();
    else if (strcmp(up, "ECHO") == 0) {
        cputs(arg);
        cputs("\r\n");
    }
    else if (strcmp(up, "CD") == 0 || strcmp(up, "CHDIR") == 0)
        cmd_cd(arg);
    else if (strcmp(up, "DIR") == 0)
        cmd_dir(arg);
    else if (strcmp(up, "TYPE") == 0)
        cmd_type(arg);
    else if (strcmp(up, "DATE") == 0)
        cmd_date();
    else if (strcmp(up, "TIME") == 0)
        cmd_time();
    else if (strcmp(up, "ABOUT") == 0)
        cmd_about();
    else {
        cprintf("Bad command or file name: %s\r\n", cmd);
    }

    return 1;
}
