/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - reads one clip and gives its pictures and its sound; draws nothing and plays nothing. AVI (Cinepak, PCM) and FLI of
 * N.I.C.E. are read here; .wmv of World Racing 2 by Windows (Media Foundation), elsewhere by an installed ffmpeg and ffprobe.
 * The AVI and FLI reader comes from opennice (game/video.c): change both. Several clips may be open at once.
 *
 * Threads: video_open and video_close by the thread that owns the clip, while nobody else uses it. The pictures (video_at) and the
 * sound (video_sound, video_sound_seek) share only what stays as it is after opening - each has its own reader of the file - so one
 * thread may take pictures while another takes sound. The sound's two calls are locked against each other. */
#ifndef VIDEO_H
#define VIDEO_H

#define VIDEO_RATE 48000                                 /* of video_sound */
typedef struct video video;

video *video_open(const char *path, char *why, int nwhy);             /* path in UTF-8; NULL = not playable, why says so */
void   video_close(video *v);                                          /* NULL is allowed */
void   video_size(const video *v, int *w, int *h);
double video_length(const video *v);                                   /* seconds, of the pictures; 0 = unknown */
double video_rate(const video *v);                                     /* pictures a second */
/* the picture that belongs to that time: RGBA, w * h * 4, valid until the next call. fresh (may be NULL) = changed since the last
 * call. Before the start = the first one, after the end = the last one. NULL = not one picture can be had. */
const unsigned char *video_at(video *v, double seconds, int *fresh);
int    video_ended(const video *v);                                    /* the time of the last video_at lies behind the last picture */
int    video_bad(const video *v);                                      /* damaged pictures met so far */
/* the next samples, left and right in turn, VIDEO_RATE; returns how many frames were filled, 0 = at the end or no sound */
int    video_sound(video *v, float *stereo, int frames);
void   video_sound_seek(video *v, double seconds);                     /* for a jump; the pictures jump by themselves */
int    video_has_sound(const video *v);

#endif
