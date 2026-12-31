/* drive_patch.h — 「驾驶动态」P06 / P10 补丁配置（libQtCarGUI.so.1.0.0）
 *
 * 2 个开关共用 libQtCarGUI.so.1.0.0 补丁文件（patch_path_gui()）：
 *   01 P06 VehicleUtils::hasTractionControlSlider @ 59480576：e9db05adfd → b001c39090
 *   02 P10 switchLabels 加速模式显示三档（2 处一起开关）：
 *      36263927 强制进性能分支：0f8593000000 → e99400000090
 *      36264120 强制出三档：7579 → eb79
 */
#ifndef PATCHMANAGER_DRIVE_PATCH_H
#define PATCHMANAGER_DRIVE_PATCH_H

#define DRIVE_PATCH_COUNT 2
#define DRIVE_MAX_WRITES 2

typedef struct DrivePatchWrite {
    long offset;             /* 文件内字节偏移 */
    int  len;                /* 机器码字节数 */
    const char *orig;        /* 原厂机器码（十六进制字符串） */
    const char *applied;     /* 补丁后机器码 */
} DrivePatchWrite;

typedef struct DrivePatchDef {
    const char *id;          /* 序号：01 / 02 */
    const char *title;       /* 界面标题 */
    const char *func;        /* 说明分组 */
    const char *detail;      /* 改动说明 */
    int write_n;             /* 该开关包含的写入点数量（1..DRIVE_MAX_WRITES） */
    DrivePatchWrite w[DRIVE_MAX_WRITES];
} DrivePatchDef;

extern const DrivePatchDef DRIVE_PATCH_DEFS[DRIVE_PATCH_COUNT];
extern const char *const DRIVE_PATCH_FILE_NAME;

typedef struct DrivePatchItem {
    int  state;      /* 1 = 已开启（补丁字节），0 = 已关闭（原厂字节），-1 = 未知/读取失败/部分写入 */
    int  ok;         /* 本次读取是否成功 */
    char code[128];  /* 实际读到的机器码（多处用 " / " 连接） */
    char err[256];   /* 失败原因 */
} DrivePatchItem;

typedef struct DrivePatches {
    DrivePatchItem items[DRIVE_PATCH_COUNT];
    int on_n;        /* 已开启数量 */
    int unknown_n;   /* 未知/读取失败数量 */
} DrivePatches;

int drive_patch_read_all(DrivePatches *fp);
int drive_patch_read_item(DrivePatches *fp, int idx);
int drive_patch_set_item(DrivePatches *fp, int idx, int on);
const char *drive_patch_path(void);

#endif
