/* pngwrite.c */
#include "pngwrite.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

static void be32(unsigned char *p, unsigned v)
{
    p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16);
    p[2] = (unsigned char)(v >> 8);  p[3] = (unsigned char)v;
}

static void chunk(FILE *f, const char *type, const unsigned char *data, unsigned len)
{
    unsigned char hdr[8];
    be32(hdr, len);
    memcpy(hdr + 4, type, 4);
    fwrite(hdr, 1, 8, f);
    if (len) fwrite(data, 1, len, f);
    uLong crc = crc32(0, (const Bytef *)type, 4);
    if (len) crc = crc32(crc, data, len);
    unsigned char c[4];
    be32(c, (unsigned)crc);
    fwrite(c, 1, 4, f);
}

int png_write_rgba(const char *path, const unsigned char *data, int w, int h)
{
    size_t raw_len = (size_t)h * (1 + (size_t)w * 4);
    unsigned char *raw = (unsigned char *)malloc(raw_len);
    if (!raw) return -1;
    for (int y = 0; y < h; y++) {
        unsigned char *dst = raw + (size_t)y * (1 + (size_t)w * 4);
        dst[0] = 0;
        memcpy(dst + 1, data + (size_t)y * w * 4, (size_t)w * 4);
    }
    uLongf clen = compressBound((uLong)raw_len);
    unsigned char *comp = (unsigned char *)malloc(clen);
    if (!comp) { free(raw); return -1; }
    if (compress2(comp, &clen, raw, (uLong)raw_len, 6) != Z_OK) { free(raw); free(comp); return -1; }
    free(raw);

    FILE *f = fopen(path, "wb");
    if (!f) { free(comp); return -1; }
    static const unsigned char sig[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };
    fwrite(sig, 1, 8, f);
    unsigned char ihdr[13];
    be32(ihdr, (unsigned)w);
    be32(ihdr + 4, (unsigned)h);
    ihdr[8] = 8; ihdr[9] = 6; ihdr[10] = 0; ihdr[11] = 0; ihdr[12] = 0;
    chunk(f, "IHDR", ihdr, 13);
    /* IDAT 可分块，这里单块即可 */
    size_t max_chunk = 1u << 30;
    size_t off = 0;
    while (off < clen) {
        size_t n = clen - off;
        if (n > max_chunk) n = max_chunk;
        chunk(f, "IDAT", comp + off, (unsigned)n);
        off += n;
    }
    chunk(f, "IEND", NULL, 0);
    fclose(f);
    free(comp);
    return 0;
}