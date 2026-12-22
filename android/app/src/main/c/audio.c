/* audio.c: the core's sound out of an AAudio stream. The old app's AudioOut (app/src/main/java/com/khumam/gbaduo/emu)
 * is the model:
 * - the stream runs at the speaker's own rate (the low-latency path, no resampling in the mixer); the core's 32768 Hz
 *   is resampled to it here (the old app had mGBA itself produce the speaker's rate, which this core does not offer);
 * - a small rate control nudges the resampling by at most MAX_DRIFT so the stream's buffer stays near TARGET_MS. The game
 *   is paced by the system clock and the speaker by its own; without this the buffer drifts until it is full (the sound
 *   lags the picture) or empty (crackles). 0.5% is far below what an ear hears;
 * - while the game runs fast (speed > 1), the sound is muted (faded to silence and kept fed with silence so the stream
 *   stays warm and resumes cleanly without underruns or latency drift). */
#include "app.h"

#include <aaudio/AAudio.h>
#include <math.h>
#include <string.h>
#include <time.h>

#define TARGET_MS 50
#define MAX_DRIFT 0.005
#define STEPS 10000
#define RAISE_MS 10
#define RAISE_COOLDOWN_NS 2000000000LL

/* The most sample pairs one audio_push is given (the core's EMU_AUDIO_MAX). */
#define PUSH_MAX 2048
/* Stream frames one push can make: the speaker's rate is at most 192000. */
#define OUT_MAX (PUSH_MAX * 6 + 64)
/* ~2 ms at 48 kHz: smooths mute/unmute transitions without an audible click. */
#define FADE_FRAMES 96

static AAudioStream* g_stream;
static int32_t g_rate;        /* the stream's frames a second */
static int32_t g_capacity;
static int32_t g_baseTarget;  /* where the rate control starts holding the queued audio */
static int32_t g_target;      /* where it holds it now: a stream that keeps running dry gets more slack, never less */
static int32_t g_maxTarget;
static int32_t g_lastXRuns;
static int64_t g_lastRaise;
static int g_underruns;       /* times the speaker ran dry, since the app started */
static double g_adjust;       /* the rate control's nudge, -MAX_DRIFT..MAX_DRIFT */
static double g_level;        /* the queued frames, smoothed: what the rate control steers by */
static bool g_muted;          /* true while fast-forward is muting the speaker */
static bool g_fadeIn;         /* true on the first normal-speed frame after unmuting */
static int16_t g_lastOut[2];  /* last stereo sample written at normal speed, for click-free fade-out */
static int g_starting;        /* pushes left to wait for the stream's first silence to play down to the target; 0: playing */

static int64_t now_ns(void) {
	struct timespec time;
	clock_gettime(CLOCK_MONOTONIC, &time);
	return (int64_t) time.tv_sec * 1000000000LL + time.tv_nsec;
}

/* ---- the resampler: the core's rate to the stream's, 4-point Hermite ---- */

static int16_t g_history[3 * 2]; /* the last three input frames of the push before */
static double g_position = 1.0;  /* where the next output frame lies in the input, counted from g_history */

static void resampler_reset(void) {
	memset(g_history, 0, sizeof(g_history));
	g_position = 1.0;
}

static int16_t clamp16(float value) {
	return (int16_t) (value > 32767.0f ? 32767.0f : value < -32768.0f ? -32768.0f : value);
}

/* pairs input frames at AUDIO_CORE_RATE into out, at rate frames a second; returns the frames written. */
static size_t resample(const int16_t* samples, size_t pairs, double rate, int16_t* out) {
	static int16_t in[(3 + PUSH_MAX) * 2];
	memcpy(in, g_history, sizeof(g_history));
	memcpy(in + 3 * 2, samples, pairs * 2 * sizeof(*in));
	size_t total = 3 + pairs;
	double step = (double) AUDIO_CORE_RATE / rate;
	size_t made = 0;
	while ((size_t) g_position + 2 < total && made < OUT_MAX) {
		size_t at = (size_t) g_position;
		float t = (float) (g_position - (double) at);
		for (int channel = 0; channel < 2; ++channel) {
			float y0 = in[(at - 1) * 2 + channel];
			float y1 = in[at * 2 + channel];
			float y2 = in[(at + 1) * 2 + channel];
			float y3 = in[(at + 2) * 2 + channel];
			float c1 = 0.5f * (y2 - y0);
			float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
			float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
			out[made * 2 + channel] = clamp16(((c3 * t + c2) * t + c1) * t + y1);
		}
		++made;
		g_position += step;
	}
	memcpy(g_history, in + (total - 3) * 2, sizeof(g_history));
	g_position -= (double) (total - 3);
	return made;
}

/* ---- the stream ---- */

/* Frames written but not played yet. */
static int32_t queued(void) {
	int64_t frames = AAudioStream_getFramesWritten(g_stream) - AAudioStream_getFramesRead(g_stream);
	return frames < 0 ? 0 : (int32_t) frames;
}

static void write_frames(const int16_t* frames, size_t count) {
	/* Never waits: the rate control keeps the buffer from filling, and what does not fit is dropped. */
	aaudio_result_t done = AAudioStream_write(g_stream, frames, (int32_t) count, 0);
	if (done < 0) {
		LOGW("audio: write failed (%s): the stream is opened again", AAudio_convertResultToText(done));
		audio_stop();
		audio_start();
	}
}

/* Silence: the stream's first filling, and its slack put back after it ran dry. */
static void prime(int32_t frames) {
	static const int16_t silence[512 * 2];
	while (frames > 0) {
		int32_t count = frames < 512 ? frames : 512;
		if (AAudioStream_write(g_stream, silence, count, 0) < count) {
			break;
		}
		frames -= count;
	}
}

/* Silence written while muted, reopening the stream if a write fails (e.g. audio route changed). */
static void write_silence(int32_t frames) {
	static const int16_t silence[512 * 2];
	while (frames > 0 && g_stream) {
		int32_t count = frames < 512 ? frames : 512;
		aaudio_result_t done = AAudioStream_write(g_stream, silence, count, 0);
		if (done < 0) {
			LOGW("audio: write failed (%s): the stream is opened again", AAudio_convertResultToText(done));
			audio_stop();
			audio_start();
			return;
		}
		if (done < count) {
			break;
		}
		frames -= count;
	}
}

static void fade_out(void) {
	if (!g_lastOut[0] && !g_lastOut[1]) {
		return;
	}
	int16_t ramp[FADE_FRAMES * 2];
	for (int i = 0; i < FADE_FRAMES; ++i) {
		float gain = (float) (FADE_FRAMES - 1 - i) / (float) FADE_FRAMES;
		ramp[i * 2] = (int16_t) ((float) g_lastOut[0] * gain);
		ramp[i * 2 + 1] = (int16_t) ((float) g_lastOut[1] * gain);
	}
	g_lastOut[0] = 0;
	g_lastOut[1] = 0;
	write_frames(ramp, FADE_FRAMES);
}

void audio_start(void) {
	if (g_stream) {
		return;
	}
	AAudioStreamBuilder* builder = NULL;
	if (AAudio_createStreamBuilder(&builder) != AAUDIO_OK) {
		LOGE("audio: no stream builder");
		return;
	}
	AAudioStreamBuilder_setDirection(builder, AAUDIO_DIRECTION_OUTPUT);
	AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_I16);
	AAudioStreamBuilder_setChannelCount(builder, 2);
	AAudioStreamBuilder_setPerformanceMode(builder, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
	AAudioStreamBuilder_setUsage(builder, AAUDIO_USAGE_GAME);
	/* Room above the target so that a write is never cut short in normal play. No rate is asked for: the speaker's. */
	AAudioStreamBuilder_setBufferCapacityInFrames(builder, 48000 * TARGET_MS / 1000 * 3);
	aaudio_result_t result = AAudioStreamBuilder_openStream(builder, &g_stream);
	AAudioStreamBuilder_delete(builder);
	if (result != AAUDIO_OK) {
		LOGE("audio: no stream (%s): the game runs without sound", AAudio_convertResultToText(result));
		g_stream = NULL;
		return;
	}
	g_rate = AAudioStream_getSampleRate(g_stream);
	g_capacity = AAudioStream_getBufferCapacityInFrames(g_stream);
	/* A low-latency stream may start with a usable size far below its capacity; the target needs all of it. */
	AAudioStream_setBufferSizeInFrames(g_stream, g_capacity);
	g_maxTarget = g_capacity * 2 / 3;
	g_baseTarget = g_rate * TARGET_MS / 1000;
	if (g_baseTarget > g_maxTarget) {
		g_baseTarget = g_maxTarget;
	}
	if (g_target < g_baseTarget || g_target > g_maxTarget) {
		g_target = g_baseTarget;
	}
	g_adjust = 0.0;
	g_muted = false;
	g_fadeIn = false;
	g_lastOut[0] = 0;
	g_lastOut[1] = 0;
	resampler_reset();
	AAudioStream_requestStart(g_stream);
	/* A stream on an AudioTrack only begins to play once its buffer has been full: filled with silence here. */
	prime(g_capacity);
	g_starting = 60;
	g_level = g_target;
	g_lastXRuns = AAudioStream_getXRunCount(g_stream); /* an empty moment while starting is not a stall */
	LOGI("audio: %d Hz, burst %d, capacity %d, target %d frames", g_rate, AAudioStream_getFramesPerBurst(g_stream), g_capacity,
	     g_target);
}

void audio_stop(void) {
	if (g_stream) {
		AAudioStream_requestStop(g_stream);
		AAudioStream_close(g_stream);
		g_stream = NULL;
	}
}

void audio_push(const int16_t* samples, size_t pairs, int speed) {
	static int16_t out[OUT_MAX * 2];
	if (!g_stream || pairs == 0 || pairs > PUSH_MAX) {
		return;
	}
	if (speed > 1) {
		if (!g_muted) {
			resampler_reset();
			fade_out();
			if (!g_stream) {
				return;
			}
			g_muted = true;
		}
		int32_t before = queued();
		if (g_starting && (before <= g_target || !--g_starting)) {
			g_starting = 0;
		}
		if (!g_starting && before < g_target) {
			write_silence(g_target - before);
		}
		if (g_stream) {
			g_lastXRuns = AAudioStream_getXRunCount(g_stream);
		}
		return;
	}
	if (g_muted) {
		g_muted = false;
		g_fadeIn = true;
		g_adjust = 0.0;
		int32_t queuedNow = queued();
		if (!g_starting && queuedNow < g_target / 2) {
			write_silence(g_target / 2 - queuedNow);
			if (!g_stream) {
				return;
			}
		}
		g_level = queued();
		g_lastXRuns = AAudioStream_getXRunCount(g_stream);
	}
	int32_t before = queued();
	if (g_starting) {
		/* The silence audio_start filled the stream with plays down to the target first (a tenth of a second on the
		 * Retroid): the game's sound of that moment is dropped, not queued behind it as latency that the rate control
		 * would take many seconds to work off. Given up after a second, should the stream not play at all. */
		if (before > g_target && --g_starting) {
			return;
		}
		g_starting = 0;
		g_level = before;
		g_lastXRuns = AAudioStream_getXRunCount(g_stream);
	}
	int32_t xruns = AAudioStream_getXRunCount(g_stream);
	bool ranDry = before <= 0 || xruns > g_lastXRuns;
	if (ranDry) {
		g_underruns += xruns > g_lastXRuns ? xruns - g_lastXRuns : 1;
		g_lastXRuns = xruns;
		/* Allow RAISE_MS more slack, at most once per RAISE_COOLDOWN_NS (one stall, one step). */
		int64_t now = now_ns();
		if (g_target < g_maxTarget && now - g_lastRaise >= RAISE_COOLDOWN_NS) {
			g_lastRaise = now;
			g_target += g_rate * RAISE_MS / 1000;
			if (g_target > g_maxTarget) {
				g_target = g_maxTarget;
			}
		}
		/* Ran dry (a long stall): put the slack back, or every later frame would crackle too. */
		if (before <= 0) {
			prime(g_target / 2);
		}
	}
	size_t frames = resample(samples, pairs, (double) g_rate * (1.0 + g_adjust), out);
	if (frames) {
		if (g_fadeIn) {
			g_fadeIn = false;
			size_t ramp = frames < FADE_FRAMES ? frames : FADE_FRAMES;
			for (size_t i = 0; i < ramp; ++i) {
				float gain = (float) (i + 1) / (float) (ramp + 1);
				out[i * 2] = (int16_t) ((float) out[i * 2] * gain);
				out[i * 2 + 1] = (int16_t) ((float) out[i * 2 + 1] * gain);
			}
		}
		g_lastOut[0] = out[(frames - 1) * 2];
		g_lastOut[1] = out[(frames - 1) * 2 + 1];
		write_frames(out, frames);
	}
	if (!g_stream) {
		return;
	}
	/* Below the target: produce a touch more; above it: a touch less. Proportional, capped at MAX_DRIFT, quantised. The
	 * stream takes its frames a mixer period at a time (about one push's worth on the Retroid), so the count of queued
	 * frames is a sawtooth: steered by its average over about a second, or the pitch would wobble with it. */
	g_level += ((double) queued() - g_level) / 64.0;
	double error = ((double) g_target - g_level) / (double) g_target;
	error = error > 1.0 ? 1.0 : error < -1.0 ? -1.0 : error;
	g_adjust = round(error * MAX_DRIFT * STEPS) / STEPS;
}

void audio_stats(int* underruns, int* queuedFrames, int* target) {
	*underruns = g_underruns;
	*queuedFrames = g_stream ? queued() : 0;
	*target = g_target;
}
