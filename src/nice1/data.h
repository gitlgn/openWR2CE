/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - what n1track.c and n1car.c (from opennice, game/) need of opennice's data.h and of Windows, made by nice1.c. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>                                      /* first: with cl it has min and max already */
#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#endif
#ifndef min
#define min(a, b) ((a) < (b) ? (a) : (b))
#define max(a, b) ((a) > (b) ? (a) : (b))
#endif
typedef struct { int w, h, keyed; uint8_t *rgba; } n2d_image;  /* top row first */
int n2d_tga(const uint8_t *b, size_t n, n2d_image *out);
uint8_t *n2d_load_file(const char *real_path, size_t *size);   /* any file, \ or / in the path; a 0 behind it */
uint8_t *n2d_load(const char *path, size_t *size);             /* of the folder of N.I.C.E. 2 */
int n2d_there(const char *real_path);
int n2d_pictures(const char *dir, const char *sub, char (*name)[12], int most);    /* the .tga in it, names without ending, shorter than 12 */
int n2d_gog(char *dir, int size);                              /* where the game of GOG.com lies; 0 = not known */
