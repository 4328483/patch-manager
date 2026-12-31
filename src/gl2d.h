/* gl2d.h — EGL + OpenGL ES 2.0 批量 2D 绘制（圆角矩形 SDF、任意实心几何、字形纹理） */
#ifndef PATCHMANAGER_GL2D_H
#define PATCHMANAGER_GL2D_H

#include <stdint.h>

/* 颜色统一用 0xRRGGBBAA */
int  g2_init_window(void *display, unsigned long window, int w, int h);
int  g2_init_pbuffer(int w, int h);
void g2_shutdown(void);
int  g2_ready(void);

void g2_begin(int w, int h, uint32_t clear_rgba);
void g2_end(void);
void g2_flush(void);

void g2_set_clip(float x, float y, float w, float h);
void g2_clear_clip(void);

void g2_rect(float x, float y, float w, float h, uint32_t col);
void g2_rrect(float x, float y, float w, float h, float r, uint32_t col);
void g2_rrect_line(float x, float y, float w, float h, float r, float thick, uint32_t col);
void g2_circle(float cx, float cy, float r, uint32_t col);
void g2_ring(float cx, float cy, float r_outer, float thick, uint32_t col);
void g2_line(float x0, float y0, float x1, float y1, float w, uint32_t col);
void g2_line_cap(float x0, float y0, float x1, float y1, float w, uint32_t col);
void g2_polyline(const float *pts, int n, float w, uint32_t col); /* pts: x0,y0,x1,y1,... 带圆帽 */
void g2_tri(float x0, float y0, float x1, float y1, float x2, float y2, uint32_t col);

/* 字形等纹理四边形：uv 为像素坐标（0..atlas） */
void g2_set_font_tex(unsigned int tex, int tex_w, int tex_h);
void g2_tex_quad(float x, float y, float w, float h, float u0, float v0, float u1, float v1, uint32_t col);

/* 离屏截图：读回 RGBA 像素（行序自下而上，调用方翻转） */
void g2_read_pixels(unsigned char *rgba);

#endif