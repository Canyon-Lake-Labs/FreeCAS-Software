/*
 * FreeCAS Software - native DOS shell
 * Copyright (c) 2026 Canyon Lake Labs.
 * SPDX-License-Identifier: LicenseRef-CLL-2.0
 */

#include <conio.h>
#include "freecas.h"

void fc_banner(void)
{
    cputs("FreeCAS Software " FC_VERSION "\r\n");
    cputs("Free Compute Architectural System\r\n");
    cputs("(C) 2026 Canyon Lake Labs. CLL-2.0.\r\n");
    cputs("Running on FreeDOS.\r\n\r\n");
    cputs("Type HELP for commands, EXIT to return to FreeCOM.\r\n\r\n");
}

int main(void)
{
    char line[FC_MAXLINE];
    int len;

    fc_clrscr();
    fc_banner();

    for (;;) {
        fc_prompt();
        len = fc_readline(line, FC_MAXLINE);
        if (len == 0)
            continue;
        if (fc_execute(line) == 0)
            break;
    }

    cputs("\r\nReturning to FreeCOM...\r\n");
    return 0;
}
