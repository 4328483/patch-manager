/* gl2d.c — EGL + GLES2 2D 批量渲染实现 */
#include "gl2d.h"

#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <X11/Xlib.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define MAX_VERTS 60000
#define VERT_FLOATS 16

static EGLDisplay s_dpy = EGL_NO_DISPLAY;
static EGLSurface s_surf = EGL_NO_SURFACE;
static EGLContext s_ctx = EGL_NO_CONTEXT;
static int s_ready = 0;
static int s_off = 0;            /* 当前是否离屏（pbuffer） */

static GLuint s_prog = 0, s_vbo = 0;
static GLint  s_a0, s_a1, s_a2, s_a3, s_u_size, s_u_tex;
static float  s_verts[MAX_VERTS * VERT_FLOATS];
static int    s_nverts = 0;
static int    s_vw = 0, s_vh = 0;      /* 视口尺寸 */
static int    s_has_clip = 0;
static float  s_clip[4];
static int    s_font_tex = 0, s_texx = 1, s_texy = 1;

static const char *VS =
    "attribute vec4 a0;\n"      /* pos.xy, uv.xy */
    "attribute vec4 a1;\n"      /* rgba */
    "attribute vec4 a2;\n"      /* local.xy, half.xy */
    "attribute vec4 a3;\n"      /* radius, soft, mode, extra(thick) */
    "uniform vec2 u_size;\n"
    "varying vec2 v_uv; varying vec4 v_col; varying vec4 v_rect; varying vec4 v_shape;\n"
    "void main(){\n"
    "  vec2 p = a0.xy;\n"
    "  gl_Position = vec4(p.x / u_size.x * 2.0 - 1.0, 1.0 - p.y / u_size.y * 2.0, 0.0, 1.0);\n"
    "  v_uv = a0.zw; v_col = a1; v_rect = a2; v_shape = a3;\n"
    "}\n";

static const char *FS =
    "precision mediump float;\n"
    "uniform sampler2D u_tex;\n"
    "varying vec2 v_uv; varying vec4 v_col; varying vec4 v_rect; varying vec4 v_shape;\n"
    "float sdRoundBox(vec2 p, vec2 b, float r){\n"
    "  vec2 q = abs(p) - b + vec2(r);\n"
    "  return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r;\n"
    "}\n"
    "void main(){\n"
    "  float cov = 1.0;\n"
    "  float mode = v_shape.z;\n"
    "  if (mode > 0.5 && mode < 1.5) {\n"          /* 圆角矩形填充 */
    "    float d = sdRoundBox(v_rect.xy, v_rect.zw, v_shape.x);\n"
    "    cov = clamp(0.5 - d, 0.0, 1.0);\n"
    "  } else if (mode > 2.5 && mode < 3.5) {\n"  /* 圆环 */
    "    float rr = v_rect.z;\n"
    "    float t = v_shape.w;\n"
    "    float d = abs(length(v_rect.xy) - (rr - t * 0.5)) - t * 0.5;\n"
    "    cov = clamp(0.5 - d, 0.0, 1.0);\n"
    "  } else if (mode > 3.5) {\n"                /* 圆角矩形描边 */
    "    float d1 = sdRoundBox(v_rect.xy, v_rect.zw, v_shape.x);\n"
    "    float t = v_shape.w;\n"
    "    float d2 = sdRoundBox(v_rect.xy, v_rect.zw - vec2(t), max(v_shape.x - t, 0.0));\n"
    "    float d = max(d1, -d2);\n"
    "    cov = clamp(0.5 - d, 0.0, 1.0);\n"
    "  } else if (mode < 0.5) {\n"                /* 字形纹理 */
    "    cov = texture2D(u_tex, v_uv).a;\n"
    "  }\n"
    "  gl_FragColor = vec4(v_col.rgb, v_col.a * cov);\n"
    "}\n";

static GLuint compile(GLenum type, const char *src)
{
    GLuint sh = glCreateShader(type);
    glShaderSource(sh, 1, &src, NULL);
    glCompileShader(sh);
    GLint ok = 0;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetShaderInfoLog(sh, sizeof log, NULL, log);
        fprintf(stderr, "patchmanagerd: shader compile failed: %s\n", log);
        glDeleteShader(sh);
        return 0;
    }
    return sh;
}

static void put_col(float *v, uint32_t col)
{
    v[4] = (float)((col >> 24) & 0xFF) / 255.0f;
    v[5] = (float)((col >> 16) & 0xFF) / 255.0f;
    v[6] = (float)((col >> 8) & 0xFF) / 255.0f;
    v[7] = (float)(col & 0xFF) / 255.0f;
}

static float *push_vertex(void)
{
    if (s_nverts >= MAX_VERTS) g2_flush();
    float *v = s_verts + (size_t)s_nverts * VERT_FLOATS;
    s_nverts++;
    memset(v, 0, sizeof(float) * VERT_FLOATS);
    return v;
}

/* 实心（模式 2）顶点：任意三角形 */
static void solid_tri(float x0, float y0, float x1, float y1, float x2, float y2, uint32_t col)
{
    float *a = push_vertex(); a[0] = x0; a[1] = y0; put_col(a, col); a[14] = 2.0f;
    float *b = push_vertex(); b[0] = x1; b[1] = y1; put_col(b, col); b[14] = 2.0f;
    float *c = push_vertex(); c[0] = x2; c[1] = y2; put_col(c, col); c[14] = 2.0f;
}

void g2_rect(float x, float y, float w, float h, uint32_t col)
{
    g2_rrect(x, y, w, h, 0.0f, col);
}

/* SDF 形状：在矩形内生成 2 个三角形 */
static void sdf_quad(float x, float y, float w, float h, float cx, float cy,
                     float hx, float hy, float radius, float mode, float thick, uint32_t col)
{
    float xs[4] = { x, x + w, x + w, x };
    float ys[4] = { y, y, y + h, y + h };
    float lx[4] = { -hx, hx, hx, -hx };
    float ly[4] = { -hy, -hy, hy, hy };
    int idx[6] = { 0, 1, 2, 0, 2, 3 };
    for (int i = 0; i < 6; i++) {
        int k = idx[i];
        float *v = push_vertex();
        v[0] = xs[k]; v[1] = ys[k];
        put_col(v, col);
        v[8] = lx[k]; v[9] = ly[k];
        v[10] = hx; v[11] = hy;
        v[12] = radius; v[13] = 1.0f; v[14] = mode; v[15] = thick;
    }
}

void g2_rrect(float x, float y, float w, float h, float r, uint32_t col)
{
    if (w <= 0.0f || h <= 0.0f) return;
    if (r > w * 0.5f) r = w * 0.5f;
    if (r > h * 0.5f) r = h * 0.5f;
    if (r < 0.0f) r = 0.0f;
    sdf_quad(x, y, w, h, x + w * 0.5f, y + h * 0.5f, w * 0.5f, h * 0.5f, r, 1.0f, 0.0f, col);
}

void g2_rrect_line(float x, float y, float w, float h, float r, float thick, uint32_t col)
{
    if (w <= 0.0f || h <= 0.0f || thick <= 0.0f) return;
    if (r > w * 0.5f) r = w * 0.5f;
    if (r > h * 0.5f) r = h * 0.5f;
    sdf_quad(x, y, w, h, x + w * 0.5f, y + h * 0.5f, w * 0.5f, h * 0.5f, r, 4.0f, thick, col);
}

void g2_circle(float cx, float cy, float r, uint32_t col)
{
    if (r <= 0.0f) return;
    sdf_quad(cx - r, cy - r, r * 2.0f, r * 2.0f, cx, cy, r, r, r, 1.0f, 0.0f, col);
}

void g2_ring(float cx, float cy, float r_outer, float thick, uint32_t col)
{
    if (r_outer <= 0.0f || thick <= 0.0f) return;
    sdf_quad(cx - r_outer, cy - r_outer, r_outer * 2.0f, r_outer * 2.0f, cx, cy,
             r_outer, r_outer, r_outer, 3.0f, thick, col);
}

void g2_line(float x0, float y0, float x1, float y1, float w, uint32_t col)
{
    float dx = x1 - x0, dy = y1 - y0;
    float len = sqrtf(dx * dx + dy * dy);
    if (len < 0.0001f || w <= 0.0f) return;
    float nx = -dy / len * w * 0.5f, ny = dx / len * w * 0.5f;
    float ax = x0 + nx, ay = y0 + ny, bx = x0 - nx, by = y0 - ny;
    float cx = x1 - nx, cy = y1 - ny, dx2 = x1 + nx, dy2 = y1 + ny;
    solid_tri(ax, ay, bx, by, cx, cy, col);
    solid_tri(ax, ay, cx, cy, dx2, dy2, col);
}

void g2_line_cap(float x0, float y0, float x1, float y1, float w, uint32_t col)
{
    g2_line(x0, y0, x1, y1, w, col);
    g2_circle(x0, y0, w * 0.5f, col);
    g2_circle(x1, y1, w * 0.5f, col);
}

void g2_polyline(const float *pts, int n, float w, uint32_t col)
{
    for (int i = 0; i + 1 < n; i++)
        g2_line_cap(pts[i * 2], pts[i * 2 + 1], pts[i * 2 + 2], pts[i * 2 + 3], w, col);
}

void g2_tri(float x0, float y0, float x1, float y1, float x2, float y2, uint32_t col)
{
    solid_tri(x0, y0, x1, y1, x2, y2, col);
}

void g2_set_font_tex(unsigned int tex, int tex_w, int tex_h)
{
    s_font_tex = (int)tex;
    s_texx = tex_w > 0 ? tex_w : 1;
    s_texy = tex_h > 0 ? tex_h : 1;
}

void g2_tex_quad(float x, float y, float w, float h, float u0, float v0, float u1, float v1, uint32_t col)
{
    float xs[4] = { x, x + w, x + w, x };
    float ys[4] = { y, y, y + h, y + h };
    float us[4] = { u0 / s_texx, u1 / s_texx, u1 / s_texx, u0 / s_texx };
    float vs[4] = { v0 / s_texy, v0 / s_texy, v1 / s_texy, v1 / s_texy };
    int idx[6] = { 0, 1, 2, 0, 2, 3 };
    for (int i = 0; i < 6; i++) {
        int k = idx[i];
        float *v = push_vertex();
        v[0] = xs[k]; v[1] = ys[k];
        v[2] = us[k]; v[3] = vs[k];
        put_col(v, col);
        v[14] = 0.0f;
    }
}

void g2_flush(void)
{
    if (!s_ready || s_nverts == 0) { s_nverts = 0; return; }
    glUseProgram(s_prog);
    glUniform2f(s_u_size, (float)s_vw, (float)s_vh);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, (GLuint)s_font_tex);
    glUniform1i(s_u_tex, 0);

    glBindBuffer(GL_ARRAY_BUFFER, s_vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)((size_t)s_nverts * VERT_FLOATS * sizeof(float)),
                 s_verts, GL_STREAM_DRAW);

    const GLsizei stride = VERT_FLOATS * sizeof(float);
    const uint8_t *base = (const uint8_t *)0;
    glEnableVertexAttribArray((GLuint)s_a0);
    glVertexAttribPointer((GLuint)s_a0, 4, GL_FLOAT, GL_FALSE, stride, base + 0);
    glEnableVertexAttribArray((GLuint)s_a1);
    glVertexAttribPointer((GLuint)s_a1, 4, GL_FLOAT, GL_FALSE, stride, base + 4 * sizeof(float));
    glEnableVertexAttribArray((GLuint)s_a2);
    glVertexAttribPointer((GLuint)s_a2, 4, GL_FLOAT, GL_FALSE, stride, base + 8 * sizeof(float));
    glEnableVertexAttribArray((GLuint)s_a3);
    glVertexAttribPointer((GLuint)s_a3, 4, GL_FLOAT, GL_FALSE, stride, base + 12 * sizeof(float));

    glDrawArrays(GL_TRIANGLES, 0, s_nverts);
    s_nverts = 0;
}

void g2_set_clip(float x, float y, float w, float h)
{
    g2_flush();
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > s_vw) w = s_vw - x;
    if (y + h > s_vh) h = s_vh - y;
    if (w < 0) w = 0;
    if (h < 0) h = 0;
    s_has_clip = 1;
    s_clip[0] = x; s_clip[1] = y; s_clip[2] = w; s_clip[3] = h;
    glEnable(GL_SCISSOR_TEST);
    glScissor((GLint)x, s_vh - (GLint)(y + h), (GLsizei)w, (GLsizei)h);
}

void g2_clear_clip(void)
{
    g2_flush();
    s_has_clip = 0;
    glDisable(GL_SCISSOR_TEST);
}

void g2_begin(int w, int h, uint32_t clear_rgba)
{
    s_vw = w;
    s_vh = h;
    s_nverts = 0;
    glViewport(0, 0, w, h);
    glDisable(GL_SCISSOR_TEST);
    s_has_clip = 0;
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glClearColor((float)((clear_rgba >> 24) & 0xFF) / 255.0f,
                 (float)((clear_rgba >> 16) & 0xFF) / 255.0f,
                 (float)((clear_rgba >> 8) & 0xFF) / 255.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
}

void g2_end(void)
{
    g2_clear_clip();
    g2_flush();
    if (s_surf != EGL_NO_SURFACE && s_dpy != EGL_NO_DISPLAY)
        eglSwapBuffers(s_dpy, s_surf);
    glFlush();
}

void g2_read_pixels(unsigned char *rgba)
{
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, s_vw, s_vh, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
}

int g2_ready(void) { return s_ready; }

static int init_gl_objects(void)
{
    GLuint vs = compile(GL_VERTEX_SHADER, VS);
    GLuint fs = compile(GL_FRAGMENT_SHADER, FS);
    if (!vs || !fs) return -1;
    s_prog = glCreateProgram();
    glAttachShader(s_prog, vs);
    glAttachShader(s_prog, fs);
    glLinkProgram(s_prog);
    GLint ok = 0;
    glGetProgramiv(s_prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetProgramInfoLog(s_prog, sizeof log, NULL, log);
        fprintf(stderr, "patchmanagerd: program link failed: %s\n", log);
        return -1;
    }
    s_a0 = glGetAttribLocation(s_prog, "a0");
    s_a1 = glGetAttribLocation(s_prog, "a1");
    s_a2 = glGetAttribLocation(s_prog, "a2");
    s_a3 = glGetAttribLocation(s_prog, "a3");
    s_u_size = glGetUniformLocation(s_prog, "u_size");
    s_u_tex = glGetUniformLocation(s_prog, "u_tex");
    glGenBuffers(1, &s_vbo);
    s_ready = 1;
    return 0;
}

int g2_init_window(void *display, unsigned long window, int w, int h)
{
    s_off = 0;
    s_dpy = eglGetDisplay((EGLNativeDisplayType)display);
    if (s_dpy == EGL_NO_DISPLAY) { fprintf(stderr, "patchmanagerd: eglGetDisplay failed\n"); return -1; }
    if (!eglInitialize(s_dpy, NULL, NULL)) { fprintf(stderr, "patchmanagerd: eglInitialize failed\n"); return -1; }
    if (!eglBindAPI(EGL_OPENGL_ES_API)) { fprintf(stderr, "patchmanagerd: eglBindAPI failed\n"); return -1; }
    EGLint cfg_attr[] = {
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_NONE
    };
    EGLConfig cfg;
    EGLint n = 0;
    if (!eglChooseConfig(s_dpy, cfg_attr, &cfg, 1, &n) || n < 1) {
        fprintf(stderr, "patchmanagerd: eglChooseConfig failed (0x%x)\n", eglGetError());
        return -1;
    }
    s_surf = eglCreateWindowSurface(s_dpy, cfg, (EGLNativeWindowType)window, NULL);
    if (s_surf == EGL_NO_SURFACE) {
        fprintf(stderr, "patchmanagerd: eglCreateWindowSurface failed (0x%x)\n", eglGetError());
        return -1;
    }
    EGLint ctx_attr[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
    s_ctx = eglCreateContext(s_dpy, cfg, EGL_NO_CONTEXT, ctx_attr);
    if (s_ctx == EGL_NO_CONTEXT) { fprintf(stderr, "patchmanagerd: eglCreateContext failed\n"); return -1; }
    if (!eglMakeCurrent(s_dpy, s_surf, s_surf, s_ctx)) {
        fprintf(stderr, "patchmanagerd: eglMakeCurrent failed (0x%x)\n", eglGetError());
        return -1;
    }
    eglSwapInterval(s_dpy, 0);
    return init_gl_objects();
}

int g2_init_pbuffer(int w, int h)
{
    s_off = 1;
    s_dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (s_dpy == EGL_NO_DISPLAY) { fprintf(stderr, "patchmanagerd: eglGetDisplay failed\n"); return -1; }
    if (!eglInitialize(s_dpy, NULL, NULL)) { fprintf(stderr, "patchmanagerd: eglInitialize failed\n"); return -1; }
    if (!eglBindAPI(EGL_OPENGL_ES_API)) { fprintf(stderr, "patchmanagerd: eglBindAPI failed\n"); return -1; }
    EGLint cfg_attr[] = {
        EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_NONE
    };
    EGLConfig cfg;
    EGLint n = 0;
    if (!eglChooseConfig(s_dpy, cfg_attr, &cfg, 1, &n) || n < 1) {
        fprintf(stderr, "patchmanagerd: eglChooseConfig(pbuffer) failed (0x%x)\n", eglGetError());
        return -1;
    }
    EGLint pb_attr[] = { EGL_WIDTH, w, EGL_HEIGHT, h, EGL_NONE };
    s_surf = eglCreatePbufferSurface(s_dpy, cfg, pb_attr);
    if (s_surf == EGL_NO_SURFACE) { fprintf(stderr, "patchmanagerd: eglCreatePbufferSurface failed (0x%x)\n", eglGetError()); return -1; }
    EGLint ctx_attr[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
    s_ctx = eglCreateContext(s_dpy, cfg, EGL_NO_CONTEXT, ctx_attr);
    if (s_ctx == EGL_NO_CONTEXT) { fprintf(stderr, "patchmanagerd: eglCreateContext failed\n"); return -1; }
    if (!eglMakeCurrent(s_dpy, s_surf, s_surf, s_ctx)) { fprintf(stderr, "patchmanagerd: eglMakeCurrent failed (0x%x)\n", eglGetError()); return -1; }
    return init_gl_objects();
}

void g2_shutdown(void)
{
    if (s_dpy != EGL_NO_DISPLAY) {
        eglMakeCurrent(s_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (s_surf != EGL_NO_SURFACE) eglDestroySurface(s_dpy, s_surf);
        if (s_ctx != EGL_NO_CONTEXT) eglDestroyContext(s_dpy, s_ctx);
        eglTerminate(s_dpy);
    }
    s_dpy = EGL_NO_DISPLAY; s_surf = EGL_NO_SURFACE; s_ctx = EGL_NO_CONTEXT; s_ready = 0;
}