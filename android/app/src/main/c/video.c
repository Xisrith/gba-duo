/* video.c: the two screens. Each is a window with an EGL surface of its own; one GLES2 context draws both, on the
 * emulation thread: the screen black, then the screen's last picture as one textured rectangle at the screen's scale,
 * centred (spec 9). The GBA colour correction is in the fragment shader.
 *
 * The bottom is drawn nearest-neighbour: its scale is a whole number, and the old app drew a mirrored menu unfiltered.
 * The top is drawn as the old app's GameView drew it (emu/GameView.kt drawPicture, drawPrescaled; shaders/blit): at a
 * scale that is not a whole number (6.75 on the Retroid), nearest-neighbour would give columns and rows of 6 or 7
 * screen pixels, which shimmer as the game scrolls, so each screen pixel is the average of exactly the area it covers
 * of the colour-corrected picture. The old app got there by drawing the picture, corrected, nearest-neighbour at the
 * next whole scale (ScreenFit.prescale) into an offscreen texture and averaging each screen pixel's footprint in that.
 * A whole-number copy holds nothing its source does not, so here the offscreen texture is the corrected picture at its
 * own size and the footprint is averaged in it: the same areas of the same colours, a 49th of the texture. */
#include "app.h"

#include "BottomFit.h"
#include "ScreenFit.h"

#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <math.h>
#include <string.h>

/* The largest picture a screen is given: the core's largest bottom canvas (duo_screens.h). */
#define PICTURE_MAX_W 512
#define PICTURE_MAX_H 384

/* The old app's limit on its whole-scale offscreen texture (GameView.kt): past it the picture was drawn unsmoothed. */
#define MAX_PRESCALE_SIDE 4096

struct Screen {
	EGLSurface surface;
	bool fresh;   /* the surface has not been current yet */
	bool dirty;   /* the picture or the surface changed since the screen was last drawn */
	bool upload;  /* pixels is newer than the texture */
	GLuint texture;
	unsigned textureW, textureH;
	unsigned w, h; /* the picture's size; 0: none, the screen is black */
	uint32_t pixels[PICTURE_MAX_W * PICTURE_MAX_H]; /* XRGB8888, w to a row */
};

static struct Screen g_screens[SCREEN_COUNT];
static EGLDisplay g_display = EGL_NO_DISPLAY;
static EGLConfig g_config;
static EGLContext g_context = EGL_NO_CONTEXT;
static int g_current = -1; /* the screen whose surface is current */
static GLuint g_program;
static GLint g_correction;
static GLint g_flip;
static bool g_colorCorrection = true;
/* The top's smoothing: the program that averages a screen pixel's footprint, and the corrected picture it reads. */
static GLuint g_areaProgram;
static GLint g_areaSource, g_areaTarget;
static GLuint g_corrected, g_correctedTarget;
static unsigned g_correctedW, g_correctedH;
static bool g_smooth = true;  /* off: a debug extra, for screenshots that hold the core's own pixels */
static bool g_smoothBroken;   /* the GPU does not draw into a texture: the top is drawn unsmoothed */
static float g_topScale = 1.0f;
static int g_bottomScale = 1;
static unsigned g_canvasW, g_canvasH;

static const char g_vertexShader[] =
	"attribute vec2 corner;\n"
	"varying vec2 uv;\n"
	"uniform float flip;\n" /* 1: the texture's first row is the top of what is drawn (a screen); 0: its bottom */
	"void main() {\n"
	"	uv = vec2(corner.x, mix(corner.y, 1.0 - corner.y, flip));\n"
	"	gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);\n"
	"}\n";

/* The picture's bytes are XRGB8888 read as RGBA: blue, green, red, and an X that is not alpha. The correction is the old
 * app's "GBA screen" (app/src/main/assets/shaders/color_correction.glsl, ccMode 1: mGBA's gba-color shader, MPL-2.0),
 * its formula and constants as they are there. */
static const char g_fragmentShader[] =
	"#ifdef GL_FRAGMENT_PRECISION_HIGH\n"
	"precision highp float;\n"
	"#else\n"
	"precision mediump float;\n"
	"#endif\n"
	"varying vec2 uv;\n"
	"uniform sampler2D picture;\n"
	"uniform float correction;\n"
	"void main() {\n"
	"	vec3 c = texture2D(picture, uv).bgr;\n"
	"	if (correction > 0.5) {\n"
	"		const float darken = 0.5;\n"
	"		vec3 lin = pow(c, vec3(2.2 + darken)) * 0.99;\n"
	"		mat3 m = mat3(0.84, 0.09, 0.15,\n"
	"		              0.18, 0.67, 0.10,\n"
	"		              0.00, 0.26, 0.73);\n"
	"		c = pow(clamp(m * lin, 0.0, 1.0), vec3(1.0 / 2.5 + darken * 0.125));\n"
	"	}\n"
	"	gl_FragColor = vec4(c, 1.0);\n"
	"}\n";

/* The old app's shaders/blit/fragment.glsl, for a source that is the picture at its own size instead of a whole-number
 * copy of it: the screen pixel's footprint in the picture is under one game pixel wide, so it lies in at most two game
 * pixels each way, and its average is those four colours weighted by the share of the footprint in each. */
static const char g_areaShader[] =
	"#ifdef GL_FRAGMENT_PRECISION_HIGH\n"
	"precision highp float;\n"
	"#else\n"
	"precision mediump float;\n"
	"#endif\n"
	"varying vec2 uv;\n"
	"uniform sampler2D picture;\n" /* the corrected picture, sampled without filtering */
	"uniform vec2 sourceSize;\n"    /* its size in game pixels */
	"uniform vec2 targetSize;\n"    /* its size on the screen */
	"void main() {\n"
	"	vec2 ratio = sourceSize / targetSize;\n"      /* game pixels under one screen pixel (under 1) */
	"	vec2 lo = uv * sourceSize - ratio * 0.5;\n"   /* the screen pixel's footprint, in game pixels */
	"	vec2 hi = lo + ratio;\n"
	"	vec2 first = floor(lo);\n"
	"	vec2 next = max(hi - (first + 1.0), 0.0) / ratio;\n" /* the share of the footprint past the first game pixel */
	"	vec2 texel = 1.0 / sourceSize;\n"
	"	vec2 at = (first + 0.5) * texel;\n"
	"	vec3 a = texture2D(picture, at).rgb;\n"
	"	vec3 b = texture2D(picture, at + vec2(texel.x, 0.0)).rgb;\n"
	"	vec3 c = texture2D(picture, at + vec2(0.0, texel.y)).rgb;\n"
	"	vec3 d = texture2D(picture, at + texel).rgb;\n"
	"	gl_FragColor = vec4(mix(mix(a, b, next.x), mix(c, d, next.x), next.y), 1.0);\n"
	"}\n";

static const GLfloat g_corners[] = { 0, 0, 1, 0, 0, 1, 1, 1 };

static bool egl_open(void) {
	if (g_context != EGL_NO_CONTEXT) {
		return true;
	}
	g_display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
	if (g_display == EGL_NO_DISPLAY || !eglInitialize(g_display, NULL, NULL)) {
		LOGE("video: no EGL display (0x%x)", eglGetError());
		return false;
	}
	const EGLint want[] = { EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RED_SIZE, 8,
		                    EGL_GREEN_SIZE,      8,                  EGL_BLUE_SIZE,    8,              EGL_NONE };
	EGLint count = 0;
	if (!eglChooseConfig(g_display, want, &g_config, 1, &count) || count < 1) {
		LOGE("video: no EGL config (0x%x)", eglGetError());
		return false;
	}
	const EGLint version[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
	g_context = eglCreateContext(g_display, g_config, EGL_NO_CONTEXT, version);
	if (g_context == EGL_NO_CONTEXT) {
		LOGE("video: no GLES2 context (0x%x)", eglGetError());
		return false;
	}
	return true;
}

static GLuint shader_make(GLenum type, const char* source) {
	GLuint shader = glCreateShader(type);
	glShaderSource(shader, 1, &source, NULL);
	glCompileShader(shader);
	GLint ok = 0;
	glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		char log[512];
		glGetShaderInfoLog(shader, sizeof(log), NULL, log);
		LOGE("video: shader: %s", log);
	}
	return shader;
}

static GLuint program_link(const char* fragmentShader) {
	GLuint program = glCreateProgram();
	glAttachShader(program, shader_make(GL_VERTEX_SHADER, g_vertexShader));
	glAttachShader(program, shader_make(GL_FRAGMENT_SHADER, fragmentShader));
	glBindAttribLocation(program, 0, "corner");
	glLinkProgram(program);
	glUseProgram(program);
	glUniform1i(glGetUniformLocation(program, "picture"), 0);
	glUniform1f(glGetUniformLocation(program, "flip"), 1.0f);
	return program;
}

/* With a surface current for the first time: the two programs, and the rectangle's corners. */
static void program_make(void) {
	g_areaProgram = program_link(g_areaShader);
	g_areaSource = glGetUniformLocation(g_areaProgram, "sourceSize");
	g_areaTarget = glGetUniformLocation(g_areaProgram, "targetSize");
	g_program = program_link(g_fragmentShader);
	g_correction = glGetUniformLocation(g_program, "correction");
	g_flip = glGetUniformLocation(g_program, "flip");
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, g_corners);
	glEnableVertexAttribArray(0);
	glDisable(GL_DITHER);
}

static bool make_current(int screen) {
	struct Screen* s = &g_screens[screen];
	if (g_current != screen) {
		if (!eglMakeCurrent(g_display, s->surface, s->surface, g_context)) {
			LOGE("video: screen %d cannot be drawn on (0x%x)", screen, eglGetError());
			g_current = -1;
			return false;
		}
		g_current = screen;
	}
	if (s->fresh) {
		s->fresh = false;
		/* The emulation thread paces itself by the clock (main.c): showing a picture never waits for the screen. */
		eglSwapInterval(g_display, 0);
	}
	if (!g_program) {
		program_make();
	}
	return true;
}

void video_set_window(int screen, ANativeWindow* window) {
	struct Screen* s = &g_screens[screen];
	if (s->surface != EGL_NO_SURFACE) {
		eglMakeCurrent(g_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
		g_current = -1;
		eglDestroySurface(g_display, s->surface);
		s->surface = EGL_NO_SURFACE;
	}
	if (!window || !egl_open()) {
		return;
	}
	EGLint format = 0;
	eglGetConfigAttrib(g_display, g_config, EGL_NATIVE_VISUAL_ID, &format);
	ANativeWindow_setBuffersGeometry(window, 0, 0, format);
	s->surface = eglCreateWindowSurface(g_display, g_config, window, NULL);
	if (s->surface == EGL_NO_SURFACE) {
		LOGE("video: no surface for screen %d (0x%x)", screen, eglGetError());
		return;
	}
	s->fresh = true;
	s->dirty = true;
}

void video_set_scales(float topScale, int bottomScale, unsigned bottomCanvasW, unsigned bottomCanvasH) {
	g_topScale = topScale;
	g_bottomScale = bottomScale;
	g_canvasW = bottomCanvasW;
	g_canvasH = bottomCanvasH;
	g_screens[SCREEN_TOP].dirty = true;
	g_screens[SCREEN_BOTTOM].dirty = true;
}

void video_set_color_correction(bool on) {
	g_colorCorrection = on;
	g_screens[SCREEN_TOP].dirty = true;
	g_screens[SCREEN_BOTTOM].dirty = true;
}

void video_set_smooth(bool on) {
	g_smooth = on;
	g_screens[SCREEN_TOP].dirty = true;
}

void video_frame(int screen, const void* data, unsigned w, unsigned h, size_t pitch) {
	struct Screen* s = &g_screens[screen];
	if (w > PICTURE_MAX_W || h > PICTURE_MAX_H) {
		return;
	}
	if (!data) {
		w = 0;
		h = 0;
	}
	/* The pitch may be more than the width (the widened battle picture cut to a narrower canvas): rows packed here. */
	for (unsigned y = 0; y < h; ++y) {
		memcpy(s->pixels + (size_t) y * w, (const uint8_t*) data + (size_t) y * pitch, (size_t) w * sizeof(*s->pixels));
	}
	s->w = w;
	s->h = h;
	s->upload = true;
	s->dirty = true;
}

/* Where a w x h picture goes on a screen of sw x sh pixels, from the screen's top left. */
static struct Placement placement(int screen, int w, int h, int sw, int sh) {
	float scale = g_topScale;
	if (screen == SCREEN_BOTTOM) {
		if ((unsigned) w == g_canvasW && (unsigned) h == g_canvasH) {
			/* The bottom canvas: at the bottom's whole scale, one game pixel as large as on the top. */
			return BottomFit_place(w, h, sw, sh, g_bottomScale);
		}
		/* A mirrored menu, the game's whole frame on a canvas smaller than it: scaled to fit the screen, as the old app
		 * drew it (core/README.md, Gen3Bottom.kt renderMirror): the scale a fraction, the size rounded. */
		scale = fminf((float) sw / (float) w, (float) sh / (float) h);
	}
	int pw = (int) lroundf((float) w * scale);
	int ph = (int) lroundf((float) h * scale);
	int x = (sw - pw) / 2;
	int y = (sh - ph) / 2;
	return (struct Placement) { x, y, x + pw, y + ph };
}

static void texture_make(GLuint* texture) {
	glGenTextures(1, texture);
	glBindTexture(GL_TEXTURE_2D, *texture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

/* The offscreen texture of the top's smoothing at the picture's size; false (and the smoothing off for good) when the
 * GPU will not draw into it. Leaves it bound. */
static bool corrected_make(unsigned w, unsigned h) {
	if (!g_corrected) {
		texture_make(&g_corrected);
		glGenFramebuffers(1, &g_correctedTarget);
	}
	glBindTexture(GL_TEXTURE_2D, g_corrected);
	if (w == g_correctedW && h == g_correctedH) {
		return true;
	}
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (GLsizei) w, (GLsizei) h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glBindFramebuffer(GL_FRAMEBUFFER, g_correctedTarget);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_corrected, 0);
	bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	if (!complete) {
		LOGE("video: offscreen %ux%u not renderable, the top is drawn unsmoothed", w, h);
		g_smoothBroken = true;
		return false;
	}
	g_correctedW = w;
	g_correctedH = h;
	return true;
}

void video_present(int screen, bool always) {
	struct Screen* s = &g_screens[screen];
	if (s->surface == EGL_NO_SURFACE || (!always && !s->dirty) || !make_current(screen)) {
		return;
	}
	EGLint sw = 0;
	EGLint sh = 0;
	eglQuerySurface(g_display, s->surface, EGL_WIDTH, &sw);
	eglQuerySurface(g_display, s->surface, EGL_HEIGHT, &sh);
	glViewport(0, 0, sw, sh);
	glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);
	if (s->w && s->h) {
		if (!s->texture) {
			texture_make(&s->texture);
		} else {
			glBindTexture(GL_TEXTURE_2D, s->texture);
		}
		if (s->upload) {
			s->upload = false;
			if (s->w == s->textureW && s->h == s->textureH) {
				glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, (GLsizei) s->w, (GLsizei) s->h, GL_RGBA, GL_UNSIGNED_BYTE, s->pixels);
			} else {
				glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (GLsizei) s->w, (GLsizei) s->h, 0, GL_RGBA, GL_UNSIGNED_BYTE,
				             s->pixels);
				s->textureW = s->w;
				s->textureH = s->h;
			}
		}
		struct Placement at = placement(screen, (int) s->w, (int) s->h, sw, sh);
		struct ViewportSize size = { Placement_width(&at), Placement_height(&at) };
		/* GameView's rule: smoothed unless the scale is a whole number or its whole-scale texture would be too large. */
		int32_t factor = ScreenFit_prescale(&size, (int32_t) s->w, (int32_t) s->h);
		bool smooth = screen == SCREEN_TOP && g_smooth && !g_smoothBroken &&
		              !ScreenFit_isWholeNumber(&size, (int32_t) s->w, (int32_t) s->h) &&
		              (int32_t) s->w * factor <= MAX_PRESCALE_SIDE && (int32_t) s->h * factor <= MAX_PRESCALE_SIDE;
		glUseProgram(g_program);
		glUniform1f(g_correction, g_colorCorrection ? 1.0f : 0.0f);
		if (smooth && corrected_make(s->w, s->h)) {
			/* The picture, corrected, into the offscreen texture at its own size (first row first)... */
			glBindTexture(GL_TEXTURE_2D, s->texture);
			glBindFramebuffer(GL_FRAMEBUFFER, g_correctedTarget);
			glViewport(0, 0, (GLsizei) s->w, (GLsizei) s->h);
			glUniform1f(g_flip, 0.0f);
			glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
			glBindFramebuffer(GL_FRAMEBUFFER, 0);
			/* ...and each screen pixel the average of the area of it that it covers. */
			glBindTexture(GL_TEXTURE_2D, g_corrected);
			glUseProgram(g_areaProgram);
			glUniform2f(g_areaSource, (GLfloat) s->w, (GLfloat) s->h);
			glUniform2f(g_areaTarget, (GLfloat) size.width, (GLfloat) size.height);
		} else {
			glBindTexture(GL_TEXTURE_2D, s->texture);
			glUniform1f(g_flip, 1.0f);
		}
		glViewport(at.left, sh - at.bottom, size.width, size.height);
		glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
	}
	eglSwapBuffers(g_display, s->surface);
	s->dirty = false;
}

void video_close(void) {
	if (g_display != EGL_NO_DISPLAY) {
		eglMakeCurrent(g_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
		for (int i = 0; i < SCREEN_COUNT; ++i) {
			if (g_screens[i].surface != EGL_NO_SURFACE) {
				eglDestroySurface(g_display, g_screens[i].surface);
			}
		}
		if (g_context != EGL_NO_CONTEXT) {
			eglDestroyContext(g_display, g_context); /* the program and the textures go with it */
		}
		eglReleaseThread();
	}
	memset(g_screens, 0, sizeof(g_screens));
	g_context = EGL_NO_CONTEXT;
	g_current = -1;
	g_program = 0;
	g_areaProgram = 0;
	g_corrected = 0;
	g_correctedTarget = 0;
	g_correctedW = 0;
	g_correctedH = 0;
	g_colorCorrection = true;
	g_smooth = true;
	g_smoothBroken = false;
}
