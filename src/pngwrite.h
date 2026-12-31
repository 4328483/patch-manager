/* pngwrite.h — 极简 PNG 写出（RGBA8，zlib 压缩） */
#ifndef PATCHMANAGER_PNGWRITE_H
#define PATCHMANAGER_PNGWRITE_H

/* data 为自上而下的 RGBA8 像素；成功返回 0 */
int png_write_rgba(const char *path, const unsigned char *data, int w, int h);

#endif