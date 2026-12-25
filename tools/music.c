/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - checks the music without a sound card.
 * cl /O2 /Ideps\SDL3\include /Isrc tools\music.c deps\SDL3\lib\x64\SDL3.lib    or    gcc -O2 -Isrc tools/music.c -lSDL3 -lm
 * music <scratch folder>: the player, with pieces it writes there itself (and removes again), and damaged files
 * music <game folder> <folder of N.I.C.E. 2 or -> [seconds of each piece]: every piece found is read for a while, then one after the other as in the game */
#define _CRT_SECURE_NO_WARNINGS
#include <math.h>
#include "../src/music.c"
static int faults;
static void check(int ok, const char *what) { printf("%s  %s\n", ok ? "ok  " : "FAIL", what); faults += !ok; }
static float hear(int seconds, float *peak)
{
    static float b[2 * 480]; double sum = 0; int i, k;
    for (*peak = 0, k = 0; k < seconds * 100; k++) for (memset(b, 0, sizeof b), music_mix(b, 480, 1), i = 0; i < 960; i++) sum += b[i] * b[i], *peak = fmaxf(*peak, fabsf(b[i]));
    return (float)sqrt(sum / (seconds * 96000.));
}

/* ---- pieces of our own: each holds one level, so what is heard tells which it is */
static char g_top[300], g_made_path[64][420]; static int g_nmade;
static const char *made(const char *name)
{
    static char p[420];
    snprintf(p, sizeof p, "%s/%s", g_top, name);
    if (g_nmade < 64) strcpy(g_made_path[g_nmade++], p);
    return p;
}
static void dir(const char *name) { SDL_CreateDirectory(made(name)); }
static void file(const char *name, const void *b, size_t n) { if (!SDL_SaveFile(made(name), b, n)) printf("cannot write %s\n", name), faults++; }
static size_t wav(unsigned char *b, int level, int frames)
{
    const Uint32 data = (Uint32)frames * 2, head[11] = {0x46464952, data + 36, 0x45564157, 0x20746d66, 16, 0x00010001, SOUND_RATE, SOUND_RATE * 2, 0x00100002, 0x61746164, data}; int i;
    memcpy(b, head, 44);
    for (i = 0; i < frames; i++) b[44 + 2 * i] = (unsigned char)level, b[45 + 2 * i] = (unsigned char)(level >> 8);
    return 44 + data;
}
static unsigned char g_wav[44 + 2 * SOUND_RATE * 2];
static void piece_of(const char *name, int level, double seconds) { file(name, g_wav, wav(g_wav, level, (int)(seconds * SOUND_RATE))); }

static float g_block[2 * 480];
static float step(void)                                  /* 10 ms; the level of its last frame */
{
    memset(g_block, 0, sizeof g_block), music_mix(g_block, 480, 1);
    return g_block[958];
}
static int until_change(int was)                         /* mixes until another piece is heard */
{
    int k;
    for (k = 0; k < 1000; k++) { step(); if (music_now() != was && music_now() >= 0) return music_now(); }
    return -1;
}
static int at_of(const char *title) { int i; for (i = 0; i < music_count(); i++) if (!strcmp(music_title(i), title)) return i; return -1; }
/* pieces one after the other: how often each, and how often the same twice */
static int draw(int n, int *seen)
{
    int k, now = music_now(), twice = 0, last = now;
    memset(seen, 0, sizeof *seen * PIECES);
    for (k = 0; k < n; k++) {
        if ((now = until_change(last)) < 0) break;
        seen[now]++, twice += now == last, last = now;
    }
    return k;
}
static void sleep_full(void) { SDL_Delay(150); }          /* the reader gets ahead */

static SDL_AtomicInt g_quit;
static int SDLCALL mixer(void *unused)
{
    static float b[2 * 256]; (void)unused;
    while (!SDL_GetAtomicInt(&g_quit)) music_mix(b, 256, 0), memset(b, 0, sizeof b), SDL_Delay(1);
    return 0;
}

static void tidied(const char *name, const char *want)
{
    char t[128], line[300];
    tidy(t, sizeof t, name);
    snprintf(line, sizeof line, "title of \"%s\" is \"%s\"", name, t);
    check(!strcmp(t, want), line);
}

static void own_checks(const char *scratch)
{
    static const char *const order[] = {"Alpha", "Beta", "Gamma", "Delta", "Own one", "Own two"};
    char game[420], n2[420], text[4000], tiny[8]; int i, k, a, b, c, d, seen[PIECES], ok; float at, len, lv, peak;
    snprintf(g_top, sizeof g_top, "%s/music_check", scratch);
    SDL_CreateDirectory(g_top), dir("wr2"), dir("wr2/Music"), dir("wr2/MyMusic"), dir("wr2/MyMusic/more"), dir("n2"), dir("n2/Music");
    piece_of("wr2/Music/03_Gamma.wav", 6000, .3), piece_of("wr2/Music/01 - Alpha.wav", 2000, .3), piece_of("wr2/Music/2. Beta.wav", 4000, .3);
    piece_of("n2/Music/Delta.wav", 8000, .3), piece_of("wr2/MyMusic/Own_one.wav", 10000, .3), piece_of("wr2/MyMusic/more/Own two.wav", 12000, .3);
    snprintf(game, sizeof game, "%s/wr2", g_top), snprintf(n2, sizeof n2, "%s/n2", g_top);
    g_steam = 0;

    tidied("01 - Alpha.wav", "Alpha"), tidied("2. Beta.wav", "Beta"), tidied("03_Gamma.mp3", "Gamma"), tidied("1-01 Song.wav", "Song"), tidied("99 Balloons.ogg", "99 Balloons");
    tidied("BB1_T1.wma", "BB1 T1"), tidied("Track01.wav", "Track01"), tidied("07.wav", "07"), tidied("1.5 Volt.wav", "1.5 Volt"), tidied("2000 Miles.flac", "2000 Miles");

    check(music_count() == 0 && music_now() == -1 && !*music_title(0) && !music_from(3) && !music_allowed(0), "before anything is found");
    music_skip(1), music_skip(-1), music_play(0), music_pause(0), music_mix(g_block, 480, 1);
    check(music_find(game, n2) == (MUSIC_WR2 | MUSIC_NICE2 | MUSIC_OWN) && music_count() == 6, "six pieces of three sources");
    for (ok = 1, i = 0; i < 6; i++) ok &= !strcmp(music_title(i), order[i]) && music_from(i) == (i < 3 ? MUSIC_WR2 : i == 3 ? MUSIC_NICE2 : MUSIC_OWN) && music_allowed(i);
    check(ok, "sorted by source then title, all allowed");
    check(!*music_title(-1) && !*music_title(6) && !music_from(6) && !music_allowed(-1), "an index that is not there");

    music_choose(MUSIC_WR2), music_volume(100);
    check(music_now() >= 0 && music_now() < 3, "a piece of the chosen source is known at once");
    for (ok = 1, k = 0; k < 400; k++) {
        const int now = (lv = step(), music_now());
        if (k % 30 > 3 && k % 30 < 27) ok &= now >= 0 && fabsf(lv - (now + 1) * 2000 / 32768.f * .66f) < .002f;
    }
    check(ok, "what is heard is the piece that is named (400 blocks)");
    k = draw(60, seen);
    check(k == 60 && seen[0] && seen[1] && seen[2] && seen[0] + seen[1] + seen[2] == 60, "by lot: only the chosen source, all of it");
    k = draw(60, seen);
    check(k == 60, "and on");

    music_allow(1, 0), sleep_full(), draw(8, seen), k = draw(40, seen);
    check(!music_allowed(1) && k == 40 && !seen[1] && seen[0] == 20 && seen[2] == 20, "one off: the two others in turn");
    music_allow(0, 0), sleep_full(), draw(8, seen), k = draw(10, seen);
    check(k == 0 || (seen[2] + seen[0] + seen[1] <= 1), "one left: it repeats, and is not another piece");
    for (ok = 1, i = 0; i < 100; i++) step(), ok &= music_now() == 2;
    check(ok, "one left: it is heard on");
    music_allow(2, 0), sleep_full(), draw(8, seen), k = draw(30, seen);
    check(k == 30 && seen[0] && seen[1] && seen[2], "all off: as if all were on");
    music_allow(0, 1), music_allow(1, 1), music_allow(2, 1);

    /* saving */
    check(music_write(text, sizeof text) == 0 && !*text, "nothing off, nothing written");
    music_allow(1, 0), music_allow(3, 0), music_allow(5, 0), music_allow(5, 0);
    k = music_write(text, sizeof text);
    check(k == (int)strlen(text) && !strcmp(text, "wr2 2. Beta.wav\nnice2 Delta.wav\nown Own two.wav\n"), "a line for each that is off, by source and file name");
    check(!music_write(tiny, sizeof tiny) && !*tiny && !music_write(tiny, 0), "no room: nothing");
    music_read(NULL);
    check(music_allowed(1) && music_allowed(3) && music_allowed(5), "read nothing: all on");
    music_read("wr2 2. Beta.wav\r\nnice1 gone.mp3\nrubbish\nwr3 x\nwr2\nwr2 \n\nown Own two.wav");
    check(!music_allowed(1) && music_allowed(3) && !music_allowed(5) && music_allowed(0), "read back, nonsense left out");
    music_write(text, sizeof text);
    check(!strcmp(text, "wr2 2. Beta.wav\nnice1 gone.mp3\nown Own two.wav\n"), "a name that is not there now is kept");
    music_close(), music_find(game, n2), music_choose(MUSIC_WR2), music_volume(100);
    check(!music_allowed(1) && !music_allowed(5), "kept when looked for again");
    music_read("");

    /* play, skip */
    music_play(4);
    check(music_now() == 4, "play: at once, though its source is not chosen");
    lv = step(), check(fabsf(lv - 10000 / 32768.f * .66f) < .002f, "and it is what is heard");
    a = until_change(4), check(a >= 0 && a < 3, "after it, the chosen source again");
    music_allow(1, 0), music_play(1), check(music_now() == 1, "play a piece that is off"), music_allow(1, 1);

    music_choose(MUSIC_ALL);
    music_play(0), step(), music_play(3), step(), music_play(5), step();
    music_skip(-1), check(music_now() == 3, "one back");
    music_skip(-1), check(music_now() == 0, "two back");
    music_play(2), step(), music_play(4), step(), music_play(1), step();
    music_skip(-2), check(music_now() == 2, "by -2");
    music_skip(-1000), step(), a = music_now(), music_skip(-1), check(a >= 0 && music_now() == a, "back as far as the history goes");
    for (ok = 1, k = 0; k < 200; k++) b = music_now(), music_skip(1), ok &= music_now() != b && music_now() >= 0;
    check(ok, "200 times on by lot, never the same twice");
    b = music_now(), music_skip(1), c = music_now(), music_skip(1), d = music_now(), music_skip(-1);
    check(music_now() == c, "back after on");
    music_skip(-1), check(music_now() == b && c != d, "and further");
    music_skip(0), check(music_now() == b, "by 0 does nothing");
    music_play(0), a = until_change(0), sleep_full(), music_skip(-1);
    check(music_now() == 0, "back from a piece while the next is read ahead");

    /* time, pause */
    piece_of("wr2/Music/04 Long.wav", 3000, 2.0);
    music_close(), music_find(game, n2), music_choose(MUSIC_WR2), music_volume(100);
    a = at_of("Long"), check(a >= 0, "04 Long"), music_play(a);
    for (k = 0; k < 50; k++) step();
    music_time(&at, &len), check(fabsf(at - .5f) < .03f && fabsf(len - 2) < .001f, "half a second of two");
    music_pause(1);
    for (peak = 0, k = 0; k < 50; k++) peak = fmaxf(peak, fabsf(step()));
    music_time(&lv, &len), check(peak == 0 && lv == at && music_now() == a, "paused: silent, stays");
    music_pause(0), lv = step(), music_time(&at, &len);
    check(lv != 0 && at > .5f, "on again");
    for (k = 0; k < 100; k++) step();
    music_time(&at, &len), check(music_now() == a && fabsf(at - 1.51f) < .03f, "still counting");
    music_pause(1), music_play(a), check(step() != 0, "play ends a pause");

    /* quieter while a film speaks */
    for (k = 0; k < 5; k++) step();
    lv = step(), music_duck(.25f);
    for (ok = 1, peak = lv, k = 0; k < 60; k++) {
        const float was = peak;
        step(); for (i = 0; i < 480; i++) { ok &= g_block[2 * i] <= peak + 1e-6f && peak - g_block[2 * i] < lv / 5000; peak = g_block[2 * i]; }
        if (k == 10) check(was > lv * .5f && was < lv * .95f, "softly on the way down");
    }
    check(ok && fabsf(peak - lv * .25f) < 1e-4f, "down to a quarter without a step");
    music_duck(1);
    for (k = 0; k < 40; k++) peak = step();
    check(fabsf(peak - lv) < 1e-4f, "and back");
    music_duck(-3), music_play(a); for (k = 0; k < 60; k++) peak = step();
    check(peak == 0, "0 = silent"), music_duck(7);
    for (k = 0; k < 60; k++) peak = step();
    check(fabsf(peak - lv) < 1e-4f, "not above 1"), music_duck(NAN);
    for (k = 0; k < 60; k++) peak = step();
    check(peak == 0, "not a number = 0"), music_duck(1);

    /* silent */
    music_volume(0);
    check(music_now() == -1 && step() == 0, "volume 0: nothing");
    music_play(4), check(music_now() == -1, "play while silent"), music_volume(100);
    check(music_now() == 4, "comes when there is volume");
    music_volume(0), music_choose(MUSIC_OWN), music_volume(100), check(music_from(music_now()) == MUSIC_OWN, "choose while silent");

    /* files that cannot be played */
    file("wr2/Music/bad.wav", "this is none", 12), file("wr2/Music/empty.wav", "", 0);
    music_close(), music_find(game, n2), music_choose(MUSIC_WR2), music_volume(100);
    k = draw(30, seen), a = at_of("bad"), b = at_of("empty");
    check(k == 30 && !seen[a] && !seen[b], "broken files are passed by");
    music_play(a), c = until_change(a), check(c != a && c >= 0, "a broken one asked for: on to another");
    music_close(), file("wr2/MyMusic/Own_one.wav", "x", 1), file("wr2/MyMusic/more/Own two.wav", "y", 1), music_find(game, n2), music_choose(MUSIC_OWN), music_volume(100);
    SDL_Delay(1000);
    check(step() == 0 && music_now() == -1, "only broken ones: nothing, and no waiting");
    music_skip(1), music_skip(-1), SDL_Delay(200), step();

    /* the mixer in a thread of its own while everything is done to it */
    piece_of("wr2/MyMusic/Own_one.wav", 10000, .05), piece_of("wr2/MyMusic/more/Own two.wav", 12000, .4);
    music_close(), music_find(game, n2), music_choose(MUSIC_ALL), music_volume(70);
    {
        SDL_Thread *t = SDL_CreateThread(mixer, "mix", NULL);
        for (k = 0; k < 600; k++) {
            const int r = SDL_rand(14), j = SDL_rand(8) - 1;
            if (r == 0) music_play(j); else if (r == 1) music_skip(SDL_rand(5) - 2); else if (r == 2) music_pause(SDL_rand(2)); else if (r == 3) music_duck(SDL_randf());
            else if (r == 4) music_allow(j, SDL_rand(2)); else if (r == 5) music_choose(1 << SDL_rand(4)); else if (r == 6) music_volume(SDL_rand(3) * 50);
            else if (r == 7) music_write(text, sizeof text); else if (r == 8) music_read("own Own two.wav\nwr2 2. Beta.wav"); else if (r == 9) music_close(), music_volume(60);
            music_now(), music_time(&at, &len), SDL_Delay((Uint32)SDL_rand(4));
        }
        SDL_SetAtomicInt(&g_quit, 1), SDL_WaitThread(t, NULL), music_close();
    }
    check(1, "600 calls while another thread mixes");

    /* damaged input: what is saved, the pieces, Steam's lists */
    for (k = 0; k < 2000; k++) {
        const int n = SDL_rand(sizeof text - 1);
        for (i = 0; i < n; i++) text[i] = SDL_rand(5) ? "wr2 nice1own.\n\r"[SDL_rand(15)] : (char)(1 + SDL_rand(255));
        text[n] = 0, music_read(text), music_write(text, 1 + SDL_rand(sizeof text - 1));
    }
    check(g_noff <= OFFS, "2000 damaged texts read");
    music_read("");
    for (k = 0; k < 150; k++) {
        size_t n = wav(g_wav, 3000, 400);
        for (i = 1 + SDL_rand(8); i > 0; i--) g_wav[SDL_rand(44)] = (unsigned char)SDL_rand(256);
        if (k % 3 == 0) n = (size_t)SDL_rand((int)n);
        file("wr2/Music/bad.wav", g_wav, n), g_nmade--;
        music_find(game, n2), music_choose(MUSIC_WR2), music_volume(100), music_play(at_of("bad"));
        for (i = 0; i < 3; i++) step(), music_time(&at, &len), SDL_Delay(1);
        music_close();
    }
    check(1, "150 damaged pieces");
    dir("steam"), dir("steam/steamapps"), dir("steam/steamapps/music"), dir("steam/steamapps/music/x"), piece_of("steam/steamapps/music/x/s.wav", 100, .1);
    {
        char vdf[900], acf[] = "\"AppState\" { \"installdir\"  \"x\" }"; int found = 0;
        snprintf(vdf, sizeof vdf, "\"libraryfolders\" { \"0\" { \"path\"  \"%s/steam\" } }", g_top);
        file("steam/steamapps/libraryfolders.vdf", vdf, strlen(vdf)), file("steam/steamapps/appmanifest_42.acf", acf, strlen(acf));
        snprintf(text, sizeof text, "%s/steam", g_top);
        g_n = 0, check(steam_at(text, 42, MUSIC_NICE1) && g_n == 1, "a soundtrack of Steam");
        for (k = 0; k < 400; k++) {
            char bad[900]; const int which = k & 1; size_t n = strlen(which ? acf : vdf);
            memcpy(bad, which ? acf : vdf, n);
            for (i = 1 + SDL_rand(6); i > 0; i--) bad[SDL_rand((int)n)] = (char)SDL_rand(256);
            if (k % 3 == 0) n = (size_t)SDL_rand((int)n);
            file(which ? "steam/steamapps/appmanifest_42.acf" : "steam/steamapps/libraryfolders.vdf", bad, n), g_nmade--;
            g_n = 0, found += steam_at(text, 42, MUSIC_NICE1);
            file(which ? "steam/steamapps/appmanifest_42.acf" : "steam/steamapps/libraryfolders.vdf", which ? acf : vdf, strlen(which ? acf : vdf)), g_nmade--;
        }
        check(found >= 0, "400 damaged lists of Steam");
    }
    music_close();
    while (g_nmade) SDL_RemovePath(g_made_path[--g_nmade]);
    SDL_RemovePath(g_top);
    if (faults) printf("%d faults\n", faults); else printf("all fine\n");
}

int main(int argc, char **argv)
{
    int i, k, bad = 0, from[4] = {0}; const int seconds = argc > 3 ? atoi(argv[3]) : 20; float level, peak;
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc == 2) { own_checks(argv[1]); return faults != 0; }
    if (argc < 3) { printf("music <scratch folder>, or music <game folder> <folder of N.I.C.E. 2 or -> [seconds]\n"); return 2; }
    music_find(argv[1], argv[2][0] == '-' ? "" : argv[2]);
    for (i = 0; i < music_count(); i++) {
        const Uint64 t = SDL_GetTicks(); float at, len;
        for (k = 0; k < 4; k++) from[k] += music_from(i) == 1 << k;
        music_volume(100), music_play(i), level = hear(seconds, &peak), music_time(&at, &len);
        k = music_now(), music_close();
        printf("%-3d from %d  %-32s level %.3f peak %.2f  at %5.1f of %6.1f s  %4d ms\n", i, music_from(i), music_title(i), level, peak, at, len, (int)(SDL_GetTicks() - t));
        if (level < .005f || k != i) bad++, printf("    silent or another piece: %s\n", g_piece[i].path);
    }
    music_choose(MUSIC_ALL), music_volume(100);
    for (k = 0; k < 60; k++) { const int now = music_now(); if (level = hear(10, &peak), level < .0005f) printf("quiet at %d s\n", k * 10); if (k % 6 == 0) printf("at %d s: %s\n", k * 10, music_title(now)); }
    music_close(), printf("World Racing 2 %d, N.I.C.E. 2 %d, N.I.C.E. 1 %d, own %d pieces, %d silent\n", from[0], from[1], from[2], from[3], bad);
    if (bad) printf("%d faults\n", bad); else printf("all fine\n");
    return bad != 0;
}
