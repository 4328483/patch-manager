#include "patch_io.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int hexval(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

int patch_parse_hex(const char *h, int len, unsigned char *out, int max_len)
{
    if (!h || !out || len < 1 || max_len < 1 || len > max_len) return -1;
    if ((int)strlen(h) != len * 2) return -1;
    for (int i = 0; i < len; i++) {
        int hi = hexval(h[i * 2]), lo = hexval(h[i * 2 + 1]);
        if (hi < 0 || lo < 0) return -1;
        out[i] = (unsigned char)((hi << 4) | lo);
    }
    return 0;
}

void patch_format_hex(const unsigned char *bytes, int len, char *out, size_t cap)
{
    if (!out || cap == 0) return;
    size_t pos = 0;
    out[0] = 0;
    for (int i = 0; i < len && pos + 2 < cap; i++) {
        int n = snprintf(out + pos, cap - pos, "%02x", bytes[i]);
        if (n < 2) break;
        pos += 2;
    }
}

int patch_read_hex(const char *path, long offset, int len,
                   char *hex_out, size_t hex_cap, char *err, size_t errcap)
{
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        if (err && errcap) snprintf(err, errcap, "无法打开补丁文件 %s（%s）", path, strerror(errno));
        return -1;
    }
    unsigned char b[32];
    if (len < 1) len = 1;
    if (len > (int)sizeof b) len = (int)sizeof b;
    errno = 0;
    ssize_t n = pread(fd, b, (size_t)len, (off_t)offset);
    int e = errno;
    close(fd);
    if (n < 0) {
        if (err && errcap) snprintf(err, errcap, "读取失败（%s）", strerror(e));
        return -1;
    }
    if (n != len) {
        if (err && errcap)
            snprintf(err, errcap, "文件长度不足（偏移 %lld 只读到 %ld 字节）",
                     (long long)offset, (long)n);
        return -1;
    }
    patch_format_hex(b, len, hex_out, hex_cap);
    return 0;
}

int patch_write_block(const char *path, long offset, const unsigned char *bytes, int len,
                      char *err, size_t errcap)
{
    int fd = open(path, O_RDWR);
    if (fd < 0) {
        if (err && errcap)
            snprintf(err, errcap, "写入失败：无法打开补丁文件 %s（%s）", path, strerror(errno));
        return -1;
    }
    errno = 0;
    ssize_t w = pwrite(fd, bytes, (size_t)len, (off_t)offset);
    int e = errno;
    if (w == len) fsync(fd);
    close(fd);
    if (w != len) {
        if (err && errcap) {
            if (w < 0) snprintf(err, errcap, "写入失败：%s", strerror(e));
            else snprintf(err, errcap, "写入失败：只写入 %ld 字节", (long)w);
        }
        return -1;
    }
    return 0;
}

int patch_code_state(const char *code, const char *orig, const char *applied)
{
    if (!code || !orig || !applied) return -1;
    if (strcmp(code, orig) == 0) return 0;
    if (strcmp(code, applied) == 0) return 1;
    return -1;
}
