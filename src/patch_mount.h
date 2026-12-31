/* patch_mount.h — patch 目录扫描与挂载状态检测（首页「挂载状态」用）
 *
 * 规则：patch 目录（默认 /var/wany/patchmanager/patch）下每个文件 <name>.patch
 * 对应系统文件 <target_dir>/<name>（target_dir 默认 /usr/tesla/UI/lib，可再试 /usr/tesla/UI/bin 等）。
 * 挂载检测：优先解析 /proc/self/mountinfo，取出目标路径最上层挂载的来源文件：
 *   - 来源就是本目录补丁文件 -> 本目录已挂载（mounted=1, mount_state=PATCH_MOUNT_SELF）
 *   - 来源是其它路径（如 /var/car-menu/QtCar）-> 其它来源挂载（mount_state=PATCH_MOUNT_OTHER，
 *     mount_source 保存解析出的来源文件路径，界面显示并提供「覆盖挂载 / 卸载」）
 *   - 没有任何挂载 -> 未挂载；同时保留 stat dev+ino 比较作为硬链接/降级兜底。
 *
 * 环境变量（仅测试/预览用）：
 *   PATCHMANAGER_PATCH_DIR     覆盖补丁目录
 *   PATCHMANAGER_TARGET_DIR    覆盖目标目录（只查这一个目录）
 *   PATCHMANAGER_MOUNTINFO     覆盖 mountinfo 文件路径（默认 /proc/self/mountinfo）
 */
#ifndef PATCHMANAGER_PATCH_MOUNT_H
#define PATCHMANAGER_PATCH_MOUNT_H

#include <stddef.h>

#define PATCH_DIR_DEFAULT       "/var/wany/patchmanager/patch"
#define PATCH_TARGET_DIR_DEFAULT "/usr/tesla/UI/lib"
#define PATCH_MOUNT_MAX         16
#define PATCH_REQUIRED_MAX      8
#define PATCH_MOUNTINFO_DEFAULT "/proc/self/mountinfo"

enum {
    PATCH_MOUNT_NONE  = 0,   /* 未挂载 */
    PATCH_MOUNT_SELF  = 1,   /* 本目录补丁文件已挂载生效 */
    PATCH_MOUNT_OTHER = 2    /* 被其它来源文件挂载 */
};

typedef struct PatchEntry {
    char file[256];       /* 补丁目录里的文件名，如 libQtCarGUI.so.1.0.0.patch */
    char target[512];     /* 对应系统文件路径，如 /usr/tesla/UI/lib/libQtCarGUI.so.1.0.0 */
    int  mounted;         /* 1 = 本目录补丁文件已生效（mount_state == PATCH_MOUNT_SELF） */
    int  mount_state;     /* PATCH_MOUNT_NONE / SELF / OTHER */
    int  target_ok;       /* 目标文件是否存在 */
    char mount_source[512]; /* 顶层挂载来源文件路径（其它来源时显示） */
    char sha256[65];      /* 补丁文件 SHA-256 */
    char factory_sha256[65]; /* 原厂基准 SHA-256（来自 factory_hash.h） */
    int  sha_ok;          /* 1 = SHA-256 计算成功 */
    int  factory_known;   /* 1 = 有原厂基准 */
    int  sha_match;       /* 1 与原厂一致，0 已修改，-1 未知/失败 */
} PatchEntry;

typedef struct PatchMissing {
    char name[128];       /* 缺少的补丁文件名（不带 .patch），如 libQtCarVAPI.so.1.0.0 */
    char source[512];     /* 系统里对应的目标文件路径，复制来源 */
    int  source_ok;       /* 系统目标文件是否存在 */
} PatchMissing;

typedef struct PatchMounts {
    PatchEntry items[PATCH_MOUNT_MAX];
    int  n;
    int  dir_ok;          /* 补丁目录能否打开 */
    int  mounted_n;       /* 本目录补丁已生效数量 */
    int  other_n;         /* 被其它来源挂载数量 */
    char dir[512];        /* 实际扫描的补丁目录 */
    char err[160];        /* 目录打开失败原因 */
    PatchMissing missing[PATCH_REQUIRED_MAX];
    int  missing_n;       /* 功能需要的挂载文件中，补丁目录里缺少的数量 */
} PatchMounts;

const char *patch_mount_dir(void);
void patch_mounts_scan(PatchMounts *pm);
/* 单个补丁文件状态：不存在 / 存在未挂载 / 已挂载生效 */
enum {
    PATCH_FILE_MISSING   = 0,
    PATCH_FILE_UNMOUNTED = 1,
    PATCH_FILE_MOUNTED   = 2
};
int patch_file_mount_status(const char *patch_path);
/* 把缺少的功能挂载文件从系统目标路径复制到补丁目录（<name>.patch），完成后自动重新扫描。
 * 全部成功返回 0 并写入 copied_n；有任一文件失败返回 -1，err 写入原因，已成功的仍会保留。 */
int  patch_mounts_copy_missing(PatchMounts *pm, int *copied_n, char *err, size_t errcap);

/* 手动挂载/卸载（mount --bind / umount2）。成功返回 0，失败返回 -1 并写入 err */
int  patch_mount_bind(const char *patch_path, const char *target, char *err, size_t errcap);
int  patch_mount_unbind(const char *target, char *err, size_t errcap);
/* 卸载目标上的所有挂载层（如本目录覆盖层 + 下层 /var/car-menu），恢复底层文件 */
int  patch_mount_unbind_all(const char *target, char *err, size_t errcap);

#endif