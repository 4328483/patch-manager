/* factory_hash.h — 固件 2026.26.300.12 原厂文件 SHA-256 基准表
 *
 * 基准值获取方式：在车机私有挂载命名空间（unshare -m）里卸载 /var/car-menu 对
 * /usr/tesla/UI/... 的 bind 覆盖后，对底层原厂文件执行 sha256sum。
 * 固件升级或新增补丁文件时，可在这里追加/修改对应文件名与 64 位 SHA-256。
 */
#ifndef PATCHMANAGER_FACTORY_HASH_H
#define PATCHMANAGER_FACTORY_HASH_H

#include <string.h>

typedef struct FactoryHashEntry {
    const char *name;     /* 目标文件名（补丁文件去掉 .patch 后缀） */
    const char *sha256;   /* 固件 2026.26.300.12 原厂文件 SHA-256 */
} FactoryHashEntry;

static const FactoryHashEntry PATCH_FACTORY_HASHES[] = {
    { "QtCar",
      "ce1e2b1f1c41d8bb531f986dbfbc919a727b58bc84fe13e7fed1b04ff9750e12" },
    { "libQtCarGUI.so.1.0.0",
      "b7dd5f29b211cd1a5b6996428984a2d79ed0638d262071b5e27aa233699d45f0" },
    { "ChromiumWebAppAdapter",
      "aba256427c51258129ed2305cb2057d080d1de7aa1c3ce5845a5ffc6f3419fc5" },
    { "libQtCarVAPI.so.1.0.0",
      "e755633e725083628f274643e3cbda6766b42deff382a56f5368618730864b67" },
    { "libQtCarUIFramework.so.1.0.0",
      "8064ed76fc1204150919aca21896bf2280f78eef02b86a5f44c3c89d66a9d0fd" },
    { "libQtCarUtils.so.1.0.0",
      "0f23fb29509982e93ddf5154e62deef08fbb36fe612ca1d5972e29c869e6d849" },
    { "QtCarServer",
      "b7af1f2618fe22add6447bd462a49f7ef98f124cf73af0fab029dd5ea647164a" },
};

static inline const char *factory_sha256_lookup(const char *name)
{
    for (size_t i = 0; i < sizeof PATCH_FACTORY_HASHES / sizeof PATCH_FACTORY_HASHES[0]; i++) {
        if (strcmp(PATCH_FACTORY_HASHES[i].name, name) == 0) return PATCH_FACTORY_HASHES[i].sha256;
    }
    return NULL;
}

#endif
