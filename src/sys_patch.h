/* sys_patch.h — 「系统功能」补丁配置
 *
 * 01 配置变化后不自动重启（libQtCarUtils.so.1.0.0）：
 *      4704979：0f84b7040000 -> e94803000090
 * 02 远程摄像头访问（GUI 5 处 + VAPI 5 处 + QtCarServer 5 处，共 15 处）：
 *      三个文件中的 hasWebcamCapabilities / hasMobileDashcamViewer / hasWebcamFeature /
 *      webcamEnabled / mobileDashcamViewerEnabled 按 2026.26.300.12 固件定位。
 * 03 喷漆车间自定义车膜（libQtCarGUI.so.1.0.0，3 处）：
 *      updateCopiedSkinBtns / onCachedFileChanged / onUsbAssetLoaded 的 CN 地区拦截跳转改为无条件跳转。
 */
#ifndef PATCHMANAGER_SYS_PATCH_H
#define PATCHMANAGER_SYS_PATCH_H

#define SYS_PATCH_COUNT 3
#define SYS_MAX_WRITES 15

#define SYS_PATCH_FILE_UTILS  "libQtCarUtils.so.1.0.0"
#define SYS_PATCH_FILE_GUI    "libQtCarGUI.so.1.0.0"
#define SYS_PATCH_FILE_VAPI   "libQtCarVAPI.so.1.0.0"
#define SYS_PATCH_FILE_SERVER "QtCarServer"

typedef struct SysPatchWrite {
    long offset;             /* 文件内字节偏移 */
    int  len;                /* 机器码字节数 */
    const char *orig;        /* 原厂机器码（十六进制字符串） */
    const char *applied;     /* 补丁后机器码 */
    const char *file;        /* 所属补丁文件 */
} SysPatchWrite;

typedef struct SysPatchDef {
    const char *id;          /* 序号：01 ~ 03 */
    const char *title;       /* 界面标题 */
    const char *func;        /* 说明分组 */
    const char *detail;      /* 改动说明 */
    int write_n;             /* 写入点数，最大 SYS_MAX_WRITES */
    SysPatchWrite w[SYS_MAX_WRITES];
} SysPatchDef;

extern const SysPatchDef SYS_PATCH_DEFS[SYS_PATCH_COUNT];
extern const char *const SYS_PATCH_FILE_NAME;

typedef struct SysPatchItem {
    int  state;      /* 1 = 已开启（全部补丁字节），0 = 已关闭（全部原厂字节），-1 = 未知/不一致/读取失败 */
    int  ok;         /* 本次读取是否成功 */
    int  write_n;    /* 本项实际检查的写入点数 */
    int  applied_n;  /* 读到补丁值的点数 */
    int  orig_n;     /* 读到原厂值的点数 */
    int  bad_n;      /* 读到未知值的点数 */
    char code[40];   /* 首个读到的机器码（十六进制，便于界面/错误提示） */
    char err[160];   /* 失败原因或部分不一致说明 */
} SysPatchItem;

typedef struct SysPatches {
    SysPatchItem items[SYS_PATCH_COUNT];
    int on_n;        /* 已开启数量 */
    int unknown_n;   /* 未知/读取失败数量 */
} SysPatches;

int sys_patch_read_all(SysPatches *sp);
int sys_patch_read_item(SysPatches *sp, int idx);
int sys_patch_set_item(SysPatches *sp, int idx, int on);
const char *sys_patch_path(void);
const char *sys_patch_path_for(const char *file_name);

#endif
