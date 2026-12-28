/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see profile.h */
#define _CRT_SECURE_NO_WARNINGS
#define _DEFAULT_SOURCE
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif
#include "profile.h"

#define BIG 1000000000
static const char *const stat_name[STATS] = {"races", "finished", "wins", "second", "third", "km", "seconds", "drifts", "driftpoints", "overtaking", "twocount", "twoseconds",
                                             "jumpcount", "jumpmetres", "combocount", "combosum", "damage", "topspeed"};
static int clamp(long long v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : (int)v; }
static double amount(double v) { return v > 0 ? v < 1e12 ? v : 1e12 : 0; }     /* NaN is nothing, too */
static int whole(float v) { return v > 0 ? v < BIG ? (int)v : BIG : 0; }

/* a name goes into one field of one line: no control characters, and never cut inside a UTF-8 letter */
static void text(char *to, int size, const char *from)
{
    int n = 0;
    for (; from && *from && n < size - 1; from++) if ((unsigned char)*from >= ' ' && *from != 127) to[n++] = *from;
    if (from && ((unsigned char)*from & 0xc0) == 0x80) { while (n && ((unsigned char)to[n - 1] & 0xc0) == 0x80) n--; if (n) n--; }
    to[n] = 0;
}
/* the plate's font has no small letters */
static void plate(char *to, int size, const char *from) { text(to, size, from); for (; *to; to++) if (*to >= 'a' && *to <= 'z') *to -= 'a' - 'A'; }

void profile_new(profile *p) { memset(p, 0, sizeof *p), p->plate = 1, p->body = 2, p->unlocked = 1; }
void profile_set_name(profile *p, const char *name, const char *plate_text)
{
    if (name) text(p->name, sizeof p->name, name);
    if (plate_text) plate(p->plate_text, sizeof p->plate_text, plate_text);
}

/* ---- cars and tracks, made when first needed. A name is compared as it would be stored */
static profile_car *car_at(const profile *p, const char *name, profile *make)
{
    char n[PROFILE_NAME]; int i;
    text(n, sizeof n, name);
    if (!*n) return NULL;
    for (i = 0; i < p->ncars; i++) if (!strcmp(p->car[i].name, n)) return (profile_car *)&p->car[i];
    if (!make || make->ncars >= PROFILE_CARS) return NULL;
    memset(&make->car[make->ncars], 0, sizeof *make->car), strcpy(make->car[make->ncars].name, n);
    return &make->car[make->ncars++];
}
static profile_track *track_at(const profile *p, const char *name, profile *make)
{
    char n[PROFILE_NAME]; int i;
    text(n, sizeof n, name);
    if (!*n) return NULL;
    for (i = 0; i < p->ntracks; i++) if (!strcmp(p->track[i].name, n)) return (profile_track *)&p->track[i];
    if (!make || make->ntracks >= PROFILE_TRACKS) return NULL;
    memset(&make->track[make->ntracks], 0, sizeof *make->track), strcpy(make->track[make->ntracks].name, n);
    return &make->track[make->ntracks++];
}
const profile_car *profile_car_of(const profile *p, const char *name) { return car_at(p, name, NULL); }
const profile_track *profile_track_of(const profile *p, const char *name) { return track_at(p, name, NULL); }
static int part_at(const profile *p, int kind, const char *car, const char *name)
{
    char c[PROFILE_NAME], n[PROFILE_NAME]; int i;
    text(c, sizeof c, car), text(n, sizeof n, name);
    for (i = 0; i < p->nparts; i++) if (p->part[i].kind == kind && !strcmp(p->part[i].car, c) && !strcmp(p->part[i].name, n)) return i;
    return -1;
}
static int add_part(profile *p, int kind, const char *car, const char *name)
{
    profile_part *q;
    if (p->nparts >= PROFILE_PARTS) return 0;
    q = &p->part[p->nparts], q->kind = kind, text(q->car, sizeof q->car, car), text(q->name, sizeof q->name, name);
    if (!*q->car || !*q->name) return 0;
    return p->nparts++, 1;
}

/* ---- score and money */
int profile_score(const profile_race *r, int row[SCORE_ROWS])
{
    static const int prize[] = {0, 30, 24, 18, 12, 6, 3}; long long sum = 0; int i;
    memset(row, 0, SCORE_ROWS * sizeof *row);
    row[SCORE_LEAD] = clamp(r->lead, 0, 100), row[SCORE_BEST_LAP] = clamp(r->best_lap, 0, 12);
    row[SCORE_DRIFT] = r->career && r->drift_goal ? 0 : clamp(r->drift_points, 0, BIG);
    row[SCORE_OVERTAKING] = clamp(r->overtaking, 0, BIG);
    row[SCORE_TWO_WHEELS] = clamp(10LL * r->two_tenths, 0, BIG);             /* the engine hands the menu ten times the points */
    row[SCORE_JUMPS] = whole(r->jump_metres), row[SCORE_COMBOS] = clamp(r->combo_sum, 0, BIG);
    row[SCORE_MISFORTUNE] = -clamp(r->misfortune, 0, BIG), row[SCORE_FAIRNESS] = -clamp(r->fairness, 0, BIG), row[SCORE_CHEATING] = -clamp(r->cheating, 0, BIG);
    if (!r->career) {                                                        /* place and the drive's own rows pay only outside the career */
        row[SCORE_RANKING] = r->finished && !r->alone && r->place >= 1 && r->place <= 6 ? prize[r->place] : 0;
        for (i = 0; i < 3; i++) row[SCORE_LAPS + i] = clamp(r->extra[i], -BIG, BIG);
    }
    for (i = 0; i < SCORE_ROWS; i++) sum += row[i];
    return clamp(sum, -BIG, BIG);
}
static void count(profile *p, int i, double v) { p->stat[i] = amount(p->stat[i] + amount(v)); }
void profile_drove(profile *p, const profile_race *r)
{
    profile_car *c = car_at(p, r->car, p); profile_track *t = track_at(p, r->track, p); int row[SCORE_ROWS], i;
    profile_score(r, row);
    for (i = 0; i < SCORE_ROWS; i++) p->score[i] = clamp((long long)p->score[i] + row[i], -BIG, BIG);
    if (c) c->drives = clamp(c->drives + 1LL, 0, BIG), c->km = amount(c->km + amount(r->km));
    if (t) t->drives = clamp(t->drives + 1LL, 0, BIG), t->seconds = amount(t->seconds + amount(r->seconds));
    count(p, STAT_RACES, 1), count(p, STAT_FINISHED, r->finished != 0);
    if (r->finished && r->place >= 1 && r->place <= 3) count(p, STAT_WINS + r->place - 1, 1);
    count(p, STAT_KM, r->km), count(p, STAT_SECONDS, r->seconds), count(p, STAT_DRIFTS, r->drifts), count(p, STAT_DRIFT_POINTS, r->drift_points), count(p, STAT_OVERTAKING, r->overtaking);
    count(p, STAT_TWO_COUNT, r->two_count), count(p, STAT_TWO_SECONDS, r->two_tenths * .1), count(p, STAT_JUMP_COUNT, r->jump_count), count(p, STAT_JUMP_METRES, r->jump_metres);
    count(p, STAT_COMBO_COUNT, r->combo_count), count(p, STAT_COMBO_SUM, r->combo_sum), count(p, STAT_DAMAGE, r->damage);
    if (amount(r->top_speed) > p->stat[STAT_TOP_SPEED]) p->stat[STAT_TOP_SPEED] = amount(r->top_speed);
}
int profile_experience(const profile *p, int missions)
{
    long long n = clamp(missions, 0, BIG); double km = 0; int i;
    for (i = 0; i < p->ncars; i++) n += p->car[i].drives > 0, km += p->car[i].km;
    for (i = 0; i < p->ntracks; i++) n += p->track[i].drives > 0;
    return clamp(n + (long long)amount(km), 0, BIG);
}
static long long paid(const profile *p, int career_points)                   /* the score without experience */
{
    long long n = career_points; int i;
    for (i = SCORE_RANKING; i < SCORE_ROWS; i++) if (i != SCORE_EXPERIENCE) n += p->score[i];
    return n;
}
int profile_total_score(const profile *p, int career_points, int missions) { return clamp(paid(p, career_points) + profile_experience(p, missions), -BIG, BIG); }
int profile_money(const profile *p, int career_points)
{
    long long n = paid(p, career_points); int i;
    for (i = CASH_CHEATS; i < CASH_ROWS; i++) n += p->cash[i];
    return clamp(n, -BIG, BIG);
}

/* ---- the shop */
int profile_price(int kind, int value)
{
    if (kind == PROFILE_RIM || kind == PROFILE_VINYL) return 100;
    if (value < 0) return -1;
    return kind == PROFILE_RENT ? value / 100 : kind == PROFILE_CAR || kind == PROFILE_TRACK ? value / 10 : -1;
}
int profile_owns(const profile *p, int kind, const char *name, const char *part)
{
    if (kind == PROFILE_CAR) { const profile_car *c = car_at(p, name, NULL); return c && c->owned; }
    if (kind == PROFILE_TRACK) { const profile_track *t = track_at(p, name, NULL); return t && t->owned; }
    if (kind == PROFILE_RIM || kind == PROFILE_VINYL) return part && part_at(p, kind, name, part) >= 0;
    return 0;
}
int profile_may(const profile *p, int kind, const char *name, const char *part)
{
    if ((kind == PROFILE_RIM || kind == PROFILE_VINYL) && (!part || !*part)) return 1;
    return p->unlocked || profile_owns(p, kind, name, part);
}
int profile_buy(profile *p, int kind, const char *name, const char *part, int value, int career_points)
{
    static const int row[] = {CASH_CARS, CASH_TRACKS, CASH_RIMS, CASH_VINYLS, CASH_RENT};
    const int price = profile_price(kind, value), isPart = kind == PROFILE_RIM || kind == PROFILE_VINYL;
    profile_car *c = NULL; profile_track *t = NULL; char n[PROFILE_NAME], q[PROFILE_NAME];
    text(n, sizeof n, name), text(q, sizeof q, part);
    if (price < 0 || !*n || (isPart && !*q)) return PROFILE_BAD;
    if (kind != PROFILE_RENT && profile_owns(p, kind, n, q)) return PROFILE_OWNED;
    if (profile_money(p, career_points) < price) return PROFILE_NO_MONEY;     /* to the last one is allowed */
    /* room first: nothing is paid for that cannot be kept */
    if (kind == PROFILE_CAR && !(c = car_at(p, n, p))) return PROFILE_BAD;
    if (kind == PROFILE_TRACK && !(t = track_at(p, n, p))) return PROFILE_BAD;
    if (isPart && !add_part(p, kind, n, q)) return PROFILE_BAD;
    if (c) c->owned = 1;
    if (t) t->owned = 1;
    p->cash[row[kind]] = clamp((long long)p->cash[row[kind]] - price, -BIG, BIG);
    return PROFILE_OK;
}
int profile_choose(profile *p, int kind, const char *car, const char *part)
{
    profile_car *c;
    if ((kind != PROFILE_RIM && kind != PROFILE_VINYL) || !profile_may(p, kind, car, part) || !(c = car_at(p, car, p))) return 0;
    text(kind == PROFILE_RIM ? c->rim : c->vinyl, PROFILE_NAME, part);
    return 1;
}

/* ---- the file: lines of fields with tabs between them */
static void put(char *to, int size, int *n, const char *line) { const int k = (int)strlen(line); if (*n >= 0 && *n + k < size) memcpy(to + *n, line, k + 1), *n += k; else *n = -1; }
int profile_write(const profile *p, char *to, int size)
{
    char l[320]; int n = 0, i;
#define LINE(...) (snprintf(l, sizeof l, __VA_ARGS__), put(to, size, &n, l))
    LINE("openwr2ce profile 1\nname\t%s\nplatetext\t%s\nplate\t%d\ncolour\t%d\nbody\t%d\nunlocked\t%d\n", p->name, p->plate_text, p->plate, p->colour, p->body, p->unlocked != 0);
    for (i = SCORE_RANKING; i < SCORE_ROWS; i++) if (p->score[i]) LINE("score\t%d\t%d\n", i, p->score[i]);
    for (i = CASH_CHEATS; i < CASH_ROWS; i++) if (p->cash[i]) LINE("cash\t%d\t%d\n", i, p->cash[i]);
    for (i = 0; i < STATS; i++) if (p->stat[i] > 0) LINE("stat\t%s\t%.12g\n", stat_name[i], p->stat[i]);
    for (i = 0; i < p->ncars; i++) LINE("car\t%s\t%d\t%d\t%.12g\t%s\t%s\n", p->car[i].name, p->car[i].owned, p->car[i].drives, p->car[i].km, p->car[i].rim, p->car[i].vinyl);
    for (i = 0; i < p->ntracks; i++) LINE("track\t%s\t%d\t%d\t%.12g\n", p->track[i].name, p->track[i].owned, p->track[i].drives, p->track[i].seconds);
    for (i = 0; i < p->nparts; i++) LINE("part\t%s\t%s\t%s\n", p->part[i].kind == PROFILE_RIM ? "rim" : "vinyl", p->part[i].car, p->part[i].name);
    put(to, size, &n, p->unknown);
#undef LINE
    return n > 0 ? n : 0;
}
/* a whole field must be a number; then it is brought into bounds. 0 = the line is not to be believed */
static int number(const char *s, double lo, double hi, double *v)
{
    char *end; double x = strtod(s, &end);
    if (end == s || *end || x != x) return 0;
    *v = x < lo ? lo : x > hi ? hi : x;
    return 1;
}
static void read_line(profile *p, char *line)
{
    char *f[8], *s = line, raw[320]; double a, b, c; int n = 0, i; const size_t length = strlen(line);
    if (length < sizeof raw) strcpy(raw, line); else raw[0] = 0;
    for (;;) { f[n++] = s; if (n == 8 || !(s = strchr(s, '\t'))) break; *s++ = 0; }
    for (i = n; i < 8; i++) f[i] = "";
#define IS(k) !strcmp(f[0], k)
#define NUM(i, lo, hi, v) number(f[i], lo, hi, &v)
    if (IS("name")) text(p->name, sizeof p->name, f[1]);
    else if (IS("platetext")) plate(p->plate_text, sizeof p->plate_text, f[1]);
    else if (IS("plate")) { if (NUM(1, 1, 12, a)) p->plate = (int)a; }
    else if (IS("colour")) { if (NUM(1, 0, 18, a)) p->colour = (int)a; }
    else if (IS("body")) { if (NUM(1, 0, 11, a)) p->body = (int)a; }
    else if (IS("unlocked")) { if (NUM(1, 0, 1, a)) p->unlocked = a != 0; }
    else if (IS("score")) { if (NUM(1, -1, SCORE_ROWS, a) && a >= SCORE_RANKING && a < SCORE_ROWS && NUM(2, -BIG, BIG, b)) p->score[(int)a] = (int)b; }
    else if (IS("cash")) { if (NUM(1, -1, CASH_ROWS, a) && a >= CASH_CHEATS && a < CASH_ROWS && NUM(2, -BIG, BIG, b)) p->cash[(int)a] = (int)b; }
    else if (IS("stat")) { for (i = 0; i < STATS; i++) if (!strcmp(f[1], stat_name[i]) && NUM(2, 0, 1e12, a)) p->stat[i] = a; }
    else if (IS("car")) {
        profile_car *q;
        if (NUM(2, 0, 1, a) && NUM(3, 0, BIG, b) && NUM(4, 0, 1e12, c) && (q = car_at(p, f[1], p))) q->owned = a != 0, q->drives = (int)b, q->km = c, text(q->rim, sizeof q->rim, f[5]), text(q->vinyl, sizeof q->vinyl, f[6]);
    } else if (IS("track")) {
        profile_track *q;
        if (NUM(2, 0, 1, a) && NUM(3, 0, BIG, b) && NUM(4, 0, 1e12, c) && (q = track_at(p, f[1], p))) q->owned = a != 0, q->drives = (int)b, q->seconds = c;
    } else if (IS("part")) {
        const int kind = !strcmp(f[1], "rim") ? PROFILE_RIM : !strcmp(f[1], "vinyl") ? PROFILE_VINYL : -1;
        if (kind >= 0 && part_at(p, kind, f[2], f[3]) < 0) add_part(p, kind, f[2], f[3]);
    } else if (raw[0] && p->nunknown + length + 2 <= PROFILE_UNKNOWN) {
        memcpy(p->unknown + p->nunknown, raw, length), p->nunknown += (int)length, p->unknown[p->nunknown++] = '\n', p->unknown[p->nunknown] = 0;
    }
#undef IS
#undef NUM
}
int profile_read(profile *p, const char *t, int length)
{
    static const char head[] = "openwr2ce profile 1"; const int h = (int)sizeof head - 1; char line[512]; const char *end, *nl;
    if (!t || length <= h || length > PROFILE_TEXT || memcmp(t, head, h) || (t[h] != '\n' && t[h] != '\r')) return 0;
    profile_new(p);
    for (end = t + length, t = memchr(t, '\n', length); t && ++t < end; t = nl) {
        size_t n;
        if (!(nl = memchr(t, '\n', end - t))) break;                         /* a line without an end was cut off */
        n = nl - t;
        if (n && t[n - 1] == '\r') n--;
        if (!n || n >= sizeof line || memchr(t, 0, n)) continue;
        memcpy(line, t, n), line[n] = 0, read_line(p, line);
    }
    return 1;
}

#ifdef _WIN32
static int wide(const char *path, wchar_t *to, int size) { return MultiByteToWideChar(CP_UTF8, 0, path, -1, to, size) > 0; }
static FILE *open_at(const char *path, const char *mode) { wchar_t w[1024], m[8]; return wide(path, w, 1024) && wide(mode, m, 8) ? _wfopen(w, m) : NULL; }
static int replace(const char *from, const char *to) { wchar_t a[1024], b[1024]; return wide(from, a, 1024) && wide(to, b, 1024) && MoveFileExW(a, b, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH); }
#define synced(f) (!_commit(_fileno(f)))
#else
static FILE *open_at(const char *path, const char *mode) { return fopen(path, mode); }
static int replace(const char *from, const char *to) { return !rename(from, to); }
#define synced(f) (!fsync(fileno(f)))
#endif
int profile_save(const profile *p, const char *path)
{
    char next[1024], *t; FILE *f; int n, ok = 0;
    if (snprintf(next, sizeof next, "%s.new", path) >= (int)sizeof next || !(t = malloc(PROFILE_TEXT))) return 0;
    if ((n = profile_write(p, t, PROFILE_TEXT)) && (f = open_at(next, "wb"))) {
        ok = fwrite(t, 1, n, f) == (size_t)n && !fflush(f) && synced(f);     /* on the disk before it takes the old one's place */
        ok = !fclose(f) && ok && replace(next, path);
    }
    return free(t), ok;
}
int profile_load(profile *p, const char *path)
{
    FILE *f = open_at(path, "rb"); char *t; int n, ok = 0;
    profile_new(p);
    if (!f) return 0;
    if ((t = malloc(PROFILE_TEXT + 1))) n = (int)fread(t, 1, PROFILE_TEXT + 1, f), ok = !ferror(f) && profile_read(p, t, n), free(t);
    fclose(f);
    return ok ? 1 : -1;
}
