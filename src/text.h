/* text.h — FreeType 字形图集、UTF-8 文本测量 / 排版 / 绘制 */
#ifndef PATCHMANAGER_TEXT_H
#define PATCHMANAGER_TEXT_H

#include <stdint.h>

int   text_init(const char *font_path);
void  text_shutdown(void);

int   text_measure(const char *s, int px, int bold);
void  text_draw(float x, float baseline, const char *s, int px, int bold, uint32_t col);
void  text_draw_spaced(float x, float baseline, const char *s, int px, int bold, uint32_t col, float spacing);

/* 段落排版：自动换行（CJK 逐字断行、ASCII 按词断行），返回占用高度 */
float text_block_height(float maxw, float line_h, const char *s, int px, int bold);
/* 绘制段落，返回排版底部 y。align：0 左对齐（x 为左边）1 居中（x 为中心）2 右对齐（x 为右边） */
float text_draw_block(float x, float top, float maxw, float line_h, const char *s, int px, int bold, uint32_t col, int align);

#endif