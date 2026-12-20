/* video.c: the two screens. Each is a window with an EGL surface of its own; one GLES2 context draws both, on the
 * emulation thread: the screen black, then the screen's last picture as one textured rectangle, nearest-neighbour, at
 * the screen's scale and centred (spec 9). The GBA colour correction is in the fragment shader. */
#include "app.h"

#include "BottomFit.h"

#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <math.h>
#include <string.h>

/* The largest picture a screen is given: the core's largest bottom canvas (duo_screens.h). */
#define PICTURE_MAX_W 512
#define PICTURE_MAX_H 384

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
static bool g_colorCorrection = true;
static float g_topScale = 1.0f;
static int g_bottomScale = 1;
static unsigned g_canvasW, g_canvasH;

static const char g_vertexShader[] =
	"attribute vec2 corner;\n"
	"varying vec2 uv;\n"
	"void main() {\n"
	"	uv = vec2(corner.x, 1.0 - corner.y);\n"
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

/* With a surface current for the first time: the one program, and the rectangle's corners. */
static void program_make(void) {
	g_program = glCreateProgram();
	glAttachShader(g_program, shader_make(GL_VERTEX_SHADER, g_vertexShader));
	glAttachShader(g_program, shader_make(GL_FRAGMENT_SHADER, g_fragmentShader));
	glBindAttribLocation(g_program, 0, "corner");
	glLinkProgram(g_program);
	glUseProgram(g_program);
	g_correction = glGetUniformLocation(g_program, "correction");
	glUniform1i(glGetUniformLocation(g_program, "picture"), 0);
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
			glGenTextures(1, &s->texture);
			glBindTexture(GL_TEXTURE_2D, s->texture);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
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
		glViewport(at.left, sh - at.bottom, at.right - at.left, at.bottom - at.top);
		glUniform1f(g_correction, g_colorCorrection ? 1.0f : 0.0f);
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
	g_colorCorrection = true;
}
