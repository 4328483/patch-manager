/* patch_io.h — 补丁读写公共工具（十六进制解析、文件块读取/写入、状态判定） */
#ifndef PATCHMANAGER_COMMON_PATCH_IO_H
#define PATCHMANAGER_COMMON_PATCH_IO_H

#include <stddef.h>

/* 解析长度为 len 字节的十六进制字符串；len 超过 max_len 或格式错误返回 -1 */
int patch_parse_hex(const char *hex, int len, unsigned char *out, int max_len);

/* 把字节格式化为小写十六进制字符串（自动截断并 NUL 结尾） */
void patch_format_hex(const unsigned char *bytes, int len, char *out, size_t cap);

/* 从 path 的 offset 读取 len 字节并格式化为十六进制；失败时写 err 并返回 -1 */
int patch_read_hex(const char *path, long offset, int len,
                   char *hex_out, size_t hex_cap, char *err, size_t errcap);

/* 把 bytes 写入 path 的 offset（成功后 fsync）；失败时写 err 并返回 -1 */
int patch_write_block(const char *path, long offset, const unsigned char *bytes, int len,
                      char *err, size_t errcap);

/* 比较当前机器码：返回 0=原厂，1=已打补丁，-1=未知 */
int patch_code_state(const char *code, const char *orig, const char *applied);

#endif
