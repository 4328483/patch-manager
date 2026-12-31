/* sha256.h — 文件 SHA-256 计算（自包含实现，不依赖 OpenSSL） */
#ifndef PATCHMANAGER_SHA256_H
#define PATCHMANAGER_SHA256_H

/* 计算文件 SHA-256，输出 64 位小写十六进制 + '\0' 到 out_hex（至少 65 字节）。
 * 成功返回 0，打不开/读取失败返回 -1。 */
int sha256_file_hex(const char *path, char out_hex[65]);

#endif
