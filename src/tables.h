/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the tables in the player's nice_2.dat of N.I.C.E. 2 (prices, prizes, sponsors, clips; layout: opennice, docs/formats.md, "nice_2.dat").
 * From opennice (game/tables.c, tables.h). Values come out in UTF-8; names of tables and columns are given as they stand in the file (Latin-1:
 * "Grundpr\xe4mie"). Knows no graphics, no driving. */
#ifndef TABLES_H
#define TABLES_H

int  tables_load(const char *nice2_dir);                  /* the folder of the installed game; 0 = no such file or not readable */
void tables_free(void);
int  table_rows(const char *table);                       /* 0 = no such table */
void table_text(const char *table, int row, const char *column, char *out, int size);      /* "" = not there */
double table_number(const char *table, int row, const char *column);      /* also with a decimal comma; within -1e9 .. 1e9, 0 = not there */
int  table_find(const char *table, const char *column, const char *value);                 /* row or -1; letters A to Z in either case */

#endif
