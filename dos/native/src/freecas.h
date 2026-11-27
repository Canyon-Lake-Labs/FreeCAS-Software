/*
 * FreeCAS Software - native DOS shell
 * Copyright (c) 2026 Canyon Lake Labs.
 * SPDX-License-Identifier: LicenseRef-CLL-2.0
 *
 * This program is Canyon Lake Labs material. It is NOT part of FreeDOS and
 * contains no FreeDOS code. It runs on FreeDOS as a separate program.
 */

#ifndef FREECAS_H
#define FREECAS_H

#define FC_VERSION  "0.1"
#define FC_MAXLINE  128
#define FC_HISTORY  16

void fc_banner(void);
void fc_prompt(void);
void fc_clrscr(void);
void fc_drivepath(char *out, int max);
int  fc_readline(char *buf, int max);
int  fc_execute(char *line);

#endif
