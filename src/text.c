/* text.c — FreeType 字形图集 + 文本绘制 */
#include "text.h"
#include "gl2d.h"

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H
#include <GLES2/gl2.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ATLAS 2048
#define HSIZE 16384

typedef struct {
    uint32_t cp;
    uint16_t px;
    uint8_t  bold;
    uint8_t  valid;
    int16_t  ax, ay;      /* 图集内位置 */
    int16_t  w, h;        /* 位图尺寸 */
    int16_t  left, top;   /* 相对基线偏移 */
    int16_t  adv;         /* 步进 */
} Glyph;

static FT_Library s_lib = NULL;
static FT_Face s_face = NULL;
static int s_cur_px = -1;
static GLuint s_tex = 0;
static Glyph s_tab[HSIZE];
static int s_ax = 0, s_ay = 0, s_rowh = 0;
static int s_font_px = 0;

static const char *FONT_CANDIDATES[] = {
    "/usr/share/fonts/noto/NotoSansCJKsc-Regular.otf",
    "/usr/share/fonts/opentype/noto/NotoSansCJKsc-Regular.otf",
    "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
    "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc",
    "/usr/share/fonts/truetype/wqy/wqy-microhei.ttc",
    "/usr/share/fonts/truetype/arphic/uming.ttc",
    NULL
};

static void atlas_reset(void)
{
    memset(s_tab, 0, sizeof s_tab);
    s_ax = 0; s_ay = 0; s_rowh = 0;
}

int text_init(const char *font_path)
{
    /* 每次调用都在当前 GL 上下文中（重新）创建字形图集纹理：窗口销毁后 EGL 上下文会重建，
     * 旧纹理 id 失效；若不重建，采样未绑定纹理得到 alpha=1，文字会变成实心方块。 */
    if (!s_face) {
    if (FT_Init_FreeType(&s_lib)) {
        fprintf(stderr, "patchmanagerd: FT_Init_FreeType failed\n");
        return -1;
    }
    const char *tries[16];
    int n = 0;
    if (font_path && *font_path) tries[n++] = font_path;
    const char *env = getenv("PATCHMANAGER_FONT");
    if (env && *env) tries[n++] = env;
    for (int i = 0; FONT_CANDIDATES[i] && n < 15; i++) tries[n++] = FONT_CANDIDATES[i];
    tries[n] = NULL;

    for (int i = 0; tries[i]; i++) {
        if (FT_New_Face(s_lib, tries[i], 0, &s_face) == 0) {
            if (FT_IS_SCALABLE(s_face)) {
                fprintf(stderr, "patchmanagerd: font %s\n", tries[i]);
                break;
            }
            FT_Done_Face(s_face);
            s_face = NULL;
        }
    }
    if (!s_face) {
        fprintf(stderr, "patchmanagerd: no usable font found (Chinese text would be missing)\n");
        return -1;
    }
    s_cur_px = -1;
    s_font_px = 0;
    }

    s_tex = 0;
    glGenTextures(1, &s_tex);
    glBindTexture(GL_TEXTURE_2D, s_tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    unsigned char *zero = (unsigned char *)calloc((size_t)ATLAS * ATLAS * 4, 1);
    /* 必须用 RGBA 而不是 GL_ALPHA：车机真实 GLES2 驱动（Mesa radeonsi 窗口表面）下
     * GL_ALPHA 纹理采样 .a 恒为 1.0，字形会全部变成实心方块（中文显示成乱码块）。 */
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, ATLAS, ATLAS, 0, GL_RGBA, GL_UNSIGNED_BYTE, zero);
    free(zero);
    g2_set_font_tex(s_tex, ATLAS, ATLAS);
    atlas_reset();
    return 0;
}

void text_shutdown(void)
{
    if (s_tex) { glDeleteTextures(1, &s_tex); s_tex = 0; }
    if (s_face) { FT_Done_Face(s_face); s_face = NULL; }
    if (s_lib) { FT_Done_FreeType(s_lib); s_lib = NULL; }
}

static int utf8_next(const char **ps, uint32_t *out)
{
    const unsigned char *s = (const unsigned char *)*ps;
    uint32_t c = s[0];
    int len = 1;
    if (c == 0) return 0;
    if (c < 0x80) { *out = c; len = 1; }
    else if ((c & 0xE0) == 0xC0 && s[1]) { *out = ((c & 0x1F) << 6) | (s[1] & 0x3F); len = 2; }
    else if ((c & 0xF0) == 0xE0 && s[1] && s[2]) { *out = ((c & 0x0F) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F); len = 3; }
    else if ((c & 0xF8) == 0xF0 && s[1] && s[2] && s[3]) { *out = ((c & 0x07) << 18) | ((s[1] & 0x3F) << 12) | ((s[2] & 0x3F) << 6) | (s[3] & 0x3F); len = 4; }
    else { *out = '?'; len = 1; }
    *ps += len;
    return 1;
}

static Glyph *glyph_get(uint32_t cp, int px, int bold)
{
    if (!s_face) return NULL;
    uint32_t h = (cp * 2654435761u) ^ ((uint32_t)px * 40503u) ^ ((uint32_t)bold * 911382323u);
    h ^= h >> 15;
    uint32_t idx = h & (HSIZE - 1);
    for (int probe = 0; probe < 64; probe++) {
        Glyph *g = &s_tab[idx];
        if (!g->valid) break;
        if (g->cp == cp && g->px == px && g->bold == (uint8_t)bold) return g;
        idx = (idx + 1) & (HSIZE - 1);
    }

    /* 生成新字形 */
    if (s_cur_px != px) {
        if (FT_Set_Pixel_Sizes(s_face, 0, (FT_UInt)px)) return NULL;
        s_cur_px = px;
    }
    if (FT_Load_Char(s_face, cp, FT_LOAD_DEFAULT | FT_LOAD_TARGET_NORMAL)) return NULL;
    if (bold) {
        FT_Pos strength = (FT_Pos)(px * 64 / 24);
        FT_Outline_Embolden(&s_face->glyph->outline, strength);
    }
    if (FT_Render_Glyph(s_face->glyph, FT_RENDER_MODE_NORMAL)) return NULL;
    FT_GlyphSlot slot = s_face->glyph;
    int gw = slot->bitmap.width, gh = slot->bitmap.rows;

    /* 图集打包（按行） */
    if (gw > 0 && gh > 0) {
        if (s_ax + gw + 1 > ATLAS) { s_ax = 0; s_ay += s_rowh + 1; s_rowh = 0; }
        if (s_ay + gh + 1 > ATLAS) { atlas_reset(); }
    }
    Glyph ng;
    memset(&ng, 0, sizeof ng);
    ng.cp = cp; ng.px = (uint16_t)px; ng.bold = (uint8_t)bold; ng.valid = 1;
    ng.adv = (int16_t)(slot->advance.x >> 6);
    if (gw > 0 && gh > 0) {
        ng.ax = (int16_t)s_ax; ng.ay = (int16_t)s_ay;
        ng.w = (int16_t)gw; ng.h = (int16_t)gh;
        ng.left = (int16_t)slot->bitmap_left;
        ng.top = (int16_t)slot->bitmap_top;
        /* 把 FreeType 的 8 位覆盖率扩成 RGBA（白色 + alpha=覆盖率），对齐 GL_RGBA 图集 */
        size_t npix = (size_t)gw * (size_t)gh;
        unsigned char *rgba = (unsigned char *)malloc(npix * 4);
        if (rgba) {
            const unsigned char *src = slot->bitmap.buffer;
            for (size_t k = 0; k < npix; k++) {
                rgba[k * 4 + 0] = 255;
                rgba[k * 4 + 1] = 255;
                rgba[k * 4 + 2] = 255;
                rgba[k * 4 + 3] = src[k];
            }
            glBindTexture(GL_TEXTURE_2D, s_tex);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glTexSubImage2D(GL_TEXTURE_2D, 0, s_ax, s_ay, gw, gh, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
            free(rgba);
        }
        s_ax += gw + 1;
        if (gh > s_rowh) s_rowh = gh;
    }
    /* 写入哈希表 */
    idx = h & (HSIZE - 1);
    for (int probe = 0; probe < 64; probe++) {
        if (!s_tab[idx].valid) { s_tab[idx] = ng; return &s_tab[idx]; }
        idx = (idx + 1) & (HSIZE - 1);
    }
    return NULL;
}

/* 全局界面字号放大系数（相对原始设计稿的 1.0）：量测、绘制、段落排版统一放大，保证布局一致 */
#define TEXT_UI_SCALE 1.40f
static int ui_px(int px)
{
    int v = (int)((float)px * TEXT_UI_SCALE + 0.5f);
    return v < 1 ? 1 : v;
}

int text_measure(const char *s, int px, int bold)
{
    if (!s || !s_face) return 0;
    px = ui_px(px);
    int pen = 0;
    uint32_t cp;
    while (utf8_next(&s, &cp)) {
        if (cp == '\n') continue;
        Glyph *g = glyph_get(cp, px, bold);
        if (g) pen += g->adv;
    }
    return pen;
}

static void text_draw_raw(float x, float baseline, const char *s, int px, int bold, uint32_t col)
{
    if (!s || !s_face) return;
    float pen = x;
    uint32_t cp;
    while (utf8_next(&s, &cp)) {
        if (cp == '\n') { pen = x; baseline += px * 1.5f; continue; }
        Glyph *g = glyph_get(cp, px, bold);
        if (!g) continue;
        if (g->w > 0 && g->h > 0) {
            float gx = floorf(pen + g->left + 0.5f);
            float gy = floorf(baseline - g->top + 0.5f);
            g2_tex_quad(gx, gy, g->w, g->h, g->ax, g->ay, g->ax + g->w, g->ay + g->h, col);
        }
        pen += g->adv;
    }
}

void text_draw(float x, float baseline, const char *s, int px, int bold, uint32_t col)
{
    text_draw_raw(x, baseline, s, ui_px(px), bold, col);
}

void text_draw_spaced(float x, float baseline, const char *s, int px, int bold, uint32_t col, float spacing)
{
    if (!s || !s_face) return;
    px = ui_px(px);
    float pen = x;
    uint32_t cp;
    while (utf8_next(&s, &cp)) {
        Glyph *g = glyph_get(cp, px, bold);
        if (!g) continue;
        if (g->w > 0 && g->h > 0) {
            float gx = floorf(pen + g->left + 0.5f);
            float gy = floorf(baseline - g->top + 0.5f);
            g2_tex_quad(gx, gy, g->w, g->h, g->ax, g->ay, g->ax + g->w, g->ay + g->h, col);
        }
        pen += g->adv + spacing;
    }
}

/* ---------------------------------------------------------------- 换行排版 */

static int is_cjk(uint32_t c)
{
    return (c >= 0x2E80 && c <= 0x9FFF) || (c >= 0xF900 && c <= 0xFAFF) ||
           (c >= 0xFF00 && c <= 0xFFEF) || (c >= 0x3000 && c <= 0x303F) ||
           c == 0x2014 || c == 0x2026 || c == 0x00B7 || c == 0x201C || c == 0x201D;
}

typedef void (*line_cb)(void *ud, const char *start, int bytes, float width, int index, int last);

/* 把字符串拆成行；每行用 [start, start+bytes) 表示 */
static void text_break(const char *s, int px, int bold, float maxw, line_cb cb, void *ud)
{
    if (!s) return;
    const char *line_start = s;
    float line_w = 0.f;
    int line_idx = 0;
    const char *p = s;
    while (*p) {
        uint32_t cp;
        const char *tok_start = p;
        utf8_next(&p, &cp);

        if (cp == '\n') {
            cb(ud, line_start, (int)(tok_start - line_start), line_w, line_idx++, 0);
            line_start = p;
            line_w = 0.f;
            continue;
        }
        /* 计算该“排版单元”的范围与宽度 */
        const char *unit_end = p;
        float unit_w = 0.f;
        int is_space = (cp == ' ' || cp == '\t' || cp == 0x3000);
        if (!is_space && !is_cjk(cp)) {
            /* ASCII 单词：与后续 ASCII 连续字符合并 */
            const char *q = p;
            while (*q) {
                const char *q0 = q;
                uint32_t c2;
                utf8_next(&q, &c2);
                if (c2 == ' ' || c2 == '\n' || c2 == '\t' || is_cjk(c2)) { q = q0; break; }
            }
            unit_end = q;
        }
        for (const char *t = tok_start; t < unit_end;) {
            uint32_t c2;
            utf8_next(&t, &c2);
            Glyph *g = glyph_get(c2, px, bold);
            if (g) unit_w += g->adv;
        }
        p = unit_end; /* 整个单元已计入，跳过剩余字符 */
        if (is_space) {
            /* 行首空格忽略；行中空格超宽则在空格处换行 */
            if (line_w == 0.f) { line_start = unit_end; continue; }
            if (line_w + unit_w > maxw) {
                cb(ud, line_start, (int)(tok_start - line_start), line_w, line_idx++, 0);
                line_start = unit_end;
                line_w = 0.f;
                continue;
            }
            line_w += unit_w;
            continue;
        }
        if (line_w > 0.f && line_w + unit_w > maxw) {
            /* 去掉行尾空格 */
            const char *trim = tok_start;
            while (trim > line_start && (trim[-1] == ' ' || trim[-1] == '\t')) trim--;
            cb(ud, line_start, (int)(trim - line_start), line_w, line_idx++, 0);
            line_start = tok_start;
            line_w = 0.f;
        }
        if (unit_w > maxw && line_w == 0.f) {
            /* 单个单元超宽：硬切逐字输出 */
            const char *t = tok_start;
            const char *seg_start = t;
            float seg_w = 0.f;
            while (t < unit_end) {
                uint32_t c2;
                const char *t0 = t;
                utf8_next(&t, &c2);
                Glyph *g = glyph_get(c2, px, bold);
                float cw = g ? g->adv : 0.f;
                if (seg_w > 0.f && seg_w + cw > maxw) {
                    cb(ud, seg_start, (int)(t0 - seg_start), seg_w, line_idx++, 0);
                    seg_start = t0; seg_w = 0.f;
                }
                seg_w += cw;
            }
            line_start = seg_start;
            line_w = seg_w;
        } else {
            line_w += unit_w;
        }
    }
    cb(ud, line_start, (int)(p - line_start), line_w, line_idx, 1);
}

typedef struct { int lines; } CountCtx;
static void count_cb(void *ud, const char *s, int bytes, float w, int idx, int last)
{
    (void)s; (void)bytes; (void)w; (void)last;
    CountCtx *c = (CountCtx *)ud;
    if (idx + 1 > c->lines) c->lines = idx + 1;
}

float text_block_height(float maxw, float line_h, const char *s, int px, int bold)
{
    line_h *= TEXT_UI_SCALE;
    if (!s || !*s || !s_face) return line_h;
    px = ui_px(px);
    CountCtx c = { 0 };
    text_break(s, px, bold, maxw, count_cb, &c);
    if (c.lines < 1) c.lines = 1;
    return c.lines * line_h;
}

typedef struct {
    float x, top, line_h;
    int px, bold, align;
    uint32_t col;
} DrawCtx;

static void draw_line_cb(void *ud, const char *s, int bytes, float w, int idx, int last)
{
    (void)last;
    DrawCtx *d = (DrawCtx *)ud;
    char buf[1024];
    if (bytes > (int)sizeof(buf) - 1) bytes = (int)sizeof(buf) - 1;
    memcpy(buf, s, (size_t)bytes);
    buf[bytes] = 0;
    float x = d->x;
    if (d->align == 1) x -= w * 0.5f;
    else if (d->align == 2) x -= w;
    float baseline = d->top + idx * d->line_h + d->line_h * 0.5f + d->px * 0.36f;
    text_draw_raw(x, baseline, buf, d->px, d->bold, d->col);
}

float text_draw_block(float x, float top, float maxw, float line_h, const char *s, int px, int bold, uint32_t col, int align)
{
    line_h *= TEXT_UI_SCALE;
    if (!s || !*s) return top;
    px = ui_px(px);
    DrawCtx d = { x, top, line_h, px, bold, align, col };
    CountCtx c = { 0 };
    text_break(s, px, bold, maxw, draw_line_cb, &d);
    text_break(s, px, bold, maxw, count_cb, &c);
    if (c.lines < 1) c.lines = 1;
    return top + c.lines * line_h;
}