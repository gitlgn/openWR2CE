/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see pages.h */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "pages.h"

enum { DEEP = 12, KNOWN = 64 };
static struct { const menu_leaf *p; int row; } g_pile[DEEP]; static int g_n;
static const menu_leaf *g_known[KNOWN]; static int g_nknown;

void pages_add(const menu_leaf *p) { int i; for (i = 0; i < g_nknown; i++) if (g_known[i] == p) return; if (g_nknown < KNOWN) g_known[g_nknown++] = p; }
int  pages_open(const menu_leaf *p) { if (g_n == DEEP) return 0; g_pile[g_n].p = p, g_pile[g_n++].row = 0; return 1; }
int  pages_named(const char *name) { int i; for (i = 0; i < g_nknown; i++) if (!strcmp(g_known[i]->name, name)) return pages_open(g_known[i]); return 0; }
void pages_say(char *to, int size, const char *format, ...) { va_list a; va_start(a, format), vsnprintf(to, (size_t)size, format, a), va_end(a); }
const menu_leaf *pages_top(void) { return g_n ? g_pile[g_n - 1].p : NULL; }
int *pages_row(void) { static int none; return g_n ? &g_pile[g_n - 1].row : &none; }
int  pages_back(void) { if (g_n && g_pile[--g_n].p->close) g_pile[g_n].p->close(); return g_n > 0; }
void pages_clear(void) { while (g_n) pages_back(); }
