/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the log beside the program: all it says goes there, and where it crashed. Ours. */
#ifndef LOG_H
#define LOG_H
/* From here on stdout and stderr go to that file. A program that this one starts (each race is one) writes on in the same file; else the file before is
 * kept as <path>.old. box: a crash also says so in a window. 0 = the file cannot be written, nothing has changed */
int log_open(const char *path, int box);
/* the settings, without folders */
void log_settings(const char *ini);
#endif
