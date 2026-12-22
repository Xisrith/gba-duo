/* app.h: what the three files of the APK's libretro frontend share (main.c: the emulation thread and its JNI entry
 * points; video.c: the two screens; audio.c: the speaker). Everything declared here is called on the emulation thread. */
#ifndef DUOBOY_APP_H
#define DUOBOY_APP_H

#include <android/log.h>
#include <android/native_window.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define LOG_TAG "duoboy"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

/* ---- video.c: the two screens, each a window drawn by one GLES2 blit ---- */

enum { SCREEN_TOP, SCREEN_BOTTOM, SCREEN_COUNT };

/* The screen's window from now on (NULL: none). The caller keeps its reference until the next call for the screen. */
void video_set_window(int screen, ANativeWindow* window);
/* Screen pixels per game pixel: top and bottom (any fraction; whole-number scales draw nearest-neighbour,
 * fractional scales use the area-average shader). */
void video_set_scales(float topScale, float bottomScale);
/* The GBA colour correction of the blit, on (the app's fixed choice) or off (a debug extra). */
void video_set_color_correction(bool on);
/* Smoothing at a scale that is not a whole number (both screens), on or off (a debug extra). */
void video_set_smooth(bool on);
/* A new picture for the screen (XRGB8888, pitch bytes to a row), copied. w or h 0: no picture, the screen black. */
void video_frame(int screen, const void* data, unsigned w, unsigned h, size_t pitch);
/* Draws the screen's last picture and shows it; without always: only when it or the window changed since the last. */
void video_present(int screen, bool always);
/* Lets go of the windows and everything of EGL. */
void video_close(void);

/* ---- audio.c: the core's 32768 Hz stereo out of an AAudio stream, with rate control ---- */

#define AUDIO_CORE_RATE 32768

void audio_start(void);
void audio_stop(void);
/* The sample pairs of one emulated frame, made while the game runs speed times too fast (1: normal; >1: muted). */
void audio_push(const int16_t* samples, size_t pairs, int speed);
/* For the log line: times the speaker ran dry since the app started, the frames queued now and the target. */
void audio_stats(int* underruns, int* queued, int* target);

#endif
