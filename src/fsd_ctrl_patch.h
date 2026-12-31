/* fsd_ctrl_patch.h — 「FSD控制权」补丁配置（12 个函数，每个函数 GUI + VAPI 各 1 处）
 *
 * 2026.26.300.12 固件偏移，所有函数入口统一写入：
 *   b001c39090 = mov al,1 ; ret ; nop ; nop（恒 true）
 *
 * VehicleUtils（GUI + VAPI 各 1 处）：
 *   hasFSDControl                      GUI 63984896 / VAPI 7694848
 *   isCarLocalizedToFsdApprovedRegion   GUI 63970928 / VAPI 7680880
 *   hasFsdApp                           GUI 63847264 / VAPI 7557216
 *   allowFSDControl                     GUI 63994528 / VAPI 7704480
 *   allowAutoEnableFsd                  GUI 63850112 / VAPI 7560064
 *   hasStartFsdFromPark                 GUI 63993424 / VAPI 7703376
 *   startFsdFromFsdPanelEnabled         GUI 63993856 / VAPI 7703808
 *   enableStartFsdFromParkPreference    GUI 63993696 / VAPI 7703648
 *   hasFsdDestinationBehavior           GUI 63994016 / VAPI 7703968
 * DasUtils（GUI + VAPI 各 1 处）：
 *   startFsdFromParkEnabled             GUI 47030848 / VAPI 7970432
 *   hasFullSelfDriving                  GUI 47029488 / VAPI 7969072
 *   fullSelfDrivingEnabled              GUI 47029616 / VAPI 7969200
 */
#ifndef PATCHMANAGER_FSD_CTRL_PATCH_H
#define PATCHMANAGER_FSD_CTRL_PATCH_H

#define FSD_CTRL_PATCH_COUNT 12
#define FSD_CTRL_MAX_WRITES 2

#define FSD_CTRL_FILE_GUI  "libQtCarGUI.so.1.0.0"
#define FSD_CTRL_FILE_VAPI "libQtCarVAPI.so.1.0.0"

typedef struct FsdCtrlPatchWrite {
    long offset;             /* 文件内字节偏移 */
    int  len;                /* 机器码字节数 */
    const char *orig;        /* 原厂机器码（十六进制字符串） */
    const char *applied;     /* 补丁后机器码 */
    const char *file;        /* 所属补丁文件 */
} FsdCtrlPatchWrite;

typedef struct FsdCtrlPatchDef {
    const char *id;          /* 序号：01 ~ 12 */
    const char *title;       /* 界面标题 */
    const char *func;        /* 函数名 */
    const char *detail;      /* 改动说明 */
    int write_n;             /* 写入点数，最大 FSD_CTRL_MAX_WRITES */
    FsdCtrlPatchWrite w[FSD_CTRL_MAX_WRITES];
} FsdCtrlPatchDef;

extern const FsdCtrlPatchDef FSD_CTRL_PATCH_DEFS[FSD_CTRL_PATCH_COUNT];
extern const char *const FSD_CTRL_PATCH_FILE_NAME;

typedef struct FsdCtrlPatchItem {
    int  state;      /* 1 = 已开启（全部补丁字节），0 = 已关闭（全部原厂字节），-1 = 未知/不一致/读取失败 */
    int  ok;         /* 本次读取是否成功 */
    int  write_n;    /* 本项实际检查的写入点数 */
    int  applied_n;  /* 读到补丁值的点数 */
    int  orig_n;     /* 读到原厂值的点数 */
    int  bad_n;      /* 读到未知值的点数 */
    char code[40];   /* 首个读到的机器码（十六进制，便于界面/错误提示） */
    char err[160];   /* 失败原因或部分不一致说明 */
} FsdCtrlPatchItem;

typedef struct FsdCtrlPatches {
    FsdCtrlPatchItem items[FSD_CTRL_PATCH_COUNT];
    int on_n;        /* 已开启数量 */
    int unknown_n;   /* 未知/读取失败数量 */
} FsdCtrlPatches;

int fsd_ctrl_patch_read_all(FsdCtrlPatches *fp);
int fsd_ctrl_patch_read_item(FsdCtrlPatches *fp, int idx);
int fsd_ctrl_patch_set_item(FsdCtrlPatches *fp, int idx, int on);
const char *fsd_ctrl_patch_path(void);
const char *fsd_ctrl_patch_path_for(const char *file_name);

#endif
