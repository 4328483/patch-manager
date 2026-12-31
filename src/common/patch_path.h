/* patch_path.h — 车机补丁文件路径的统一解析（各功能模块共用）
 *
 * 规则：
 *   1. 对应环境变量非空时直接使用该路径；
 *   2. 否则在 PATCHMANAGER_PATCH_DIR（默认 /var/wany/patchmanager/patch）下查找
 *      <file_name>.patch → <file_name> → 回退 <file_name>.patch。
 */
#ifndef PATCHMANAGER_COMMON_PATCH_PATH_H
#define PATCHMANAGER_COMMON_PATCH_PATH_H

const char *patch_path_named(const char *env_name, const char *file_name);
const char *patch_path_gui(void);
int patch_file_exists(const char *path);

#endif
