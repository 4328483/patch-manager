/* ota_patch.h — 「OTA屏蔽与弹窗」补丁配置（libQtCarGUI.so.1.0.0）
 *
 * 4 个开关共用欢迎动画同一份补丁文件（patch_path_gui()），每个开关对应一段 4 字节机器码：
 *   12  关闭 OTA（SoftwareInstallPopup::canUpdate 返回 0，唯一门控点）
 *   5a  屏蔽更新弹窗/图标：ScheduleStatusBarItem::updateAvailableChanged
 *   5b  屏蔽更新弹窗/图标：SoftwareUpdateStatusItem::updateIcon
 *   5c  屏蔽更新弹窗/图标：SoftwareUpdateManager::gearChanged（整函数直接返回）
 */
#ifndef PATCHMANAGER_OTA_PATCH_H
#define PATCHMANAGER_OTA_PATCH_H

#define OTA_PATCH_COUNT 4

typedef struct OtaPatchDef {
    const char *id;          /* 序号：12 / 5a / 5b / 5c */
    const char *title;       /* 界面标题 */
    const char *func;        /* 目标函数 */
    const char *detail;      /* 改动说明 */
    long offset;             /* 文件内字节偏移 */
    int  len;                /* 改动字节数（每项可不同） */
    const char *orig;        /* 原厂 len 字节（十六进制字符串） */
    const char *applied;     /* 补丁后 len 字节 */
} OtaPatchDef;

extern const OtaPatchDef OTA_PATCH_DEFS[OTA_PATCH_COUNT];
extern const char *const OTA_PATCH_FILE_NAME;

typedef struct OtaPatchItem {
    int  state;      /* 1 = 已开启（补丁字节），0 = 已关闭（原厂字节），-1 = 未知/读取失败 */
    int  ok;         /* 本次读取是否成功 */
    char code[32];   /* 实际读到的十六进制字节 */
    char err[160];   /* 失败原因 */
} OtaPatchItem;

typedef struct OtaPatches {
    OtaPatchItem items[OTA_PATCH_COUNT];
    int on_n;        /* 已开启数量 */
    int unknown_n;   /* 未知/读取失败数量 */
} OtaPatches;

int ota_patch_read_all(OtaPatches *op);
int ota_patch_read_item(OtaPatches *op, int idx);
int ota_patch_set_item(OtaPatches *op, int idx, int on);
const char *ota_patch_path(void);

#endif
